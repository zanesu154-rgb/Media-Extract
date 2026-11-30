"""Offline contract probe; pass the trusted standalone yt-dlp executable path."""
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import subprocess
import sys
import tempfile

CANDIDATES = 'MD_FIREFOX_CANDIDATES:'
SELECTED = 'MD_FIREFOX_SELECTED:'
INFO = 'id,_type,live_status,is_live,playlist,playlist_id,playlist_index,playlist_count,extractor_key,extractor'
FIELDS = 'format_id,ext,resolution,format_note,protocol,language,vcodec,width,height,fps,vbr,acodec,abr,asr,audio_channels,tbr,dynamic_range,filesize,filesize_approx'
WIRE = f'pre_process:{CANDIDATES}[%(.{{{INFO}}})j,%(additional_urls.0&1|0)s,%(entries.0&1|0)s,%(formats.:.{{{FIELDS}}})j]'
RESULT = f'video:{SELECTED}%(format_id)j'


def probe(args, root, answer, expected):
    with subprocess.Popen(args, cwd=root, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, text=True, encoding='utf-8', errors='strict') as child:
        with ThreadPoolExecutor(max_workers=1) as read:
            first = read.submit(child.stdout.readline)
            try:
                line = first.result(timeout=15).rstrip('\r\n')
                # Intentionally log only this synthetic frame; do not use this probe on real input.
                print(f'synthetic raw frame: {line!r}', flush=True)
                assert line.startswith(CANDIDATES), repr(line)
                assert child.poll() is None
                data = json.loads(line[len(CANDIDATES):])
                assert isinstance(data, list) and len(data) == 4, data
                header, additional, entries, formats = data
                assert header['id'] == 'fixture' and header['_type'] == 'video', header
                assert header['is_live'] is False and header['live_status'] == 'not_live', header
                assert (additional, entries) == (0, 0), data
                by_id = {item['format_id']: item for item in formats}
                assert set(by_id) == {'probe.combined', '100029', '30280'}, formats
                assert by_id['100029']['height'] == 2160 and by_id['30280']['acodec'] == 'mp4a.40.2'
                assert all(set(item) <= set(FIELDS.split(',')) for item in formats), formats
                print(line, flush=True)
                if answer is None:
                    child.stdin.close()
                    child.stdin = None
                    out, err = child.communicate(timeout=10)
                    assert child.returncode != 0 and 'EOFError' in err and SELECTED not in out, (child.returncode, out, err)
                    print(f'EOF: exit={child.returncode}, no selected frame', flush=True)
                else:
                    out, err = child.communicate(answer + '\n', timeout=15)
                    matches = [line[len(SELECTED):] for line in out.splitlines() if line.startswith(SELECTED)]
                    if child.returncode != 0 or len(matches) != 1 or json.loads(matches[0]) != expected:
                        raise AssertionError((answer, expected, child.returncode, out, err))
                    print(f'{answer} => {SELECTED}{matches[0]}; exit={child.returncode}', flush=True)
            finally:
                if child.poll() is None:
                    if child.stdin is not None:
                        child.stdin.close()
                        child.stdin = None
                    # If the first line timed out, let EOF finish that pending read
                    # before asking communicate() to consume the remaining stream.
                    try:
                        if not first.done():
                            first.result(timeout=5)
                        child.communicate(timeout=8)
                    except (TimeoutError, subprocess.TimeoutExpired):
                        child.kill()
                        if not first.done():
                            first.result(timeout=5)
                        child.communicate(timeout=15)


def main():
    base = [sys.argv[1], '--ignore-config', '--no-plugin-dirs', '--no-cache-dir']
    with tempfile.TemporaryDirectory(prefix='r08-firefox-wire-') as temp:
        root = Path(temp)
        version = subprocess.check_output(base + ['--version'], cwd=root, timeout=15, text=True).strip()
        assert version == '2026.10.26', version
        print(f'yt-dlp {version}', flush=True)
        fixture = {
            'id': 'fixture', '_type': 'video', 'title': 'Synthetic wire fixture',
            'is_live': False, 'live_status': 'not_live', 'extractor': 'generic', 'extractor_key': 'Generic',
            'formats': [
                {'format_id': 'probe.combined', 'url': 'https://example.invalid/combined.mp4', 'ext': 'mp4',
                 'vcodec': 'avc1.64001f', 'acodec': 'mp4a.40.2', 'width': 1280, 'height': 720, 'fps': 30},
                {'format_id': '100029', 'url': 'https://example.invalid/video.mp4', 'ext': 'mp4',
                 'vcodec': 'av01.0.12M.08', 'acodec': 'none', 'width': 3840, 'height': 2160, 'fps': 60},
                {'format_id': '30280', 'url': 'https://example.invalid/audio.m4a', 'ext': 'm4a',
                 'vcodec': 'none', 'acodec': 'mp4a.40.2', 'asr': 48000, 'abr': 160, 'audio_channels': 2},
            ]}
        source = root / 'fixture.json'
        source.write_text(json.dumps(fixture), encoding='utf-8')
        args = base + ['--proxy', 'http://127.0.0.1:1', '--no-simulate', '--skip-download', '--no-check-formats',
                       '--encoding', 'utf-8', '--no-playlist', '--abort-on-error', '--newline', '--progress',
                       '--progress-template', 'download:MD_PROGRESS:%(progress.status)s',
                       '--progress-template', 'postprocess:MD_POSTPROCESS:%(progress.status)s',
                       '--print', 'video:MD_TITLE:%(title)j', '--print', 'after_move:MD_OUTPUT:%(filepath)s',
                       '-P', str(root), '-o', '%(title).180B [%(id)s].%(ext)s', '--no-overwrites',
                       '--color', 'never', '--no-write-playlist-metafiles', '--merge-output-format', 'mkv',
                       '--load-info-json', str(source), '-f', '-', '--print', WIRE, '--print', RESULT]
        probe(args, root, r"all[format_id~='^probe\.combined$']", 'probe.combined')
        probe(args, root, "all[format_id~='^100029$']+all[format_id~='^30280$']", '100029+30280')
        probe(args, root, None, None)
        assert set(root.iterdir()) == {source}, list(root.iterdir())
        print('PASS: only synthetic fixture present in isolated working directory', flush=True)


if __name__ == '__main__':
    main()
