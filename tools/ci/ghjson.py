#!/usr/bin/env python3
"""One GitHub JSON reader for the fleet's tools, and it survives what broke the board.

    python3 tools/ci/ghjson.py --self-test    # the payload shapes; no network, no gh
    python3 tools/ci/ghjson.py fetch PATH     # one object, by gh if it can and raw if not

Why this exists. A comment or a commit message can hold a backslash immediately
followed by the letter u, with fewer than four hex digits after it. GitHub then
returns that object as JSON that is not valid, and every client that parses it
dies: on 29 December 2026 the board of #1378 became unreadable from 06:19 to 06:57
UTC by exactly this, `check_pr.py landed N` answered "the board could not be read"
for every agent waiting on a watch, and the poisoned text was one comment reporting
the outage, whose own body carried the sequence.

`check_pr.py`'s `gh_json` was repaired the same day. This module is that repair in
one place, because a repair inside one caller protects whoever happens to call it,
and the board is written by everybody: eleven other parses in that file, three in
`gate.py`, four in `tools/watch/record.py` and one in `tools/reftests/vendor.py`
were still bare, and one of them (`check_pr.py:706`, the board tail) swallowed the
error and returned an empty list -- which reads to a waiting agent as "nobody wrote
anything to you" rather than "the board is unreadable".

Two shapes the repair cannot reach, and what to do instead. `gh api --jq ...` and
`gh api --template ...` parse the response **inside gh**, before anything of ours
sees it, so a Python-side repair never runs and gh reports its own failure. Ask for
the body (no `--jq`), parse it with `loads`, and filter in Python. That is why
`record.fetch_board` no longer pipes the board through `--jq`.

Reading an object that is already bad. A repair on the client needs the bytes, and `gh`
parses the response before it prints anything — so when the stored object itself is the malformed
shape, `gh api` fails outright and `loads` is handed nothing. `raw(path)` asks the API directly
with the token `gh` already has (stdlib `urllib`, no dependency, nothing installed in CI), and
`read(path)` tries `gh` first and falls back, printing which route answered. This is the path that
existed only in my shell on 29 December, when the poisoned comment had to be found by hand.

What it refuses to do. `loads` does not return `None`, an empty list, or a
half-parsed object when the text will not read: it raises. A tool that cannot read
the board must say so, because the difference between "nothing happened" and "I
could not look" is the whole value of a check that runs in a loop.
"""

from __future__ import annotations

import json
import re
import subprocess
import sys
from pathlib import Path

# A backslash followed by `u` that does not begin a four-hex-digit escape. In a
# JSON *document* that is illegal, and it is what GitHub hands back for a body
# carrying one. Note the pattern needs two characters in the file to mean one
# backslash in the data; the replacement doubles it, which is a legal escaped
# backslash and the `u` that follows is then ordinary text.
# Built from BACKSLASH rather than a literal so this file never carries the shape it mends:
# a pull request that edits it would otherwise echo the sequence back through the files API.
BACKSLASH = chr(92)
BAD_ESCAPE = re.compile(BACKSLASH * 2 + "u(?![0-9a-fA-F]{4})")


# A byte no GitHub JSON body ever carries, used to stand in for a pair of
# backslashes while the lone ones are mended. Checked for before it is used.
_GUARD = "\x01"


def repair(text: str) -> str:
    """Double every *unpaired* backslash that falsely opens an escape.

    Pairing matters, and getting it wrong turns this from a repair into a corrupter:
    a document holding an escaped backslash and then a literal `u00` -- which is
    valid JSON, and what a source file or a patch line looks like once GitHub has
    escaped it -- has an even run of backslashes. Doubling the last one of those
    makes the run odd and creates the invalid escape that was not there. So every
    legal `\\` pair is set aside first, only a backslash that stands alone before
    `u` is doubled, and the pairs come back after."""
    if _GUARD in text:
        return text  # cannot set the pairs aside safely; leave the text alone
    paired = text.replace(BACKSLASH * 2, _GUARD)
    mended = BAD_ESCAPE.sub(BACKSLASH * 4 + "u", paired)
    return mended.replace(_GUARD, BACKSLASH * 2)


