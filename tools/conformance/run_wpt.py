#!/usr/bin/env python3
"""Runs Web Platform Tests in Litebird, with the tests' own harness.

The files under tests/wpt/ are copied from web-platform-tests/wpt and laid
out as they are there: resources/testharness.js is the real harness, and each
test is an HTML page that includes it. Litebird's command line does not fetch
a page's external scripts, so every <script src> of a test is put into the
page inline before the page is run; nothing else of a test is changed. In
place of resources/testharnessreport.js the page gets a reporter that prints
one line for each subtest.

A `.any.js` test is not a page: wptrunner reads its `// META:` lines, picks a
global to run it in, and serves a page holding the harness, the file's
prerequisites and the file. The runner makes that page instead — the harness,
the prerequisites as `<script src>` from the suite root, then the file as a
script — so a script test is run the way an HTML one is. A file that asks for a
global other than a window, or that has `META: variant=`, is reported as one
`(harness)` row and not run: this engine has no worker tests, and a variant is
another run of the page with a query string.

A subtest that fails is either listed in tests/wpt/expected-failures.txt with
the reason, or it is an error. A listed subtest that passes is an error too:
the list says what is wrong today, and has to be kept true.

A listed subtest that the run never names is a third thing, and which of the
two it is depends on the clock: a page whose `promise_test` never settles spends
the whole of its limit inside that one test, so a listing written at 60 seconds
names lines a 600-second lane never reports. `make wpt` keeps that an error,
because that is the run the listing is written from; `make asan-wpt` is a lane
that cannot see the names, and so runs with a bound — `--max-absent-listing N`,
which says the lines and fails only when more of them are missing than that lane
measured (Phase 1440 found 59 of `dom/events`' lines unnamed there, and
`--absent-listing-ok` is still the spelling of "say them, do not fail";
tests/wpt/README.md says which lines the bound covers and how to re-measure it).

The tests are checked against tests/wpt/MANIFEST.txt first, which has the Git
blob id of every file as upstream has it: a test that was edited, added or
removed stops the run.

A line of the expectations file is three fields separated by tabs: the test file, the
name of the subtest, and a word for the reason (tests/wpt/README.md says what
each word means). A name that starts with "glob:" is a pattern for many
subtests of the file (fnmatch, case-sensitive); every subtest it matches has
to fail, and it has to match one.

The summary also gives pass, total and file counts for each directory below
the suite root. A directory's counts include its subdirectories, so the rows
for `dom/nodes`, `domparsing` and `encoding` can be added without overlap.
`--json` writes the same rows as `directories`.

Usage:
    python3 tools/conformance/run_wpt.py [options]

    --binary PATH        Litebird binary (default: build/litebird)
    --suite DIR          the tests (default: tests/wpt)
    --expectations FILE  the failures that are known
                         (default: <suite>/expected-failures.txt)
    --filter TEXT        only the test files whose path contains TEXT
    --show N             print the first N failures that are not expected
                         (default: 10)
    --list-failures      print every failing subtest in the form of the
                         expectations file, to copy from
    --jobs N             processes at a time (default: the CPU count)
    --timeout SECONDS    for one test file (default: 60). The harness in the
                         page has a limit of its own, 10 seconds, which is
                         meant for a build of ordinary speed: it is multiplied
                         by SECONDS / 60, so a run that allows a slow build
                         ten times as long allows the harness that too
    --min-pass N         fail unless at least N subtests pass
    --max-absent-listing N
                         fail when more than N listed lines were never named by
                         this run (0: not one, which is what `make wpt` asks;
                         -1: say them, do not fail)
    --absent-listing-ok  `--max-absent-listing -1`, spelled out: for a lane
                         whose wall clock is not the one the listing was
                         written at
    --max-pin-age DAYS   fail when the copy is older than this; the head of
                         MANIFEST.txt says which commit it is and when, and a
                         `# later:` line each file taken at a newer one
    --json FILE          write the results there
    --quiet              the summary only, and what --show prints

Exit status: 0 when every failure is a listed one, no listed subtest passes,
no listed line goes unnamed beyond the run's bound, and the floor is met; 1
otherwise; 2 for a wrong invocation.
"""

from __future__ import annotations

import argparse
import concurrent.futures
import datetime
import fnmatch
import hashlib
import json
import os
import re
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
DEFAULT_BINARY = REPO / "build" / "litebird"
DEFAULT_SUITE = REPO / "tests" / "wpt"
ORIGIN = "https://web-platform.test"
DEFAULT_TIMEOUT = 60.0      # seconds for one test file, in a build of ordinary speed

