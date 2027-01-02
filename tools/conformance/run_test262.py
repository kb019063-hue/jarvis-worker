#!/usr/bin/env python3
"""Run directories of test262 in one binary, or in two to see what changed.

    python3 tools/conformance/run_test262.py
    python3 tools/conformance/run_test262.py built-ins/Object language/expressions/super
    python3 tools/conformance/run_test262.py --binary before=/tmp/litebird-main --binary now=build/litebird

test262 (https://github.com/tc39/test262) is the conformance suite of the
language's standard. It is not a scoreboard here: Litebird passes about two
thirds of the directories below and a little over half of `built-ins`,
`language` and `annexB` together, and whole features the suite tests do not
exist (BigInt, Proxy, typed arrays, modules).

What this is for is the difference between two builds. `tests/js-conformance`
was written alongside the engine; these tests were written by nobody who has
seen it, so a change to how functions, classes or properties work can be
checked against them: with two --binary arguments the run lists every test
that passes in the first and not in the second, and exits 1 if there is one.

The suite is downloaded once from GitHub, at a pinned commit, and unpacked
under build/test262/. Nothing of it is vendored.

How a test is run:
  - its harness files (`includes:`, plus assert.js and sta.js) and the test
    go to the binary as one script file (Phase 1777);
  - in strict mode when it is flagged `onlyStrict`, as written otherwise (a
    test that could run both ways is run once);
  - `module` tests and tests that need a harness file that does not exist
    are skipped; `raw` tests get no harness;
  - a test with a U+0000 in its source, or one too long to be a single
    argument, runs from its temp file like any other (Phase 1777);
  - a test's source keeps its own line terminators, CR included: two files in
    `built-ins/Function/prototype/toString/` are written with CR, and
    `Function.prototype.toString` must answer them unchanged (§20.1.3.6);
  - a negative test passes when the run fails and names the expected error;
  - an async test passes when it prints Test262:AsyncTestComplete;
  - `$262` is provided for the five members the engine can answer — `global`,
    `evalScript`, `detachArrayBuffer`, `gc` and `IsHTMLDDA` (the engine's own
    `document.all`, Phase 1725) — so a test that detaches a buffer, or asks the
    global object or the collector, is graded; `createRealm` (a second realm),
    `agent` (`Atomics`) and a `SharedArrayBuffer` to refuse are not, and a test
    that asks for one of those still fails.

Options:
    --binary NAME=PATH   A build to run. Repeat for a second one. Default:
                         litebird=build/litebird.
    --suite DIR          An unpacked test262 (the directory that has `test/`
                         and `harness/`). Default: downloaded.
    --timeout SECONDS    Per test and binary. Default 20.
    --jobs N             Tests run at once. Default: the number of cores.
    --show N             List up to N failures of the last binary.
    --json PATH          Write every result.
    --min-pass N         Exit 1 if the last binary passes fewer than N.
"""

from __future__ import annotations

import argparse
import atexit
import concurrent.futures
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import threading
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

# The commit of tc39/test262 the numbers in the documents were measured at.
COMMIT = "2e58f87d8350ad51224617a041c6e041d52f8444"
ARCHIVE_URL = "https://codeload.github.com/tc39/test262/tar.gz/" + COMMIT

# What a change to functions, classes, prototypes or property definition can
# move (ARCHITECTURE.md, Phase 34). 15,686 tests at the commit above.
DEFAULT_DIRECTORIES = [
    "built-ins/Object", "built-ins/Reflect", "built-ins/Function", "built-ins/Error",
    "built-ins/NativeErrors", "built-ins/Symbol",
    "language/statements/class", "language/expressions/class", "language/expressions/super",
    "language/expressions/new.target", "language/expressions/instanceof", "language/expressions/new",
    "language/statements/function", "language/expressions/function", "language/expressions/object",
    "language/expressions/assignment", "language/expressions/call", "language/expressions/delete",
    "language/expressions/in", "language/expressions/typeof", "language/expressions/property-accessors",
]

PRELUDE = "if (typeof print === 'undefined') { var print = function () { console.log.apply(console, arguments); }; }\n"

