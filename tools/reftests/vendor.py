#!/usr/bin/env python3
"""Vendor the web-platform-tests reftest pairs this engine can run with no harness.

A WPT reftest is two pages and one sentence about them: *this* page must paint
the same pixels as *that* one (`<link rel="match">`), or must not
(`rel="mismatch"`). Nothing in the corpus states a colour, a coordinate or an
expected string, so the pair is the assertion — which is the one kind of test an
engine cannot talk itself into passing by writing the expectation and the code
from the same idea of what CSS means. `tests/render/reftests.json` is this
repository grading itself against itself; `tests/wpt` is someone else's
expectations, but they are text a harness compares; here the check is two
renderings.

What is taken, and what is not
------------------------------

`SETS` names the upstream directories, and only their **top level**: the files
there are the reftests of the area. The subdirectories that hold them are taken
by reference only — `reference/`, `support/`, `resources/` — because a reftest is
nothing without the page it is compared with. `parsing/`, `crashtests/`,
`animations/` and `hidpi/` are left where they are: the first is a testharness
suite (a JavaScript runner this engine does not have), the second must not crash
rather than must match, the third changes while it is being looked at, and the
fourth is measured in device pixels of a scale this renderer does not model.

The closure is walked from the tests, so a support image nobody points at is not
copied, and every byte that is copied is pointed at by something that runs.

Usage
-----
    python3 tools/reftests/vendor.py --dest tests/wpt-reftests          # what CI reads
    python3 tools/reftests/vendor.py --dest /tmp/try --limit 12         # a smell
    python3 tools/reftests/vendor.py --check                            # manifest only

Needs `gh` (an authenticated `GET` per file: the unauthenticated rate limit is
sixty an hour and this is hundreds), and it needs the network once. What lands
is committed, so CI and every later run need neither: `tools/reftests/run_reftests.py`
re-reads `MANIFEST.txt` and stops when a file and the blob id upstream has for it
disagree, so a test cannot be edited into passing.
"""

from __future__ import annotations

import argparse
import base64
import concurrent.futures
import hashlib
import json
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pin  # noqa: E402  the shared gate, so a check here and a check in CI cannot drift
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "ci"))
import ghjson  # the one GitHub JSON reader: tools/ci/ghjson.py

# Pinned: the commit the files are read at, so a later `--check` and the
# manifest mean something. Move it on purpose, never by accident — the ledger
# in tests/wpt-reftests/ledger.txt is a statement about *this* tree, and moves
# with it: the pairs this engine paints apart are named by their own file names.
WPT_REPO = "web-platform-tests/wpt"
WPT_REF = os.environ.get("WPT_REF", "master")

SETS = {
    "css/css-color": ["reference", "support"],
    "css/css-backgrounds": ["reference", "support", "resources"],
}

MARKUP = (".html", ".xht", ".htm", ".svg", ".xht.zip")
LINK = re.compile(
    r"""<(?:link|img|embed|object)\b[^>]*?(?:href|src|data)\s*=\s*["']?([^"'>\s;]+)""",
    re.I,
)
# The other half of a page's references, and the half this walk used to miss:
# an element is not the only thing that names a file. `background-image:
# url(...)` does, and `@font-face`'s `src:` does, and the corpus is mostly
# pictures that no `<img>` mentions. A page whose support image was never
# fetched is a page that paints its fallback colour, so a pair it is in
# disagrees for a reason that has nothing to do with the engine — Phase 952
# found 27 ledger pairs in that state and this regexp is why.
URLREF = re.compile(r"""url\(\s*(?:"([^"]*)"|'([^']*)'|([^)'"\s]*))\s*\)""", re.I)
MATCH = re.compile(r"""<link\b[^>]*?rel\s*=\s*["']?(match|mismatch)["']?[^>]*?>""", re.I)
HREF = re.compile(r"""href\s*=\s*["']?([^"'>\s]+)""", re.I)


def gh(path: str) -> object:
    """One `gh api` read through the shared transport; raises as it always did.

    It had no timeout, which for a vendoring run over many paths meant one hung request could stop
    the whole job with nothing printed at all."""
    ran = ghjson.exec_gh("api", path)
    if ran.returncode != 0:
        raise RuntimeError(f"gh api {path}: {ran.stderr.strip()[:200]}")
    return ghjson.loads(ran.stdout)


def fetch_bytes(api_path: str) -> bytes | None:
    """The file's bytes, or None when upstream has no such file (a dangling
    reference is a fact about the corpus, not a reason to stop vendoring)."""
    try:
        entry = gh(api_path)
    except RuntimeError as error:
        if "404" in str(error):
            return None
        raise
    if isinstance(entry, list):
        raise RuntimeError(f"{api_path} is a directory, not a file")
    data = entry.get("content")
    if data:
        return base64.b64decode(data)
    # The API answers with a download url only for what it will not inline.
    if not data:
        blob = gh("repos/" + entry["git_url"].split("/repos/")[1])
        data = blob["content"]
    return base64.b64decode(data)


