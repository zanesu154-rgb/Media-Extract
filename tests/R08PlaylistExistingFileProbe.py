"""Offline yt-dlp check: existing output versus fresh output with no overwrites."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile


def main():
    exe = str(Path(sys.argv[1]).resolve(strict=True))
    base = [exe, '--ignore-config', '--no-plugin-dirs', '--no-cache-dir', '--encoding', 'utf-8']
    print('yt-dlp', subprocess.check_output(base + ['--version'], text=True, timeout=15).strip(), flush=True)
    for existing in ({1}, {1, 2}, set()):
        with tempfile.TemporaryDirectory(prefix='r08-existing-') as temp:
            root = Path(temp)
            output = root / 'output'
            output.mkdir()
            fixture = root / 'playlist.json'
            paths = [output / f'Title {i} [video{i}].mp4' for i in (1, 2)]
            entries = []
            for i, path in enumerate(paths, 1):
                source = root / f'source-{i}.mp4'
                source.write_bytes(f'fresh-{i}'.encode())
                if i in existing:
                    path.write_bytes(f'existing-{i}'.encode())
                entries.append(dict(_type='video', id=f'video{i}', title=f'Title {i}',
                    extractor='generic', extractor_key='Generic', formats=[dict(format_id=str(300+i),
                    height=720, ext='mp4', vcodec='avc1', acodec='none', url=source.as_uri())]))
            other = output / 'unrelated.bin'
            other.write_bytes(b'unrelated')
            fixture.write_text(json.dumps(dict(_type='playlist', id='list', title='List',
                extractor='generic', extractor_key='Generic', entries=entries)), encoding='utf-8')
            before = {i: paths[i-1].stat().st_mtime_ns for i in existing}
            result = subprocess.run(base + ['--enable-file-urls', '--no-clean-info-json', '--no-overwrites',
                '--no-check-formats', '--no-write-playlist-metafiles', '--no-simulate', '--abort-on-error',
                '--proxy', 'http://127.0.0.1:1', '-P', str(output), '-o', '%(title).180B [%(id)s].%(ext)s',
                '--print', 'video:SELECTED:%(.{id,playlist_index,format_id})j',
                '--print', 'after_move:FINAL:%(.{id,playlist_index,filepath})j', '-f', '-',
                '--load-info-json', str(fixture)], input="all[format_id~='^301$']\nall[format_id~='^302$']\n",
                text=True, encoding='utf-8', capture_output=True, timeout=30, cwd=root)
            assert result.returncode == 0, (result.returncode, result.stderr, result.stdout)
            for prefix in ('SELECTED:', 'FINAL:'):
                frames = [json.loads(line[len(prefix):]) for line in result.stdout.splitlines() if line.startswith(prefix)]
                assert [(f['id'], f['playlist_index']) for f in frames] == [('video1', 1), ('video2', 2)], frames
                if prefix == 'FINAL:':
                    assert [Path(f['filepath']) for f in frames] == paths, frames
            for i, path in enumerate(paths, 1):
                assert path.read_bytes() == (f'existing-{i}' if i in existing else f'fresh-{i}').encode()
                if i in existing:
                    assert path.stat().st_mtime_ns == before[i]
            assert other.read_bytes() == b'unrelated' and set(output.iterdir()) == {*paths, other}
            print(f'PASS: existing={sorted(existing)}, both selected and final frames emitted, exit 0, old bytes and mtimes unchanged')


if __name__ == '__main__':
    main()
