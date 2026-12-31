# Phase 1696 — a flex container paints its items in `order`

Phase 1667 placed a flex container's items in `order`-modified order, so their boxes are
where the browser has them. The paint still walked the box's children in document order,
so of two overlapping items the one that `order` puts later was painted under its neighbour.
CSS Flexbox 1 §5.4 gives the `order`-modified list as the order the items are painted in.

## Change

`src/render/PaintCommand.cpp`: a helper `paint_order_children` returns a box's children, and
for a flex container (`is_flex()`, so `flex` and `inline-flex`) it returns them in a stable
sort by `flex_order`. The four walks that paint in-flow children use it instead of
`box->children`: the block backgrounds (step 4), the floats (step 5), the inline contents of
in-flow blocks (step 7), and the stacking-context collection (steps 2, 8 and 9). Any other box
keeps its children in document order. The box tree itself is not reordered, so the
children's sibling logic (margins, the first child, the line boxes) does not change.

The helper sorts the children of the flex container, not only the ones in flow, so an
absolutely positioned child is stepped in the same order among its siblings. It is painted
by its z-index, as before.

## Measurement

Chromium 158.0.8127.0 with `document.elementFromPoint` at the strip the two items share, and
the engine on `main` at `74a938c` read through `--dump-paint`. A 300px row `display:flex`, each
item 50px wide with `margin-right:-50px`, so two items share x = 0..50:

| the items, in document order | Chromium 158 on top | the engine on `main` | this phase |
| :--- | :--- | :--- | :--- |
| row 1: `a1` red, `order:1`; then `b1` blue, `order:0` | `a1` (red) | blue | red |
| row 2: `c2` red, no `order`; then `d2` blue, `order:-1` | `c2` (red) | blue | red |

## Suite

`tests/suites/1696-a-flex-container-paints-its-items-in-order.cpp`: one `TEST`, reading the
display list the rows build (`DisplayList::build`) and the colour of the last rectangle
painted at each row's top edge. The check is on the display list because
`document.elementFromPoint` is a stub in this engine (it answers `null`), so a hit test
cannot measure the order.

## Not in this phase

- Hit testing: `elementFromPoint` answers `null` here; it is a different row of its own.
- The paint order of a grid container's items: this phase changes only flex containers.
- A flex item that is itself a stacking context (`z-index`, `opacity`, a transform) is painted
  as one, as before; this phase changes only the order of the children a walk visits.

## Verification

Run on this checkout after the change:

- `make -j2 all`, then the suite `make suite SUITE=tests/suites/1696-a-flex-container-paints-its-items-in-order.cpp`: PASSED.
- `make -j2 reference-diff`: 36 pages measured, 321 boxes graded, 0 boxes disagree.
- `make -j2 reftests`: 502 pairs from 808 pages, 373 agree, 129 disagree, 0 ungraded; the ledger holds exactly those 129, nothing marked FIXED. The same 129 as before the change.
- `make -j2 render-conformance`: canvas toDataURL 45016/45016 checks agree; exit 0.
- `make -j2 diff-trees`: 1500 random pages in each of three modes, 0 trees differ.
- `make -j2 test`: not green on this sandbox. Three runs, three different worker tests aborted on their `wait_for` (a fixed four-second wall-clock budget in a worker test): `worker_options_module_policy_and_global_scope`, then `worker_event_target_error_and_message_dispatch`, then `worker_concurrent_startup_nested_and_clean_shutdown`. None of the three reads paint or layout (checked in the test bodies), and the run that got past `worker_options_module_policy_and_global_scope` had 1273 `PASSED` lines before its abort. The failures are timing under a loaded two-CPU sandbox, not an assertion about paint; CI's run on the pushed head is the check.
- `python3 tools/ci/check_docs.py --base origin/main` and `python3 tools/ci/check_suites.py`: see the pull request.

Not run here: the AddressSanitizer suite. A cold sanitizer build has run out of memory in
this sandbox before. CI's sanitizer jobs are where it runs, after a push.
