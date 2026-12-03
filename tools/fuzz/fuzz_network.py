#!/usr/bin/env python3
"""Mock-server network fuzzing: what a hostile HTTP server sends back.

The page-side fuzzers (fuzz_parser, fuzz_pipeline, fuzz_xml) mutate the bytes
the engine reads from a file. Nothing mutated the bytes the engine reads from
a *server*: the status line, the headers, the framing, the encodings, the
redirects and the drips a response can be made of. This fuzzer does, through
the real CLI, the way tools/security/verify_https.py does: a loopback socket
server on an ephemeral port answers each case with the case's own bytes, and
the engine is run against it.

Three surfaces are graded, because the engine reads a response three ways:

  nav    the CLI loads the hostile response as the page itself
         (--dump-dom <url>). The verdict is the exit code, the reason the CLI
         prints after "Error loading '<url>': ", and whether the served marker
         reached the dump.
  fetch  a served page runs fetch('/case') and records the resolved Response
         (status, ok, type, body) or the rejection's identity in its title;
         the dump shows it.
  xhr    a served page runs a synchronous XMLHttpRequest and records the
         status, the body, or the name of what send() threw. A "cookie" page
         variant also echoes document.cookie and a second request's status,
         for the Set-Cookie cases.

A case fails the run when the engine crashes (a signal, an exit above 1),
hangs (the per-case timeout), produces a sanitizer report, sends a request
that is not a well-formed HTTP/1.1 request (finding 17's injection family,
checked server-side on every recorded request), or answers differently from
the verdict the corpus pins for it. A curated case whose expectation is the
standard's and which the engine is known to miss carries "known": a row of
docs/tasks/ — its mismatch is reported as KNOWN and does not fail the run,
and when the engine starts matching, the fuzzer says the row can be struck
(the FIXED gate, as in the media verifier).

Every curated case is checked against its own fixture first: a case built to
be a malformed status line whose bytes parse as a valid one proves nothing
about malformed status lines and is reported as FIXTURE IS WRONG (the lesson
of verify_https.py's named reasons). Before the corpus runs, four negative
controls prove the harness can fail: a planted wrong verdict, a planted wrong
reason, a fixture-integrity violation, and a synthetic crash. A control the
harness does not catch stops the run with exit 2.

Deterministic: --seed fixes the mutation stream; the corpus is committed.

    make fuzz-network                       # build/litebird, the corpus, 150 mutations
    python3 tools/fuzz/fuzz_network.py --binary build-asan/litebird --iterations 500

Run against a sanitizer build for real value.
"""

from __future__ import annotations

import argparse
import json
import random
import re
import socket
import struct
import subprocess
import sys
import threading
import time
from pathlib import Path

MARK = b"NETFUZZ-MARKER"
DEFAULT_BINARY = "build/litebird"
CORPUS = Path("tests/fuzz/network/corpus.json")
ARTIFACTS = Path("build/fuzz-network")
SERVER_READ_CAP = 262144          # what the server will read of a request
REQUEST_CAP = 65536               # finding 17: a complete request is capped at 64 KiB
TITLE_RE = re.compile(rb'#text: "([^"]*)"')
VALID_STATUS_RE = re.compile(rb"^HTTP/1\.[01] (\d{3})(?:[ \t].*)?$")

# ---------------------------------------------------------------- pages ----

FETCH_PAGE = (
    b"<!doctype html><html><head><title>start</title></head><body>\n<script>\n"
    b"fetch(location.origin + '/case').then(function(r){\n"
    b"  r.text().then(function(t){\n"
    b"    document.title = 'FETCH status=' + r.status + '|ok=' + r.ok + '|type=' + r.type"
    b" + '|len=' + t.length + '|text=' + t.slice(0, 40);\n"
    b"  }, function(e){ document.title = 'FETCH-BODYERR ' + (e && e.name); });\n"
    b"}, function(e){\n"
    b"  document.title = 'FETCH-REJECT typeof=' + typeof e + '|isTE=' + (e instanceof TypeError)"
    b" + '|str=' + String(e).slice(0, 60);\n"
    b"});\n"
    b"</script>\n</body></html>"
)

