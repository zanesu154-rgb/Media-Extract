"""R08 standalone yt-dlp probe using generated metadata and simulated selection.

Run with Python 3 and pass the path to a trusted yt-dlp executable as argv[1].
"""
import json
import subprocess
import sys
import tempfile
import time
from pathlib import Path

exe = sys.argv[1]
with tempfile.TemporaryDirectory(prefix='r08-offline-') as temp:
    root = Path(temp)
    meta = root / 'fixture.json'
    meta.write_text(json.dumps({'id': 'probe', 'title': 'Synthetic fixture', 'formats': [
        {'format_id': 'synthetic-a', 'url': 'https://example.invalid/a.mp4', 'ext': 'mp4', 'vcodec': 'avc1', 'acodec': 'aac', 'height': 720},
        {'format_id': 'synthetic-b', 'url': 'https://example.invalid/b.mp4', 'ext': 'mp4', 'vcodec': 'avc1', 'acodec': 'aac', 'height': 1080},
    ]}), encoding='utf-8')
    base = [exe, '--ignore-config', '--no-plugin-dirs', '--no-cache-dir']
    print('tool version:', subprocess.check_output(base + ['--version'], cwd=root, timeout=15, text=True).strip(), flush=True)
    args = base + ['--proxy', 'http://127.0.0.1:1', '--simulate', '--no-check-formats', '--no-playlist', '--load-info-json', str(meta), '-f', '-', '--print', 'pre_process:R08-METADATA %(formats.:.{format_id,height})j', '--print', 'video:R08-SELECTED %(format_id)s']
    p = subprocess.Popen(args, cwd=root, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, encoding='utf-8', errors='replace')
    try:
        # A background read avoids assuming that a piped CLI flushes its metadata before input.
        from concurrent.futures import ThreadPoolExecutor
        with ThreadPoolExecutor(max_workers=1) as pool:
            try:
                line = pool.submit(p.stdout.readline).result(timeout=12)
                print('first line before response:', repr(line), flush=True)
                assert 'R08-METADATA' in line and 'synthetic-a' in line and 'synthetic-b' in line
                assert p.poll() is None
                out, err = p.communicate('synthetic-a\n', timeout=12)
                print('selection exit:', p.returncode, repr(out), repr(err), flush=True)
                assert p.returncode == 0 and 'R08-SELECTED synthetic-a' in out
            finally:
                if p.poll() is None:
                    p.kill()
                    p.wait(timeout=5)
    finally:
        if p.poll() is None:
            p.kill()
            p.wait(timeout=5)
    p = subprocess.Popen(args, cwd=root, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, encoding='utf-8', errors='replace')
    try:
        with ThreadPoolExecutor(max_workers=1) as pool:
            try:
                line = pool.submit(p.stdout.readline).result(timeout=12)
                assert 'R08-METADATA' in line and p.poll() is None
                started = time.monotonic()
                # Cancellation of the prompt means EOF, not a blank selection or OS kill.
                p.stdin.close()
                p.stdin = None
                out, err = p.communicate(timeout=5)
                print('prompt EOF exit:', p.returncode, 'seconds:', round(time.monotonic()-started, 3), flush=True)
                assert p.returncode != 0 and 'R08-SELECTED' not in out and 'EOFError' in err
            finally:
                if p.poll() is None:
                    p.kill()
                    p.wait(timeout=5)
    finally:
        if p.poll() is None:
            p.kill()
            p.wait(timeout=5)
    assert list(root.iterdir()) == [meta]
    print('PASS: no additional output files in probe directory')