# Printed by the page for each subtest and once for the harness. The fields
# are separated by tabs; the harness's own status names are kept.
#
# The harness gives a page 10 seconds (60 with <meta name=timeout content=long>)
# and then reports TIMEOUT for the file, whatever its subtests did. The timer
# starts when testharness.js is read, and a page that needs longer than that to
# reach its load event loses to it even when every subtest has passed by then:
# the harness finishes from a zero-delay timer set in the load event, and the
# 10-second timer is due first. A sanitizer build on a busy machine is that
# slow. So the limit is scaled the way wptrunner scales it for slow builds,
# with the harness's own `timeout_multiplier`; @MULTIPLIER@ is filled in from
# --timeout, and is 1 for an ordinary run, which then calls nothing.
REPORTER = r"""
(function () {
  var multiplier = @MULTIPLIER@;
  // The harness reads every assertion it is given into `tests.asserts_run`
  // when `settings.output` is true, which is its default, and a page has a
  // document: `assert_wrapper` then calls `get_stack()` for each one — a
  // stack split, a RegExp built and tested against every frame — and keeps
  // the answer. Nothing here reads that list; a line is printed for each
  // subtest and once for the harness. `encoding/encodeInto-tail-unmodified
  // .any.js` asserts 1,721,440 times inside one `test()`, which with the log
  // on ran past ten minutes and grew without bound (it was listed as
  // too-slow-for-the-runner), and with it off the file passes in 14 s.
  setup({output: false});
  if (multiplier > 1) setup({timeout_multiplier: multiplier});
  var names = ['PASS', 'FAIL', 'TIMEOUT', 'NOTRUN', 'PRECONDITION_FAILED'];
  var harness = ['OK', 'ERROR', 'TIMEOUT', 'PRECONDITION_FAILED'];
  function one_line(text) {
    return String(text === null || text === undefined ? '' : text).replace(/\s+/g, ' ');
  }
  add_completion_callback(function (tests, status) {
    for (var i = 0; i < tests.length; i++) {
      console.log('WPT-SUBTEST\t' + names[tests[i].status] + '\t' + one_line(tests[i].name) +
                  '\t' + one_line(tests[i].message));
    }
    console.log('WPT-HARNESS\t' + harness[status.status] + '\t' + one_line(status.message));
  });
})();
"""

SCRIPT_SRC = re.compile(
    rb"""<script\b([^>]*?)\bsrc\s*=\s*("[^"]*"|'[^']*'|[^\s>]+)([^>]*?)(?:>\s*</script\s*>|/\s*>)""",
    re.IGNORECASE | re.DOTALL,
)

HARNESS_ROW = "(harness)"
CRASH_ROW = "(does not crash)"

# What `--shim-body-json` puts in front of every page. The engine's `Body.json()`
# turns a `\uXXXX` escape above U+007F into U+003F, which is what `body-json-escape-lossy`
# in expected-failures.txt counts (Phase 1457, board #1378); `JSON.parse` and
# `Response.text()` on the same bytes are correct. A run with this shim on answers
# the one question the list cannot: how much of a family is that defect and how much
# is the engine. It is a measurement only — `make wpt` never passes this flag, and no
# number a shim produces belongs in docs/metrics.json or the Makefile's floor.
SHIM_BODY_JSON = False

BODY_JSON_SHIM = (
    "<script>(function(){var p=(typeof Response!=='undefined')&&Response.prototype;"
    "if(p&&p.json){p.json=function(){return this.text().then(JSON.parse)};}"
    "var q=(typeof Request!=='undefined')&&Request.prototype;"
    "if(q&&q.json){q.json=function(){return this.text().then(JSON.parse)};}})();</script>"
)


def add_body_json_shim(raw: bytes, is_xml: bool) -> bytes:
    """The page with the shim in front of its first script; unchanged if it has none.

    Placed before the first `<script` so it runs before testharness or any test reads
    a body. In an XML document the same element goes in the same place with the body
    wrapped in a CDATA section, as `inline_scripts` does for the scripts it inlines.
    """
    match = re.search(rb"<script\b", raw, re.IGNORECASE)
    if not match:
        return raw
    shim = BODY_JSON_SHIM
    if is_xml:
        inner = shim[shim.index(">") + 1:shim.rindex("<")].replace("]]>", "]]]]><![CDATA[>")
        head = shim[:shim.index(">") + 1]
        shim = head + "<![CDATA[" + inner + "]]>" + shim[shim.rindex("<"):]
    return raw[:match.start()] + shim.encode("utf-8") + b"\n" + raw[match.start():]

# A test whose page wptrunner makes from the script itself: `foo.any.js` runs in
# whatever global the file's `// META: global=` names, in a page that includes
# the harness. There is no page in the tree to run, so one is made here.
ANY_TEST = re.compile(r"\.any\.js$")
META_LINE = re.compile(r"^//\s*META:\s*(.*)$")


@dataclass
class Subtest:
    name: str
    status: str
    message: str = ""


@dataclass
class FileResult:
    path: str
    subtests: list[Subtest] = field(default_factory=list)
    note: str = ""


def directory_totals(results: list[FileResult]) -> list[dict[str, int | str]]:
    """Pass, total and file counts for every directory containing a test.

    A directory's total includes its subdirectories. Thus ``dom/nodes``,
    ``domparsing`` and ``encoding`` are disjoint groups that can be added for
    the known-gaps measurement, while ``encoding`` also includes
    ``encoding/streams``. The same rows are written to ``--json`` as
    ``directories``.
    """
    counts: dict[str, list[int]] = {}
    for result in results:
        parts = result.path.split("/")
        directories = ["/".join(parts[:i]) for i in range(1, len(parts))]
        if not directories:
            directories = ["."]
        passed = sum(subtest.status == "PASS" for subtest in result.subtests)
        for directory in directories:
            row = counts.setdefault(directory, [0, 0, 0])
            row[0] += passed
            row[1] += len(result.subtests)
            row[2] += 1
    return [
        {"directory": directory, "passed": counts[directory][0],
         "total": counts[directory][1], "files": counts[directory][2]}
        for directory in sorted(counts)
    ]


# The head of MANIFEST.txt: `# <repo> at <sha>:` is the pin (the same line
# tools/reftests/pin.py reads), `# pin: <sha> <date>` its date, and a
# `# later: <path> <sha> <date>` line a file taken at a newer commit. The
# listing below the head is `<blob>  <name>`, one a line.
PIN_LINE = re.compile(r"^#\s*pin:\s*(\S+)\s+(\d{4}-\d{2}-\d{2})\s*$")
LATER_LINE = re.compile(r"^#\s*later:\s*(\S+)\s+(\S+)\s+(\d{4}-\d{2}-\d{2})\s*$")
REPO_LINE = re.compile(r"^#\s*(\S+/\S*)\s+at\s+(\S+?):?\s*$")