XHR_PAGE = (
    b"<!doctype html><html><head><title>start</title></head><body>\n<script>\n"
    b"var out = [];\n"
    b"try {\n"
    b"  var x = new XMLHttpRequest();\n"
    b"  x.open('GET', location.origin + '/case', false);\n"
    b"  x.send();\n"
    b"  out.push('status=' + x.status);\n"
    b"  out.push('text=' + String(x.responseText).slice(0, 40));\n"
    b"} catch (e) {\n"
    b"  out.push('throw=' + (e && e.name));\n"
    b"}\n"
    b"document.title = out.join('|');\n"
    b"</script>\n</body></html>"
)

COOKIE_PAGE = (
    b"<!doctype html><html><head><title>start</title></head><body>\n<script>\n"
    b"var out = [];\n"
    b"try {\n"
    b"  var x = new XMLHttpRequest();\n"
    b"  x.open('GET', location.origin + '/case', false);\n"
    b"  x.send();\n"
    b"  out.push('status=' + x.status);\n"
    b"  out.push('cookies=' + document.cookie);\n"
    b"  var y = new XMLHttpRequest();\n"
    b"  y.open('GET', location.origin + '/again', false);\n"
    b"  y.send();\n"
    b"  out.push('second=' + y.status);\n"
    b"} catch (e) {\n"
    b"  out.push('throw=' + (e && e.name));\n"
    b"}\n"
    b"document.title = out.join('|');\n"
    b"</script>\n</body></html>"
)

PAGES = {"fetch": FETCH_PAGE, "xhr": XHR_PAGE, "cookie": COOKIE_PAGE}

# --------------------------------------------------------------- server ----


class MockServer:
    """A loopback HTTP server that answers with the case's own bytes.

    One per case, on an ephemeral port, a thread per connection so a drip
    never blocks the accept loop. Every request it is sent is recorded for
    the request-shape check; the server reads at most SERVER_READ_CAP bytes
    of a request head, and a request larger than REQUEST_CAP is a finding of
    its own (the engine caps its own requests at 64 KiB, finding 17).

    The responder is a function of the request head returning either bytes,
    a list of parts (sent with `gap` seconds between them), or None to close
    without answering; `meta` may carry {"reset": true} to turn the close
    into an RST after the parts.
    """

    def __init__(self, responder, gap: float = 0.0):
        self._responder = responder
        self._gap = gap
        self.requests: list[bytes] = []
        self._stop = threading.Event()
        self._listener = socket.socket(socket.AF_INET)
        self._listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self._listener.bind(("127.0.0.1", 0))
        self._listener.listen(16)
        self._listener.settimeout(0.2)
        self.port = self._listener.getsockname()[1]
        self._thread = threading.Thread(target=self._serve, daemon=True)

    def __enter__(self):
        self._thread.start()
        return self

    def __exit__(self, *exc):
        self._stop.set()
        self._thread.join(timeout=5)
        self._listener.close()
        return False

    def _serve(self):
        while not self._stop.is_set():
            try:
                conn, _ = self._listener.accept()
            except socket.timeout:
                continue
            except OSError:
                return
            threading.Thread(target=self._handle, args=(conn,), daemon=True).start()

    def _handle(self, conn):
        reset = False
        try:
            conn.settimeout(8)
            data = b""
            while b"\r\n\r\n" not in data and len(data) < SERVER_READ_CAP:
                chunk = conn.recv(4096)
                if not chunk:
                    break
                data += chunk
            self.requests.append(data)
            if not data:
                return
            out = self._responder(data)
            if out is None:
                return
            if isinstance(out, tuple):
                out, meta = out
                reset = bool(meta.get("reset"))
            parts = out if isinstance(out, list) else [out]
            for i, part in enumerate(parts):
                conn.sendall(part)
                if i + 1 < len(parts) and self._gap:
                    time.sleep(self._gap)
        except OSError:
            pass
        finally:
            try:
                if reset:
                    # SO_LINGER with a zero timeout turns the close into an RST.
                    conn.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER,
                                    struct.pack("ii", 1, 0))
                conn.close()
            except OSError:
                pass


def _spec_payload(spec: dict):
    if "parts_hex" in spec:
        return [bytes.fromhex(h) for h in spec["parts_hex"]]
    return bytes.fromhex(spec["hex"])


