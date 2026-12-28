# Phase 992 — The value sanitisers are asked

- **Finding:** [992 — The sanitisers were written and never asked](../findings/992-the-sanitisers-were-written-and-never-asked.md)
- **Task:** [945 — A form's state, its validity and its data, by three implementations](../tasks/945-a-forms-state-its-validity-and-its-data.md) (row 16): the date/time/color value sanitisers
- **Suite:** `tests/suites/992-date-time-and-color-value-sanitisers.cpp`
- **Pull request:** `#992`
- **Date:** 2026-12-09

## What changed

No line of the engine. The sanitisers of a `date`, `time`, `datetime-local`,
`month`, `week` and `color` input have existed in `src/dom/FormState.cpp`
since Phase 37 and no measurement had ever graded them; the forms lane asked
a form's machine and one `text`-to-`checkbox` type switch and stopped there.

1. **Eleven questions in `tools/computed/forms_corpus.py`**, a block of their
   own at the end of `READS`: `date-value-sanitised`,
   `date-attribute-sanitised`, `time-value-sanitised`, `time-edge-sanitised`,
   `datetime-value-sanitised`, `month-value-sanitised`, `week-value-sanitised`,
   `week-edge-sanitised`, `color-value-sanitised`, `color-short-sanitised`,
   `type-switch-sanitised`. Each question owns a detached control (the
   `type-switch` question owns the template's `a`, as the lane's other
   questions do), so no question can see another's value or dirty flag. The
   odd edges — a `24:00:00`, a `23:59:60`, a `2026-W53`, a `#abc` — are
   questions of their own, so a place where the two references answer
   differently excludes one probe and not a family. The corpus module's
   docstring names the new block.
2. **`tests/suites/992-date-time-and-color-value-sanitisers.cpp`** pins the
   answers, one block per question, with the count of graded answers each
   block stands for in its comment. The two `color` blocks pin the engine's
   current rule deliberately, under a comment that names the split.

## Verification

Every number below is from a run on this pull request's tree (`make -j2 all`
of it; the corpus change is not compiled in), pinned jsdom 31.0.0 and
Chromium 158.0.0 of `build/reference`:

- `make diff-forms` (200 cases, seed 1): **4,267 graded answers, 122
  excluded, 0 disagreements, 0 unanswered, 0 refusals; the ledger stays
  empty.** Phase 945's run of the corpus before this block was 4,389 graded,
  0 excluded, 0 disagreements: the sampling draws the same number of
  questions per case either way, so the totals move between the two only as
  the vocabulary takes in eleven more questions. Of the 122 excluded, every
  one is a `color` question (63 `color-value-sanitised`, 59
  `color-short-sanitised`); the finding's table is what each side answered.
- The eleven questions were asked 652 times at seed 1 (59 + 52 + 63 + 55 +
  64 + 70 + 55 + 65 + 63 + 59 + 47), so **530 graded answers stand for the
  nine questions the references agree on, and all 530 agree**.
- `make diff-forms-mutation`: the mutation control perturbs the template's
  number control and every difference reaches the failure list — the harness
  can still see a difference.
- `make forms-selftest`: `diff_forms.py --self-test` and
  `forms_corpus.py --vocabulary` pass with the new block.
- `make suite SUITE=tests/suites/992-date-time-and-color-value-sanitisers.cpp`:
  `1 suite(s) passed` (and the whole suite with `make test` below).
- `make -j2 all && make -j2 test`: every suite passes, this one beside the
  rest.
- `make js-conformance` (1,154/1,158) and `make dom-conformance` (678/678)
  are unchanged: this pull request touches no line of the engine.

## What is still open

The color rule needs an oracle the two references cannot be (the finding
names the split). The rest of row 16 — `input[type=file]`, `datalist`, the
`formdata` event, `validationMessage` text — stands where it did.