def loads(text: str):
    """Parse GitHub's JSON, mending an invalid escape if that is all that is wrong.

    Raises json.JSONDecodeError when the text is unreadable for any other reason --
    an empty body, an HTML error page, a truncated response -- so a caller cannot
    mistake a broken read for an empty one.
    """
    try:
        return json.loads(text)
    except json.JSONDecodeError as first:
        if not text.strip():
            raise
        fixed = repair(text)
        if fixed == text:
            raise          # not this problem; let the caller see the real one
        try:
            return json.loads(fixed)
        except json.JSONDecodeError:
            raise first    # repairing did not help; report what the parse said


def lines(text: str) -> list:
    """Parse JSON-lines output (`gh api --jq`-shaped streams) one object per line.

    A single unreadable line raises, with its number, because a dropped line off the
    board is a dropped note addressed to somebody.
    """
    out = []
    for number, line in enumerate(text.splitlines(), 1):
        if not line.strip():
            continue
        try:
            out.append(loads(line))
        except json.JSONDecodeError as error:
            raise json.JSONDecodeError(f"{error.msg} (line {number})", error.doc, error.pos) from None
    return out


MAX_PAGES = 200          # a list walk gives up rather than growing forever
DEFAULT_TIMEOUT = 600      # seconds; three of the fleet's five callers had no timeout at all


def exec_gh(*arguments: str, timeout: int = DEFAULT_TIMEOUT) -> subprocess.CompletedProcess:
    """The one place that knows how to run `gh`. Returns the process; never exits.

    Five tools call `gh` today, each with its own habit: `check_pr.py` and `vendor.py` and
    `run_report.py` set no timeout, `gate.py` wants the exit code back rather than an exception,
    `record.py` prefixes failures with its own name, and `run_report.py` parses with a bare
    `json.loads` that never got the repair below. Unifying the command is the point; unifying the
    error handling is not, because those contracts are what their callers depend on and a watch loop
    that starts raising where it used to see a code will misbehave quietly. So this returns the
    completed process for each tool to translate, and raises only when `gh` itself cannot run —
    which is a different fault from the API answering no, and the only one no caller can handle.

    `timeout` is why this exists as much as the shape of the return is: a hung `gh` inside
    `landed N` is an agent waiting forever with no answer and no error, and inside CI it burns a
    job until GitHub's own limit. 600 s is generous against the largest call the fleet makes
    (a board page, a run's job list) and makes "never answered" impossible to sit on.
    """
    try:
        return subprocess.run(("gh",) + tuple(arguments), capture_output=True, text=True,
                              timeout=timeout)
    except subprocess.TimeoutExpired:
        raise RuntimeError(f"gh {' '.join(arguments[:3])} did not answer within {timeout}s") from None
    except (OSError, subprocess.SubprocessError) as error:
        raise RuntimeError(f"gh {' '.join(arguments[:3])}: {error}") from None


def gh(*arguments: str, check: bool = True, timeout: int = DEFAULT_TIMEOUT) -> str:
    """Run `gh`, and return its stdout. `check=False` returns empty on a failure."""
    done = exec_gh(*arguments, timeout=timeout)
    if done.returncode != 0:
        if check:
            raise RuntimeError(f"gh {' '.join(arguments[:3])}: {(done.stderr or '').strip()[:300]}")
        return ""
    return done.stdout


def read_pages(path: str, per_page: int = 100, limit: int | None = None) -> list:
    """Every page of a list endpoint, through `read`.

    `check_pr.py` and `record.py` each walk this loop by hand today, and a hand-rolled page walk
    has one failure mode that matters: it stops early and returns what it got. A board read that
    came back short is a note nobody sees, which is the same class of fault as a read that returned
    empty and was believed. So a page that will not parse raises, and only a short page ends the
    walk.
    """
    out: list = []
    page = 1
    while True:
        joiner = "&" if "?" in path else "?"
        found = read(f"{path}{joiner}per_page={per_page}&page={page}")
        if not isinstance(found, list):
            raise RuntimeError(f"ghjson: {path} page {page} answered with a "
                               f"{type(found).__name__}, not a list")
        out += found
        if limit is not None and len(out) >= limit:
            return out[:limit]
        if len(found) < per_page:
            return out
        if page >= MAX_PAGES:
            # An endpoint that ignores `page` would otherwise answer full pages forever. This was
            # not hypothetical: a first draft of the test fed exactly that, and the suite was
            # killed by the kernel for growing a list without end.
            raise RuntimeError(f"ghjson: {path} is still answering full pages after {MAX_PAGES} "
                               f"pages ({len(out)} items); it is not paging, and returning what "
                               "we had would read as a complete answer")
        page += 1


