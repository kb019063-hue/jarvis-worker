# A root path that exists and an own path that does not is a link to rewrite

Phase 1417, finding 1417.

## The rule

A link is eligible when both halves hold: **the target exists read from
the repository root** (so the author meant that file — the root form is
the only form that names anything), and **the link does not resolve from
the file that holds it** (so it is actually broken where it stands). That
pair excludes every link that must stay: a placeholder such as
`docs/tasks/NAME.md` resolves from nowhere and is rewritten to nothing; a
link already written relative resolves and is left; a dead target
(`docs/tasks/847-…`, `docs/tasks/935-…`) has no root path to move to.
Both halves are one line each in `tools/docs_relative_links.py`
(`broken_but_rooted`), and the rewrite is `os.path.relpath` from the
holding file with the anchor appended back on.

## Why the split by file

The row forbids the single giant pull request: 155 files are held by many
open pull requests, and a `docs/tasks/` file may change only in the pull
request for its own task (AGENTS.md, "The files every pull request
changes"). So the scope is computed, not guessed: `docs/` with
`docs/tasks/` excluded, minus files passed to `--skip` because an open
pull request holds them. What that leaves is 722 links in 7 files — of
which 714 are one file, `docs/tasks-done.md`, whose link farm is the row
in archive form.

## What proved it

After the run, `--check` reported 0 eligible links in scope; then every
link in every changed file was resolved from its own file again
independently of the tool's own accounting — 722 checked, 0 broken. The
before/after counts and the file split are in
[the phase](../phases/1417-the-root-links-outside-docs-tasks-are-relative.md),
and the rest — the `docs/tasks/` half — is the row's to finish, file by
file, in the pull requests that hold those files.