@dataclass
class LaterFile:
    path: str
    commit: str
    date: str


@dataclass
class Pin:
    """What the copy is pinned to, and when: the manifest's head, and nothing else."""
    repo: str = ""
    commit: str = ""
    date: str = ""          # the day upstream's commit is, ISO, or "" when not written
    later: list[LaterFile] = field(default_factory=list)


def read_pin(suite: Path) -> Pin:
    """MANIFEST.txt's head as a Pin: the commit, its date and the files taken later."""
    plain = Pin()
    path = suite / "MANIFEST.txt"
    if not path.is_file():
        return plain
    for line in path.read_text(encoding="utf-8").split("\n"):
        line = line.strip()
        if not line.startswith("#"):
            break           # the head is the prose; the listing follows it
        if not plain.commit:
            found = REPO_LINE.match(line)
            if found:
                plain.repo, plain.commit = found.group(1), found.group(2)
                continue
        found = PIN_LINE.match(line)
        if found and (not plain.commit or found.group(1) == plain.commit):
            plain.commit = found.group(1)
            plain.date = found.group(2)
            continue
        found = LATER_LINE.match(line)
        if found:
            plain.later.append(LaterFile(found.group(1), found.group(2), found.group(3)))
    return plain


def age_in_days(pin_date: str, today: "datetime.date | None" = None) -> "int | None":
    """How old the copy is, in days; None when the manifest writes no date."""
    if not pin_date:
        return None
    try:
        when = datetime.date.fromisoformat(pin_date)
    except ValueError:
        return None
    return ((today or datetime.date.today()) - when).days


def say_pin(pin: Pin, max_age: int, quiet: bool) -> tuple[list[str], list[str]]:
    """(the lines a run prints about its copy, the lines that make it fail)."""
    said: list[str] = []
    failed: list[str] = []
    if not pin.commit:
        return said, failed
    age = age_in_days(pin.date)
    line = f"the pinned copy: {pin.repo or 'upstream'} at {pin.commit[:7]}"
    if age is None:
        line += " (no date in MANIFEST.txt, so its age is not known)"
    else:
        line += f" ({pin.date}), {age} day{'s' if age != 1 else ''} old"
    if pin.later:
        line += f"; {len(pin.later)} file(s) later than the pin"
    said.append(line)
    if pin.later and not quiet:
        for one in pin.later:
            said.append(f"  later: {one.path} ({one.commit}, {one.date})")
    if max_age and age is not None and age > max_age:
        failed.append(f"FAIL: the pinned copy is {age} days old, the limit is {max_age} "
                      f"(tests/wpt/README.md, \"When to re-vendor\")")
    return said, failed


def verify_copy(suite: Path) -> list[str]:
    """What differs between the files and MANIFEST.txt; empty when nothing does."""
    manifest = suite / "MANIFEST.txt"
    if not manifest.is_file():
        return ["there is no MANIFEST.txt"]
    listed: dict[str, str] = {}
    for line in manifest.read_text(encoding="utf-8").split("\n"):
        if line.strip() and not line.startswith("#"):
            blob, name = line.split(None, 1)
            listed[name] = blob
    ours = {"README.md", "expected-failures.txt", "MANIFEST.txt"}
    problems = []
    for name, blob in sorted(listed.items()):
        path = suite / name
        if not path.is_file():
            problems.append(f"missing: {name}")
            continue
        data = path.read_bytes()
        # The id Git gives a file: so the list can be compared with upstream.
        if hashlib.sha1(b"blob %d\0" % len(data) + data).hexdigest() != blob:
            problems.append(f"changed: {name}")
    for path in sorted(suite.rglob("*")):
        name = path.relative_to(suite).as_posix()
        if path.is_file() and name not in listed and name not in ours:
            problems.append(f"not in the manifest: {name}")
    return problems


def is_test_file(path: Path, suite: Path) -> bool:
    relative = path.relative_to(suite).parts
    if relative[0] in ("resources", "common"):
        return False
    if any(part in ("resources", "support") for part in relative[:-1]):
        return False
    if path.name.endswith(".any.js"):
        return True
    return path.suffix in (".html", ".xhtml")


def any_test_page(page: Path, suite: Path) -> tuple[bytes | None, str]:
    """The page a `.any.js` test is, with the harness; or why it cannot be run.

    wptrunner reads the `// META:` lines at the top of the file, picks a global
    it runs the file in, and serves a page that includes the harness, the
    file's own `script=` prerequisites and the file. This makes that page: the
    harness, the prerequisites, then the test's text as a script. The scripts
    are written as paths from the suite root so that `inline_scripts()` finds
    them whatever directory the page is staged in.

    Two things are refused rather than run wrong: a file that asks for a global
    other than a window (Litebird runs no worker tests), and a file with
    `META: variant=` (each variant is another run with a query string, and a
    page run once would report one variant's subtests and silently lose the
    rest)."""
    text = page.read_text(encoding="utf-8", errors="replace")
    directory = page.parent.relative_to(suite).as_posix()
    scripts: list[str] = []
    title = page.name
    long_timeout = False
    for line in text.split("\n"):
        match = META_LINE.match(line.strip())
        if not match:
            if line.strip() and not line.strip().startswith("//"):
                break
            continue
        for pair in match.group(1).split(";"):
            if "=" not in pair:
                continue
            key, value = pair.split("=", 1)
            key, value = key.strip(), value.strip()
            if key == "global":
                if "window" not in [name.strip() for name in value.split(",")]:
                    return None, f"this runner has no {value} global to run the file in"
            elif key == "variant":
                return None, "the file has META: variant=, which needs more than one run"
            elif key == "script":
                source = value if value.startswith("/") else "/" + (directory + "/" if directory else "") + value
                scripts.append(source)
            elif key == "title":
                title = value
            elif key == "timeout":
                long_timeout = value == "long"
    head = [
        "<!DOCTYPE html>",
        '<meta charset="utf-8">',
        f"<title>{title}</title>",
    ]
    if long_timeout:
        head.append('<meta name="timeout" content="long">')
    head.append('<script src="/resources/testharness.js"></script>')
    head.append('<script src="/resources/testharnessreport.js"></script>')
    for source in scripts:
        head.append(f'<script src="{source}"></script>')
    # wptrunner's `.any.js` wrapper defines `self.GLOBAL` for the file, and the
    # files use it to ask which global they are in (`if (!self.GLOBAL.isWorker())`).
    # This runner runs windows, so that is what it says.
    head.append('<script>self.GLOBAL = {isWorker: function () { return false; }, '
                'isWindow: function () { return true; }};</script>')
    body = re.sub(r"</(script)", r"<\\/\1", text, flags=re.IGNORECASE)
    return ("\n".join(head) + "\n<script>\n" + body + "\n</script>\n").encode("utf-8"), ""


