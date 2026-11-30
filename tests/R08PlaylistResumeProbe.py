"""Verify yt-dlp partial-file behavior with an in-process loopback HTTP server."""
import json
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from threading import Thread


BODY = bytes(range(256)) * 257
OFFSET = 2048


class Fixture(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path != '/synthetic.mp4':
            self.send_error(404)
            return
        match = re.fullmatch(r'bytes=(\d+)-', self.headers.get('Range', ''))
        start = int(match[1]) if match else 0
        self.server.offsets.append(start)
        self.send_response(206 if match else 200)
        self.send_header('Content-Type', 'video/mp4')
        self.send_header('Content-Length', str(len(BODY) - start))
        if match:
            self.send_header('Content-Range', f'bytes {start}-{len(BODY)-1}/{len(BODY)}')
        self.end_headers()
        self.wfile.write(BODY[start:])

    def log_message(self, *args):
        pass


def main():
    exe = str(Path(sys.argv[1]).resolve(strict=True))
    with ThreadingHTTPServer(('127.0.0.1', 0), Fixture) as server:
        server.offsets = []
        thread = Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            for mode in ('fresh', 'matching-part', 'different-part', 'final-and-part', 'no-continue-with-part'):
                with tempfile.TemporaryDirectory(prefix='r08-resume-') as tmp:
                    root = Path(tmp)
                    out = root / 'output'
                    out.mkdir()
                    (out / 'other-dir').mkdir()
                    sentinel = out / 'other-dir' / 'keep.bin'
                    sentinel.write_bytes(b'keep')
                    unrelated = [out / 'unrelated.mp4.part', out / 'unrelated.mp4.ytdl']
                    for path in unrelated:
                        path.write_bytes(b'unrelated')
                    final = out / 'Title [video1].mp4'
                    part = final.with_suffix('.mp4.part')
                    prefix = b'x' * OFFSET if mode in ('different-part', 'no-continue-with-part') else BODY[:OFFSET]
                    if mode != 'fresh':
                        part.write_bytes(prefix)
                    if mode == 'final-and-part':
                        final.write_bytes(b'keep-final')
                    fixture = root / 'list.json'
                    fixture.write_text(json.dumps(dict(_type='playlist', id='list', title='List', extractor='generic',
                        extractor_key='Generic', entries=[dict(_type='video', id='video1', title='Title', extractor='generic',
                            extractor_key='Generic', formats=[dict(format_id='301', height=720, vcodec='avc1', acodec='none',
                                ext='mp4', url=f'http://127.0.0.1:{server.server_port}/synthetic.mp4')])])), encoding='utf-8')
                    server.offsets.clear()
                    continuation = ['--no-continue'] if mode == 'no-continue-with-part' else []
                    run = subprocess.run([exe, '--ignore-config', '--no-plugin-dirs', '--no-cache-dir', '--proxy', '', *continuation,
                        '--no-clean-info-json', '--no-overwrites', '--no-check-formats', '--abort-on-error',
                        '--no-write-playlist-metafiles', '--no-simulate', '-P', str(out), '-o', '%(title).180B [%(id)s].%(ext)s',
                        '--print', 'after_move:FINAL:%(.{id,playlist_index,filepath})j', '-f', '-', '--load-info-json', str(fixture)],
                        cwd=root, input="all[format_id~='^301$']\n", capture_output=True, text=True, timeout=30, encoding='utf-8')
                    assert run.returncode == 0, (mode, run.stdout, run.stderr)
                    frames = [json.loads(line[6:]) for line in run.stdout.splitlines() if line.startswith('FINAL:')]
                    assert len(frames) == 1 and Path(frames[0]['filepath']) == final, frames
                    assert sentinel.read_bytes() == b'keep' and all(p.read_bytes() == b'unrelated' for p in unrelated)
                    if mode == 'final-and-part':
                        assert server.offsets == [] and final.read_bytes() == b'keep-final' and part.read_bytes() == prefix
                    else:
                        restarted = mode in ('fresh', 'no-continue-with-part')
                        assert server.offsets == [0 if restarted else OFFSET], server.offsets
                        expected = BODY if restarted else prefix + BODY[OFFSET:]
                        assert final.read_bytes() == expected and not part.exists(), mode
                    print(f'PASS {mode}: requested offsets {server.offsets}; unrelated directory and residues unchanged', flush=True)
        finally:
            server.shutdown()
            thread.join(timeout=5)


if __name__ == '__main__':
    main()
