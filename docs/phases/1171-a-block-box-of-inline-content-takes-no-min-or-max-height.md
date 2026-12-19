# Phase 1171 — a block box that holds inline content takes no `min-height`, `max-height` or `box-sizing: border-box` height

**Phase 1171, finding 1171.** Claimed 16 December 2026 as row 132 of the table
(`docs/tasks/990-a-block-box-of-inline-content-takes-no-min-or-max-height.md`),
after task 806's row was measured and found already fixed and withdrawn. Branch
`arena/1f9c8eb7-jarvis-worker`, base `b6d455b`.

## What was measured

Three ways are not available for layout: jsdom 31.0.0 has no layout, so the
oracle is Chromium 158.0.8127.0 alone, through `tools/watch/chrome.sh`, with
this engine beside it. All three of the task's cases were still wrong on
`b6d455b` before the claim:

| case (block 300px wide, `font: 10px/12px monospace`) | engine before | Chromium |
| --- | --- | --- |
| `<div><i style="display:block;min-height:20px">x</i>one</div>` | 24px | 32px |
| `<i style="display:block;max-height:4px;overflow:hidden">x</i>` inside the same outer div | 24px | 16px |
| `<div style="box-sizing:border-box;height:30px;padding:5px">x</div>` | 40px | 30px |

And one that the task file did not name, found while implementing:

| `min-height: 40px; max-height: 20px` (over-constrained pair) | 20px | 40px |

Chromium answers the minimum (CSS 2.1 §10.4 sets the maximum to the minimum
when the pair is over-constrained), on a box with text, on an empty block, and
through an empty inline child alike.

## What was wrong

`layout_block` calls `layout_inline_formatting_context` and returns: a block
whose children are blocks runs step 4 — declared height with `box-sizing`,
float growth, then the `min-height`/`max-height` clamps — and a block with text
in it never reaches it. The inline path set

    dimensions.content.height = (s.height >= 0.0f) ? s.height : y_cursor;

at both of its exits (the empty-items return and the end of the line layout),
which takes the declared height as a content-box height and never clamps. Step
4 had the same over-constraint the other way round: minimum then maximum, so
the maximum won where Chromium answers the minimum.

## What changed

`src/layout/LayoutBox.cpp`, in `layout_inline_formatting_context`:

- `v_padding_border` beside the existing `h_padding_border`, and a
  `content_height_from(auto_height)` that is step 4's height resolution —
  declared height with `box-sizing`, maximum first, then minimum — applied at
  both exits;
- step 4 in `layout_block` swaps its two clamps for the same order, so an
  over-constrained pair answers the minimum on both paths.

Nothing else moved: the width half of the function already had `box-sizing`
and the `min-width`/`max-width` clamps, and float growth, margins and line
placement are untouched.

## Results

- The three task cases: 32/20, 16/4, 30 — Chromium's answers, byte for byte,
  with the `<i>`'s own box read beside the outer one.
- Fourteen more shapes measured beside Chromium, all matching: content-box
  declared height with padding (40), minimum above the content (50), maximum
  below a taller declared height (20), the over-constrained pair on all three
  paths (40/40/40), `box-sizing: border-box` with a minimum (22), an
  inline-block through the same path with a declared border-box height (20)
  and with a minimum (50), an empty inline child under a minimum (30), and a
  percentage-height parent whose child takes a minimum (0/25).
- `make test`: 1057/1057 (the new suite among them).
- `make reftests`: 502 pairs, 364 agree / 138 disagree — the same counts as
  the same run with the change stashed, so no pair moved either way.
- The suite is `tests/suites/1171-a-block-box-of-inline-content-takes-no-min-or-max-height.cpp`,
  every number in it measured on Chromium 158.0.8127.0 first.

## Not asked

Floats that intrude on the inline path's height (the growth to the lowest
float is `layout_block`'s and is row 168's), `height` as a percentage of an
intrinsic-height parent, and writing modes other than `horizontal-tb`.
