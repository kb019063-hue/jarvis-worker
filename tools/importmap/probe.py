#!/usr/bin/env python3
"""Measure the import-map matrix in the reference browser and in the engine.

    python3 tools/importmap/probe.py

A loopback HTTP server serves one page per case — an inline
`<script type="importmap">` (or none, or two, or one with `src`), and a
module script that imports a specifier the map should (or should not)
resolve — plus the target modules, each exporting a marker naming itself.
The reference browser (Chromium, build/reference) loads every page and
answers which marker the import bound, or `{err: 1}` when the module
never ran; the engine answers the same pages through
`--run-script tools/importmap/report.js`. Both answer sets are printed,
one line per case, with a `!` on every disagreement.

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

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

# name -> (page path, [importmap script HTML], main module source)
# Addresses in maps are rooted (/m/...) except where a case is about how a
# relative address resolves. Target modules live at /m/<name>/... and
# export `v` as their marker (the file's stem).
def cases() -> list[tuple[str, str, list[str], str]]:
    out: list[tuple[str, str, list[str], str]] = []

    def add(name: str, path: str, maps: list[str], spec: str, extra: str = "") -> None:
        main = (f"import {{v}} from '{spec}'; window.__R = v;\n" + extra)
        out.append((name, path, maps, main))

    add("exact", "/case/exact",
        ['{"imports": {"./alias.js": "/m/exact/real.js"}}'], "./alias.js")
    add("bare", "/case/bare",
        ['{"imports": {"pkg": "/m/bare/real.js"}}'], "pkg")
    add("prefix", "/case/prefix",
        ['{"imports": {"lib/": "/m/prefix/dir/"}}'], "lib/deep/x.js")
    out.append(("longest-prefix", "/case/longest-prefix",
                ['{"imports": {"lib/": "/m/lp/a/", "lib/deep/": "/m/lp/b/"}}'],
                "import {v} from 'lib/deep/x.js';\n"
                "import {v as w} from 'lib/y.js';\n"
                "window.__R = v + ',' + w;\n"))
    add("scope", "/features/scope1",
        ['{"imports": {"pkg": "/m/scope/root.js"},'
         ' "scopes": {"/features/": {"pkg": "/m/scope/feat.js"}}}'], "pkg")
    add("scope-control", "/case/scope1",
        ['{"imports": {"pkg": "/m/scope/root.js"},'
         ' "scopes": {"/features/": {"pkg": "/m/scope/feat.js"}}}'], "pkg")
    add("scope-longest", "/features/deep/sl",
        ['{"imports": {"pkg": "/m/sl/root.js"},'
         ' "scopes": {"/features/": {"pkg": "/m/sl/a.js"},'
         '            "/features/deep/": {"pkg": "/m/sl/b.js"}}}'], "pkg")
    add("scope-longest-control", "/features/sl",
        ['{"imports": {"pkg": "/m/sl/root.js"},'
         ' "scopes": {"/features/": {"pkg": "/m/sl/a.js"},'
         '            "/features/deep/": {"pkg": "/m/sl/b.js"}}}'], "pkg")
    add("relative-address", "/case/rel",
        ['{"imports": {"pkg": "./real.js"}}'], "pkg")
    out.append(("absolute-address", "/case/absolute",
                [],  # filled at serve time with the cross port
                "import {v} from 'pkg'; window.__R = v;\n"))
    out.append(("invalid-json", "/case/invalid-json",
                ["not json {"],
                "import {v} from 'pkg'; window.__R = v;\n"))
    out.append(("array-json", "/case/array-json",
                ["[1, 2]"],
                "import {v} from 'pkg'; window.__R = v;\n"))
    out.append(("imports-not-object", "/case/imports-not-object",
                ['{"imports": 5, "scopes": {"/": {"pkg": "/m/ino/real.js"}}}'],
                "import {v} from 'pkg'; window.__R = v;\n"))
    out.append(("address-not-string", "/case/address-not-string",
                ['{"imports": {"pkg": 5, "ok/": "/m/ans/ok/"}}'],
                "import {v} from 'ok/x.js'; window.__R = v;\n"))
    out.append(("second-map", "/case/second-map",
                ['{"imports": {"pkg": "/m/sm1/one.js"}}',
                 '{"imports": {"pkg": "/m/sm1/two.js"}}'],
                "import {v} from 'pkg'; window.__R = v;\n"))
    out.append(("map-after-module", "/case/map-after-module",
                ['{"imports": {"pkg": "/m/am/late.js"}}'],
                "import {v} from 'pkg'; window.__R = v;\n"))
    out.append(("dynamic", "/case/dynamic",
                ['{"imports": {"pkg": "/m/dyn/real.js"}}'],
                "import('pkg').then(function (m) { window.__R = m.v; });\n"))
    out.append(("scope-fallthrough", "/features/sf",
                ['{"imports": {"pkg": "/m/sf/root.js"},'
                 ' "scopes": {"/features/": {"other": "/m/sf/other.js"}}}'],
                "import {v} from 'pkg'; window.__R = v;\n"))
    out.append(("mapped-page-relative", "/case/mpr",
                ['{"imports": {"pkg": "/m/mpr/real.js"}}'],
                "import {v} from './real.js'; window.__R = v;\n"))
    out.append(("invalid-first", "/case/invalid-first",
                ["not json {",
                 '{"imports": {"pkg": "/m/if/real.js"}}'],
                "import {v} from 'pkg'; window.__R = v;\n"))
    out.append(("scope-relative", "/features/rs",
                ['{"imports": {"pkg": "/m/sr/root.js"},'
                 ' "scopes": {"./": {"pkg": "/m/sr/feat.js"}}}'],
                "import {v} from 'pkg'; window.__R = v;\n"))
    out.append(("no-map-bare", "/case/no-map-bare",
                [], "import {v} from 'pkg'; window.__R = v;\n"))
    out.append(("external-src", "/case/external-src",
                ['<script type="importmap" src="/im/ext.json"></script>'],
                "import {v} from 'pkg'; window.__R = v;\n"))
    out.append(("pns-lib", "/case/pns-lib",
                ['{"imports": {"lib/": "/m/pns/dir", "pkg": "/m/pns/real.js"}}'],
                "import {v} from 'lib/x.js'; window.__R = v;\n"))
    out.append(("pns-pkg", "/case/pns-pkg",
                ['{"imports": {"lib/": "/m/pns/dir", "pkg": "/m/pns/real.js"}}'],
                "import {v} from 'pkg'; window.__R = v;\n"))
    out.append(("relative-no-map", "/case/relative-no-map",
                [], "import {v} from './real.js'; window.__R = v;\n"))
    return out


def module_file(name: str, stem: str) -> bytes:
    # The map-after-module case fetches a module before the map: it must
    # still run, so it carries a marker of its own the page never reads.
    return f"export const v = '{stem}';\n".encode("utf-8")


def page_html(name: str, path: str, maps: list[str], main: str, cross: str) -> str:
    if name == "absolute-address":
        maps = [json.dumps({"imports": {"pkg": f"{cross}/m/absolute/real.js"}})]
    if name == "map-after-module":
        early = ('<script type="module">import "/m/am/early.js";</script>')
    else:
        early = ""
    map_tags = "".join(
        m if m.startswith("<") else f'<script type="importmap">{m}</script>' for m in maps)
    return (
        "<!DOCTYPE html><meta charset=utf-8><title>" + name + "</title>"
        + early + map_tags +
        "<script type=\"module\">" + main + "</script>"
    )


def render(cases_list, cross: str) -> dict[str, str]:
    # Keyed the way the handler looks the path up: no leading slash, not
    # the case's name.
    return {path.lstrip("/"): page_html(name, path, maps, main, cross)
            for name, path, maps, main in cases_list}


class Handler(BaseHTTPRequestHandler):
    pages: dict[str, str] = {}
    cross_port = 0

    def log_message(self, *args):
        pass

    def do_GET(self):
        path = self.path.split("?", 1)[0]
        body: bytes | None = None
        ctype = "text/html; charset=utf-8"
        if path in ("/im/ext.json",):
            body = json.dumps({"imports": {"pkg": "/m/ext/real.js"}}).encode()
            ctype = "application/json"
        elif path.endswith(".js"):
            # Every .js path is a target module: /m/... for rooted and
            # absolute addresses, /case/... for relative ones.
            stem = path.rstrip("/").rsplit("/", 1)[-1][:-3]
            body = module_file(path, stem)
            ctype = "text/javascript"
        else:
            name = path.lstrip("/")
            if name in self.pages:
                body = self.pages[name].encode("utf-8")
        if body is None:
            self.send_response(404)
            self.end_headers()
            return
        self.send_response(200)
        self.send_header("Content-Type", ctype)
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)


def chrome_answers(urls: list[str]) -> dict[str, dict]:
    env = dict(os.environ)
    env["NODE_PATH"] = os.path.join(ROOT, "build", "reference", "node_modules")
    lib = os.path.join(ROOT, "build", "reference", "lib", "lib")
    if os.path.isdir(lib):
        env["LD_LIBRARY_PATH"] = lib + (":" + env["LD_LIBRARY_PATH"] if env.get("LD_LIBRARY_PATH") else "")
    out = subprocess.run(
        ["node", os.path.join(ROOT, "tools", "importmap", "reference.cjs"), *urls],
        capture_output=True, text=True, timeout=240, env=env, cwd=ROOT,
    )
    answers: dict[str, dict] = {}
    for line in (out.stdout + out.stderr).splitlines():
        if line.startswith("IMAP "):
            _, name, json_part = line.split(" ", 2)
            answers[name] = json.loads(json_part)
    if len(answers) < len(urls):
        raise SystemExit(f"the reference browser answered {len(answers)} of {len(urls)}:\n{out.stdout}\n{out.stderr}")
    return answers


def engine_answers(url: str) -> dict:
    binary = os.environ.get("LITEBIRD", os.path.join(ROOT, "build", "litebird"))
    out = subprocess.run(
        [binary, "--run-script", os.path.join(ROOT, "tools", "importmap", "report.js"), url],
        capture_output=True, text=True, timeout=60, cwd=ROOT,
    )
    lines = [ln for ln in (out.stdout + out.stderr).splitlines() if " IMAP " in ln]
    if not lines:
        raise SystemExit(f"the engine answered no IMAP line for {url} (status {out.returncode}):\n{out.stdout}\n{out.stderr}")
    last = lines[-1]
    return json.loads(last[last.rindex(" IMAP ") + len(" IMAP "):])


def main() -> int:
    cases_list = cases()
    # The cross-origin server: another loopback port, another origin.
    cross_server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    threading.Thread(target=cross_server.serve_forever, daemon=True).start()
    Handler.cross_port = cross_server.server_address[1]

    server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    Handler.pages = render(cases_list, f"http://127.0.0.1:{Handler.cross_port}")
    threading.Thread(target=server.serve_forever, daemon=True).start()
    base = f"http://127.0.0.1:{server.server_address[1]}"

    try:
        urls = [name + "=" + base + path for name, path, _maps, _main in cases_list]
        chrome = chrome_answers(urls)
        engine = {name: engine_answers(base + path)
                  for name, path, _maps, _main in cases_list}
    finally:
        server.shutdown()
        cross_server.shutdown()

    def show(answer: dict) -> str:
        if "v" in answer:
            return str(answer["v"])
        if answer.get("err"):
            return "err"
        return json.dumps(answer)

    same = 0
    print(f"{'case':24} chrome        engine")
    for name, _path, _maps, _main in cases_list:
        c, e = show(chrome[name]), show(engine[name])
        mark = " " if c == e else "!"
        same += c == e
        print(f"{name:24} {c:12}  {e:12} {mark}")
    print(f"\n{same} of {len(cases_list)} cases agree")
    return 0


if __name__ == "__main__":
    sys.exit(main())