def gh_json(*arguments: str, check: bool = True, timeout: int = DEFAULT_TIMEOUT):
    """`gh ...` and parse what it printed."""
    return loads(gh(*arguments, check=check, timeout=timeout))


# --- the raw route -------------------------------------------------------------------

API = "https://api.github.com/"
_TOKEN: list[str] = []


def token() -> str:
    """The token `gh` is logged in with. Cached, never printed."""
    if not _TOKEN:
        try:
            done = subprocess.run(("gh", "auth", "token"), capture_output=True, text=True, timeout=60)
        except (OSError, subprocess.SubprocessError) as error:
            raise RuntimeError(f"ghjson: cannot ask gh for a token: {error}") from None
        value = done.stdout.strip()
        if done.returncode != 0 or not value:
            raise RuntimeError("ghjson: gh has no token to offer, so the raw route cannot authenticate")
        _TOKEN.append(value)
    return _TOKEN[0]


def raw(path: str, method: str = "GET", payload: dict | None = None, timeout: int = 90):
    """One request to the API, parsed by `loads`. Stdlib only.

    This is the route that reaches an object `gh` cannot deliver. `gh` parses the
    response before it prints anything, so when a stored comment or commit message
    holds the sequence that makes GitHub's own JSON invalid, `gh api` fails and the
    repair in `loads` never receives a byte to repair. On 29 December 2026 that is why
    the poisoned comment on the board could only be found by hand, with urllib and a
    token, while every tool in the repository said only "the board could not be read".
    """
    import urllib.error
    import urllib.request

    path = expand(path)
    body = json.dumps(payload).encode() if payload is not None else None
    request = urllib.request.Request(
        API + path.lstrip("/"),
        data=body,
        method=method,
        headers={"Authorization": "Bearer " + token(),
                 "Accept": "application/vnd.github+json",
                 "X-GitHub-Api-Version": "2022-11-28",
                 "User-Agent": "litebird-tools",
                 **({"Content-Type": "application/json"} if body else {})},
    )
    try:
        with urllib.request.urlopen(request, timeout=timeout) as answer:
            body = answer.read().decode("utf-8", "replace")
            # A DELETE answers 204 with no body at all; that is a success, not a parse failure.
            return loads(body) if body.strip() else None
    except urllib.error.HTTPError as error:
        # read() gives bytes when there is a body and something else when there is not,
        # so it is decoded defensively rather than assumed to be bytes.
        try:
            detail = error.read()
        except Exception:                                    # noqa: BLE001 - any broken body
            detail = b""
        if isinstance(detail, bytes):
            detail = detail.decode("utf-8", "replace")
        raise RuntimeError(f"ghjson: raw {method} {path} -> HTTP {error.code}: "
                           f"{str(detail or '')[:200].strip()}") from None
    except (urllib.error.URLError, TimeoutError, OSError) as error:
        raise RuntimeError(f"ghjson: raw {method} {path} did not answer: {error}") from None


def slug_from_url(url: str) -> tuple[str, str]:
    """`owner`, `repo` from an origin remote in either shape GitHub offers.

    Both are checked by the self-test: the ssh form's separator is a colon and the
    https form's is a slash after the host, and getting that wrong makes every raw
    request a 404 that looks like a missing object rather than a bad path."""
    url = url.strip()
    if url.endswith(".git"):
        url = url[:-4]
    if url.startswith("git@"):
        tail = url.split(":", 1)[1]                      # git@host:owner/repo
    else:
        rest = url.split("://", 1)[-1]                   # https://host/owner/repo
        tail = rest.split("/", 1)[1] if "/" in rest else rest
    parts = tail.split("/")
    if len(parts) < 2 or not parts[0] or not parts[1]:
        raise RuntimeError(f"ghjson: cannot read owner and repo from the origin remote {url!r}")
    return parts[0], parts[1]