def _request_target(req: bytes) -> bytes:
    parts = req.split(b"\r\n", 1)[0].split(b" ", 2)
    return parts[1] if len(parts) > 1 else b""


def nav_responder(case: dict):
    spec = case["response"]
    payload = _spec_payload(spec)
    gap = case.get("drip_gap_ms", 0) / 1000.0
    reset = case.get("reset_after", False)

    def responder(req: bytes):
        return payload, {"reset": reset}
    return responder, gap


def page_responder(case: dict):
    """For the fetch/xhr surfaces: /page gets the driver page, everything
    else gets the case's response (or its `paths` entry for that prefix)."""
    page = PAGES[case.get("page", case["surface"])]
    framed_page = (b"HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nContent-Length: "
                   + str(len(page)).encode() + b"\r\nConnection: close\r\n\r\n" + page)
    default = case["response"]
    paths = case.get("paths") or {}
    gap = case.get("drip_gap_ms", 0) / 1000.0
    reset = case.get("reset_after", False)

    def responder(req: bytes):
        target = _request_target(req)
        if target.startswith(b"/page"):
            return framed_page, {}
        for prefix, spec in paths.items():
            if target.startswith(prefix.encode()):
                return _spec_payload(spec), {"reset": reset}
        return _spec_payload(default), {"reset": reset}
    return responder, gap

# ------------------------------------------------------- request shape ----

_TOKEN_RE = re.compile(rb"^[!#$%&'*+\-.^_`|~0-9A-Za-z]+$")


def request_fault(raw: bytes) -> str | None:
    """None when the request is a well-formed HTTP/1.1 request head, else why not.

    Finding 17's family: whatever a server sends back, the engine's own
    request must stay a valid request — no injected line, no control byte,
    no empty header name, no obs-fold from the client, within the cap.
    """
    if len(raw) > REQUEST_CAP:
        return f"request is {len(raw)} bytes, over the 64 KiB cap"
    if not raw.endswith(b"\r\n\r\n"):
        return "request head not terminated by an empty line"
    head = raw[:-4]                      # what is left of the first request head
    if b"\r\n\r\n" in head:
        head = head.split(b"\r\n\r\n", 1)[0]
    lines = head.split(b"\r\n")
    parts = lines[0].split(b" ")
    if len(parts) != 3:
        return "request line is not three space-separated parts"
    method, target, version = parts
    if not _TOKEN_RE.match(method):
        return f"method {method[:20]!r} is not a token"
    if not version.startswith(b"HTTP/1."):
        return f"version {version[:12]!r} is not HTTP/1.x"
    if any(c < 0x20 or c == 0x7F for c in target):
        return "target carries a control byte"
    for line in lines[1:]:
        if line.startswith(b" ") or line.startswith(b"\t"):
            return "client sent an obs-fold"
        if b":" not in line:
            return f"header line without a colon: {line[:30]!r}"
        name, _, value = line.partition(b":")
        if not _TOKEN_RE.match(name):
            return f"header name {name[:30]!r} is not a token"
        if any((c < 0x20 and c != 0x09) or c == 0x7F for c in value):
            return "header value carries a control byte"
    return None

# ------------------------------------------------------------- runners ----


def run_cli(url: str, binary: str, timeout: float):
    try:
        r = subprocess.run([binary, "--dump-dom", url], capture_output=True,
                           timeout=timeout)
        return r.returncode, r.stdout, r.stderr, False
    except subprocess.TimeoutExpired:
        return None, b"", b"", True


def process_fault(code, stderr: bytes, timed_out: bool) -> str | None:
    if timed_out:
        return "timeout"
    if code is None or code < 0 or code > 1:
        return f"exit {code}"
    for marker in (b"AddressSanitizer", b"UndefinedBehaviorSanitizer",
                   b"runtime error:", b"SUMMARY: ", b"LeakSanitizer"):
        if marker in stderr:
            return "sanitizer"
    return None


def nav_reason(stderr: bytes) -> str:
    text = stderr.decode("utf-8", "replace").strip()
    if not text:
        return ""
    first = text.splitlines()[0]
    if "': " in first:
        return first.split("': ", 1)[1].strip()
    return first.strip()


def title_of(stdout: bytes) -> str:
    m = TITLE_RE.search(stdout)
    return m.group(1).decode("utf-8", "replace") if m else ""


