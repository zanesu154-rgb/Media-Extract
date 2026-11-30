"""Compare current and height-capped list selectors without network or media writes."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile


def video(fmt, height, audio):
    result = dict(format_id=fmt, ext='mp4', vcodec='avc1', acodec=audio,
                  url='https://example.invalid/unused.mp4')
    if height is not None:
        result['height'] = height
    return result


def main():
    tool = str(Path(sys.argv[1]).resolve(strict=True))
    with tempfile.TemporaryDirectory(prefix='r08-compat-') as directory:
        root = Path(directory)
        fixture = root / 'fixture.json'
        entries = [
            [video('p1', 720, 'none'), video('m1', 720, 'aac')],
            [video('p2', 1080, 'none'), video('m2', 720, 'aac')],
            [video('p3', 1080, 'none'), video('m3', 1080, 'aac')],
            [video('m4', 480, 'aac')],
        ]
        fixture.write_text(json.dumps(dict(_type='playlist', id='fixture', title='Fixture',
            extractor='generic', extractor_key='Generic', entries=[dict(_type='video', id=f'id{i}',
                title=f'Title {i}', extractor='generic', extractor_key='Generic', formats=formats)
                for i, formats in enumerate(entries, 1)])), encoding='utf-8')
        base = [tool, '--ignore-config', '--no-plugin-dirs', '--no-cache-dir', '--no-check-formats',
                '--simulate', '--proxy', 'http://127.0.0.1:1', '--abort-on-error', '--no-clean-info-json',
                '--no-write-playlist-metafiles', '--encoding', 'utf-8', '-o', '%(title).180B [%(id)s].%(ext)s',
                '--print', 'video:R08:%(.{playlist_index,format_id,height,_filename})j']

        def check(selector, expected, success, items=None):
            limit = ['--playlist-items', items] if items else []
            p = subprocess.run(base + limit + ['-f', selector, '--load-info-json', str(fixture)],
                               cwd=root, capture_output=True, encoding='utf-8', timeout=30)
            rows = [json.loads(line[4:]) for line in p.stdout.splitlines() if line.startswith('R08:')]
            assert (p.returncode == 0) == success, (p.returncode, p.stderr)
            assert [(r['playlist_index'], r['format_id'], r['height']) for r in rows] == expected, rows
            for r in rows:
                i = r['playlist_index']
                assert Path(r['_filename']).name == f'Title {i} [id{i}].mp4', r
            assert set(root.iterdir()) == {fixture}, list(root.iterdir())

        legacy = 'bestvideo[height<=720]/best'
        capped = 'bestvideo[height<=720]/best[height<=720]'
        first_two = [(1, 'p1', 720), (2, 'm2', 720)]
        check(legacy, first_two + [(3, 'm3', 1080), (4, 'm4', 480)], True)
        print('PASS: legacy muxed fallback can exceed 720; names preserve title and ID')
        check(capped, first_two, False)
        print('PASS: strict cap accepts in-range muxed fallback, then aborts before item 4')
        check(capped, first_two, True, '1-2')
        print('PASS: positive limit processes only the eligible prefix')
        check('bestvideo/best', [(1, 'p1', 720), (2, 'p2', 1080), (3, 'p3', 1080), (4, 'm4', 480)], True)
        print('PASS: uncapped legacy selection retains pure-first and muxed fallback')


if __name__ == '__main__':
    main()