def expand(path: str) -> str:
    """Fill `{owner}` and `{repo}` the way `gh api` does, from the clone's origin.

    `gh` substitutes the two itself; a raw request would otherwise send the braces
    literally and get a 404 that looks like a missing object rather than a bad path.
    """
    if "{owner}" not in path and "{repo}" not in path:
        return path
    import subprocess as _sp
    done = _sp.run(("git", "remote", "get-url", "origin"), capture_output=True, text=True)
    url = (done.stdout or "").strip()
    if url.endswith(".git"):
        url = url[:-4]
    owner, repo = slug_from_url(url)
    return path.replace("{owner}", owner).replace("{repo}", repo)


def read(path: str):
    """An API object, by `gh` if it can deliver it and by the raw route if it cannot.

    `gh` first, because it owns the auth, the retries and the paging the tools already
    rely on; the raw route second, because it is the only one that sees unparsed bytes.
    The route that answered is printed: a fallback that works in silence is how a fleet
    starts trusting a read it cannot explain. A failure of both raises — this returns an
    object or it does not return."""
    path = expand(path)
    try:
        text = gh("api", path, check=True)
        if text.strip():
            return loads(text)
        first = "gh answered nothing"
    except (RuntimeError, json.JSONDecodeError) as error:
        first = str(error)[:160]
    print(f"ghjson: gh could not read {path} ({first}); fetching it raw")
    return raw(path)


# --- self-test ----------------------------------------------------------------------

# The payload as GitHub returns it: a body holding a backslash that is not an
# escape. Written as a raw string so the file itself is honest about the bytes.
# Built at runtime so this file never carries the shape it tests: a run of backslashes
# immediately before the letter u is what makes GitHub's own JSON invalid, and writing it
# literally here would poison the pull-request files payload that carries this patch -- which
# is exactly what the first draft of this fixture did, on 29 December, to its own author.
POISON = '{"number": 1, "body": "the fix is out += (' + '\\\\\\' + 'u00) and then"}'
VALID_EVEN_RUN = '{"body": "already legal: ' + '\\\\' + 'u00 is a literal then text"}'
BSL = chr(92)   # a single backslash, spelled so this file stays clean of the shape
GOOD = '{"number": 2, "body": "ordinary text"}'
ESCAPED_BACKSLASH = r'{"body": "a literal \\u0041 stays a literal"}'
LEGAL_ESCAPE = '{"body": "an actual \\u00e9 accent"}'
TRUNCATED = '{"body": "cut off'
NOT_JSON = "<html><body>502 Bad Gateway</body></html>"


def case(name: str, want, got) -> bool:
    ok = want == got
    print(f"  {'ok  ' if ok else 'FAIL'}  {name:46s} {'' if ok else f'want={want!r} got={got!r}'}")
    return ok


def raises(name: str, thunk) -> bool:
    try:
        value = thunk()
    except json.JSONDecodeError:
        print(f"  ok    {name:46s} raises, as it must")
        return True
    print(f"  FAIL  {name:46s} returned {value!r} instead of raising")
    return False