def run_case(case: dict, binary: str, timeout: float) -> dict:
    """Run one case and return its verdict record."""
    surface = case["surface"]
    verdict: dict = {"name": case["name"], "surface": surface}
    if surface == "nav":
        responder, gap = nav_responder(case)
    else:
        responder, gap = page_responder(case)

    with MockServer(responder, gap) as server:
        pad = case.get("url_path_pad", 0)
        url = f"http://127.0.0.1:{server.port}/page" + ("A" * pad if pad else "")
        code, so, se, timed_out = run_cli(url, binary, timeout)
        verdict.update(exit=code, timed_out=timed_out, stderr=se,
                       requests=list(server.requests))

    fault = process_fault(code, se, timed_out)
    if fault:
        return verdict

    if surface == "nav":
        verdict["rendered"] = MARK in so
        verdict["reason"] = nav_reason(se)
        return verdict

    title = title_of(so)
    verdict["title"] = title
    if surface == "fetch":
        m = re.match(r"FETCH status=(\d+)\|ok=(\w+)\|type=(.*?)\|len=(\d+)\|text=(.*)", title)
        if m:
            verdict.update(resolved=True, status=int(m.group(1)),
                           ok=m.group(2) == "true", type=m.group(3),
                           length=int(m.group(4)), text=m.group(5))
        elif title.startswith("FETCH-REJECT"):
            verdict.update(resolved=False)
            rm = re.search(r"typeof=(\w+)\|isTE=(\w+)\|str=(.*)", title)
            if rm:
                verdict.update(reject_typeof=rm.group(1),
                               reject_is_te=rm.group(2) == "true",
                               reject_str=rm.group(3))
        elif title.startswith("FETCH-BODYERR"):
            verdict.update(resolved=True, body_error=title.split()[-1])
        else:
            verdict.update(unreadable=True)
    elif surface == "xhr":
        m = re.match(r"status=(\d+)\|text=(.*)", title)
        if m:
            verdict.update(resolved=True, status=int(m.group(1)), text=m.group(2))
        elif "|cookies=" in title:
            verdict.update(resolved=True, cookie_case=True)
            cm = re.search(r"status=(\d+)\|cookies=(.*?)\|second=(\d+)", title)
            if cm:
                verdict.update(status=int(cm.group(1)), cookies=cm.group(2),
                               second=int(cm.group(3)))
            else:
                verdict.update(unreadable=True)
        elif title.startswith("throw="):
            verdict.update(resolved=False, throw=title.split("=", 1)[1])
        else:
            verdict.update(unreadable=True)
    return verdict

# --------------------------------------------------------- expectations ----


def fixture_fault(case: dict) -> str | None:
    """A fixture must fail for the reason it was built for (verify_https's lesson)."""
    must = case.get("fixture_must_be")
    if not must:
        return None
    spec = case["response"]
    head = _spec_payload(spec)
    if isinstance(head, list):
        head = head[0]
    if must == "malformed-status-line":
        first = head.split(b"\r\n", 1)[0]
        m = VALID_STATUS_RE.match(first)
        # A status line the engine's own grammar accepts: HTTP/1.0 or 1.1, a
        # code from 100 to 999 (a three-digit code below 100 is a refusal the
        # engine states as a malformed line, so it is not a "valid" fixture).
        if m and 100 <= int(m.group(1)) <= 999:
            return (f"fixture {case['name']!r} was built as a malformed status line "
                    f"but {first[:40]!r} parses as a valid one")
    if must == "truncated-body":
        m = re.search(rb"Content-Length: (\d+)", head, re.IGNORECASE)
        body = head.split(b"\r\n\r\n", 1)[1] if b"\r\n\r\n" in head else b""
        if m and int(m.group(1)) <= len(body):
            return f"fixture {case['name']!r} was built as truncated but carries its whole body"
    return None