def harness_timeout_multiplier(timeout: float) -> int:
    """What the harness's own time limit is multiplied by, for --timeout SECONDS."""
    return max(1, int(round(timeout / DEFAULT_TIMEOUT)))


def inline_scripts(page: Path, suite: Path, multiplier: int = 1) -> tuple[bytes, bool]:
    """The page with each external script put inline; and whether it uses the harness."""
    raw = page.read_bytes()
    uses_harness = False
    is_xml = page.suffix == ".xhtml"

    def wrap_script_body(attrs_before: bytes, attrs_after: bytes, body: bytes) -> bytes:
        if is_xml:
            return b"<script" + attrs_before + attrs_after + b"><![CDATA[" + body.replace(b"]]>", b"]]]]><![CDATA[>") + b"]]></script>"
        body = re.sub(rb"</(script)", rb"<\\/\1", body, flags=re.IGNORECASE)
        return b"<script" + attrs_before + attrs_after + b">" + body + b"</script>"

    def replace(match: re.Match) -> bytes:
        nonlocal uses_harness
        source = match.group(2).decode("ascii", "ignore").strip("\"'")
        if source.endswith("/resources/testharnessreport.js"):
            return wrap_script_body(b"", b"", REPORTER.replace("@MULTIPLIER@", str(multiplier)).encode("utf-8"))
        if source.endswith("/resources/testharness.js"):
            uses_harness = True
        target = suite / source.lstrip("/") if source.startswith("/") else page.parent / source
        if not target.is_file():
            # Left as it is: the engine will not load it, and the test says so.
            return match.group(0)
        body = target.read_bytes()
        return wrap_script_body(match.group(1), match.group(3), body)

    return SCRIPT_SRC.sub(replace, raw), uses_harness


def sidecar_content_type(page: Path) -> str | None:
    sidecar = page.parent / (page.name + ".headers")
    if not sidecar.is_file():
        return None
    for line in sidecar.read_text(encoding="utf-8", errors="replace").splitlines():
        if ":" in line:
            k, v = line.split(":", 1)
            if k.strip().lower() == "content-type":
                return v.strip()
    return None


def run_file(binary: str, suite: Path, page: Path, workdir: Path, timeout: float) -> FileResult:
    relative = page.relative_to(suite).as_posix()
    result = FileResult(relative)
    staged = workdir / (relative.replace("/", "__") + (".html" if page.name.endswith(".any.js") else ""))
    source = page
    if page.name.endswith(".any.js"):
        generated, problem = any_test_page(page, suite)
        if generated is None:
            result.subtests.append(Subtest(HARNESS_ROW, "ERROR", problem))
            return result
        staged.write_bytes(generated)
        source = staged
    raw, uses_harness = inline_scripts(source, suite, harness_timeout_multiplier(timeout))
    if SHIM_BODY_JSON:
        raw = add_body_json_shim(raw, page.suffix == ".xhtml")
    staged.write_bytes(raw)
    empty = workdir / "empty.js"
    command = [
        binary,
        "--run-script", str(empty),
        f"--map-origin={ORIGIN}={suite}",
        f"--url={ORIGIN}/{relative}",
        # The engine stops a page's callbacks after 10 s of real time unless
        # told otherwise, and what it leaves is a page with no result. This
        # runner has a limit of its own, which reports a slow page as slow.
        f"--wall-limit={max(1, int(timeout))}",
    ]
    ct = sidecar_content_type(page)
    if ct:
        command.append(f"--content-type={ct}")
    command.append(str(staged))
    env = dict(os.environ, TZ="UTC")
    try:
        completed = subprocess.run(command, capture_output=True, timeout=timeout, env=env)
    except subprocess.TimeoutExpired:
        result.subtests.append(Subtest(HARNESS_ROW if uses_harness else CRASH_ROW, "TIMEOUT",
                                       f"no result in {timeout:g} s"))
        return result
    output = completed.stdout.decode("utf-8", "replace")
    if completed.returncode < 0:
        result.subtests.append(Subtest(HARNESS_ROW if uses_harness else CRASH_ROW, "CRASH",
                                       f"signal {-completed.returncode}"))
        return result
    if not uses_harness:
        result.subtests.append(Subtest(CRASH_ROW, "PASS"))
        return result
    harness = None
    for line in output.split("\n"):
        fields = line.split("\t")
        if fields[0] == "WPT-SUBTEST" and len(fields) >= 3:
            result.subtests.append(Subtest(fields[2], fields[1], fields[3] if len(fields) > 3 else ""))
        elif fields[0] == "WPT-HARNESS" and len(fields) >= 2:
            harness = (fields[1], fields[2] if len(fields) > 2 else "")
    if harness is None:
        stderr = completed.stderr.decode("utf-8", "replace").strip().split("\n")
        tail = (output.strip().split("\n")[-1:] + stderr[-1:])
        result.subtests.append(Subtest(HARNESS_ROW, "ERROR", "the harness reported nothing: " + " | ".join(tail)[:300]))
    elif harness[0] != "OK":
        result.subtests.append(Subtest(HARNESS_ROW, harness[0], harness[1]))
    elif not result.subtests:
        result.subtests.append(Subtest(HARNESS_ROW, "ERROR", "the page has no subtests"))
    return result