# The host's half of the suite.  test262 asks the *host* — not the language —
# for the things a language cannot describe about itself, through one global
# object, `$262`.  This runner provided none of it, so every test that so much
# as mentions it was counted against the engine for a reason of the runner's:
# the detached-buffer family across the typed-array directories
# (`built-ins/Uint8Array/prototype/toBase64/detached-buffer.js` and its kin),
# the seven `this-cross-realm-*` files in Annex B's `RegExp` statics, and
# `AggregateError`'s four.  `built-ins/RegExp/escape` is 19 of 20 for the same
# reason: the twentieth asks for a realm.
#
# Four members the engine can answer honestly, and only those are given:
#
#   - `global` is the global object;
#   - `evalScript(source)` runs the text in the global scope and answers its
#     completion value, the way the harness contract asks: a *script*, not an
#     indirect `eval` — the shell installs `__litebird_run_script__` for it,
#     the same run `--run-js` gives a test, so a second script's vars are
#     non-configurable properties and its lexical declarations collide with
#     the first script's (ECMA-262 §16.1.7), which is what
#     `language/global-code` grades;
#   - `detachArrayBuffer(buffer)` is `ArrayBuffer.prototype.transfer`: the
#     standard's own way of detaching, which the engine has had since Phase 157
#     (`docs/phases/157-arraybuffer-transfer-and-resize.md`).  A live buffer is
#     detached; an already detached `ArrayBuffer` is a quiet no-op, as the
#     harness expects.  The native transfer call still refuses any other
#     receiver;
#   - `gc()` is the shell's own `gc`, a real collection and not a no-op.
#
# What is not given is what the engine has not.  `createRealm` needs a second
# realm, `agent` needs `Atomics` and a second agent, and `SharedArrayBuffer`
# is absent — so `$262.detachArrayBuffer(new SharedArrayBuffer(1))`, which the
# contract says throws a `TypeError`, has nothing to refuse here.  A test that
# asks for one of those still fails, and it fails naming the member it asked
# for, which is the honest reading.  `IsHTMLDDA` used to be among the absent;
# since Phase 1725 the engine has the exotic object and the hooks hand over
# `document.all` itself.
HOST_HOOKS = """\
var $262 = {
    global: globalThis,
    // The contract (test262/test262/tools/wpt $262: "evalScript(source):
    // Run source as a script") is a *script* run, which indirect eval is
    // not: a script's vars are non-configurable global properties and its
    // lexical declarations collide with the ones a previous script made
    // (ECMA-262 §16.1.7), where an eval's var is configurable and refused
    // by the same check only the same way. The engine runs the text the
    // way --run-js does, through the hidden native the shell installs.
    evalScript: function (source) { return __litebird_run_script__(source); },
    detachArrayBuffer: function (buffer) {
        var detached = Object.getOwnPropertyDescriptor(ArrayBuffer.prototype, "detached").get;
        if (detached.call(buffer)) return;
        ArrayBuffer.prototype.transfer.call(buffer);
    },
    gc: function () { gc(); },
    // The host's [[IsHTMLDDA]] object: the engine's own `document.all`
    // exotic (Phase 1725), the object a browser host hands over.
    IsHTMLDDA: document.all,
    createRealm: function () {
        var root = document.documentElement;
        if (!root) root = document.appendChild(document.createElement('html'));
        var realm = root.appendChild(document.createElement('iframe')).contentWindow;
        return {
            global: realm,
            evalScript: function (source) { return realm.eval(source); }
        };
    }
};
"""


def fetch_suite() -> Path:
    """The unpacked suite, downloaded if it is not there yet."""
    target = ROOT / "build" / "test262" / ("test262-" + COMMIT)
    if (target / "harness" / "assert.js").exists():
        return target
    sys.stderr.write("downloading test262 at %s ...\n" % COMMIT[:12])
    try:
        with urllib.request.urlopen(ARCHIVE_URL, timeout=120) as reply:
            data = reply.read()
    except OSError as error:
        sys.stderr.write("test262 could not be downloaded: %s\nGet %s, unpack it and pass --suite DIR.\n"
                         % (error, ARCHIVE_URL))
        sys.exit(2)
    target.parent.mkdir(parents=True, exist_ok=True)
    with tarfile.open(fileobj=io.BytesIO(data), mode="r:gz") as archive:
        # Only the tests and their harness; the archive's one top directory
        # is named after the commit.
        members = [m for m in archive.getmembers()
                   if "/test/" in m.name or "/harness/" in m.name]
        for member in members:
            parts = Path(member.name).parts
            if ".." in parts or member.name.startswith("/") or not (member.isfile() or member.isdir()):
                continue
            member.name = str(Path(*parts[1:]))
            archive.extract(member, target)
    return target