def match_expectation(case: dict, verdict: dict) -> tuple[bool, str]:
    """(matched, detail). The expectation is the standard's, unless the corpus
    pins the engine's documented behaviour (then the row says which)."""
    exp = case.get("expect", {})
    surface = case["surface"]
    if surface == "nav":
        if "verdict" in exp:
            want_accept = exp["verdict"] == "accept"
            got_accept = verdict["exit"] == 0 and not verdict["timed_out"]
            if got_accept != want_accept:
                return False, (f"verdict: expected {'accept' if want_accept else 'reject'}, "
                               f"engine {'accepted' if got_accept else 'rejected'} "
                               f"(exit {verdict['exit']}, reason {verdict['reason']!r})")
        if "rendered" in exp and verdict["rendered"] != exp["rendered"]:
            return False, f"rendered: expected {exp['rendered']}, engine {verdict['rendered']}"
        if "reason" in exp and verdict["reason"] != exp["reason"]:
            return False, f"reason: expected {exp['reason']!r}, engine {verdict['reason']!r}"
        if exp.get("reason_present") and not verdict["reason"]:
            return False, "reason: expected a stated reason, engine stated none"
    elif surface == "fetch":
        if "reject" in exp:
            if verdict.get("resolved", True):
                return False, (f"rejection: expected a rejection, engine resolved "
                               f"(status {verdict.get('status')})")
            identity = exp["reject"].get("identity")
            if identity == "TypeError" and not verdict.get("reject_is_te"):
                return False, (f"rejection identity: expected a TypeError, engine rejected with "
                               f"{verdict.get('reject_typeof')} {verdict.get('reject_str', '')!r}")
            if identity == "string" and verdict.get("reject_typeof") != "string":
                return False, "rejection identity: expected the engine's string, got something else"
        else:
            if not verdict.get("resolved"):
                return False, (f"verdict: expected a resolved Response, engine rejected "
                               f"({verdict.get('reject_str', '')!r})")
            for field, want in (("status", exp.get("status")), ("ok", exp.get("ok")),
                                ("type", exp.get("type")), ("text", exp.get("text"))):
                if want is None:
                    continue
                got = verdict.get(field)
                if got != want:
                    return False, f"{field}: expected {want!r}, engine {got!r}"
    elif surface == "xhr":
        if "throw" in exp:
            if verdict.get("throw") != exp["throw"]:
                if verdict.get("resolved"):
                    return False, (f"throw: expected {exp['throw']!r}, engine resolved "
                                   f"(status {verdict.get('status')}, "
                                   f"text {verdict.get('text', '')!r})")
                return False, f"throw: expected {exp['throw']!r}, engine threw {verdict.get('throw')!r}"
        elif "status" in exp:
            if not verdict.get("resolved"):
                return False, f"verdict: expected status {exp['status']}, engine threw {verdict.get('throw')!r}"
            if verdict.get("status") != exp["status"]:
                return False, f"status: expected {exp['status']}, engine {verdict.get('status')}"
        if "text" in exp and verdict.get("text") is not None and verdict.get("text") != exp["text"]:
            return False, f"text: expected {exp['text']!r}, engine {verdict.get('text')!r}"
        if "cookies" in exp and verdict.get("cookies") != exp["cookies"]:
            return False, f"cookies: expected {exp['cookies']!r}, engine {verdict.get('cookies')!r}"
        if "second" in exp and verdict.get("second") != exp["second"]:
            return False, f"second request status: expected {exp['second']}, engine {verdict.get('second')}"
    if "requests_expect" in case:
        got = len(verdict.get("requests", []))
        want = case["requests_expect"]
        if got != want:
            return False, f"requests: expected {want}, engine sent {got}"
    return True, ""

# ------------------------------------------------------------ mutations ----

SEED_RESPONSES = [
    b"HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: "
    + str(len(MARK)).encode() + b"\r\nConnection: close\r\n\r\n" + MARK,
    b"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nConnection: close\r\n\r\n"
    + format(len(MARK), "x").encode() + b"\r\n" + MARK + b"\r\n0\r\n\r\n",
    b"HTTP/1.1 302 Found\r\nLocation: /target\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",
    b"HTTP/1.1 404 Not Found\r\nContent-Length: " + str(len(MARK)).encode()
    + b"\r\nConnection: close\r\n\r\n" + MARK,
    b"HTTP/1.0 200 OK\r\nConnection: close\r\n\r\n",
]

