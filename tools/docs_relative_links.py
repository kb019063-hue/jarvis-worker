#!/usr/bin/env python3
"""Rewrite repo-root markdown links in docs/ to file-relative ones.

Task 1404: about 1,550 links under docs/ are written from the repository
root (`](docs/phases/196-….md)`), but GitHub resolves a relative link from
the file that holds it, so each one points at `docs/docs/…` and breaks. A
link is rewritten only when the root path exists and the link as written
does not resolve from its own file — the two conditions that make it a
root-style link that is broken here and nowhere else. Anchors are kept.

docs/tasks/ is never touched: a task's file changes only in the pull
request for that task (AGENTS.md, "The files every pull request changes"),
so its links are that pull request's to rewrite. Files another open pull
request holds are passed with --skip.

    python3 tools/docs_relative_links.py --check
    python3 tools/docs_relative_links.py --fix --skip docs/findings/943-….md
"""

import argparse
import os
import pathlib
import re
import sys

REPO = pathlib.Path(__file__).resolve().parent.parent
LINK = re.compile(r"\]\(([^)\s]+)\)")


def broken_but_rooted(path: pathlib.Path, target: str):
    """(the root path exists) and (as written the link does not resolve)."""
    root_part, _, anchor = target.partition("#")
    if not root_part or root_part.startswith(("http://", "https://", "mailto:")):
        return None
    if not (REPO / root_part).exists():
        return None
    if (path.parent / root_part).exists():
        return None  # resolves as written already
    rel = pathlib.PurePosixPath(os.path.relpath(root_part, path.parent))
    return "%s#%s" % (rel.as_posix(), anchor) if anchor else rel.as_posix()


def files(scope_tasks: bool, skips):
    for path in sorted((REPO / "docs").rglob("*.md")):
        rel = path.relative_to(REPO)
        if not scope_tasks and rel.parts[1] == "tasks":
            continue
        if str(rel) in skips:
            continue
        yield path, rel


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--fix", action="store_true", help="rewrite in place")
    ap.add_argument("--check", action="store_true", help="only count what is left")
    ap.add_argument("--skip", action="append", default=[],
                    help="repo-relative file to leave alone (an open pull request holds it)")
    ap.add_argument("--scope-tasks", action="store_true",
                    help="include docs/tasks/ (its own pull request should do this instead)")
    args = ap.parse_args(argv)
    if not (args.fix or args.check):
        sys.exit("say --fix or --check")

    touched = 0
    rewritten = 0
    for path, rel in files(args.scope_tasks, set(args.skip)):
        text = path.read_text()
        out = []
        pos = 0
        changed = False
        for m in LINK.finditer(text):
            new = broken_but_rooted(rel, m.group(1))
            if new is None:
                continue
            out.append(text[pos:m.start(1)])
            out.append(new)
            pos = m.end(1)
            rewritten += 1
            changed = True
        if changed:
            out.append(text[pos:])
            if args.fix:
                path.write_text("".join(out))
            touched += 1
    verb = "rewrote" if args.fix else "would rewrite"
    print("%s %d link(s) in %d file(s)" % (verb, rewritten, touched))
    if args.fix and rewritten:
        left = sum(1 for _, rel in files(args.scope_tasks, set(args.skip))
                   for m in LINK.finditer((REPO / rel).read_text())
                   if broken_but_rooted(rel, m.group(1)))
        print("%d eligible link(s) left in scope" % left)
    return 0


if __name__ == "__main__":
    sys.exit(main())