def front_matter(source: str) -> dict:
    """The fields of a test's `/*--- ... ---*/` block that decide how it is
    run. The block is YAML; these four are all that is read from it, and they
    are written in two forms only: `[a, b]` on the line, or `- a` below it."""
    found = re.search(r"/\*---(.*?)---\*/", source, re.S)
    meta = {"flags": [], "includes": [], "features": [], "negative": None}
    if not found:
        return meta
    # Any line terminator, not just `\n`: a test may be written with CR alone
    # (two are, in `built-ins/Function/prototype/toString/`), and splitting on
    # `\n` alone makes such a file one long line, so **no** field of it is
    # read — `includes:` came back empty and the test ran without its harness.
    lines = re.split(r"\r\n|\r|\n", found.group(1))
    index = 0
    while index < len(lines):
        line = lines[index]
        key = re.match(r"^(flags|includes|features):\s*(.*)$", line)
        if key:
            name, rest = key.group(1), key.group(2).strip()
            if rest.startswith("["):
                while "]" not in rest and index + 1 < len(lines):      # a list broken over lines
                    index += 1
                    rest += " " + lines[index].strip()
                meta[name] = [item.strip() for item in rest.strip("[]").split(",") if item.strip()]
            else:
                items = []
                while index + 1 < len(lines) and re.match(r"^\s*-\s+", lines[index + 1]):
                    index += 1
                    items.append(re.sub(r"^\s*-\s+", "", lines[index]).strip())
                meta[name] = items
        elif re.match(r"^negative:", line):
            negative = {}
            while index + 1 < len(lines) and re.match(r"^\s+\S", lines[index + 1]):
                index += 1
                field = re.match(r"^\s+(\w+):\s*(\S+)", lines[index])
                if field:
                    negative[field.group(1)] = field.group(2)
            meta["negative"] = negative
        index += 1
    return meta


class Suite:
    def __init__(self, root: Path):
        self.root = root
        self.harness_cache: dict[str, str] = {}

    def harness(self, name: str) -> str:
        if name not in self.harness_cache:
            self.harness_cache[name] = (self.root / "harness" / name).read_text(encoding="utf-8")
        return self.harness_cache[name]

    def script(self, source: str, meta: dict) -> str | None:
        """The whole script text for one run, or None for a test to skip."""
        flags = meta["flags"]
        if "module" in flags:
            return None
        if "raw" in flags:
            return source
        includes = []
        for name in meta["includes"]:
            try:
                includes.append(self.harness(name))
            except OSError:
                return None
        # The host object goes to the tests that ask the host, and to no
        # other: every script here is one argument to the binary, and the
        # ~700 bytes it would add to each of 47,967 pushed
        # `language/identifiers/start-unicode-10.0.0-escaped.js` past the
        # kernel's argument limit, which turned a passing test into a skip.
        # Two harness files ask for it on a test's behalf (`detachArrayBuffer.js`
        # and `atomicsHelper.js`), so an included file counts as asking.
        parts = [PRELUDE]
        if "$262" in source or any("$262" in text for text in includes):
            parts.append(HOST_HOOKS)
        parts.append(self.harness("assert.js"))
        parts.append(self.harness("sta.js"))
        if "async" in flags:
            parts.append(self.harness("doneprintHandle.js"))
        parts.extend(includes)
        code = "\n".join(parts) + "\n" + source
        if "onlyStrict" in flags:
            code = '"use strict";\n' + code
        return code


def read_source(path: Path) -> str:
    """A test's text exactly as the file holds it, line terminators included.

    `Path.read_text` opens in universal-newline mode, so every `\r\n` and `\r`
    becomes `\n` before the script is seen. That is right for reading a
    configuration file and wrong for this one: `Function.prototype.toString`
    must answer a function's source text unchanged (§20.1.3.6), and two tests
    in `built-ins/Function/prototype/toString/` are written with CR alone to
    prove it — `line-terminator-normalisation-CR.js` and
    `line-terminator-normalisation-CR-LF.js`. Read that way they asked the
    engine for `\n` and then compared it with `\r`, so both were counted as
    failures the engine does not have. `newline=""` keeps what is in the file.
    """
    with open(path, encoding="utf-8", errors="surrogateescape", newline="") as source:
        return source.read()


def _remove_quietly(path: str) -> None:
    try:
        os.unlink(path)
    except OSError:
        pass


