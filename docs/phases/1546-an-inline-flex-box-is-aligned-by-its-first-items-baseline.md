# Phase 1546 — an inline-flex box is aligned by its first item's baseline

Row 1151's file asked whether the line that holds an `inline-flex` box is as high as
the browser's. Probing it, the line was wrong for a different reason: an `inline-flex`
box was aligned by its **last** item's first line, which is the `inline-block` rule.
The browser takes the first item (CSS Flexbox 1 §8.5).

## What was wrong

With `font: 16px/20px serif` and `line-height: 20px` on a block, an `inline-flex`
holding a `30px` span then a `16px` span is 20px high in both, and the block after it
starts 25px down in Chromium 158 and 20px down in the engine. The other order gives
20 in Chromium and 25 in the engine. The engine was reading the baseline of whichever
item came last.

## Change

`inline_block_baseline` (`src/layout/LayoutBox.cpp`) now handles an `inline-flex`
before the `inline-block` rule:

- it walks the in-flow children in order (out-of-flow and floated boxes are skipped,
  as `last_line_in_flow` skips them);
- the first child with a line in its flow gives the baseline, read as the line's
  position with the offsets of the boxes between the box and the line removed, the
  way the `inline-block` rule reads it, and including the child's own relative offset;
- a replaced image with no line gives its border-box bottom edge, less its own
  relative offset, which is where the normal flow put it;
- a child that has neither is passed over, as a block with no line has no baseline;
- if no child gives one, the box's own font's baseline is used, as before.

`first_line_in_flow` is a new helper beside `last_line_in_flow`. The `inline-block` and
`inline-grid` rules are unchanged.

## Measurement

Chromium 158.0.8127.0, against `build/litebird` with this change. The probe pages
were run through `tools/watch/chrome.sh` and `build/litebird --run-script`. Heights
and tops match on every case except those named under Still open.

| case | Chromium | engine, before | engine, now |
| :--- | :--- | :--- | :--- |
| 30px item first, 16px after | next block 25 | 20 | 25 |
| 16px item first, 30px after | next block 20 | 25 | 20 |
| empty block first, 30px after | next block 25 | 20 | 25 |
| image 30px first, span after | box 30, next block 35 | 30 | 35 |
| image `position: relative; top: 10px` first | box 30, next block 35 | 45 | 35 |
| one 30px `div` | next block 25 | 25 | 25 |
| `inline-block`, 30px span then 16px | next block 25 | 25 | 25 |

Left as they were, and not in this phase (the original build measured the same):
the `align-items: baseline` box is 20px where Chromium has 25px; a `span` that is a
flex item has a 35px rectangle where Chromium has 20px; and an empty `inline-flex`
takes its own font's baseline where Chromium takes its bottom edge.

## Suite

`tests/suites/1546-an-inline-flex-box-is-aligned-by-its-first-items-baseline.cpp`:
seven cases, one test. It passes with the change; on the code before it fails at the
first case (next block at 20px, want 25px).

## Verification

Run on this checkout after the change, on 28 December 2026:

- `make -j2 all` and `make -j2 test`: all 1,333 engine suites passed, including
  `1546`.
- Suite 1546 on the code before this phase: it fails (next block at 20px, want 25px).
- `make -j2 reference-diff`: 36 pages measured, 321 boxes graded, 36 pages agree with
  Chromium, 0 boxes disagree.
- `make -j2 reftests`: 502 pairs from 808 pages, 368 agree, 134 disagree; the ledger
  reports 134 recorded and exactly those this run.
- `make -j2 render-conformance`: 41/41 pages match their reference pixels; canvas
  `toDataURL` 45,016/45,016 checks agree.
- `make -j2 diff-trees`: 0 trees differ (1,500 random pages in four configurations).
- `python3 tools/ci/check_docs.py --base origin/main` and
  `python3 tools/ci/check_suites.py`: exit 0.

Not run here: the AddressSanitizer suite (`make -j2 asan-suite SUITE=...`). A cold
sanitizer build has run out of memory in this sandbox before; CI's sanitizer jobs
are where it runs.
