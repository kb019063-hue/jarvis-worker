# Phase 1020 — A datalist has its options, and an input's `list` is its datalist

- **Finding:** [1020 — The datalist was bound and never asked](../findings/1020-the-datalist-was-bound-and-never-asked.md)
- **Task:** [945 — A form's state, its validity and its data, by three implementations](../tasks/945-a-forms-state-its-validity-and-its-data.md) (row 15): the `datalist` piece
- **Suite:** `tests/suites/1020-a-datalist-has-its-options.cpp`
- **Pull request:** `#1020`
- **Date:** 2026-12-10

## What changed

No line of the engine. `HTMLDataListElement.options` (a live `HTMLCollection`
of the datalist's descendant `option` elements) and an input's `list` (the
first element of the document whose id is the `list` attribute, when it is a
`datalist`) have existed in `src/js/DomFormBindings.cpp` since `ea8d709c`
(2026-11-13, the form-controls batch of the DOM bindings), and no lane had
ever graded them — the task row's open list said so ("Still open: …
`datalist` …").

1. **Seven questions in `tools/computed/forms_corpus.py`**, a block of their
   own at the end of `READS`: `datalist-options`, `datalist-options-live`,
   `datalist-options-nested`, `datalist-option-fields`, `input-list-datalist`,
   `input-list-missing`, `input-list-readonly`. The options questions own a
   detached datalist; the `list` questions own a container appended to the
   page, because an id is only found in the document's tree. The narrow edges
   — an option under a span, an id naming a non-datalist, the readonly write —
   are questions of their own, so a place where the two references answer
   differently excludes one probe and not a family. **Each question owns its
   own ids.** The first draft shared `id="d"` across three questions, and the
   forced three-way run showed the second question reading the first one's
   datalist (`get_element_by_id` answers in tree order): the probe measured
   the corpus's shape, not the engine. The corpus module's docstring names
   both the block and the rule.
2. **`tests/suites/1020-a-datalist-has-its-options.cpp`** pins the answers,
   one block per question, with the count of graded answers each block stands
   for in its comment.

## Verification

Every number below is from a run on this pull request's tree (`make -j2 all`
of it; the corpus change is not compiled in), pinned jsdom 31.0.0 and
Chromium 158.0.0 of `build/reference`:

- `make diff-forms` (200 cases, seed 1): **4,281 graded answers, 108
  excluded, 0 disagreements, 0 unanswered, 0 refusals; the ledger stays
  empty.** The seven questions were asked 368 times (44–60 each) and every
  answer was graded — nothing of theirs is excluded; the 108 excluded are the
  two `color` questions' (finding 992's split), 122 → 108 by the seeded
  reshuffle the new entries cause, not by anything moving.
- `make diff-forms-mutation` (the control): the corpus's own canary is caught
  4/4.
- `make forms-selftest`: passed.
- `make -j2 suite SUITE=tests/suites/1020-a-datalist-has-its-options.cpp`:
  passed, each suite alone.
- `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base
  origin/main`, `make check-numbers`: clean.
- `make -j2 test`: all suites pass (the count keeps moving as `main` gains
  suites); conformance floors unchanged — html5lib 1,973/1,973, js 1,154/1,158,
  dom 678/678, url 1,188/1,188, xml 1,718/1,718, wpt 9,570/9,824; `make
  diff-trees` 1,500/1,500; `make diff-xml` 0 files DIFFER.

## What does not move

An option under a **span** inside the datalist is in `options` (it is a
descendant), in document order after the direct one; a bare `<option>` has an
empty `label` and an empty `value`; a sloppy write to `list` is swallowed
(the IDL attribute is readonly) and the property still answers the element;
the three nulls of `list` (no such id, an id naming a non-datalist, no
attribute) are three separate questions so they cannot cover each other.