def self_test() -> int:
    """What the page of a `.any.js` file is, on fixed texts; no engine, no suite.

    The runner's own answers are the ones a `.any.js` test depends on and the
    ones nothing else here can check: which files are tests, what the META
    lines make of a page, and what is refused. Run it after changing any of
    that."""
    checks: list[tuple[str, bool, str]] = []
    with tempfile.TemporaryDirectory(prefix="litebird-wpt-selftest-") as tmp:
        suite = Path(tmp)
        (suite / "resources").mkdir()
        (suite / "resources" / "testharness.js").write_text("//harness\n", encoding="utf-8")
        (suite / "encoding" / "resources").mkdir(parents=True)
        (suite / "encoding" / "resources" / "encodings.js").write_text("//encodings\n", encoding="utf-8")
        (suite / "common").mkdir()
        (suite / "common" / "subset-tests.js").write_text("//subset\n", encoding="utf-8")
        page = suite / "encoding" / "probe.any.js"
        page.write_text("// META: global=window,dedicatedworker\n"
                        "// META: script=resources/encodings.js\n"
                        "// META: script=/common/subset-tests.js\n"
                        "// META: title=Encoding API: probe\n"
                        "test(() => { assert_equals(1, 1); }, 'one');\n", encoding="utf-8")

        html, why = any_test_page(page, suite)
        text = html.decode("utf-8") if html else ""
        checks.append(("a .any.js file is a test file", is_test_file(page, suite), ""))
        checks.append(("a file under resources/ is not", not is_test_file(suite / "encoding" / "resources" / "encodings.js", suite), ""))
        shimmed = add_body_json_shim(b"<html><head><script src=a.js></script></head></html>", False)
        checks.append(("the shim runs before the page's first script",
                       0 < shimmed.index(b"Response.prototype") < shimmed.index(b"src=a.js"),
                       shimmed.decode("utf-8", "replace")[:150]))
        checks.append(("the shim says nothing when there is no script",
                       add_body_json_shim(b"<html><body>x</body></html>", False) == b"<html><body>x</body></html>",
                       "no script, no place for it"))
        xml_page = add_body_json_shim(b"<html><head><script src=a.js></script></head></html>", True)
        checks.append(("the shim keeps an XML document well-formed",
                       b"<![CDATA[" in xml_page and b"]]>" in xml_page and xml_page.count(b"<![CDATA[") == 1,
                       xml_page.decode("ascii", "replace")[:170]))
        checks.append(("the shim is one script element", BODY_JSON_SHIM.count("</script>") == 1, BODY_JSON_SHIM[:60]))
        checks.append(("nothing shims unless asked", SHIM_BODY_JSON is False, "make wpt runs the engine"))
        checks.append(("the page includes the harness", '<script src="/resources/testharness.js"></script>' in text, why))
        checks.append(("the page includes the reporter", '<script src="/resources/testharnessreport.js"></script>' in text, why))
        checks.append(("a relative META script is from the file's directory",
                       '<script src="/encoding/resources/encodings.js"></script>' in text, why))
        checks.append(("an absolute META script is from the suite root",
                       '<script src="/common/subset-tests.js"></script>' in text, why))
        checks.append(("the title is the META title", "<title>Encoding API: probe</title>" in text, why))
        checks.append(("the file's own text is the page's script", "assert_equals(1, 1)" in text, why))
        checks.append(("no meta timeout unless asked", 'name="timeout"' not in text, why))

        long_page = suite / "encoding" / "long.any.js"
        long_page.write_text("// META: timeout=long\ntest(() => {}, 'one');\n", encoding="utf-8")
        html, why = any_test_page(long_page, suite)
        checks.append(("META: timeout=long asks the harness for it",
                       html is not None and 'name="timeout" content="long"' in html.decode("utf-8"), why))

        worker_page = suite / "encoding" / "worker.any.js"
        worker_page.write_text("// META: global=worker\ntest(() => {}, 'one');\n", encoding="utf-8")
        html, why = any_test_page(worker_page, suite)
        checks.append(("a worker-only file is refused", html is None and "worker" in why, why))

        variant_page = suite / "encoding" / "variant.any.js"
        variant_page.write_text("// META: variant=?1-1000\ntest(() => {}, 'one');\n", encoding="utf-8")
        html, why = any_test_page(variant_page, suite)
        checks.append(("a file with variants is refused", html is None and "variant" in why, why))

        staged = suite / "staged.html"
        html, why = any_test_page(page, suite)
        staged.write_bytes(html or b"")
        inlined, uses_harness = inline_scripts(staged, suite)
        inlined_text = inlined.decode("utf-8")
        checks.append(("the harness is counted as used", uses_harness, ""))
        checks.append(("the harness is put inline", "//harness" in inlined_text, ""))
        checks.append(("the prerequisites are put inline",
                       "//encodings" in inlined_text and "//subset" in inlined_text, ""))
        checks.append(("the reporter replaces testharnessreport.js",
                       "WPT-SUBTEST" in inlined_text and 'src="/resources/testharnessreport.js"' not in inlined_text, ""))
        checks.append(("the test's own script is left alone", "assert_equals(1, 1)" in inlined_text, ""))
        checks.append(("the reporter keeps no assertion log", "setup({output: false})" in inlined_text, ""))
        checks.append(("an ordinary run leaves the harness's limit alone",
                       "var multiplier = 1;" in inlined_text, ""))
        scaled, _ = inline_scripts(staged, suite, 6)
        checks.append(("a longer limit is the harness's own multiplier",
                       "var multiplier = 6;" in scaled.decode("utf-8"), ""))

        # The head of MANIFEST.txt: what the copy is pinned to, when, and the
        # files taken at a newer commit. A run says the age and can refuse an
        # old copy; neither can be checked against the tree here, only parsed.
        (suite / "MANIFEST.txt").write_text(
            "# web-platform-tests/wpt at abcdef0123456789abcdef0123456789abcdef01:\n"
            "# the Git blob id of each file copied here.\n"
            "# pin: abcdef0123456789abcdef0123456789abcdef01 2026-11-14\n"
            "# later: encoding/late.any.js 1111111111111111111111111111111111111111 2026-11-20\n"
            "0123456789abcdef0123456789abcdef01234567  encoding/probe.any.js\n", encoding="utf-8")
        pin = read_pin(suite)
        checks.append(("the pin is the commit the head names", pin.commit.startswith("abcdef0") and pin.repo.endswith("wpt"), pin.commit))
        checks.append(("its date is on the `# pin:` line", pin.date == "2026-11-14", pin.date))
        checks.append(("a `# later:` line names a file and its own commit",
                       len(pin.later) == 1 and pin.later[0].path == "encoding/late.any.js"
                       and pin.later[0].commit.startswith("1111111"), str(pin.later)))
        said, failed = say_pin(pin, 0, False)
        checks.append(("a run with no limit says the age and does not fail",
                       any("2026-11-14" in line for line in said) and not failed, " | ".join(said)))
        said, failed = say_pin(pin, 1, True)
        checks.append(("a limit the copy is older than fails",
                       len(failed) == 1 and "the limit is 1" in failed[0], " | ".join(failed)))
        checks.append(("the age is counted from the pin's date",
                       age_in_days("2026-11-14", datetime.date(2026, 11, 24)) == 10
                       and age_in_days("2026-11-14", datetime.date(2026, 11, 14)) == 0
                       and age_in_days("") is None, ""))

        totals = directory_totals([
            FileResult("dom/nodes/probe.html", [Subtest("pass", "PASS"), Subtest("fail", "FAIL")]),
            FileResult("domparsing/probe.html", [Subtest("pass", "PASS")]),
            FileResult("encoding/streams/probe.any.js", [Subtest("pass", "PASS"), Subtest("fail", "FAIL")]),
        ])
        by_directory = {row["directory"]: row for row in totals}
        checks.append(("directory totals include subdirectories",
                       by_directory["encoding"]["passed"] == 1
                       and by_directory["encoding"]["total"] == 2
                       and by_directory["encoding"]["files"] == 1
                       and by_directory["encoding/streams"]["total"] == 2, ""))
        checks.append(("directory totals count files and subtests separately",
                       by_directory["dom"]["files"] == 1
                       and by_directory["dom/nodes"]["passed"] == 1
                       and by_directory["dom/nodes"]["total"] == 2, ""))
        checks.append(("the known-gaps directories are disjoint",
                       sum(by_directory[name]["passed"] for name in ("dom/nodes", "domparsing", "encoding")) == 3
                       and sum(by_directory[name]["total"] for name in ("dom/nodes", "domparsing", "encoding")) == 5
                       and sum(by_directory[name]["files"] for name in ("dom/nodes", "domparsing", "encoding")) == 3, ""))
        # The listing's three states, on a file of its own: a name the run
        # reports is a listed failure, a name it reports and passes is an error,
        # and a name no run reports is a line that clock cannot see. Which lines
        # count as seen is what `--absent-listing-ok` turns on and off, so it is
        # worth asserting here rather than hoping a lane notices.
        listing = suite / "expected-failures.txt"
        listing.write_text(
            "encoding/probe.any.js\tone\tmeasured\n"
            "encoding/probe.any.js\tglob:missing *\tmeasured\n"
            "encoding/late.any.js\tgone\tmeasured\n", encoding="utf-8")
        seen = Expectations(listing)
        seen.reason("encoding/probe.any.js", "one")
        checks.append(("a listed name the run reports is used",
                       ("encoding/probe.any.js", "one") in seen.used, str(sorted(seen.used))))
        checks.append(("a name and a pattern no run reports are both stale lines",
                       sorted(seen.unused("")) == [("encoding/late.any.js", "gone"),
                                                   ("encoding/probe.any.js", "glob:missing *")],
                       str(seen.unused(""))))
        checks.append(("a filtered run blames only the lines inside the filter",
                       seen.unused("encoding/late") == [("encoding/late.any.js", "gone")],
                       str(seen.unused("encoding/late"))))

        # And what the run makes of those lines at each bound. The lanes argue
        # about this number, so it is the runner's own answer and not a shell's.
        two = [("encoding/late.any.js", "gone"), ("encoding/probe.any.js", "glob:missing *")]
        ok_zero, said_zero = absent_verdict(two, 0)
        ok_two, said_two = absent_verdict(two, 2)
        ok_one, _ = absent_verdict(two, 1)
        ok_free, said_free = absent_verdict(two, -1)
        ok_none, quiet = absent_verdict([], 0)
        checks.append(("a bound of none fails on a line no clock names",
                       not ok_zero and "the bound is 0" in said_zero[0], said_zero[0][:70]))
        checks.append(("a bound the run is within stands, and says which",
                       ok_two and "the bound being 2" in said_two[0]
                       and "encoding/late.any.js" in said_two[1], " | ".join(said_two)[:70]))
        checks.append(("one line over it fails", not ok_one, ""))
        checks.append(("the spelled-out tolerance says the lines and stands",
                       ok_free and "says them rather than failing" in said_free[0], said_free[0][:60]))
        checks.append(("a run that lost nothing says nothing", ok_none and not quiet, str(quiet)))

    for name, ok, detail in checks:
        print(f"{'ok  ' if ok else 'FAIL'}  {name}{'' if ok or not detail else ': ' + detail}")
    failed = sum(1 for _, ok, _ in checks if not ok)
    print(f"run_wpt --self-test: {len(checks) - failed}/{len(checks)} checks pass")
    return 0 if failed == 0 else 1


