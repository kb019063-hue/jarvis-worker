# Phase 1787 — a float that overflows its block bands the following sibling's line

Phase 873 left one boundary open in row 873: a float of a block that is not a block
formatting context, and that reaches below the block's bottom, did not shorten the lines of
the block after it. The band of the float stayed in the block that held it.

## Change

`include/litebird/layout/LayoutBox.hpp`: a box keeps `escaping_bands`, the floats it placed
that reach below its border edge, in its own content coordinates. Empty for a box that
establishes a block formatting context.

`src/layout/LayoutBox.cpp` (`layout_block`): the box collects the bands it placed
(`placed_here`) and, after each block child is placed, moves that child's escaping bands
into its own coordinates (the child's content origin, and the right edge measured from this
box's right edge) and adds them as its own. A box with no floats of its own first takes its
inherited bands in, as the inline pass does, so that those keep shortening the lines.

The `LayoutBox` size budget grows from 392 to 416 bytes, by one 24-byte vector, and the two
assertions that hold it (`tests/suites/423-html-root-layout-box.cpp`, `tests/test_suite.cpp`)
now read `< 417`, as the user approved on 3 December 2026.

## Measured

Chromium 158.0.8127.0, `font: 16px/20px serif`, zero margins, 800 px wide, by
`getBoundingClientRect`, against the engine on `main` at `2ad04f9` and after this change:

| page | `word` at x, Chromium 158 | `main` | this change |
| :--- | :--- | :--- | :--- |
| a 60 px float of 100 px inside a 300 px block, then `<p>` | 60 | 0 | 60 |
| the float two blocks down inside `padding-left` blocks | 110 | 0 | 110 |
| a float of 10 px over three lines (no overflow) | 0 | 0 | 0 |

The suite `tests/suites/1787-…cpp` holds the three rows.

## Gates

`make reftests`: 128 of 502 pairs disagree, down from 129 on `main`, ledger exactly those
this run. `make reference-diff`: 0 of 321 boxes disagree. `make render-conformance`:
45016/45016. `make diff-trees`: 0 of 1500 differ. `check_docs.py --base origin/main`: 0
failures.

## Still open

The rest of row 873: the pen of an `rtl` line, and a block-level positioned box's
block-start edge outside `horizontal-tb`/`ltr`.
