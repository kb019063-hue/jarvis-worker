# Phase 1279: The layout reads `aspect-ratio`

Row `docs/tasks/1267-the-layout-never-reads-aspect-ratio.md` (row 155 of the
table), [finding 1279](../findings/1279-the-layout-never-asked-for-the-ratio.md).

## What was wrong

Phase 1267 gave `aspect-ratio` its grammar and `getComputedStyle` its answer;
no line of layout read the property. CSS Sizing 4 §5 says a used size follows
the ratio where the other axis is settled, and here the box took its content's
height instead: `width: 200px; aspect-ratio: 16/9` around a 20px line was
`200 by 20` in both engines before this phase, where Chromium 158.0.8127.0 has
`200 by 112.5`. Measured first, through `tools/watch/chrome.sh`, then written:

| the box (font `16px/20px monospace`) | Chromium 158 | here before | this head |
| :--- | ---: | ---: | ---: |
| `width:200px; aspect-ratio:16/9` | 200 x 112.5 | 200 x 20 | **200 x 112.5** |
| `height:100px; aspect-ratio:16/9`, a block | 177.77 x 100 | 800 x 100 | **177.78 x 100** |
| the same, `display:inline-block` | 177.77 x 100 | 9.63 x 100 | **177.78 x 100** |
| `width:200px; aspect-ratio:16/9`, empty | 200 x 112.5 | 200 x 0 | **200 x 112.5** |
| the empty box, and the box under it | y 0, y 122.5 | both collapse | **y 0, y 122.5** |
| `<img>` 96x96, `width:200px; aspect-ratio:3/1` | 200 x 66.66 | 200 x 200 | **200 x 66.67** |
| `<img>` 96x96, `aspect-ratio:3/1`, no width | 96 x 32 | 96 x 96 | **96 x 32** |
| `<img>` 96x96, `width:200px; aspect-ratio:auto 3/1` | 200 x 200 | 200 x 200 | **200 x 200** |
| a flex item, content width, `aspect-ratio:16/9` | 9.64 x 20 | 9.63 x 20 | **9.63 x 20** |
| a grid item in a 200px column, same ratio | 200 x 112.5 | 200 x 20 | **200 x 112.5** |
| `width:200px; aspect-ratio:16/9; min-height:200px` | 200 x 200 | 200 x 20 | **200 x 200** |
| `width:200px; aspect-ratio:16/9; max-height:50px` | 200 x 50 | 200 x 20 | **200 x 50** |
| `box-sizing:border-box; width:200px; padding:20px; border:10px; ratio 16/9` | 200 x 112.5 | 200 x 80 | **200 x 112.5** |
| `width:50%` of a shrink-to-fit parent, `aspect-ratio:2/1` | 4.81 x 20 | 4.82 x 20 | **4.82 x 20** |

