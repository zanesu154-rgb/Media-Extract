"""Standalone yt-dlp interactive playlist contract; synthetic local metadata only."""
import json
from pathlib import Path
from queue import Queue
import subprocess
import sys
import tempfile
from threading import Thread
from time import monotonic

CANDIDATE = 'MD_LIST_CANDIDATES:'
SELECTED = 'MD_LIST_SELECTED:'
CANDIDATE_TEMPLATE = ('pre_process:' + CANDIDATE
                      + '[%(.{id,playlist_id,playlist_index})j,%(formats.:.{format_id,height})j]')
SELECTED_TEMPLATE = 'video:' + SELECTED + '%(.{id,playlist_id,playlist_index,format_id})j'


def entry(ids):
    return {
        '_type': 'video', 'id': 'repeated', 'title': 'Same title',
        'extractor': 'generic', 'extractor_key': 'Generic',
        'formats': [{'format_id': fmt, 'ext': 'mp4', 'vcodec': 'avc1', 'acodec': 'aac',
                     'height': height, 'url': 'https://example.invalid/not-fetched.mp4'}
                    for fmt, height in ids],
    }


def emit_frames(stream, lines):
    try:
        for line in stream:
            lines.put(line.rstrip('\r\n'))
    except Exception as exc:
        lines.put(exc)
    finally:
        lines.put(None)


def probe(base, root, entries, steps):
    fixture = root / 'synthetic.json'
    fixture.write_text(json.dumps({'_type': 'playlist', 'id': 'fixture-list', 'title': 'Fixture',
                                   'extractor': 'generic', 'extractor_key': 'Generic',
                                   'entries': [entry(ids) for ids in entries]}), encoding='utf-8')
    # A file, not a pipe, prevents diagnostic output from blocking the child.
    with tempfile.TemporaryFile() as stderr:
        with subprocess.Popen(base + ['--load-info-json', str(fixture)], cwd=root, stdin=subprocess.PIPE,
                              stdout=subprocess.PIPE, stderr=stderr, text=True, encoding='utf-8') as child:
            lines = Queue()
            reader = Thread(target=emit_frames, args=(child.stdout, lines), daemon=True)
            reader.start()

            def next_frame():
                deadline = monotonic() + 15
                while True:
                    line = lines.get(timeout=max(0, deadline - monotonic()))
                    if monotonic() > deadline:
                        raise TimeoutError('Timed out waiting for a structured frame')
                    if isinstance(line, Exception):
                        raise line
                    if line is None or line.startswith((CANDIDATE, SELECTED)):
                        return line

            try:
                for index, expected_ids, answer, selected in steps:
                    line = next_frame()
                    assert line and line.startswith(CANDIDATE), line
                    header, formats = json.loads(line[len(CANDIDATE):])
                    expected_header = {'id': 'repeated', 'playlist_id': 'fixture-list', 'playlist_index': index}
                    assert header == expected_header, header
                    observed = [] if formats is None else [(f['format_id'], f['height']) for f in formats]
                    assert sorted(observed) == sorted(expected_ids), observed
                    if answer is None:
                        child.stdin.close()
                        break
                    child.stdin.write(f"all[format_id~='^{answer}$']\n")
                    child.stdin.flush()
                    if selected is None:
                        child.stdin.close()
                    else:
                        line = next_frame()
                        assert line and line.startswith(SELECTED), line
                        assert json.loads(line[len(SELECTED):]) == dict(expected_header, format_id=selected), line
                assert next_frame() is None, 'Unexpected later candidates or selection acknowledgement'
                code = child.wait(timeout=10)
            finally:
                if child.poll() is None:
                    child.kill()
                child.wait(timeout=10)
                reader.join(timeout=5)
            stderr.seek(0)
            message = stderr.read().decode('utf-8', errors='replace')
    assert set(root.iterdir()) == {fixture}, (list(root.iterdir()), message)
    return code, message


def main():
    exe = str(Path(sys.argv[1]).resolve(strict=True))
    fixed = [exe, '--ignore-config', '--no-plugin-dirs', '--no-cache-dir', '--encoding', 'utf-8']
    base = fixed + ['--proxy', 'http://127.0.0.1:1', '--no-check-formats', '--simulate',
                    '--no-write-playlist-metafiles', '--abort-on-error', '--no-clean-info-json',
                    '--print', CANDIDATE_TEMPLATE, '--print', SELECTED_TEMPLATE, '-f', '-']
    first = [('301', 1080), ('311', 720)]
    second = [('302', 1080), ('312', 720)]
    accepted = (1, first, '311', '311')
    with tempfile.TemporaryDirectory(prefix='r08-list-interactive-') as directory:
        root = Path(directory)
        version = subprocess.check_output(fixed + ['--version'], cwd=root, text=True, timeout=15).strip()
        print(f'yt-dlp {version}', flush=True)
        code, error = probe(base, root, [first, second], [accepted, (2, second, '302', '302')])
        assert code == 0, (code, error)
        print('PASS: same video ID, two positions, distinct candidate arrays and confirmed answers', flush=True)
        code, error = probe(base, root, [first, second, first], [accepted, (2, second, '311', None)])
        assert code != 0 and 'Requested format is not available' in error, (code, error)
        print(f'PASS: stale answer rejected, no second acknowledgement or third candidate; exit={code}', flush=True)
        code, error = probe(base, root, [first, second, first], [accepted, (2, second, None, None)])
        assert code != 0 and 'EOFError' in error, (code, error)
        print(f'PASS: host closes stdin at item 2, no second acknowledgement or third candidate; exit={code}', flush=True)
        # Empty formats can fail before the pre_process print hook: do not wait for a prompt.
        code, error = probe(base, root, [first, [], second], [accepted])
        assert code != 0 and 'No video formats found' in error, (code, error)
        print(f'PASS: empty formats fail before item 2 candidate frame; no later frame in abort mode; exit={code}',
              flush=True)
        # Contrast the broader yt-dlp policy, not a proposed production flag change.
        continue_base = [arg for arg in base if arg != '--abort-on-error'] + ['--ignore-errors']
        code, error = probe(continue_base, root, [first, [], second], [accepted, (3, second, '302', '302')])
        assert 'No video formats found' in error, (code, error)
        print(f'PASS: ignore-errors reaches item 3 after empty item 2; exit={code}', flush=True)


if __name__ == '__main__':
    main()
