# The root-style links outside `docs/tasks/` now resolve from the file that holds them

Phase 1417, finding 1417
([finding](../findings/1417-a-root-path-that-exists-and-an-own-path-that-does-not-is-a-link-to-rewrite.md)).

## What was wrong

The audit recorded in [the row](../tasks/1404-relative-links-in-docs-are-written-from-the-root.md)
found 1,554 links under `docs/` that GitHub resolves from the file that
holds them while they are written from the repository root: from
`docs/phases/…`, `](docs/findings/…)` points at `docs/docs/findings/…`.
Of those, 1,522 name a file that exists when read from the root. The row
splits the work by rule, not by size: a `docs/tasks/` file changes only in
the pull request for its own task (AGENTS.md, "The files every pull request
changes"), so those links belong to their task's pull request, and a file
another open pull request holds is left for that pull request. What is
outside both classes is the part this pull request took: **722 eligible
links in 7 files** — `docs/tasks-done.md` (714), five `docs/phases/`
files, two `docs/findings/` files, one link into `tests/`.

## What this pull request did

`tools/docs_relative_links.py` does the measurement and the rewrite with
one rule: a link is rewritten only when **its root path exists** and **it
does not resolve as written from its own file** — root-style and broken,
and nothing else. Anchors are kept; placeholders, prose in brackets, links
whose root target exists under no name, and links already relative are
left alone. `--skip` holds back a file another pull request holds (the
`943` phase and finding were passed this way; neither had an eligible
link), and `--scope-tasks` exists for the later pull request the row
allows "after those land" — this run did not use it.

The run rewrote 722 links in 7 files and left **0** eligible links in
scope; every rewritten link was then resolved from its own file again as
a check (722/722). `python3 tools/ci/check_docs.py` passes.

## What is left

- `docs/tasks/` — about 800 of the 1,522 links. Each belongs to the pull
  request for its own task; `--scope-tasks` finishes them when those land
  (or in the later pull request the row allows).
- The links whose root target exists under no name — the row names
  `docs/tasks/847-…` and `docs/tasks/935-…` — and the placeholders and
  bracketed prose: they need the author's word, and stay.
- `AGENTS.md`, `ROADMAP.md`, `README.md`: root files, not files under
  `docs/`, and held by open pull requests besides.
- `tools/ci/check_docs.py` still does not read links in the body of a
  file. A check that fails on every remaining `docs/tasks/` link would
  fail CI for as long as those tasks are open, so it waits with them.