The last row is the other half of the rule: a share of a width that was
*measured* (an `inline-block`'s shrink-to-fit, `width: fit-content`, a flex
item's content basis) is not definite, and no size is transferred from it —
the same for its children, one level down.

## What changed

**`src/css/StyleResolver.cpp`, `include/litebird/css/StyleResolver.hpp`.**
`apply_longhand` answers `aspect-ratio` (`auto || <ratio>`, a math function
where a number stands, keywords resetting to `auto`) into four fields on
`ComputedStyle` — the number, the denominator, whether a ratio was written,
whether `auto` was written. `hash()` counts them; `operator==` needs no line.
An unparseable value leaves the fields as they are.

**`include/litebird/layout/LayoutBox.hpp`, `src/layout/LayoutBox.cpp`.**
No new member: `sizeof(LayoutBox)` is 392 against suite 423's `static_assert`
of 400, so the one new fact — *the width this box is laid out against was
measured* — is a bit in the flags word, `width_intrinsic`, set by the parent
just before it calls `layout()` and read and cleared at the top of `layout()`,
the one entry every path crosses.

- **Height from a settled width.** `preferred_ratio` and
  `transferred_content_height` in an anonymous namespace above `layout_block`;
  the transfer is a floor under the content box (content-box terms for a
  content-box box, border-box terms taken out again for a `border-box` one),
  applied before the min/max-height clamps, in section 4 of `layout_block`
  and in the IFC's `content_height_from`, and on the self-collapsing path —
  where the box then does not collapse through the height it was given
  (Chromium puts the next sibling at y 122.5, not y 0).
- **Width from a settled height.** A block's transfer replaces the fill; an
  `inline-block`'s keeps the larger of it and the shrink-to-fit — in
  `layout_block`'s width section and again after the IFC's line-based
  re-fit, which is the ceiling `height:100px; aspect-ratio:16/9` has to floor
  (177.78, not the line's 9.47). Min/max-width still clamp after both.
- **The definiteness bit.** `layout_block` computes what its children are
  given (`self_width_intrinsic`: measured, or a fill of a measured width) and
  sets it on each child before `child->layout`; `layout_flex` sets it from
  the flex base size, `layout_grid` from the area. A box whose width is
  definite by default — a table cell's child, an atomic inline in a line —
  keeps the default `false`.
- **Replaced elements.** `layout_image` computes an *effective* ratio: a
  written `<ratio>` without `auto` overrides the picture's own, `auto
  <ratio>` keeps the picture's own where there is one and falls back to the
  written one where there is not, and with neither the picture's width stands
  and the ratio gives the height. The ratio block and the min/max-width
  re-ratios all ask the effective one.

## What this settles in the row

- The row's five measured questions are the browser's: a definite width's
  transferred height (before `min-height`, under `max-height`, in
  border-box and content-box terms, and around taller content), a definite
  height's transferred width (replacing a block's fill, flooring an
  `inline-block`, under `min-width`, centred by auto margins), `auto 16/9`
  and `auto` alone and `aspect-ratio:1`, an `<img>`'s intrinsic ratio
  against an override, and a percentage width in a shrink-to-fit parent
  (no transfer, in the box or its children).
- Re-measured on this head against Chromium 158.0.8127.0 with
  `tools/watch/chrome.sh`: every one of the 45 probe answers across the four
  rounds agrees, to the hundredth Chromium's layout units print.

## Verified

- `make suite SUITE=tests/suites/1279-aspect-ratio-in-layout.cpp` — the
  suite reads this head's page against the same oracle's 37 rows (width,
  height, x and y, within 0.05px of Chromium's printed numbers) and prints
  `PASSED`; it fails on `main` at its first row (`a`, 200 x 20).
- `make test` — `All 1139 engine test suites passed successfully!`, and the
  cross-origin suite's 114 checks with 0 failures.
- `make reftests` — exit 0; the 40 FAIL lines are the pre-existing
  `css-backgrounds/*` set, none of them a layout size.
- `make -j2 asan-suite SUITE=tests/suites/1279-aspect-ratio-in-layout.cpp`
  — `PASSED` under ASan and UBSan (run `-j1` in a small sandbox; `-j2` was
  OOM-killed compiling `DomStyleBindings.o`).

## Still open

- `height: fit-content` beside a ratio keeps the fit-content height and the
  transfer is skipped by the gates; Chromium was not asked for that pair.
- The effective ratio is computed in `layout_image`; an `<iframe>` still
  sizes from its own intrinsic pair in the branch above it.
- A table cell's children are laid with the default (definite) bit: a
  percentage chain through a content-sized cell was not part of the row and
  was not measured.
- The height→width transfer reads the specified `height` before the
  max/min clamps: `height: 200px; max-height: 100px; aspect-ratio: 2/1`
  answers 400 wide here and 200 in Chromium 158, which clamps first
  (Junco's `mm_maxh_xfer`, pre-existing-shaped; the pair was not mended).

## Files

`src/layout/LayoutBox.cpp`, `include/litebird/layout/LayoutBox.hpp`,
`src/css/StyleResolver.cpp`, `include/litebird/css/StyleResolver.hpp`,
`tests/suites/1279-aspect-ratio-in-layout.cpp`,
`docs/tasks/1267-the-layout-never-reads-aspect-ratio.md`

## Gates

```text
make suite SUITE=tests/suites/1279-aspect-ratio-in-layout.cpp  PASSED
make test                all 1,139 engine suites passed; cross-origin suite 114 checks, 0 failures
make reftests            exit 0 (40 pre-existing css-backgrounds FAIL lines)
make -j2 asan-suite      PASSED (ASan + UBSan), this suite alone
```