def listing(set_name: str, ref: str) -> list[dict]:
    entries = gh(f"repos/{WPT_REPO}/contents/{set_name}?ref={ref}")
    if isinstance(entries, dict):
        raise RuntimeError(f"{set_name}: {entries.get('message')}")
    return entries


blob_id = pin.blob_id


def match_links(markup: str) -> list[tuple[str, str]]:
    out = []
    for tag in MATCH.finditer(markup):
        found = HREF.search(tag.group(0))
        if found:
            out.append((tag.group(1).lower(), found.group(1)))
    return out


def relative(set_dir: str, from_file: str, target: str) -> str | None:
    """A file inside the set, or None for a url that leaves it."""
    target = target.strip()
    if not target or target.startswith(("http:", "https:", "//", "data:", "#", "/")) \
            or ":" in target.split("/")[0]:
        return None          # a url, a data: url, an absolute path, or `mailto:`
    if "${" in target or target == "location.href":
        return None          # a template an upstream script fills in, not a name
    clean = os.path.normpath(os.path.join(os.path.dirname(from_file), target.split("#")[0].split("?")[0]))
    if clean.startswith(".."):
        return None
    return clean.replace("\\", "/")


def references(markup: str) -> list[str]:
    """Every file a page names: through an element, or through `url()`.

    `LINK` covers `<link href>`, `<img src>`, `<embed src>` and `<object data>`;
    `URLREF` covers a stylesheet's `url()` and `src:` — which is how a page
    that draws a background image names it, and the corpus is mostly that.
    """
    found = list(LINK.findall(markup))
    for groups in URLREF.findall(markup):
        found.append(next((g for g in groups if g), ""))
    return found


def vendor(set_name: str, extra: list[str], ref: str, dest: str, limit: int) -> dict:
    top = listing(set_name, ref)
    files: dict[str, str] = {}          # path within the set -> upstream path
    wanted: list[str] = []
    for entry in top:
        if entry["type"] != "file":
            continue
        name = entry["name"]
        if not name.endswith(MARKUP):
            continue
        wanted.append(name)
    if limit:
        wanted = wanted[:limit]

    def one(name: str) -> tuple[str, bytes] | None:
        return name, fetch_bytes(f"repos/{WPT_REPO}/contents/{set_name}/{name}?ref={ref}")

    closures: set[str] = set()
    with concurrent.futures.ThreadPoolExecutor(max_workers=12) as pool:
        for name, data in filter(None, pool.map(one, wanted)):
            if data is None:
                continue
            markup = data.decode("utf-8", "replace")
            if not match_links(markup):
                continue                     # not a reftest: no rel=match, no rel=mismatch
            files[name] = data
            for _kind, target in match_links(markup):
                sub = relative(set_name, name, target)
                if sub:
                    closures.add(sub)
            for target in references(markup):
                sub = relative(set_name, name, target)
                if sub:
                    closures.add(sub)
        # The referenced pages, and what they in turn reference. This used to be
        # two rounds on the argument that "a reference page that pulls in a
        # support image is still two hops at most" — but a test's own `url()`
        # is one hop and was not matched at all, and a reference that names a
        # support image that names another is three. Walk until the set stops
        # growing: the closure is closed, so what a page asks for is either
        # vendored or not in the set (and `relative()` has said so).
        for _round in range(12):
            todo = sorted(c for c in closures if c not in files)
            if not todo:
                break
            def more(name: str) -> tuple[str, bytes] | None:
                return name, fetch_bytes(f"repos/{WPT_REPO}/contents/{set_name}/{name}?ref={ref}")
            found_next: list[str] = []
            with concurrent.futures.ThreadPoolExecutor(max_workers=12) as pool:
                for item in pool.map(more, todo):
                    if item is None or item[1] is None:
                        continue
                    name, data = item
                    files[name] = data
                    found_next.append(name)
            for name in found_next:
                text = files[name].decode("utf-8", "replace")
                for target in references(text):
                    sub = relative(set_name, name, target)
                    if sub and sub not in files:
                        closures.add(sub)
        for sub in extra:
            pass  # kept in the signature so the set says what it allows, not the code

    out_root = os.path.join(dest, set_name.split("/")[-1])
    manifest = []
    for name, data in sorted(files.items()):
        target = os.path.join(out_root, name)
        os.makedirs(os.path.dirname(target), exist_ok=True)
        with open(target, "wb") as handle:
            handle.write(data)
        manifest.append((blob_id(data), name))
    tests = sum(1 for n, d in files.items() if match_links(d.decode("utf-8", "replace")))
    return {"set": set_name, "out": out_root, "files": len(files), "tests": tests, "manifest": manifest}


# A target upstream itself does not have. `fetch_bytes` answers None for a 404
# and vendoring goes on ("a dangling reference is a fact about the corpus, not a
# reason to stop vendoring"), so the page that names it paints a fallback in
# the reference engine too — it is one of the pairs the ledger is allowed to
# keep. Listed here so the check can say "these and no others".
UPSTREAM_ABSENT = {
    "css-backgrounds/resources/blue.png",
}


