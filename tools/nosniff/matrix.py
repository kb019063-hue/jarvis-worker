#!/usr/bin/env python3
"""Measure the nosniff matrix in the reference browser and in the engine.

    python3 tools/nosniff/matrix.py

A loopback HTTP server serves one page of subresources -- classic scripts,
module scripts and stylesheets, each under a Content-Type from a fixed set,
each with and without `X-Content-Type-Options: nosniff` (plus the header
value's case and a value that is not `nosniff`). The reference browser
(Chromium, build/reference) loads the page and answers which scripts ran
and which stylesheets applied; the engine answers the same page through
`--run-script tools/nosniff/report.js`. Both answer sets are printed, one
line per case, with the two answers side by side.

The answers are what a phase of this kind records as its floor: the
engine's column after the change, and the browser's column as the reason
for it.
"""
from __future__ import annotations

import json
import os
import subprocess
import sys
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

MIME = {
    "js": "text/javascript",
    "html": "text/html",
    "plain": "text/plain",
    "json": "application/json",
    "png": "image/png",
    "css": "text/css",
    "audio": "audio/mpeg",
    "video": "video/mp4",
    "csv": "text/csv",
    "none": None,  # no Content-Type header at all
}

# id -> (kind, mime slug, n). n: 0 no header, 1 `nosniff`, 2 `NOSNIFF`,
# 3 a value that is not `nosniff` (2 and 3 only where they say something).
CASES: dict[str, tuple[str, str, int]] = {}
for slug in MIME:
    CASES[f"c_{slug}_0"] = ("classic", slug, 0)
    CASES[f"c_{slug}_1"] = ("classic", slug, 1)
    CASES[f"m_{slug}_0"] = ("module", slug, 0)
    CASES[f"m_{slug}_1"] = ("module", slug, 1)
    CASES[f"s_{slug}_0"] = ("style", slug, 0)
    CASES[f"s_{slug}_1"] = ("style", slug, 1)
CASES["c_html_2"] = ("classic", "html", 2)
CASES["c_html_3"] = ("classic", "html", 3)

HEADERS_BY_N = {0: None, 1: "nosniff", 2: "NOSNIFF", 3: "nonsense"}

# Event probes, answers read out of window.__R like a script's: does a
# refused classic script fire error, a running one load, and the same for
# a stylesheet? The id names the element whose event it is.
# The two link probes that were here measured something else: the engine
# fires no load or error on a <link> at all, for a 404 as for a refusal
# (finding 1280, Still open), so they would disagree for reasons this
# task does not touch. What a refused script's error event does is here.
EVENTS: list[tuple[str, str, str, str, int, str]] = [
    ("e_c_html_0", "script", "classic", "html", 0, "onload"),
    ("e_c_html_1", "script", "classic", "html", 1, "onerror"),
]


