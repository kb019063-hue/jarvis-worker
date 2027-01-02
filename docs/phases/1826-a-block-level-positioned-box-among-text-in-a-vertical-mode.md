# Phase 1826 — a block-level positioned box among text in a vertical mode takes its block-start edge from the line

Row 873's last defect. An absolutely positioned block box with no insets, standing in a block
that holds text, takes its static position from the line (CSS 2.1 §10.6.4). In a vertical
writing mode the block axis runs across the line, and the engine kept the horizontal answer:
the box sat under the line, at the line's x.

## Change

`src/layout/LayoutBox.cpp`, the block-level branch of the static-position pass: in a vertical
mode the line's top is the box's inline start (`static_y = line.rect.y`), and the block-start
edge is the line's far side in x (`line.rect.x` in `vertical-rl`, which is the box's right
edge; `line.rect.x + line.rect.width` in `vertical-lr`), kept in `static_offset_x`. The
resolver takes a `vertical-rl` box's right edge from that offset. The `vertical-lr` case uses
the left-edge branch that was already there.

## Measured

Chromium 158.0.8127.0, `font: 16px/20px serif`, zero margins, 30 x 20 block after
`<span>ab</span>`, by `getBoundingClientRect`:

| page | Chromium 158 | `main` at `6fe8e8b` | this change |
| :--- | :--- | :--- | :--- |
| `vertical-rl`, 300 x 300 | x 250, y 0 | x 270, y 19.78 | x 250, y 0 |
| `vertical-lr`, 300 x 300 | x 20, y 0 | x 0, y 19.78 | x 20, y 0 |
| horizontal, 300 wide | y 20 below the line | y 20 | y 20 |
| `direction:rtl`, horizontal | x 270, y 690 | x 270, y 690 | x 270, y 690 |

The suite `tests/suites/1826-…cpp` holds the three vertical and horizontal rows. The rtl pen of
row 873 was measured on 3 December 2026 against Chromium (an out-of-flow `span` in an `rtl`
line among Hebrew and English runs), and agreed to 0.03 px, so it is not changed here.

## Gates

`make reftests`: 128 of 502 pairs disagree, the ledger exactly those this run. `make
reference-diff`: 0 of 321 boxes. `make render-conformance`: 45016/45016. `make diff-trees`: 0
of 1500 differ. Suites 1099, 917, 994, 1504 and 930 (the logical insets and positioned boxes
of the same files) PASSED, as did 1826.

## Still open

Nothing of row 873 is open after this phase once #1787 lands (the float piece).
