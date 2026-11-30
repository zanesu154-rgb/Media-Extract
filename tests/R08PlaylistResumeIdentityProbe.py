"""Loopback-only controls for media-version and local partial ownership checks.

The receipt is test state, not a persistent or production download mechanism.
"""
import hashlib
from http.client import HTTPConnection
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from threading import Thread
from typing import NamedTuple


OLD = b'A' * 2048 + b'a' * 4096
NEW = b'B' * 2048 + b'b' * 4096
OFFSET = 2048
RESOURCE = '/synthetic.mp4'
VIDEO_ID = 'video1'
FORMAT_ID = '301'


def digest(data):
    return hashlib.sha256(data).hexdigest()


def strong_tag(value):
    return isinstance(value, str) and re.fullmatch(r'"[\x21\x23-\x7e]+"', value) is not None


class Fixture(BaseHTTPRequestHandler):
    def serve_media(self, head):
        if self.path != RESOURCE:
            self.send_error(404)
            return
        version, body = self.server.media
        etag = None if self.server.tag_mode == 'missing' else f'"{version}"'
        if self.server.tag_mode == 'weak':
            etag = f'W/{etag}'
        match = self.headers.get('If-Match')
        range_header = self.headers.get('Range')
        if match is not None and match != etag and not self.server.ignore_if_match:
            status, payload, content_range = 412, b'', None
        elif range_header is None:
            status, payload, content_range = 200, body, None
        else:
            span = re.fullmatch(r'bytes=(\d+)-(\d*)', range_header)
            start = int(span[1]) if span else len(body)
            end = min(int(span[2]), len(body) - 1) if span and span[2] else len(body) - 1
            if start > end:
                status, payload, content_range = 416, b'', None
            else:
                status, payload = 206, body[start:end + 1]
                content_range = f'bytes {start}-{end}/{len(body)}'
        if match is not None and status == 206:
            if self.server.response_mode == 'wrong-range':
                content_range = f'bytes {OFFSET - 1}-{len(body)-1}/{len(body)}'
            elif self.server.response_mode == 'full-body':
                status, payload, content_range = 200, body, None
            elif self.server.response_mode == 'short-body':
                payload = payload[:-1]
        self.server.events.append((self.command, range_header, match, status))
        self.send_response(status)
        self.send_header('Content-Type', 'video/mp4')
        self.send_header('Content-Length', str(len(payload)))
        if etag is not None:
            self.send_header('ETag', etag)
        if content_range is not None:
            self.send_header('Content-Range', content_range)
        self.end_headers()
        if not head:
            self.wfile.write(payload)

    def do_HEAD(self):
        self.serve_media(True)

    def do_GET(self):
        self.serve_media(False)

    def log_message(self, *args):
        pass


class Receipt(NamedTuple):
    scope: tuple
    etag: str | None
    total: int
    length: int
    prefix_digest: str


def request(port, method='GET', **headers):
    conn = HTTPConnection('127.0.0.1', port, timeout=5)
    try:
        conn.request(method, RESOURCE, headers=headers)
        response = conn.getresponse()
        return response.status, response.headers, response.read()
    finally:
        conn.close()


def eligible(receipt, scope, partial, remote_tag, remote_size):
    return (receipt.scope == scope and 0 < receipt.length < receipt.total
            and len(partial) == receipt.length and digest(partial) == receipt.prefix_digest
            and strong_tag(receipt.etag) and strong_tag(remote_tag)
            and receipt.etag == remote_tag and str(receipt.total) == remote_size)


def checked_suffix(port, receipt):
    """Return bytes only for the exact range and strong version in the receipt."""
    start, total = receipt.length, receipt.total
    status, headers, body = request(port, Range=f'bytes={start}-', **{'If-Match': receipt.etag})
    if (status == 206 and headers.get_all('ETag') == [receipt.etag]
            and headers.get_all('Content-Range') == [f'bytes {start}-{total - 1}/{total}']
            and headers.get('Content-Encoding', 'identity') == 'identity'
            and len(body) == total - start):
        return body
    return None


def run_tool(exe, root, port, tag=None):
    fixture = root / 'list.json'
    fixture.write_text(json.dumps(dict(_type='playlist', id='list', title='List', extractor='generic',
        extractor_key='Generic', entries=[dict(_type='video', id=VIDEO_ID, title='Title', extractor='generic',
            extractor_key='Generic', formats=[dict(format_id=FORMAT_ID, height=720, vcodec='avc1', acodec='none',
                ext='mp4', url=f'http://127.0.0.1:{port}{RESOURCE}')])])), encoding='utf-8')
    headers = ['--add-headers', f'If-Match:{tag}'] if tag else []
    return subprocess.run([exe, '--ignore-config', '--no-plugin-dirs', '--no-cache-dir', '--proxy', '',
        '--no-restrict-filenames', '--no-clean-info-json', '--no-overwrites', '--no-check-formats', '--abort-on-error',
        '--no-write-playlist-metafiles', '--no-simulate', '--retries', '0', *headers, '-P', str(root / 'output'),
        '-o', '%(title).180B [%(id)s].%(ext)s', '--print', 'after_move:FINAL:%(.{id,playlist_index,filepath})j',
        '-f', '-', '--load-info-json', str(fixture)], cwd=root, input="all[format_id~='^301$']\n",
        capture_output=True, text=True, timeout=30, encoding='utf-8')