INTERESTING = [b"\r\n", b"\r", b"\n", b" ", b"\t", b":", b";", b",", b"0", b"9",
               b"HTTP/1.1", b"200", b"chunked", b"Content-Length", b"Transfer-Encoding",
               b"Content-Encoding", b"gzip", b"Location", b"\x00", b"\xff", b"-1",
               b"99999999999999999999", b"Set-Cookie", b"a=1"]


def mutate(resp: bytes, rng: random.Random) -> bytes:
    buf = bytearray(resp)
    for _ in range(rng.randint(1, 6)):
        choice = rng.random()
        if not buf:
            buf.extend(rng.choice(INTERESTING))
            continue
        if choice < 0.3:
            pos = rng.randrange(len(buf))
            buf[pos] = rng.randrange(256)
        elif choice < 0.55:
            pos = rng.randrange(len(buf))
            buf[pos:pos] = rng.choice(INTERESTING)
        elif choice < 0.7:
            pos = rng.randrange(len(buf))
            del buf[pos:pos + rng.randint(1, 24)]
        elif choice < 0.85:
            # Truncate at a structural boundary: a line end or the whole buffer.
            bounds = [m.end() for m in re.finditer(rb"\r\n", buf)] + [len(buf)]
            pos = rng.choice(bounds)
            del buf[pos:]
        else:
            start = rng.randrange(len(buf))
            end = min(len(buf), start + rng.randint(1, 48))
            pos = rng.randrange(len(buf))
            buf[pos:pos] = buf[start:end]
    return bytes(buf)


def mutated_status_code(resp: bytes) -> int | None:
    first = resp.split(b"\r\n", 1)[0]
    m = re.match(rb"^HTTP/\d\.\d (\d\d\d)", first)
    return int(m.group(1)) if m else None

# ------------------------------------------------------------- controls ----


def run_controls(binary: str, timeout: float) -> list[str]:
    """Four planted faults the harness must catch; anything else is exit 2."""
    missed = []
    good = SEED_RESPONSES[0]

    # C1: a planted wrong verdict — a well-formed 200 expected to be rejected.
    case = {"name": "control-wrong-verdict", "surface": "nav",
            "response": {"hex": good.hex()},
            "expect": {"verdict": "reject", "reason": "not a reason"}}
    verdict = run_case(case, binary, timeout)
    ok, _ = match_expectation(case, verdict)
    if ok:
        missed.append("C1 planted wrong verdict was not caught")

    # C2: a planted wrong reason on a genuinely malformed fixture.
    case = {"name": "control-wrong-reason", "surface": "nav",
            "response": {"hex": b"GARBAGE\r\n\r\n".hex()},
            "expect": {"verdict": "reject", "reason": "Some Other Reason"},
            "fixture_must_be": "malformed-status-line"}
    f = fixture_fault(case)
    if f:
        missed.append(f"C2 fixture check misfired on a malformed fixture: {f}")
    verdict = run_case(case, binary, timeout)
    ok, _ = match_expectation(case, verdict)
    if ok:
        missed.append("C2 planted wrong reason was not caught")

    # C3: fixture integrity — a "malformed status line" fixture that is well-formed.
    case = {"name": "control-bad-fixture", "surface": "nav",
            "response": {"hex": good.hex()},
            "expect": {"verdict": "reject", "reason": "Malformed HTTP status line"},
            "fixture_must_be": "malformed-status-line"}
    if fixture_fault(case) is None:
        missed.append("C3 fixture-integrity violation was not caught")

    # C4: a synthetic crash, hang and sanitizer report must be recognised.
    if process_fault(-11, b"", False) is None:
        missed.append("C4 synthetic crash was not caught")
    if process_fault(None, b"", True) is None:
        missed.append("C4 synthetic hang was not caught")
    if process_fault(0, b"AddressSanitizer: heap-buffer-overflow", False) is None:
        missed.append("C4 synthetic sanitizer report was not caught")

    return missed

# ------------------------------------------------------------------ main ----


def _jsonable(value):
    if isinstance(value, bytes):
        return value[:64].hex()
    if isinstance(value, list):
        return [_jsonable(v) for v in value]
    if isinstance(value, dict):
        return {k: _jsonable(v) for k, v in value.items()}
    return value