_BLANK_PAGE: str | None = None
_BLANK_PAGE_LOCK = threading.Lock()


def blank_page() -> str:
    """One shared empty page for `--run-script` runs, made on first use.

    The binary's file mode opens a page first and runs the script as a
    deferred script in it; the page's own content is never read by these
    tests beyond `document` existing.
    """
    global _BLANK_PAGE
    if _BLANK_PAGE is None:
        with _BLANK_PAGE_LOCK:
            if _BLANK_PAGE is None:
                fd, path = tempfile.mkstemp(prefix="litebird-test262-", suffix=".html")
                with os.fdopen(fd, "w", encoding="utf-8") as page:
                    page.write("<!doctype html><html><head></head><body></body></html>")
                _BLANK_PAGE = path
                atexit.register(_remove_quietly, path)
    return _BLANK_PAGE


_FIXTURES: dict[str, list[Path]] = {}
_FIXTURES_LOCK = threading.Lock()


def fixtures_beside(test_path: Path) -> list[Path]:
    """The ``*_FIXTURE.js`` modules in a test's own directory, listed once.

    A dynamic-import test names its module ``./x_FIXTURE.js`` and the
    fixture sits beside the test in the suite; fixtures import each
    other, so staging copies the whole set (Phase 1821).
    """
    directory = str(test_path.parent)
    with _FIXTURES_LOCK:
        found = _FIXTURES.get(directory)
        if found is None:
            found = sorted(p for p in test_path.parent.glob("*_FIXTURE.js") if p.is_file())
            _FIXTURES[directory] = found
    return found


