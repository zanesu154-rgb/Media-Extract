"""Offline playlist wire probe. Pass a trusted standalone yt-dlp executable."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

PREFIX = 'MD_PLAYLIST_ITEM:'
FIELDS = 'extractor_key,id,playlist_id,playlist_index,playlist_autonumber,title,format_id'


def entry(video_id, format_id):
    return {'_type': 'video', 'id': video_id, 'title': 'Same title',
            'extractor_key': 'Generic', 'extractor': 'generic',
            'formats': [{'format_id': format_id, 'ext': 'mp4',
                         'url': 'https://example.invalid/not-fetched.mp4'}]}


def main():
    exe = str(Path(sys.argv[1]).resolve(strict=True))
    base = [exe, '--ignore-config', '--no-plugin-dirs', '--no-cache-dir']
    with tempfile.TemporaryDirectory(prefix='r08-playlist-wire-') as temp:
        root = Path(temp)
        version = subprocess.check_output(base + ['--version'], cwd=root, text=True, timeout=15).strip()
        print(f'yt-dlp {version}', flush=True)
        fixture = root / 'fixture.json'

        def run(data, *flags):
            fixture.write_text(json.dumps(data), encoding='utf-8')
            result = subprocess.run(base + [
                '--encoding', 'utf-8', '--proxy', 'http://127.0.0.1:1', '--no-check-formats',
                '--simulate', '--no-write-playlist-metafiles', '--abort-on-error', '--no-clean-info-json',
                '--print', f'video:{PREFIX}%(.{{{FIELDS}}})j',
                '--print', 'video:MD_VIDEO_TITLE:%(.{title,playlist_index})j',
                '--load-info-json', str(fixture), *flags,
            ], cwd=root, capture_output=True, text=True, encoding='utf-8', timeout=20)
            assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
            rows = [json.loads(line[len(PREFIX):]) for line in result.stdout.split('\n') if line.startswith(PREFIX)]
            display_prefix = 'MD_VIDEO_TITLE:'
            display = [json.loads(line[len(display_prefix):]) for line in result.stdout.split('\n')
                       if line.startswith(display_prefix)]
            assert display == [{k: r[k] for k in ('title', 'playlist_index') if k in r} for r in rows], display
            assert all(set(row) <= set(FIELDS.split(',')) for row in rows), rows
            print(json.dumps(rows, ensure_ascii=True), flush=True)
            assert set(root.iterdir()) == {fixture}, list(root.iterdir())
            return rows

        entries = [entry('repeated', 'fmt-a'), entry('other', 'fmt-b'), entry('repeated', 'fmt-c')]
        playlist = {'_type': 'playlist', 'id': 'synthetic-list', 'title': 'Synthetic list',
                    'extractor': 'generic', 'extractor_key': 'Generic', 'entries': entries}
        full = run(playlist)
        assert [(r['playlist_index'], r['id'], r['format_id']) for r in full] == [
            (1, 'repeated', 'fmt-a'), (2, 'other', 'fmt-b'), (3, 'repeated', 'fmt-c')], full
        assert all(r['playlist_id'] == 'synthetic-list' for r in full), full
        assert run(playlist, '--playlist-items', '1-2') == full[:2]
        shifted = run(playlist, '--playlist-items', '2-3')
        assert [(r['playlist_index'], r['playlist_autonumber']) for r in shifted] == [(2, 1), (3, 2)], shifted
        single = run(entry('standalone', 'fmt-s'))
        assert len(single) == 1 and single[0]['id'] == 'standalone', single
        assert all(single[0].get(field) is None for field in ('playlist_index', 'playlist_id')), single
        unnamed = run({k: v for k, v in playlist.items() if k != 'id'})
        assert [r['playlist_index'] for r in unnamed] == [1, 2, 3], unnamed
        assert all(r.get('playlist_id') is None for r in unnamed), unnamed
        # Exercise the actual before_dl stage too, using only a local synthetic payload.
        source = root / 'source.mp4'
        source.write_bytes(b'R08 synthetic transfer fixture\n')
        local = entry('local', 'fmt-local')
        local['formats'][0]['url'] = source.as_uri()
        fixture.write_text(json.dumps({**playlist, 'entries': [local]}), encoding='utf-8')
        result = subprocess.run(base + [
            '--encoding', 'utf-8', '--proxy', 'http://127.0.0.1:1', '--enable-file-urls',
            '--no-check-formats', '--no-simulate', '--no-write-playlist-metafiles',
            '--abort-on-error', '--no-clean-info-json', '-o', 'result.%(ext)s',
            '--print', 'before_dl:MD_VIDEO_TITLE:%(.{title,playlist_index})j',
            '--load-info-json', str(fixture),
        ], cwd=root, capture_output=True, text=True, encoding='utf-8', timeout=20)
        assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
        frames = [json.loads(line.removeprefix('MD_VIDEO_TITLE:')) for line in result.stdout.split('\n')
                  if line.startswith('MD_VIDEO_TITLE:')]
        assert frames == [{'title': 'Same title', 'playlist_index': 1}], frames
        assert (root / 'result.mp4').read_bytes() == source.read_bytes()
        print('PASS: full/ranged list, repeated videos, distinct formats, missing identity, and local before_dl', flush=True)


if __name__ == '__main__':
    main()