def absent_verdict(stale: list[tuple[str, str]], bound: int) -> tuple[bool, list[str]]:
    """What a run makes of the listing lines its clock never named.

    `bound` is how many of them a lane may not know. Zero is the answer for
    `make wpt`, which is the run the listing is written from, so a line it
    cannot name is a line that has to go. A negative bound is the plain "say it
    and stand" for a lane exploring its own clock. A positive bound is the
    sanitizer lane's: the clock does lose lines — `dom/events` loses 59 of them
    at 600 s, run 52094253278 — and a listing that rots loses more than that, so
    the lane holds a number rather than nothing. It returns whether the run
    stands and the lines to say."""
    if not stale:
        return True, []
    files: dict[str, int] = {}
    for path, _ in stale:
        files[path] = files.get(path, 0) + 1
    widest = max(len(path) for path in files)
    where = "\n".join(f"  {path:<{widest}}  {count}"
                      for path, count in sorted(files.items(), key=lambda item: (-item[1], item[0])))
    if bound < 0:
        return True, [f"{len(stale)} listed lines are not named at this clock, and this run says them rather than failing:",
                      where]
    if len(stale) <= bound:
        return True, [f"{len(stale)} listed lines are not named at this clock, the bound being {bound}:", where]
    return False, [f"FAIL: {len(stale)} listed lines are not named at this clock and the bound is {bound}:", where,
                   "either the listing moved and this clock cannot see it, or the clock is slower than the "
                   "one the bound was measured at: re-measure with `--max-absent-listing 0 --timeout SECONDS`"]


