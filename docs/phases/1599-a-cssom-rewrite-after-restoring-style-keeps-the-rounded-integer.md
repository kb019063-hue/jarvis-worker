# A CSSOM rewrite after restoring style keeps the rounded integer

**Phase 1599** makes a CSSOM write of a precise integer calculation reach the cascade after the
element's `style` attribute was removed and restored. Finding 1599 says why: the style object kept
the block it had loaded, and both its reload check and its write trusted that block.

This phase is row 27 of the board (`docs/tasks/1533-a-cssom-rewrite-after-restoring-style-keeps-the-rounded-integer.md`),
which Phase 1533 found with its control page `tests/computed/1533-style-precision-control.html`.
The row's text is kept in AGENTS.md until the landing session moves it, as the rule for a finished
row says.

What changed, in one file, `src/js/DomStyleBindings.cpp`:

- `StyleState` keeps `cascade_source`, the text the cascade reads for the attribute: the precise
  snapshot of Phase 1473 when the element holds one, the attribute otherwise. It is set when the
  block is loaded and when the style object stores.
- `StyleState::load()` reloads the block when that text has changed, as well as when the public
  text has. After a restore the public text is the one it was, but the cascade reads the rounded
  value, and the block must hold that value, not the precise one a stale cache still had.

## Verification

- The control page (`tests/computed/1533-style-precision-control.js`, Chromium 158, 13 answers):
  the engine agrees on all 13 after the change. On `main` 786f5e2 it disagreed on three:
  `read CSSOM restore before ARIA`, `read ordinary ARIA attribute write` and
  `no-read ordinary ARIA attribute write`, each 1234570 where Chromium reads 1234567.
- The sequence on one `e.style` object, and on a fresh element, is the suite's first assertion.
  Chromium: `z=1234567`, then `1234570` after the restore, then `1234567` after the CSSOM write
  (`s4`). The engine on `main` gave `1234570` at `s4`; after the change it gives `1234567`.
- The suite `tests/suites/1599-a-cssom-rewrite-after-restoring-style-keeps-the-rounded-integer.cpp`
  holds both to those answers. It runs the control's script as the file has it: a transcription
  error there (the write under one branch only) hid a case for a while, and is fixed.
- `make test`: exit 0 with 1364 `PASSED` lines and no failure, the new suite among them.
- `make reference-diff`: 36 pages agree with Chromium, 321 boxes graded, 0 disagree.
- `make render-conformance`: 95/95 and 41/41 pages match their reference pixels.
- `make reftests`: 502 pairs from 808 pages; 368 agree, 134 disagree, 0 ungraded (the ledger's numbers).
- `tools/ci/check_docs.py`, `tools/ci/check_suites.py`, `make check-numbers`: each 0 failures.

## Still open

- The precise snapshot is still dropped by a change of the attribute, as Chromium drops it: a
  rewrite of the public text with a different value is not affected by this phase.
