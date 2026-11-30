"""Windows-only, offline probe: publish a staged file without replacing a destination.

Uses synthetic bytes under a TemporaryDirectory only. Not used by the application.
"""
import ctypes as c
from ctypes import wintypes as w
from enum import Enum
import os
from pathlib import Path
import stat
import subprocess
import sys
import tempfile


class Outcome(Enum):
    PUBLISHED = 'published'
    EXISTING = 'existing regular file; stage preserved'
    BLOCKED = 'not published; stage preserved'


def api():
    dll = c.WinDLL('kernel32', use_last_error=True)
    dll.MoveFileExW.argtypes = [w.LPCWSTR, w.LPCWSTR, w.DWORD]
    dll.MoveFileExW.restype = w.BOOL
    dll.CreateFileW.argtypes = [w.LPCWSTR, w.DWORD, w.DWORD, w.LPVOID, w.DWORD, w.DWORD, w.HANDLE]
    dll.CreateFileW.restype = w.HANDLE
    dll.CloseHandle.argtypes = [w.HANDLE]
    dll.CloseHandle.restype = w.BOOL
    return dll


def attributes(path):
    try:
        return path.lstat()
    except FileNotFoundError:
        return None


def plain(info, kind):
    return (info is not None and kind(info.st_mode)
            and not (info.st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT))


def publish(kernel, stage, output, name):
    # Candidate name is from a matched file frame, not a shell parameter. This
    # prototype accepts only a regular, nonempty, single-link top-level file.
    if (not name or os.path.isreserved(name) or name.endswith((' ', '.'))
            or any(ch in '<>:"/\\|?*' or ord(ch) < 32 for ch in name)
            or name.lower().endswith(('.part', '.ytdl')) or '.part-frag' in name.lower()):
        return Outcome.BLOCKED
    src, dst = stage / name, output / name
    try:
        if (stage == output or stage.parent != output or not stage.is_absolute()
                or not all(plain(attributes(path), stat.S_ISDIR) for path in (output, stage))
                or output.resolve(strict=True) != output or stage.resolve(strict=True) != stage):
            return Outcome.BLOCKED
        data = attributes(src)
        if not plain(data, stat.S_ISREG) or data.st_size <= 0 or data.st_nlink != 1:
            return Outcome.BLOCKED
        # No REPLACE_EXISTING or COPY_ALLOWED: refuse conflicts and volume changes
        # in the OS operation itself, never retry using copy/delete.
        if kernel.MoveFileExW(str(src), str(dst), 0):
            return Outcome.PUBLISHED
        error = c.get_last_error()
        # Do not infer a skip from access denied, directory collisions or a
        # reported path alone. Recheck that the conflict is a regular file.
        if error in (80, 183) and plain(attributes(dst), stat.S_ISREG):
            return Outcome.EXISTING
        return Outcome.BLOCKED
    except OSError:
        return Outcome.BLOCKED


def snapshot(path):
    return path.read_bytes(), path.stat().st_mtime_ns


def fixture(root):
    output = root / 'output'
    output.mkdir()
    stage = output / 'stage'
    stage.mkdir()
    (output / 'unrelated.bin').write_bytes(b'keep')
    (output / 'Old [id].mp4.part').write_bytes(b'old partial')
    (stage / 'First [id].mp4').write_bytes(b'complete first')
    (stage / 'Second [id2].mp4').write_bytes(b'complete second')
    (stage / 'Second [id2].mp4.part').write_bytes(b'incomplete')
    return stage, output