def page_html() -> bytes:
    ids = list(CASES) + [e[0] for e in EVENTS]
    lines = [
        "<!doctype html>",
        "<meta charset=utf-8>",
        "<title>nosniff matrix</title>",
        "<script>window.__R = {}; window.__IDS = " + json.dumps(ids) + ";</script>",
    ]
    for cid, (kind, slug, n) in CASES.items():
        if kind == "classic":
            lines.append(f'<script src="/s?id={cid}&mime={slug}&n={n}"></script>')
    for cid, (kind, slug, n) in CASES.items():
        if kind == "module":
            lines.append(f'<script type="module" src="/s?id={cid}&mime={slug}&n={n}"></script>')
    for cid, (kind, slug, n) in CASES.items():
        if kind == "style":
            lines.append(f'<link rel="stylesheet" href="/c?id={cid}&mime={slug}&n={n}">')
    for cid, (kind, slug, n) in CASES.items():
        if kind == "style":
            lines.append(f'<div id="{cid}"></div>')
    for eid, tag, kind, slug, n, event in EVENTS:
        src = "/s" if tag == "script" else "/c"
        attr = "src" if tag == "script" else "href"
        rel = " rel=stylesheet" if tag == "link" else ""
        inert = "&inert=1" if tag == "script" else ""
        lines.append(
            f"<{tag} {attr}=\"{src}?id={eid}&mime={slug}&n={n}{inert}\""
            f" {event}='window.__R[\"{eid}\"] = 1'"
            f"{rel}></{tag}>"
        )
    return "\n".join(lines).encode("utf-8")


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):  # quiet
        pass

    def do_GET(self):
        url = urlparse(self.path)
        q = parse_qs(url.query)
        n = int(q.get("n", ["0"])[0])
        header = HEADERS_BY_N.get(n)
        if url.path == "/page":
            body, ctype = page_html(), "text/html; charset=utf-8"
        elif url.path in ("/s", "/c"):
            cid = q.get("id", [""])[0]
            slug = q.get("mime", ["js"])[0]
            ctype = MIME.get(slug, "text/plain")
            if url.path == "/s":
                if q.get("inert", ["0"])[0] == "1":
                    body = b"/* an inert body: the answer is the event, not this */"
                else:
                    body = f'window.__R[{json.dumps(cid)}] = 1;'.encode("utf-8")
            else:
                body = f"#{cid} {{ color: rgb(1, 2, 3); }}".encode("utf-8")
        else:
            self.send_response(404)
            self.end_headers()
            return
        self.send_response(200)
        if ctype is not None:
            self.send_header("Content-Type", ctype)
        if header is not None:
            self.send_header("X-Content-Type-Options", header)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)


def chrome_answers(url: str) -> dict:
    env = dict(os.environ)
    env["NODE_PATH"] = os.path.join(ROOT, "build", "reference", "node_modules")
    lib = os.path.join(ROOT, "build", "reference", "lib", "lib")
    if os.path.isdir(lib):
        env["LD_LIBRARY_PATH"] = lib + (":" + env["LD_LIBRARY_PATH"] if env.get("LD_LIBRARY_PATH") else "")
    out = subprocess.run(
        ["node", os.path.join(ROOT, "tools", "nosniff", "reference.cjs"), url],
        capture_output=True, text=True, timeout=120, env=env, cwd=ROOT,
    )
    for line in (out.stdout + out.stderr).splitlines():
        if "MATRIX " in line:
            return json.loads(line[line.index("MATRIX ") + len("MATRIX "):])
    raise SystemExit(f"the reference browser answered no MATRIX line:\n{out.stdout}\n{out.stderr}")


def engine_answers(url: str) -> dict:
    binary = os.environ.get("LITEBIRD", os.path.join(ROOT, "build", "litebird"))
    out = subprocess.run(
        [binary, "--run-script", os.path.join(ROOT, "tools", "nosniff", "report.js"), url],
        capture_output=True, text=True, timeout=120, cwd=ROOT,
    )
    lines = [ln for ln in (out.stdout + out.stderr).splitlines() if "MATRIX " in ln]
    if not lines:
        raise SystemExit(f"the engine answered no MATRIX line (status {out.returncode}):\n{out.stdout}\n{out.stderr}")
    return json.loads(lines[-1][lines[-1].index("MATRIX ") + len("MATRIX "):])


def main() -> int:
    server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    url = f"http://127.0.0.1:{server.server_address[1]}/page"
    try:
        chrome = chrome_answers(url)
        engine = engine_answers(url)
    finally:
        server.shutdown()

    same = 0
    print(f"{'case':16} {'kind':8} {'mime':20} {'n':>2}  chrome  engine")
    rows = list(CASES.items()) + [(e[0], (e[2], e[3], e[4])) for e in EVENTS]
    for cid, (kind, slug, n) in rows:
        c = chrome.get(cid, 0)
        e = engine.get(cid, 0)
        mark = " " if c == e else "!"
        same += c == e
        print(f"{cid:16} {kind:8} {str(MIME[slug]):20} {n:>2}  {c:^6}  {e:^6} {mark}")
    print(f"\n{same} of {len(rows)} cases agree")
    return 0


if __name__ == "__main__":
    sys.exit(main())
