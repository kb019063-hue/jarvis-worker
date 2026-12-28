#!/usr/bin/env python3
"""The one place that knows how a vendored file is proved not to have been edited.

`tests/wpt-reftests/MANIFEST.txt` lists a Git blob id per vendored file — the id
the upstream commit has for it. Both tools read it through here:
`vendor.py` writes it, `run_reftests.py` refuses to run against a tree that
disagrees with it. Keeping the rule in one file is the point: a harness that
checks its own fixtures and a tool that writes them must not be able to drift
into two different ideas of what "unmodified" means.

The blob id is `sha1("blob <len>\\0" + bytes)`, the same id Git stores — so it can
be read off `git ls-tree` upstream and computed here with no reference to it.
"""

from __future__ import annotations

import hashlib
import os


class PinError(RuntimeError):
    """The tree and its manifest disagree, in either direction."""


def blob_id(data: bytes) -> str:
    return hashlib.sha1(b"blob %d\0" % len(data) + data).hexdigest()


def manifest_path(root: str) -> str:
    return os.path.join(root, "MANIFEST.txt")


def read_manifest(root: str) -> tuple[str, dict[str, str]]:
    """The pinned commit and the `{relative path: blob id}` the manifest lists.

    A line is `<blob>  <name>`; a `#` line is prose, and the first one carries
    `... at <sha> ...`, which is what the corpus is pinned to.
    """
    path = manifest_path(root)
    if not os.path.isfile(path):
        raise PinError(f"{path} is missing: run tools/reftests/vendor.py")
    sha = ""
    pins: dict[str, str] = {}
    with open(path, encoding="utf-8") as handle:
        for line in handle:
            if not line.strip():
                continue
            if line.startswith("#"):
                if " at " in line and not sha:
                    sha = line.split(" at ", 1)[1].split(" ", 1)[0].strip()
                continue
            blob, _, name = line.partition(" ")
            pins[name.strip()] = blob.strip()
    if not sha:
        raise PinError(f"{path}: no `# <repo> at <sha>` line, so nothing is pinned")
    if not pins:
        raise PinError(f"{path}: lists no files")
    return sha, pins


def unlisted(root: str, pins: dict[str, str]) -> list[str]:
    """Files under `root` that the manifest does not know about.

    A fixture nobody pinned is a page this repository wrote and might therefore
    have tuned, which is exactly what the corpus is supposed to be free of.
    `README.md` and `ledger.txt` are ours by design and are exempt, and nothing
    else in this directory is: every page a run can reach has to have come from
    the upstream commit the manifest names.
    """
    exempt = {"MANIFEST.txt", "README.md", "ledger.txt"}
    found = []
    for dirpath, _names, filenames in os.walk(root):
        for name in filenames:
            full = os.path.join(dirpath, name)
            rel = os.path.relpath(full, root).replace(os.sep, "/")
            if rel in exempt:
                continue
            if rel not in pins:
                found.append(rel)
    return sorted(found)


def check(root: str, only: set[str] | None = None) -> tuple[list[str], list[str], str]:
    """`(problems, checked, pinned sha)` — each problem one sentence.

    With `only`, just those paths are hashed (what a run will read); the rest of
    the tree is still searched for unlisted files, because adding a page is the
    cheaper way to fake a pass.
    """
    sha, pins = read_manifest(root)
    problems: list[str] = []
    checked: list[str] = []
    targets = sorted(only) if only is not None else sorted(pins)
    for rel in targets:
        if rel not in pins:
            problems.append(f"{rel}: read by the run, listed by nothing")
            continue
        full = os.path.join(root, rel)
        if not os.path.isfile(full):
            problems.append(f"{rel}: the manifest lists it, the tree does not have it")
            continue
        checked.append(rel)
        with open(full, "rb") as handle:
            actual = blob_id(handle.read())
        if actual != pins[rel]:
            problems.append(f"{rel}: does not hash to the blob id upstream has for it")
    problems.extend(f"{rel}: in the tree, not in the manifest" for rel in unlisted(root, pins))
    return problems, checked, sha