def run_case(exe, port, server, case):
    server.media = ('v1', OLD)
    server.tag_mode = case if case in ('weak', 'missing') else 'strong'
    server.ignore_if_match = case in ('tool-ignored', 'checked-ignored')
    server.response_mode = case.removeprefix('checked-')
    server.events = []
    scope = (port, RESOURCE, VIDEO_ID, FORMAT_ID)
    status, headers, prefix = request(port, Range=f'bytes=0-{OFFSET - 1}')
    assert status == 206 and prefix == OLD[:OFFSET]
    assert headers.get('Content-Range') == f'bytes 0-{OFFSET - 1}/{len(OLD)}'
    receipt = Receipt(scope, headers.get('ETag'), len(OLD), len(prefix), digest(prefix))
    with tempfile.TemporaryDirectory(prefix='r08-resume-identity-') as tmp:
        root = Path(tmp)
        out = root / 'output'
        out.mkdir()
        final = out / f'Title [{VIDEO_ID}].mp4'
        part = final.with_suffix('.mp4.part')
        part.write_bytes(b'X' * OFFSET if case == 'tampered' else prefix)
        if case in ('changed', 'unguarded'):
            server.media = ('v2', NEW)
        status, remote, _ = request(port, 'HEAD')
        assert status == 200
        expected_scope = (*scope[:-1], '302') if case == 'other-scope' else scope
        allow = eligible(receipt, expected_scope, part.read_bytes(), remote.get('ETag'), remote.get('Content-Length'))
        assert allow == (case in ('stable', 'race', 'tool-ignored') or case.startswith('checked-')), case
        original = (part.read_bytes(), part.stat().st_mtime_ns)
        server.events.clear()
        if case in ('race', 'tool-ignored', 'checked-ignored'):
            server.media = ('v2', NEW)
        if case.startswith('checked-'):
            suffix = checked_suffix(port, receipt)
            expected_status = 200 if case == 'checked-full-body' else 206
            assert server.events == [('GET', f'bytes={OFFSET}-', receipt.etag, expected_status)], server.events
            if case == 'checked-stable':
                assert suffix is not None and original[0] + suffix == OLD
            else:
                assert suffix is None
        elif allow or case == 'unguarded':
            tag = None if case == 'unguarded' else receipt.etag
            run = run_tool(exe, root, port, tag)
            expected_status = 412 if case == 'race' else 206
            assert server.events == [('GET', f'bytes={OFFSET}-', tag, expected_status)], server.events
            frames = [json.loads(line[6:]) for line in run.stdout.splitlines() if line.startswith('FINAL:')]
            if case == 'race':
                assert run.returncode != 0 and not frames, (run.stdout, run.stderr)
            else:
                assert run.returncode == 0 and len(frames) == 1, (run.stdout, run.stderr)
                assert frames[0]['id'] == VIDEO_ID and frames[0]['playlist_index'] == 1 and Path(frames[0]['filepath']) == final
                expected = OLD if case == 'stable' else OLD[:OFFSET] + NEW[OFFSET:]
                assert final.read_bytes() == expected and not part.exists(), case
                if case != 'stable':
                    assert expected not in (OLD, NEW)
                print(f'PASS {case}: {server.events}', flush=True)
                return
        else:
            assert not server.events
        assert (part.read_bytes(), part.stat().st_mtime_ns) == original and not final.exists(), case
        print(f'PASS {case}: {server.events}; original partial unchanged', flush=True)


def main():
    if not __debug__:
        raise SystemExit('Run this assertion-based probe without Python optimization')
    exe = str(Path(sys.argv[1]).resolve(strict=True))
    with ThreadingHTTPServer(('127.0.0.1', 0), Fixture) as server:
        thread = Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            for case in ('stable', 'unguarded', 'changed', 'weak', 'missing', 'tampered', 'other-scope',
                         'race', 'tool-ignored', 'checked-stable', 'checked-ignored',
                         'checked-wrong-range', 'checked-full-body', 'checked-short-body'):
                run_case(exe, server.server_port, server, case)
        finally:
            server.shutdown()
            thread.join(timeout=5)


if __name__ == '__main__':
    main()
