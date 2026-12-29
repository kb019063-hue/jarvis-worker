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

The landing session's trial (Virel, 28 December 2026, `tools/watch/try.sh`, Chromium
158.0.8127.0) also found three cases that the first version got wrong and that `main`
got right by chance: `order`-reordered items, `flex-direction: row-reverse`, and an
`align-self: baseline` sibling. This phase answers those too.

## Change

`inline_block_baseline` (`src/layout/LayoutBox.cpp`) now handles an `inline-flex` before
the `inline-block` rule:

- the in-flow items are taken in **order-modified** order: a stable sort by `order`,
  the document order where `order` is equal;
- a `row-reverse` box takes them from the end (the browser's answer on that direction);
- the first item that participates in baseline alignment (`align-self: baseline` or
  `first baseline`) and has a baseline gives the box's baseline;
- otherwise the first item that has a baseline does: its first line, read as the line's
  position with the offsets of the boxes between the box and the line removed, the way
  the `inline-block` rule reads it, and including the child's own relative offset, or an
  image's border-box bottom edge, less its own relative offset;
- a child that has neither is passed over, as a block with no line has no baseline;
- if no child gives one, the box's own font's baseline is used, as before.

`first_line_in_flow` is a new helper beside `last_line_in_flow`. The `inline-block` and
`inline-grid` rules are unchanged.

Two style values are read, not used for placement: `order` (`ComputedStyle::flex_order`)
and `align-self: baseline` (`ComputedStyle::align_self_baseline`). They are in the style
hash. Layout still places items in document order and still treats `align-self:
baseline` as `auto`; the rule above is the only reader.

## Measurement

Chromium 158.0.8127.0, against `build/litebird` with this change. Probe pages were run
through `tools/watch/chrome.sh` and `build/litebird --run-script`. Virel's nine-case page
(a `X` inline-block before each box, `sans-serif`) gives:

| case | Chromium | engine, first version (`e40a2bb`) | engine, now |
| :--- | :--- | :--- | :--- |
| r1: 24px item first, 16px after | dy -3, h 20 | -3 | -3 |
| r2: empty 20x30 item first, 16px after | dy -15, h 30 | 0 | 0 (left, as `main`) |
| r3: column, 16px then 28px | dy 0, h 40 | 0 | 0 |
| r4: `overflow: hidden`, padding-top 12px first | dy -12, h 32 | -12 | -12 |
| r5: `order:2` 28px, `order:1` 12px | dy 1, h 20 | -4 | 1 |
| r6: `row-reverse`, 28px then 12px | dy 1, h 20 | -4 | 1 |
| r7: `align-self: baseline` sibling | dy -18, h 38 | -24 | -18 |
| r8: empty `inline-flex`, height 40px | dy -25, h 40 | 0 | 0 (left, as `main`) |
| r9: `overflow: hidden` block item 35px, span | dy 0, h 35 | 0 | 0 |

Against `main`, the three cases of the trial are now right. Of the nine, the ones still
wrong (r2, r8) are wrong on `main` too, so no case that `main` had right is wrong now. r2 and r8 are wrong on `main` too and remain open.

A second set, the earlier probes, all match the browser except where named under Still
open: a 30px item first (next block 25), the same reversed (20), an empty block first
(25), an image first (35), a relatively positioned image first (35), a single 30px `div`
(25), and an `inline-block` with the 30px span (25).

Left as they were, and not in this phase:
- the `align-self: baseline` box's items are not baseline-aligned by layout (a flex-start
  item is placed as `auto`); r7 gives the browser's baseline because the baseline item
  is the one that decides, and the items' positions already agree in this case;
- `order` is not applied to placement (items are placed in document order); the
  baseline reads the order, and the placement is a row of its own;
- `align-items: baseline` on the container is not read;
- a span that is a flex item has a 35px rectangle where Chromium has 20px (on `main` as
  here, not an `inline-flex` baseline matter);
- an empty `inline-flex` (r8) and an empty sized first item (r2) take the box's own
  font's baseline, where Chromium takes the box's bottom edge.

## Suite

`tests/suites/1546-an-inline-flex-box-is-aligned-by-its-first-items-baseline.cpp`:
seven cases, one test. On the code before this phase it fails at the first case (next
block at 20px, want 25px).

`tests/suites/1546-an-inline-flex-box-takes-its-baseline-from-its-first-item-in-order.cpp`:
the three trial cases (r5, r6, r7), with the box's offset from the `X` and its height.

## Verification

Run on this checkout after the change:

- `make -j2 test`: every suite passes (1334 `PASSED` lines, exit 0), including the two
  1546 suites (`suite_a.log`, `suite_b.log`, `test_full.log`).
- `make -j2 reference-diff`: 36 pages measured, 321 boxes graded, 0 boxes disagree.
- `make -j2 reftests`: 502 pairs from 808 pages, 368 agree, 134 disagree, 0 ungraded;
  the ledger holds exactly those 134.
- `make -j2 render-conformance`: 41/41 pages match their reference pixels.
- `make -j2 diff-trees`: 1500 random pages in each of three modes, 0 trees differ.
- `python3 tools/ci/check_docs.py --base origin/main` and `python3 tools/ci/check_suites.py`:
  both exit 0.

Not run here: the AddressSanitizer suite (`make -j2 asan-suite SUITE=...`). A cold
sanitizer build has run out of memory in this sandbox before; CI's sanitizer jobs are
where it runs.
