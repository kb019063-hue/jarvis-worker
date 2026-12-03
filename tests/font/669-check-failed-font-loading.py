#!/usr/bin/env python3
"""Real CLI loading oracle: no-store HTTP sources, request counts and pixels.

python3 tests/font/669-check-failed-font-loading.py --binary build/litebird
The saved base must fail the all-sources-failed request-count assertion.
The tiny loopback HTTP fixture is private to this test, not an internet
service. All expected pixels/advances come from the fontTools 661 manifest.
"""
import argparse
from collections import Counter
from http.server import BaseHTTPRequestHandler, HTTPServer
import importlib.util
import os
from pathlib import Path
import subprocess
import threading

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location('render669', ROOT/'tools/conformance/render_check.py')
render = importlib.util.module_from_spec(spec)
# Dataclass annotations in the independent PNG reader need a registered module.
import sys
sys.modules[spec.name] = render
spec.loader.exec_module(render)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary', default='build/litebird')
    args = parser.parse_args()
    directory = ROOT/'build/669-loading'
    directory.mkdir(parents=True, exist_ok=True)
    binary = str(Path(args.binary).resolve())
    counts = Counter()
    state = {'recovered': False, 'page': b''}
    first = (ROOT/'tests/font/661-first.ttf').read_bytes()
    third = (ROOT/'tests/font/661-third.ttf').read_bytes()

    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *args):
            pass

        def do_GET(self):
            counts[self.path] += 1
            if self.path == '/page.html':
                status, body, content_type = 200, state['page'], 'text/html; charset=utf-8'
            elif self.path == '/empty.ttf' and not state['recovered']:
                status, body, content_type = 404, b'', 'font/ttf'
            elif self.path == '/empty.ttf':
                status, body, content_type = 200, first, 'font/ttf'
            elif self.path == '/invalid.ttf':
                status, body, content_type = 200, b'not a font', 'font/ttf'
            elif self.path in ('/good.ttf', '/unused.ttf'):
                status, body, content_type = 200, third, 'font/ttf'
            else:
                status, body, content_type = 404, b'', 'text/plain'
            self.send_response(status)
            self.send_header('Content-Type', content_type)
            self.send_header('Content-Length', str(len(body)))
            # HTTP caching must not hide repeated calls by FontRenderer.
            self.send_header('Cache-Control', 'no-store')
            self.end_headers()
            self.wfile.write(body)

    server = HTTPServer(('0.0.0.0', 0), Handler)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    origin = f'http://127.0.0.1:{server.server_port}'
    env = dict(os.environ, NO_PROXY='127.0.0.1,localhost', no_proxy='127.0.0.1,localhost')
    failures = 0
    cases = [
        ('failed-entry', False, 'Broken,Good',
         '@font-face{font-family:Broken;src:url(empty.ttf),url(invalid.ttf)}'
         '@font-face{font-family:Good;src:url(good.ttf)}',
         {'/page.html': 1, '/empty.ttf': 1, '/invalid.ttf': 1, '/good.ttf': 1}, 140),
        ('new-document-recovers', True, 'Broken,Good',
         '@font-face{font-family:Broken;src:url(empty.ttf),url(invalid.ttf)}'
         '@font-face{font-family:Good;src:url(good.ttf)}',
         {'/page.html': 1, '/empty.ttf': 1, '/good.ttf': 1}, 100),
        ('ordered-source-success', False, 'Good',
         '@font-face{font-family:Good;src:url(empty.ttf),url(invalid.ttf),url(good.ttf),url(unused.ttf)}',
         {'/page.html': 1, '/empty.ttf': 1, '/invalid.ttf': 1, '/good.ttf': 1}, 140),
    ]
    try:
        for name, recovered, families, css, expected_counts, expected_ink in cases:
            counts.clear()
            state['recovered'] = recovered
            state['page'] = ('<!doctype html><style>body{margin:0;background:white}' + css +
                             'div{font-size:20px;line-height:20px;color:black;font-family:' + families +
                             '}</style><div>XYX</div>').encode()
            output = directory/(name+'.png')
            output.unlink(missing_ok=True)
            result = subprocess.run([binary, '--render-png', str(output), origin+'/page.html'],
                                    env=env, capture_output=True, timeout=30)
            if result.returncode or not output.is_file():
                raise RuntimeError(result.stderr.decode(errors='replace'))
            image = render.read_png(output)
            black = [(x,y) for y in range(image.height) for x in range(image.width)
                     if image.at(x,y) == (0,0,0,255)]
            ink = max(x for x,y in black)-min(x for x,y in black)+1 if black else 0
            pixel_ok = ink == expected_ink and len(black) == 1200
            count_ok = dict(counts) == expected_counts
            failures += not (pixel_ok and count_ok)
            print(f'{name}: requests={dict(counts)} expected={expected_counts}; '
                  f'ink={ink}/{expected_ink} black-area={len(black)}/1200: '
                  f'{"PASS" if pixel_ok and count_ok else "FAIL"}', flush=True)
    finally:
        server.shutdown()
        server.server_close()
        thread.join(timeout=5)
    print(f'failed-font real CLI loading: {len(cases)-failures}/{len(cases)} pass', flush=True)
    return bool(failures)


if __name__ == '__main__':
    raise SystemExit(main())
