# Relative links in docs/ are written from the repo root and break on GitHub

About 1,550 markdown links in `docs/` are written as paths from the repository root (`docs/phases/196-….md`), but they sit in files under `docs/`. GitHub resolves a relative link from the file that holds it, so each one points at `docs/docs/…` and shows as broken. Checked on `main` at 16932b77f: 1,554 broken links in 174 files, and 1,522 of them name a file that does exist when read from the root (155 files). The rest are template placeholders such as `docs/tasks/NAME.md` and prose written in brackets.

**Still open:** rewrite each of the 1,522 links relative to the file that holds it, with its anchor kept. The change is mechanical: a link is rewritten only when its root path exists and the path relative to its own file does not. It must not go into one pull request that holds every file: the 155 files are held by many open pull requests, and a `docs/tasks/` file may change only in the pull request for its own task. So the rewrite goes file by file, each in the pull request that already holds the file, or in a later one after those land. Then say what is left. Of the 32 remaining links, the placeholders and bracketed prose stay as they are, and the links to files that exist under no name (in `docs/tasks/847-…` and `docs/tasks/935-…`, for instance) need the author's word on what they meant.

**Phase 1417** (23 Dec 2026) took the half outside `docs/tasks/`: 722
eligible links in 7 files — `docs/tasks-done.md` (714), five
`docs/phases/`, two `docs/findings/`, one into `tests/` — rewritten by
`tools/docs_relative_links.py`, left with 0 in scope and every rewritten
link re-resolved from its own file as a check
([phase](../phases/1417-the-root-links-outside-docs-tasks-are-relative.md),
[finding](../findings/1417-a-root-path-that-exists-and-an-own-path-that-does-not-is-a-link-to-rewrite.md)).
**Still open:** the `docs/tasks/` half (about 800 links), each in the pull
request for its own task or in the later run the row allows
(`tools/docs_relative_links.py --scope-tasks`), and the links whose root
target exists under no name — `docs/tasks/847-…` and `docs/tasks/935-…`
need the author's word.

**Done in #1561 (no phase, no finding):** `docs/tasks-done.md`, its 67 root-path links, rewritten by
`tools/docs_relative_links.py --fix` and checked by `--check`: 0 left in scope, and every link resolves from its own file.
**Still open:** the `docs/tasks/` files (`--scope-tasks`, each in its own task's pull request), and the links whose root target exists under no name, which need the author's word.

## Files

- `tools/docs_relative_links.py` (measure and rewrite, with `--check` and `--skip`)
- `docs/tasks-done.md`, five `docs/phases/` files, two `docs/findings/` files — done in Phase 1417
- the rest of `docs/`, one file at a time, as the pull requests that hold them land

## Described in

- `docs/rules/files.md` (the placeholders in it stay)

## Note

Found in the docs audit that fixed the CLI table and the example numbering in `README.md` (pull request #1404). The count was taken by hand with a script that is not in the repository. `python3 tools/ci/check_docs.py` does not read the links in the body of a `docs/` file, so it passes with them broken.
