# Phase 1158 — a line is only as high as the inline-flex or inline-grid on it

Task row 167 (`docs/tasks/1151-a-line-is-only-as-high-as-the-inline-flex-or-grid-on-it.md`).
Found by the landing session on the page that tried #1135; #1135 had already
mended the grid's own text, which left the line open.

## What was wrong

The engine's `Display` enum has no `inline-flex` or `inline-grid`. The style
resolver mapped both keywords to `Flex` and `Grid`, which are block-level, so a
box written `inline-flex` in a line was built as a block. The block was not in
the line, so the line's strut (the block's `line-height`) did not apply and the
next block started 16px down, not 20px. `inline-block` was right.

## Change

- `ComputedStyle::inline_outside` (new). Set by `inline-flex` and `inline-grid`
  (and by the two-keyword forms `inline flex`, `inline grid`), cleared by every
  other `display` value and by blockification (a float or an absolutely
  positioned box is `flex` or `grid`).
- `is_inline_block()` is true for a flex or grid box with `inline_outside`, so the
  box is an atomic inline in its line, like `inline-block`.
- `is_block_level()` is false for it.
- `inherit` keeps the parent's copy of the flag.

The style sheet and the scripted style reads are unchanged.

A flex or grid box keeps its first-item baseline whatever its `overflow`. The
rule that an `inline-block` with `overflow` other than `visible` sits on its bottom
edge (CSS 2.1 §10.8.1) now applies to `Display::InlineBlock` only; the Lander's
trial found `inline-flex; overflow: hidden` at 24.46 where Chromium has 20.

## Measurement

`line-height: 20px` block, the box with `line-height: 1` and a 16px font.
Chromium 158 and the engine after the change agree on every case:

| box | box height | block after it | Chromium 158 | engine before | engine now |
|---|---|---|---|---|---|
| `inline-flex`, text | 16 | top 20 | yes | 16 | 20 |
| `inline-flex`, `<div>` | 16 | top 20 | yes | 16 | 20 |
| `inline-grid`, `<div>` | 16 | top 20 | yes | 16 | 20 |
| `inline-grid`, text | 16 | top 20 | yes | 16 | 20 |
| `inline-block` | 16 | top 20 | yes | 20 | 20 |
| `inline-flex`, `overflow: hidden` | 16 | top 20 | yes | 24.46 | 20 |
| `inline-grid`, `overflow: hidden` | 16 | top 20 | yes | 24.46 | 20 |

## Baseline and width of the box (the second return)

The Lander's full page `il` (the generator of note 7766550053, 1,880 answers as the
harness reads them) found that the first change lost 10 lines against `main`:
an `inline-flex` or `inline-grid` with no line of its own in flow had its bottom
edge on the baseline, which put the box below the strut, and an auto-width box
was as wide as its block, so two of them side by side were two lines.

Two rules fix it:

- A flex or grid box with no in-flow line takes the baseline of its own first line
  of text (the strut's, from its own font), not its bottom edge.
- An inline-level flex or grid with `width: auto` shrinks to its content, as an
  inline-block does (CSS 2.1 §10.3.9). Its min and max content are the same
  measures the block path uses.

Measured on that page, against `main` (built at `311889e`) and against Chromium 158:

| | wrong against Chromium |
|---|---|
| `main` | 690 |
| this head, before the two rules | 632 (4 lost against `main`) |
| this head | 546 (0 lost, 144 mended) |

Still open: two `inline-flex` items that are inline (`<i>ab</i><i>cd</i>`) in a line
are 38.53px wide as in the browser, but the line after is at 22 where the browser
has 20 (the box is 20 high where the browser has 16). That is not a loss against
`main`, which has 44.46 there.

## Suite

`tests/suites/1158-a-line-is-only-as-high-as-the-inline-flex-or-grid-on-it.cpp`:
the eight cases of the table, plus the two side by side, and the empty one in a span.