def run_case(kernel, tmp, case):
    stage, output = fixture(tmp)
    name = 'First [id].mp4'
    src, dst = stage / name, output / name
    protected = {path: snapshot(path) for path in (output / 'unrelated.bin', output / 'Old [id].mp4.part',
                                                   stage / 'Second [id2].mp4.part')}
    original_stage = snapshot(src)
    published = case in ('fresh', 'interrupt-after-first', 'second-blocked')
    if case == 'existing' or case == 'case-insensitive-existing':
        existing = dst if case == 'existing' else output / name.upper()
        existing.write_bytes(b'old final')
        protected[existing] = snapshot(existing)
        assert publish(kernel, stage, output, name) == Outcome.EXISTING
    elif case == 'directory-collision':
        dst.mkdir()
        keep = dst / 'keep.bin'
        keep.write_bytes(b'keep child')
        protected[keep] = snapshot(keep)
        assert publish(kernel, stage, output, name) == Outcome.BLOCKED
    elif case == 'source-busy':
        # Read access only, no delete sharing: another process can hold this
        # handle in practice; the OS enforces the sharing mode in this test too.
        handle = kernel.CreateFileW(str(src), 0x80000000, 1, None, 3, 0x80, None)
        assert handle not in (None, c.c_void_p(-1).value), c.get_last_error()
        try:
            assert publish(kernel, stage, output, name) == Outcome.BLOCKED
        finally:
            assert kernel.CloseHandle(handle)
    elif case == 'late-conflict':
        assert attributes(dst) is None
        with dst.open('xb') as competing:
            competing.write(b'created after the initial check')
        protected[dst] = snapshot(dst)
        assert publish(kernel, stage, output, name) == Outcome.EXISTING
    elif case == 'foreign-stage':
        outside = tmp / 'outside'
        outside.mkdir()
        other = outside / name
        other.write_bytes(b'not ours')
        protected[other] = snapshot(other)
        assert publish(kernel, outside, output, name) == Outcome.BLOCKED
    elif case == 'hardlinked-source':
        alias = tmp / 'source-alias.bin'
        os.link(src, alias)
        protected[alias] = snapshot(alias)
        assert publish(kernel, stage, output, name) == Outcome.BLOCKED
    elif case == 'malformed-name':
        for bad in ('../escape.mp4', 'First [id].mp4:stream', 'First [id].mp4.', 'NUL.mp4',
                    'Second [id2].mp4.part', 'missing.mp4'):
            assert publish(kernel, stage, output, bad) == Outcome.BLOCKED, bad
        assert not (tmp / 'escape.mp4').exists()
    elif case == 'second-blocked':
        assert publish(kernel, stage, output, name) == Outcome.PUBLISHED
        folder = output / 'Second [id2].mp4'
        folder.mkdir()
        (folder / 'keep').write_bytes(b'keep')
        protected[folder / 'keep'] = snapshot(folder / 'keep')
        assert publish(kernel, stage, output, folder.name) == Outcome.BLOCKED
    elif case.startswith('interrupt-'):
        # Abrupt child exit without finally/cleanup at an exact boundary.
        reply = subprocess.run([sys.executable, '-B', __file__, '--worker', str(tmp), case], timeout=10)
        assert reply.returncode == 23, reply.returncode
    else:
        assert case == 'fresh' and publish(kernel, stage, output, name) == Outcome.PUBLISHED
    assert all(snapshot(path) == old for path, old in protected.items()), case
    if published:
        assert not src.exists() and snapshot(dst) == original_stage, case
    else:
        assert snapshot(src) == original_stage, case
        if case not in ('existing', 'case-insensitive-existing', 'directory-collision', 'late-conflict'):
            assert not dst.exists(), case
    assert (stage / 'Second [id2].mp4').read_bytes() == b'complete second'
    second = output / 'Second [id2].mp4'
    assert second.is_dir() if case == 'second-blocked' else not second.exists()
    print(f'PASS {case}', flush=True)


def main():
    if os.name != 'nt' or not __debug__:
        raise SystemExit('Requires Windows and Python assertions enabled')
    kernel = api()
    if len(sys.argv) == 4 and sys.argv[1] == '--worker':
        tmp, case = Path(sys.argv[2]), sys.argv[3]
        # Worker accepts only a probe directory placed in the system temp tree.
        assert tmp.parent == Path(tempfile.gettempdir()).resolve(strict=True) and tmp.name.startswith('r08-publish-')
        assert case in ('interrupt-before-first', 'interrupt-after-first')
        if case == 'interrupt-after-first':
            assert publish(kernel, tmp / 'output' / 'stage', tmp / 'output', 'First [id].mp4') == Outcome.PUBLISHED
        os._exit(23)
    for case in ('fresh', 'existing', 'case-insensitive-existing', 'directory-collision',
                 'source-busy', 'late-conflict', 'foreign-stage', 'hardlinked-source', 'malformed-name',
                 'interrupt-before-first', 'interrupt-after-first', 'second-blocked'):
        with tempfile.TemporaryDirectory(prefix='r08-publish-') as tmp:
            run_case(kernel, Path(tmp).resolve(strict=True), case)


if __name__ == '__main__':
    main()