class Expectations:
    """The failures that are known: by name, and by pattern."""

    def __init__(self, path: Path):
        self.exact: dict[tuple[str, str], str] = {}
        self.patterns: list[tuple[str, str, str]] = []
        self.used: set[tuple[str, str]] = set()
        if not path.is_file():
            return
        for number, line in enumerate(path.read_text(encoding="utf-8").split("\n"), 1):
            if not line.strip() or line.startswith("#"):
                continue
            fields = line.split("\t")
            if len(fields) != 3:
                print(f"error: {path}:{number}: expected three fields separated by tabs", file=sys.stderr)
                sys.exit(2)
            if fields[1].startswith("glob:"):
                self.patterns.append((fields[0], fields[1][5:], fields[2]))
            else:
                self.exact[(fields[0], fields[1])] = fields[2]

    def reason(self, path: str, name: str) -> str | None:
        """Why this subtest is expected to fail; None when it is not."""
        if (path, name) in self.exact:
            self.used.add((path, name))
            return self.exact[(path, name)]
        for file, pattern, reason in self.patterns:
            if file == path and fnmatch.fnmatchcase(name, pattern):
                self.used.add((file, "glob:" + pattern))
                return reason
        return None

    def unused(self, only: str) -> list[tuple[str, str]]:
        """Lines that matched no subtest that was run."""
        lines = list(self.exact) + [(file, "glob:" + pattern) for file, pattern, _ in self.patterns]
        return [line for line in lines if line not in self.used and (not only or only in line[0])]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--binary", default=str(DEFAULT_BINARY))
    parser.add_argument("--suite", default=str(DEFAULT_SUITE))
    parser.add_argument("--expectations")
    parser.add_argument("--filter", default="")
    parser.add_argument("--show", type=int, default=0)
    parser.add_argument("--list-failures", action="store_true")
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    parser.add_argument("--timeout", type=float, default=DEFAULT_TIMEOUT)
    parser.add_argument("--min-pass", type=int, default=0)
    parser.add_argument("--max-absent-listing", dest="absent_bound", type=int, default=0,
                        metavar="N",
                        help="fail when more than N listed lines were not named by this run (0: not one)")
    parser.add_argument("--absent-listing-ok", dest="absent_bound", action="store_const", const=-1,
                        help="`--max-absent-listing -1`: say an unnamed listed line instead of failing on it")
    parser.add_argument("--max-pin-age", type=int, default=0,
                        help="fail when the copy is more days old than this; 0 leaves age alone")
    parser.add_argument("--json")
    parser.add_argument("--quiet", action="store_true")
    parser.add_argument("--shim-body-json", action="store_true",
                        help="DIAGNOSTIC ONLY: answer Body.json() with text() + JSON.parse, so a run can "
                             "separate the engine's defects from the one decode defect this suite's data "
                             "files lean on (expected-failures.txt, body-json-escape-lossy). Nothing a run "
                             "with this flag on produced is a score; make wpt does not use it.")
    parser.add_argument("--self-test", action="store_true",
                        help="check what a .any.js test becomes, on fixed texts; no engine")
    args = parser.parse_args()

    if args.self_test:
        return self_test()

    suite = Path(args.suite).resolve()
    if not (suite / "resources" / "testharness.js").is_file():
        print(f"error: no resources/testharness.js under {suite}", file=sys.stderr)
        return 2
    if not Path(args.binary).exists():
        print(f"error: binary not found: {args.binary} (run `make` first)", file=sys.stderr)
        return 2
    # The tests are upstream's, unchanged: a test edited until it passes
    # would say nothing.
    problems = verify_copy(suite)
    if problems:
        for problem in problems[:20]:
            print(f"error: {suite.name}: {problem}", file=sys.stderr)
        print("error: the tests are not the copy MANIFEST.txt describes", file=sys.stderr)
        return 2
    global SHIM_BODY_JSON
    SHIM_BODY_JSON = args.shim_body_json
    if SHIM_BODY_JSON:
        print("diagnostic run: Body.json() is shimmed, so these figures are not the engine's "
              "score and belong in no ledger (see --shim-body-json)")
    expectations_path = Path(args.expectations) if args.expectations else suite / "expected-failures.txt"
    expected = Expectations(expectations_path)

    pages = sorted(p for p in suite.rglob("*") if p.is_file() and is_test_file(p, suite))
    if args.filter:
        pages = [p for p in pages if args.filter in p.relative_to(suite).as_posix()]
    if not pages:
        print("error: no test files", file=sys.stderr)
        return 2

    with tempfile.TemporaryDirectory(prefix="litebird-wpt-") as tmp:
        workdir = Path(tmp)
        (workdir / "empty.js").write_text("", encoding="utf-8")
        with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
            results = list(pool.map(lambda page: run_file(args.binary, suite, page, workdir, args.timeout), pages))

    passed = failed_expected = 0
    unexpected: list[tuple[str, Subtest]] = []
    unexpected_passes: list[tuple[str, str]] = []
    reasons: dict[tuple[str, str], str] = {}
    by_reason: dict[str, int] = {}
    rows = []
    for result in results:
        file_pass = 0
        for subtest in result.subtests:
            reason = expected.reason(result.path, subtest.name)
            if subtest.status == "PASS":
                passed += 1
                file_pass += 1
                if reason is not None:
                    unexpected_passes.append((result.path, subtest.name))
            elif reason is not None:
                failed_expected += 1
                reasons[(result.path, subtest.name)] = reason
                by_reason[reason] = by_reason.get(reason, 0) + 1
            else:
                unexpected.append((result.path, subtest))
        rows.append((result.path, file_pass, len(result.subtests)))
    # A line that matches no subtest is a stale line.
    stale = expected.unused(args.filter)
    total = sum(count for _, _, count in rows)
    directories = directory_totals(results)

    if not args.quiet:
        width = max(len(path) for path, _, _ in rows)
        for path, file_pass, count in rows:
            mark = " " if file_pass == count else "*"
            print(f" {mark} {path:<{width}}  {file_pass:>4}/{count:<4}")
        print()

    if directories:
        print("WPT directories (each total includes its subdirectories):")
        width = max(len(row["directory"]) for row in directories)
        for row in directories:
            print(f"  {row['directory']:<{width}}  {row['passed']:>4}/{row['total']:<4} "
                  f"subtests pass in {row['files']} files")
        print()

    if args.list_failures:
        for result in results:
            for subtest in result.subtests:
                if subtest.status != "PASS":
                    reason = reasons.get((result.path, subtest.name), "?")
                    print(f"{result.path}\t{subtest.name}\t{reason}")
                    if reason == "?":
                        print(f"#   {subtest.status}: {subtest.message[:300]}")
        print()

    # A run that fails says what failed, also when it was asked to be quiet:
    # the summary alone ("1 fail and are not listed") cannot be acted on.
    show = args.show or 10
    if show and unexpected:
        print(f"First {min(show, len(unexpected))} failures that are not in {expectations_path.name}:")
        for path, subtest in unexpected[:show]:
            print(f"  {path}: {subtest.name}")
            print(f"    {subtest.status}: {subtest.message[:400]}")
        print()

    for path, name in unexpected_passes:
        print(f"listed as failing and passes (take it off the list): {path}: {name}")
    for path, name in stale:
        print(f"listed and not run (no such subtest): {path}: {name}")
    absent_ok, absent_said = absent_verdict(stale, args.absent_bound)
    for line in absent_said:
        print(line)

    if by_reason and not args.quiet:
        print("Listed failures, by reason:")
        for reason, count in sorted(by_reason.items(), key=lambda item: (-item[1], item[0])):
            print(f"  {count:>5}  {reason}")
        print()
    pin = read_pin(suite)
    pin_lines, pin_failures = say_pin(pin, args.max_pin_age, args.quiet)
    for line in pin_lines:
        print(line)
    print(f"Web Platform Tests: {passed}/{total} subtests pass in {len(rows)} files; "
          f"{failed_expected} fail as listed, {len(unexpected)} fail and are not listed")

    if args.json:
        Path(args.json).write_text(json.dumps({
            "passed": passed, "total": total, "files": len(rows),
            "directories": directories,
            "expected_failures": failed_expected, "unexpected_failures": len(unexpected),
            "expected_failures_by_reason": by_reason,
            "pin": {"repo": pin.repo, "commit": pin.commit, "date": pin.date,
                    "age_days": age_in_days(pin.date),
                    "later": [vars(one) for one in pin.later]},
            "results": [{"path": r.path, "subtests": [vars(s) for s in r.subtests]} for r in results],
        }, indent=1), encoding="utf-8")

    ok = not unexpected and not unexpected_passes and absent_ok
    if args.min_pass and passed < args.min_pass:
        print(f"FAIL: {passed} subtests pass, the floor is {args.min_pass}")
        ok = False
    for line in pin_failures:
        print(line)
        ok = False
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
