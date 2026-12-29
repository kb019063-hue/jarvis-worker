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

import dataclasses
import datetime
import hashlib
import os
import re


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
                    # The token after `at` is the sha; `rstrip(":")` because
                    # the head's first line ends with it (`# <repo> at <sha>:`)
                    # once the parenthetical ref it used to carry is gone.
                    sha = line.split(" at ", 1)[1].split(" ", 1)[0].strip().rstrip(":")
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


# The head of MANIFEST.txt carries more than the pin: `# pin: <sha> <date>`
# is the day that commit is, and a `# later: <path> <sha> <date>` line is a
# file taken at a newer commit than the rest. The blob listing below proves
# the tree is unedited; the head's date is what lets a run say the copy is
# also not old — Phase 1357's lesson, which the wpt copy's runner learned
# (#1390) and this copy had no date to learn it from at all, its head writing
# the commit where a date could be. The reading lives here, with the listing,
# because vendor.py writes the head and run_reftests.py reads it: two ideas
# of it would drift exactly as two ideas of the listing would.
PIN_LINE = re.compile(r"^#\s*pin:\s*(\S+)\s+(\d{4}-\d{2}-\d{2})\s*$")
LATER_LINE = re.compile(r"^#\s*later:\s*(\S+)\s+(\S+)\s+(\d{4}-\d{2}-\d{2})\s*$")
REPO_LINE = re.compile(r"^#\s*(\S+/\S*)\s+at\s+(\S+?):?\s*$")


@dataclasses.dataclass
class PinHead:
    """What the copy is pinned to, and when: the manifest's head, and nothing else."""

    repo: str = ""
    commit: str = ""
    date: str = ""  # the day upstream's commit is, ISO, or "" when not written
    later: list[tuple[str, str, str]] = dataclasses.field(default_factory=list)  # (path, commit, date)


def read_pin_head(root: str) -> PinHead:
    """MANIFEST.txt's head as a PinHead: the commit, its date and any later files.

    An absent manifest, or one whose head names no commit, answers an empty
    head rather than raising: age is a second question from `check`'s, and a
    run that cannot check the listing has already stopped there.
    """
    head = PinHead()
    path = manifest_path(root)
    if not os.path.isfile(path):
        return head
    with open(path, encoding="utf-8") as handle:
        for raw in handle:
            line = raw.strip()
            if not line.startswith("#"):
                break  # the head is the prose; the listing follows it
            if not head.commit:
                found = REPO_LINE.match(line)
                if found:
                    head.repo, head.commit = found.group(1), found.group(2)
                    continue
            found = PIN_LINE.match(line)
            if found and (not head.commit or found.group(1) == head.commit):
                head.commit = found.group(1)
                head.date = found.group(2)
                continue
            found = LATER_LINE.match(line)
            if found:
                head.later.append((found.group(1), found.group(2), found.group(3)))
    return head


def age_in_days(pin_date: str, today: datetime.date | None = None) -> int | None:
    """How old the copy is, in days; None when the manifest writes no date."""
    if not pin_date:
        return None
    try:
        when = datetime.date.fromisoformat(pin_date)
    except ValueError:
        return None
    return ((today or datetime.date.today()) - when).days


def pin_age_say(head: PinHead, max_age: int) -> tuple[list[str], list[str]]:
    """(the lines a run prints about its copy, the lines that make it fail)."""
    said: list[str] = []
    failed: list[str] = []
    if not head.commit:
        return said, failed
    age = age_in_days(head.date)
    line = f"the pinned copy: {head.repo or 'upstream'} at {head.commit[:7]}"
    if age is None:
        line += " (no date in MANIFEST.txt, so its age is not known)"
    else:
        line += f" ({head.date}), {age} day{'s' if age != 1 else ''} old"
    if head.later:
        line += f"; {len(head.later)} file(s) later than the pin"
    said.append(line)
    for path, commit, date in head.later:
        said.append(f"  later: {path} ({commit}, {date})")
    if max_age and age is not None and age > max_age:
        failed.append(f"FAIL: the pinned copy is {age} days old, the limit is {max_age} "
                      f"(tests/wpt-reftests/README.md, \"When to re-vendor\")")
    return said, failed
