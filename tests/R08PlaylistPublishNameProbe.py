"""Exercise the actual R08 output template with yt-dlp and only local synthetic data."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile


def main():
    exe = Path(sys.argv[1]).resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix='r08-name-') as tmp:
        root = Path(tmp).resolve()
        output = root / 'out'
        output.mkdir()
        source = root / 'source.mp4'
        source.write_bytes(b'R08 local synthetic payload\n')
        config = root / 'synthetic.json'
        command = [str(exe), '--ignore-config', '--no-plugin-dirs', '--no-cache-dir',
                   '--encoding', 'utf-8', '--proxy', 'http://127.0.0.1:1', '--enable-file-urls',
                   '--no-check-formats', '--no-simulate', '--windows-filenames', '--no-overwrites',
                   '--no-write-playlist-metafiles', '--abort-on-error', '--no-clean-info-json',
                   '-P', str(output), '-o', '%(title).180B [%(id)s].%(ext)s',
                   '--print', 'after_move:MD_LIST_FILE:%(.{id,playlist_index,filepath})j',
                   '--load-info-json', str(config)]

        def run(entries, playlist):
            data = {'_type': 'playlist', 'id': 'fixture', 'title': 'Local fixture',
                    'extractor': 'generic', 'extractor_key': 'Generic', 'entries': entries} if playlist else entries[0]
            config.write_text(json.dumps(data), encoding='utf-8')
            result = subprocess.run(command, cwd=root, capture_output=True, encoding='utf-8', timeout=20)
            assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
            tag = 'MD_LIST_FILE:'
            return [json.loads(line[len(tag):]) for line in result.stdout.splitlines() if line.startswith(tag)]

        def entry(video_id, title, ext='mp4'):
            return {'_type': 'video', 'id': video_id, 'title': title, 'extractor': 'generic',
                    'extractor_key': 'Generic', 'formats': [{'format_id': 'local', 'ext': ext,
                    'vcodec': 'avc1', 'acodec': 'none', 'url': source.as_uri()}]}

        items = [entry('a_Z-1', '中文 [旧]：A/B?'), entry('vid2', '长' * 100, 'webm')]
        playlist = run(items, True)
        standalone = run([entry('standalone', 'Single')], False)
        assert [(r['id'], r.get('playlist_index')) for r in playlist + standalone] == [
            ('a_Z-1', 1), ('vid2', 2), ('standalone', None)]
        for row, ext in zip(playlist + standalone, ('mp4', 'webm', 'mp4'), strict=True):
            path = Path(row['filepath'])
            assert path.parent.resolve() == output and path.name.endswith(f" [{row['id']}].{ext}")
            title = path.name.split(f" [{row['id']}]")[0]
            assert title.strip() and not any(c in '<>:"/\\|?*' or ord(c) < 32 for c in title)
            assert path.read_bytes() == source.read_bytes()
        assert len(list(output.iterdir())) == 3
        print('PASS: actual tool, Unicode/sanitized/long titles, distinct IDs and extensions, playlist and single file reports')


if __name__ == '__main__':
    main()