def run_one(binary: str, code: str, meta: dict, timeout: float,
            test_path: Path | None = None) -> tuple[str, str]:
    """('pass' | 'fail' | 'crash' | 'timeout' | 'skip', why).

    The script goes to a temporary file and runs under `--run-script`
    with a blank page, not as one `--run-js` argument (Phase 1777): an
    argument cannot hold a U+0000, which seven tests have in their
    source, and the kernel caps the total argv length, which a ~140 KB
    generated test exceeds; both used to fail the spawn and be counted
    as `skip`. The file mode's exit contract matches the argument
    mode's -- 1 iff an exception went uncaught, which the classification
    below relies on.

    A test whose directory holds fixture modules runs staged
    (Phase 1821): script, blank page and the fixtures in one
    temporary directory, so `./x_FIXTURE.js` resolves beside the
    test the way test262-harness resolves it; unstaged, it resolved
    against the shared page in the system temporary directory and
    every such test failed on the fetch. A test with no fixtures
    keeps the shared blank page.
    """
    fixtures = fixtures_beside(test_path) if test_path is not None else []
    if fixtures:
        staged = Path(tempfile.mkdtemp(prefix="litebird-test262-"))
        try:
            for fixture in fixtures:
                shutil.copy2(fixture, staged / fixture.name)
            page_path = staged / "page.html"
            page_path.write_text(
                "<!doctype html><html><head></head><body></body></html>", encoding="utf-8")
            script_path = staged / "test.js"
            with open(script_path, "w", encoding="utf-8", errors="surrogateescape",
                      newline="") as script:
                script.write(code)
            try:
                done = subprocess.run(
                    [binary, str(page_path), "--run-script", str(script_path)],
                    capture_output=True, timeout=timeout)
            except subprocess.TimeoutExpired:
                return "timeout", ""
            except OSError as error:
                return "skip", str(error)
        finally:
            shutil.rmtree(staged, ignore_errors=True)
    else:
        fd, script_path = tempfile.mkstemp(prefix="litebird-test262-", suffix=".js")
        try:
            with os.fdopen(fd, "w", encoding="utf-8", errors="surrogateescape",
                           newline="") as script:
                script.write(code)
            try:
                done = subprocess.run([binary, blank_page(), "--run-script", script_path],
                                      capture_output=True, timeout=timeout)
            except subprocess.TimeoutExpired:
                return "timeout", ""
            except OSError as error:
                return "skip", str(error)
        finally:
            _remove_quietly(script_path)
    out = done.stdout.decode("utf-8", "replace")
    err = done.stderr.decode("utf-8", "replace")
    if done.returncode < 0 or done.returncode > 128:
        return "crash", "exit %d %s" % (done.returncode, err.strip()[-200:])
    negative = meta["negative"]
    if negative:
        wanted = negative.get("type", "")
        if done.returncode != 0 and wanted in err + out:
            return "pass", ""
        return "fail", "expected %s; exit %d %s" % (wanted, done.returncode, (err or out).strip()[-200:])
    if done.returncode != 0:
        return "fail", (err or out).strip()[-300:]
    if "Test262:AsyncTestFailure" in out:
        return "fail", out.strip()[-200:]
    if "async" in meta["flags"] and "Test262:AsyncTestComplete" not in out:
        return "fail", "the async test did not complete: " + (out + err).strip()[-200:]
    return "pass", ""


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--binary", action="append", metavar="NAME=PATH")
    parser.add_argument("--suite")
    parser.add_argument("--timeout", type=float, default=20.0)
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    parser.add_argument("--show", type=int, default=0)
    parser.add_argument("--json")
    parser.add_argument("--min-pass", type=int, default=0)
    parser.add_argument("directories", nargs="*")
    args = parser.parse_args()

    binaries = []
    for spec in args.binary or ["litebird=" + str(ROOT / "build" / "litebird")]:
        name, _, path = spec.partition("=")
        if not path:
            name, path = Path(spec).name, spec
        if not Path(path).exists():
            sys.stderr.write("error: %s does not exist\n" % path)
            return 2
        binaries.append((name, str(Path(path).resolve())))
    if len({name for name, _ in binaries}) != len(binaries):
        sys.stderr.write("error: two binaries have the same name\n")
        return 2

    suite = Suite(Path(args.suite).resolve() if args.suite else fetch_suite())
    tests_root = suite.root / "test"
    files: list[Path] = []
    for directory in args.directories or DEFAULT_DIRECTORIES:
        base = tests_root / directory
        if not base.exists():
            sys.stderr.write("error: %s is not in the suite\n" % directory)
            return 2
        found = [base] if base.is_file() else base.rglob("*.js")
        files.extend(path for path in found if "_FIXTURE" not in path.name)
    files = sorted(set(files))

    def work(path: Path):
        source = read_source(path)
        meta = front_matter(source)
        code = suite.script(source, meta)
        name = str(path.relative_to(tests_root))
        if code is None:
            return name, None
        return name, {label: run_one(binary, code, meta, args.timeout, path)
                      for label, binary in binaries}

    results: dict[str, dict] = {}
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
        for name, outcome in pool.map(work, files):
            if outcome is not None:
                results[name] = outcome

    print("test262 at %s: %d tests run, %d skipped (modules)" % (COMMIT[:12], len(results), len(files) - len(results)))
    passed = {}
    for label, _ in binaries:
        counts: dict[str, int] = {}
        for outcome in results.values():
            counts[outcome[label][0]] = counts.get(outcome[label][0], 0) + 1
        passed[label] = counts.get("pass", 0)
        others = "  ".join("%s %d" % item for item in sorted(counts.items()) if item[0] != "pass")
        print("  %-10s %d pass (%.1f%%)  [%s]" % (label, passed[label], 100.0 * passed[label] / max(1, len(results)), others))

    last = binaries[-1][0]
    if args.show:
        shown = 0
        for name in sorted(results):
            kind, why = results[name][last]
            if kind != "pass" and shown < args.show:
                shown += 1
                print("  %s: %s %s" % (name, kind, why.replace("\n", " ")[:160]))

    status = 0
    if len(binaries) >= 2:
        first = binaries[0][0]
        lost = sorted(name for name, outcome in results.items()
                      if outcome[first][0] == "pass" and outcome[last][0] != "pass")
        gained = sum(1 for outcome in results.values() if outcome[first][0] != "pass" and outcome[last][0] == "pass")
        print("%d pass in %s and not in %s; %d pass in %s and not in %s" % (gained, last, first, len(lost), first, last))
        for name in lost:
            kind, why = results[name][last]
            print("  LOST %s: %s %s" % (name, kind, why.replace("\n", " ")[:200]))
        if lost:
            status = 1

    if args.json:
        Path(args.json).parent.mkdir(parents=True, exist_ok=True)
        Path(args.json).write_text(json.dumps({"commit": COMMIT, "results": results}, indent=1))
    if args.min_pass and passed[last] < args.min_pass:
        sys.stderr.write("error: %s passes %d, fewer than --min-pass %d\n" % (last, passed[last], args.min_pass))
        status = 1
    return status


if __name__ == "__main__":
    sys.exit(main())