def check_references(dest: str) -> list[str]:
    """Every file a vendored page names, that the tree does not have.

    The closure walk is what this phase fixed, so the check that it worked is
    the closure itself: read every page in the tree the way `references()` does
    and say which targets are absent. A page whose support image is missing
    paints its fallback colour, and every pair it is in then disagrees for a
    reason that is not the engine's -- 27 ledger lines said so before Phase 952.
    """
    missing: list[str] = []
    for set_name in SETS:
        root = os.path.join(dest, set_name.split("/")[-1])
        if not os.path.isdir(root):
            continue
        for dirpath, _dirnames, filenames in os.walk(root):
            for filename in filenames:
                if not filename.endswith(MARKUP):
                    continue
                full = os.path.join(dirpath, filename)
                try:
                    with open(full, "r", encoding="utf-8", errors="replace") as handle:
                        markup = handle.read()
                except OSError:
                    continue
                for target in references(markup):
                    clean = target.strip()
                    if not clean or clean.startswith(("data:", "http", "//", "#", "/")):
                        continue
                    if "${" in clean or clean.split("?")[0].split("#")[0] == "location.href":
                        continue
                    if ":" in clean.split("/")[0]:
                        continue
                    resolved = os.path.normpath(
                        os.path.join(os.path.dirname(full), clean.split("?")[0].split("#")[0]))
                    # A target that climbs out of the set is upstream's own
                    # arrangement (`../reference/x.html` from a test: the
                    # `reference/` directory sits beside the tests, and the
                    # `..` is noise). `relative()` refuses it, so vendoring
                    # never held it and this check must not ask for it.
                    if not os.path.abspath(resolved).startswith(os.path.abspath(root)):
                        continue
                    if not os.path.exists(resolved):
                        rel = os.path.relpath(resolved, dest)
                        if rel not in UPSTREAM_ABSENT:
                            missing.append(rel)
    return sorted(set(missing))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--dest", default="tests/wpt-reftests")
    parser.add_argument("--ref", default=WPT_REF)
    parser.add_argument("--limit", type=int, default=0, help="vendor N candidate files per set (a smell test)")
    parser.add_argument("--check", action="store_true", help="re-hash what is on disk against MANIFEST.txt")
    args = parser.parse_args()

    if args.check:
        # No network: the header pins the commit, the files are checked against
        # the ids that commit has, and that is the whole promise. It is the same
        # gate tools/reftests/run_reftests.py runs before it renders anything.
        problems, checked, sha = pin.check(os.path.abspath(args.dest))
        print(f"{WPT_REPO} at {sha} (from MANIFEST.txt, not from a request)")
        said, _failed = pin.pin_age_say(pin.read_pin_head(os.path.abspath(args.dest)), 0)
        for line in said:
            print(f"  {line}")
        print(f"  {len(checked)} files match the blob ids the manifest lists")
        for problem in problems[:10]:
            print(f"  {problem}")
        # The closure itself: a page whose support image was never vendored
        # paints its fallback colour, so a pair it is in disagrees for a reason
        # that is not the engine's. Phase 952 found 27 ledger lines in exactly
        # that state, because the walk matched no `url()` and stopped after two
        # hops; this is the check that says it cannot happen again.
        absent = check_references(args.dest)
        print(f"  {len(absent)} file(s) a vendored page names are absent")
        for name in absent[:10]:
            print(f"  missing: {name}")
        return 1 if (problems or absent) else 0

    commit = gh(f"repos/{WPT_REPO}/commits/{args.ref}")
    sha = commit["sha"]
    # The day that commit is, from the same answer that resolved the ref:
    # the manifest's head carries it (`# pin:`), so a run can say how old
    # the copy is and not only that it is unedited (Phase 1357).
    pin_date = commit.get("commit", {}).get("committer", {}).get("date", "")[:10]
    print(f"{WPT_REPO} at {sha}")
    all_manifest: list[tuple[str, str]] = []
    os.makedirs(args.dest, exist_ok=True)
    for set_name, extra in SETS.items():
        report = vendor(set_name, extra, sha, args.dest, args.limit)
        for blob, name in report["manifest"]:
            all_manifest.append((blob, f"{os.path.basename(report['out'])}/{name}"))
        print(f"  {set_name}: {report['tests']} reftests, {report['files']} files, into {report['out']}")

    with open(os.path.join(args.dest, "MANIFEST.txt"), "w", encoding="utf-8") as handle:
        handle.write(f"# {WPT_REPO} at {sha}:\n")
        handle.write("# the Git blob id of each file copied here, as that commit has it.\n")
        handle.write("# tools/reftests/run_reftests.py checks every file against this before it runs,\n")
        handle.write("# and says how old the copy is: `# pin:` below is read by it, and README.md\n")
        handle.write("# says what an age means and what to do about one.\n")
        if re.fullmatch(r"\d{4}-\d{2}-\d{2}", pin_date):
            handle.write(f"# pin: {sha} {pin_date}\n")
        handle.write("# so a vendored test cannot be edited into passing. tools/reftests/vendor.py wrote it.\n")
        for blob, name in sorted(all_manifest):
            handle.write(f"{blob}  {name}\n")
    print(f"  MANIFEST.txt: {len(all_manifest)} files")
    return 0


if __name__ == "__main__":
    sys.exit(main())
