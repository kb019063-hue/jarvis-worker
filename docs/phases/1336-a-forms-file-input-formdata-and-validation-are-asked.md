# A form's file input, formdata event and validationMessage are asked of three implementations

**Phase 1336** works row 15's open list (`docs/tasks/945-a-forms-state-its-validity-and-its-data.md`):
`input[type=file]`, the `formdata` event, and `validationMessage` text — the
three things the forms lane had never asked. The lane
(`tools/computed/forms_corpus.py`, run by `tools/computed/diff_forms.py`)
grades a question only when jsdom 31.0.0 and Chromium 158 answer the same and
the engine gives both references' answer; a question the two references split
on is excluded and recorded. This block adds 23 read questions and three error
questions, and in asking them the engine's validity computation was found
wrong on one family — fixed here, gated by its own suite.

## What was wrong

The corpus asked nothing about a file input's `value` bookkeeping, nothing
about the `formdata` event on a real submission, and nothing about
`validationMessage` — only `willValidate`, `checkValidity` and the flags. Two
things surfaced while asking them:

1. **`valueMissing` rose for controls nothing can validate.** `validity()`
   in `src/dom/FormState.cpp` computed the flag from `required` and an empty
   value without asking whether the control is a candidate: a disabled or
   readonly text input, a disabled or readonly textarea, and a control inside
   a disabled fieldset all reported `valueMissing: true` with
   `validationMessage` empty and `willValidate: false`. Both references
   answer `false` for those (probes in the finding's table); the engine
   answered `true`. Checkbox, radio, file and select raise the flag even when
   disabled — the engine already agreed there, and a datalist-ancestor text
   input raises it too, so a blanket "not a candidate, no flags" would have
   been wrong in the other direction.
2. **jsdom never fires `formdata`** — its `requestSubmit` stops at the
   `submit` event ("Not implemented" for the submission itself). The five
   questions that observed the firing event could therefore never be graded:
   a canceled submission (the only shape that keeps Chromium's page alive in
   the lane) fires the event in neither reference, so all three answered
   `no-event`. They were removed from the lane and their answers recorded
   from Chromium into `tests/suites/1336-formdata-event-fires-on-a-real-submission.cpp`,
   which the engine passes byte-for-byte.

## What changed

- `tools/computed/forms_corpus.py` — a block of 23 reads: eight on a
  detached file input (`file-attributes`, `file-clone`, `file-default-value`,
  `file-type-switch`, `file-value-set`, `file-required`, `file-not-required`,
  `file-formdata`), three on the canceled `formdata` path (`formdata-fires`,
  `formdata-invalid`, `formdata-novalidate`), twelve on the validity object
  of a control nothing validates or of one at an edge (`vm-empty`,
  `vm-not-candidate`, `vm-flags-*`, `vm-message-*`, `vm-novalue-flags`,
  `vm-custom-message`); and three error questions whose answers are the
  exception names (`file-selection-range`, `file-step-up`,
  `file-value-set-nonempty`). Each edge is its own question so one reference
  split excludes one probe, not a family; the `vm-flags-*` and `vm-message-*`
  pairs are split deliberately so a wording difference excludes only the
  message. Vocabulary: 82 entries (71 reads, 2 mutations, 9 errors).
- `src/dom/FormState.cpp` — `value_missing` in the Value-mode input branch
  and the textarea branch is now set only when the control is not disabled
  and not readonly. Checkbox, radio, file and select branches are untouched;
  `customError` stays ungated, as both references have it.
- `tests/suites/1336-value-missing-gates-on-disabled-and-readonly.cpp` —
  the twelve recorded reference answers for the gating (red before the fix,
  green after).
- `tests/suites/1336-formdata-event-fires-on-a-real-submission.cpp` — the
  six Chromium-recorded answers for the firing event: order, content,
  mutation visibility, empty form, `method=dialog`, listener order.

## How it was verified

Against `build/reference` (Chromium 158.0.0):

- `make diff-forms`: **200 cases, 4,830 graded answers, 159 excluded,
  0 disagreements, 0 unanswered, 0 refusals; the ledger stays empty.**
  Before this block the same command on the corpus as it stood printed
  4,281 graded, 108 excluded (all `color`, 53 + 55), 0 disagreements. Of
  the 159 excluded now, 95 are the `validationMessage` wording split
  (35 `vm-message-email`, 32 `vm-message-pattern`, 28
  `vm-message-required`: jsdom answers `[Constraints not satisfied]`,
  Chromium's browser-owned text is in the finding) and 64 the pre-existing
  `color` split (35 + 29).
- `make diff-forms-mutation`: 200 cases perturbed, every touched answer
  reported, `ok`.
- `make forms-selftest`: `5 of 5 controls passed`, 82 vocabulary entries.
- `make suite SUITE=tests/suites/1336-value-missing-gates-on-disabled-and-readonly.cpp`:
  `1 suite(s) passed`. Red first: with the FormState fix reverted the same
  run aborts on the assertion at line 55; restored, it passes.
- `make suite SUITE=tests/suites/1336-formdata-event-fires-on-a-real-submission.cpp`:
  `1 suite(s) passed`.
- `make -j2 test`: **all 1,171 suites passed**, plus the 114 cross-origin
  checks.
- `python3 tools/ci/check_suites.py`: `ok` (781 suite files).
- `python3 tools/ci/check_docs.py --base origin/main`: `0 failure(s)`.

## What is still open

- The `validationMessage` wording questions stay excluded by design —
  jsdom's single sentence versus Chromium's browser-owned text. The finding
  records a direct engine-versus-Chromium probe: the engine matches on
  `required`, `pattern` and `customError`, and differs on `type=email`
  (Chromium quotes the offending value, the engine has one fixed sentence).
  Adopting Chromium's dynamic text is a wording decision for a later phase.
- jsdom still implements no `formdata` event and no non-canceled
  `requestSubmit`; if it ever does, the five firing questions can return to
  the lane beside the suite that holds their answers today.
- jsdom reports `willValidate: true` for a readonly checkbox (Chromium and
  the engine say `false`); no corpus question asks it yet.