def self_test() -> int:
    print("ghjson --self-test")
    good = []
    good.append(case("clean object", loads(GOOD), {"number": 2, "body": "ordinary text"}))
    good.append(case("poisoned body parses", loads(POISON)["number"], 1))
    # The backslash survives as a backslash, not as an escape that ate a character.
    good.append(case("the backslash is kept", loads(POISON)["body"].count(BSL + "u00"), 1))
    # The case the first version got wrong: an even run is already legal, and
    # doubling its last backslash would create the invalid escape instead of mending one.
    good.append(case("even run parses and stays as written",
                     loads(VALID_EVEN_RUN)["body"].count(BSL + "u00"), 1))
    # An escaped backslash before u was always legal: it must not be rewritten.
    good.append(case("escaped backslash untouched", loads(ESCAPED_BACKSLASH)["body"],
                     "a literal \\u0041 stays a literal"))
    # A genuine four-hex-digit escape must still decode to its character.
    good.append(case("legal escape decodes", loads(LEGAL_ESCAPE)["body"], "an actual \u00e9 accent"))
    # The repair must never touch a document that was already valid, which is the
    # property that keeps this safe to put in front of every read in the tools.
    good.append(case("valid text is never rewritten",
                     [repair(GOOD) == GOOD, repair(LEGAL_ESCAPE) == LEGAL_ESCAPE,
                      repair(ESCAPED_BACKSLASH) == ESCAPED_BACKSLASH,
                      repair(VALID_EVEN_RUN) == VALID_EVEN_RUN], [True, True, True, True]))
    good.append(case("json-lines, all of them", len(lines(GOOD + "\n" + GOOD + "\n")), 2))
    good.append(raises("truncated body does not read as empty", lambda: loads(TRUNCATED)))
    good.append(raises("an error page is not an empty list", lambda: loads(NOT_JSON)))
    good.append(raises("an empty body is not nothing", lambda: loads("   ")))
    good.append(raises("a bad line in json-lines is named", lambda: lines(GOOD + "\n" + TRUNCATED)))
    # The two remote shapes, before any transport is involved.
    good.append(slug_from_url("git@github.com:acme/widgets.git") == ("acme", "widgets")
                and slug_from_url("https://github.com/acme/widgets") == ("acme", "widgets"))
    print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'both remote shapes give owner and repo':52s}")
    try:
        slug_from_url("nonsense")
        good.append(False)
    except RuntimeError:
        good.append(True)
    print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'a remote with no repo raises':52s}")

    # --- the raw route, on fakes: nothing is fetched and no token is touched.
    import urllib.error
    import urllib.request
    module = sys.modules[__name__]
    real_gh, real_raw, real_token, real_urlopen = module.gh, module.raw, module.token, urllib.request.urlopen
    touched = {"raw": 0}
    try:
        module.token = lambda: "a token that is never sent anywhere"

        # 1. gh answers cleanly, so the raw route is never reached.
        module.gh = lambda *a, **kw: GOOD
        module.raw = lambda path, **kw: touched.__setitem__("raw", touched["raw"] + 1) or {"via": "raw"}
        good.append(read("x") == json.loads(GOOD) and touched["raw"] == 0)
        print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'a clean gh answer never reaches the raw route':52s}")

        # 2. gh cannot deliver it (the 29 December shape), so the raw route answers.
        def broken(*a, **kw):
            raise RuntimeError(f"gh: invalid character in {BSL}u hexadecimal escape")
        module.gh = broken
        good.append(read("x") == {"via": "raw"} and touched["raw"] == 1)
        print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'an object gh cannot deliver is fetched raw':52s}")

        # 3. gh answers with nothing at all: that is a failed read, not an empty one.
        module.gh = lambda *a, **kw: ""
        good.append(read("x") == {"via": "raw"})
        print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'an empty gh answer falls back, it is not empty data':52s}")

        # 4. the raw route parses the malformed body and keeps the visible text.
        module.raw = real_raw              # the real function this time; urlopen below is the fake
        class _Response:
            def __init__(self, data): self._data = data
            def read(self): return self._data
            def __enter__(self): return self
            def __exit__(self, *args): return False
        urllib.request.urlopen = lambda request, timeout=None: _Response(POISON.encode())
        repaired = raw("x")
        good.append(repaired["number"] == 1 and "u00" in repaired["body"] and BSL in repaired["body"])
        print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'the raw route repairs what gh refuses to parse':52s}")

        # 5. an HTTP error raises; it does not read as an empty object.
        def refuse(request, timeout=None):
            raise urllib.error.HTTPError("u", 502, "Bad Gateway", None, None)   # type: ignore[arg-type]
        urllib.request.urlopen = refuse
        try:
            raw("x")
            good.append(False)
        except RuntimeError as error:
            good.append("502" in str(error))
        print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'a refused raw fetch raises, it is not empty':52s}")
        # 5b. a 204 with no body is a success, not a parse failure.
        urllib.request.urlopen = lambda request, timeout=None: _Response(b"")
        good.append(raw("x", method="DELETE") is None)
        print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'an empty 204 body is a success, not a parse error':52s}")

        # 6. no token: raise, rather than send an unauthenticated request or read empty.
        def no_token():
            raise RuntimeError("ghjson: gh has no token to offer")
        module.token = no_token
        try:
            raw("x")
            good.append(False)
        except RuntimeError as error:
            good.append("no token" in str(error))
        print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'a missing token raises, it is not an empty read':52s}")

    finally:
        module.gh, module.raw, module.token, urllib.request.urlopen = real_gh, real_raw, real_token, real_urlopen

    # --- the transport: one place runs gh, and it never decides for the caller.
    module = sys.modules[__name__]
    real_run = subprocess.run
    try:
        class _Done:
            def __init__(self, code=0, out="ok", err=""):
                self.returncode, self.stdout, self.stderr = code, out, err

        # A non-zero answer comes back as a process, not as an exception or an exit:
        # gate needs the code to tell an empty board from an unreadable one.
        subprocess.run = lambda *a, **kw: _Done(1, "", "gh: Not Found (HTTP 404)")
        done = exec_gh("api", "x")
        good.append(done.returncode == 1 and "404" in done.stderr)
        print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'a failed call returns the process, it does not raise':52s}")

        # Silence is not an answer: a hung gh now says so.
        def hang(*a, **kw):
            raise subprocess.TimeoutExpired(a[0], kw.get("timeout", 1))
        subprocess.run = hang
        try:
            exec_gh("api", "x", timeout=7)
            good.append(False)
        except RuntimeError as error:
            good.append("7s" in str(error))
        print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'a hung gh raises with the timeout it used':52s}")

        def missing(*a, **kw):
            raise FileNotFoundError("gh not installed")
        subprocess.run = missing
        try:
            exec_gh("api", "x")
            good.append(False)
        except RuntimeError:
            good.append(True)
        print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'a gh that cannot run raises rather than returning nothing':52s}")

        # read_pages: full pages keep going, a short page ends it, a limit truncates
        # deliberately, and a page that will not read is raised rather than dropped.
        real_read = module.read
        try:
            module.read = lambda path: [{"n": i} for i in range(100)] if "&page=1" in path \
                else [{"n": 100}]
            good.append(len(read_pages("repos/o/r/issues/1/comments", per_page=100)) == 101)
            print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'read_pages walks to the short page':52s}")
            good.append(len(read_pages("repos/o/r/issues/1/comments", per_page=100, limit=50)) == 50)
            print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'read_pages honours a limit':52s}")
            def broken_page(path):
                raise RuntimeError("gh could not read it")
            module.read = broken_page
            try:
                read_pages("repos/o/r/issues/1/comments")
                good.append(False)
            except RuntimeError:
                good.append(True)
            print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'an unreadable page raises, it is not a short list':52s}")
            module.read = lambda path: {"unexpected": "object"}
            try:
                read_pages("repos/o/r/issues/1/comments")
                good.append(False)
            except RuntimeError:
                good.append(True)
            print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'a page that is not a list raises':52s}")
            def always_full(path):
                return [{"n": i} for i in range(100)]
            module.read = always_full
            try:
                read_pages("repos/o/r/issues/1/comments")
                good.append(False)
            except RuntimeError as error:
                good.append("not paging" in str(error))
            print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'an endpoint that ignores page is stopped, not looped':52s}")
        finally:
            module.read = real_read
    finally:
        subprocess.run = real_run

    # --- the transport is the transport: no tool runs gh somewhere else.
    # The grep is the finding of #1775 made permanent. Six callers had drifted past this module --
    # one of them parsing with a bare json.loads, so the repair below never ran -- and every one of
    # them was written by someone who believed ghjson was already the only way. Belief is not a
    # check; this is.
    offenders = []
    for candidate in sorted(Path(__file__).resolve().parents[1].glob("*/*.py")):
        if candidate.name == "ghjson.py":
            continue
        body = candidate.read_text(encoding="utf-8", errors="replace")
        if re.search(r'subprocess\.run\(\s*\(?\s*("gh"|\("gh")', body) or 'subprocess.run(("gh"' in body:
            offenders.append(str(candidate.relative_to(Path(__file__).resolve().parents[2])))
    good.append(not offenders)
    print(f"  {'ok  ' if good[-1] else 'FAIL'}  {'no tool runs gh except through this module':52s}"
          f"{'' if not offenders else '  ' + ', '.join(offenders[:4])}")

    failed = good.count(False)
    print(f"ghjson --self-test: {len(good) - failed}/{len(good)} checks pass")
    return 1 if failed else 0


def main(argv: list[str]) -> int:
    if argv[1:] == ["--self-test"]:
        return self_test()
    if len(argv) == 3 and argv[1] == "fetch":
        print(json.dumps(read(argv[2]), indent=2))
        return 0
    sys.exit(__doc__)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