def save_artifact(name: str, index: int, resp, verdict: dict) -> Path:
    ARTIFACTS.mkdir(parents=True, exist_ok=True)
    # A part-list fixture (a drip, an informational-then-final response) is
    # written with the same separator the requests file uses.
    data = (b"\r\n===PART===\r\n".join(resp) if isinstance(resp, list) else resp)
    (ARTIFACTS / f"{index:04d}-{name}.response.bin").write_bytes(data)
    (ARTIFACTS / f"{index:04d}-{name}.verdict.json").write_text(
        json.dumps(_jsonable({k: v for k, v in verdict.items() if k != "requests"}), indent=1))
    (ARTIFACTS / f"{index:04d}-{name}.requests.bin").write_bytes(
        b"\r\n---\r\n".join(verdict.get("requests", [])))
    return ARTIFACTS


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--binary", default=DEFAULT_BINARY)
    parser.add_argument("--iterations", type=int, default=150)
    parser.add_argument("--seed", type=int, default=20261203)
    parser.add_argument("--timeout", type=float, default=12.0)
    parser.add_argument("--corpus", default=str(CORPUS))
    args = parser.parse_args()

    if not Path(args.binary).exists():
        print(f"error: {args.binary} not found (run `make`)", file=sys.stderr)
        return 2
    corpus = json.loads(Path(args.corpus).read_text())
    for case in corpus:
        case["_bytes"] = _spec_payload(case["response"])

    print(f"fuzz-network: {len(corpus)} curated cases, {args.iterations} mutations, "
          f"binary {args.binary}")

    missed = run_controls(args.binary, args.timeout)
    for line in missed:
        print(f"  !! {line}")
    if missed:
        print("fuzz-network: the harness missed planted faults; its verdicts cannot be trusted")
        return 2
    print("controls: 4/4 planted faults caught")

    findings = 0
    known_hits = 0
    index = 0

    def report(name: str, resp: bytes, verdict: dict, detail: str):
        nonlocal findings
        findings += 1
        print(f"  ! finding #{findings} ({name}: {detail})")
        save_artifact(name, index, resp, verdict)

    for case in corpus:
        index += 1
        f = fixture_fault(case)
        if f:
            print(f"  !! FIXTURE IS WRONG: {f}")
            findings += 1
            continue
        verdict = run_case(case, args.binary, args.timeout)
        fault = process_fault(verdict["exit"], verdict["stderr"], verdict["timed_out"])
        if fault:
            report(case["name"], case["_bytes"], verdict, fault)
            continue
        shape_fault = None
        for req in verdict.get("requests", []):
            shape_fault = request_fault(req)
            if shape_fault:
                break
        if shape_fault:
            report(case["name"], case["_bytes"], verdict, f"request shape: {shape_fault}")
            continue
        ok, detail = match_expectation(case, verdict)
        if not ok:
            if case.get("known"):
                known_hits += 1
                print(f"  KNOWN ({case['known']}): {case['name']} — {detail}")
            else:
                report(case["name"], case["_bytes"], verdict, detail)
        elif case.get("known"):
            report(case["name"], case["_bytes"], verdict,
                   f"the KNOWN case now matches the standard — strike {case['known']}")

    rng = random.Random(args.seed)
    for i in range(args.iterations):
        index += 1
        seed = rng.choice(SEED_RESPONSES)
        resp = mutate(seed, rng)
        surface = "nav" if i % 3 else "xhr"
        case = {"name": f"mutation-{i:04d}", "surface": surface,
                "response": {"hex": resp.hex()}}
        verdict = run_case(case, args.binary, args.timeout)
        bad = process_fault(verdict["exit"], verdict["stderr"], verdict["timed_out"])
        if not bad:
            for req in verdict.get("requests", []):
                bad = request_fault(req)
                if bad:
                    bad = f"request shape: {bad}"
                    break
        if not bad and surface == "nav" and verdict["exit"] == 1 and verdict["reason"] == "":
            code = mutated_status_code(resp)
            if code is not None and 200 <= code < 400:
                bad = f"rejected without a reason at status {code}"
        if bad:
            report(case["name"], resp, verdict, bad)

    print(f"fuzz-network: {len(corpus)} curated + {args.iterations} mutations, "
          f"{findings} finding(s), {known_hits} KNOWN")
    return 1 if findings else 0


if __name__ == "__main__":
    raise SystemExit(main())
