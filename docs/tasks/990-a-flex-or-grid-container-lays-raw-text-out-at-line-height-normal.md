# A grid container lays its raw text out at `line-height: normal`

**A grid container lays its raw text out at its own `line-height` since Phase
1135** ([phase](../phases/1135-a-grid-container-lays-its-raw-text-out-at-its-line-height.md),
[finding 1135](../findings/1135-a-grid-containers-raw-text-was-a-bare-text-box.md)).
`normalize_grid_children` in `src/layout/LayoutTree.cpp` wraps each run of a
grid container's text in an anonymous block item, as `normalize_flex_children`
does for a flex container (CSS Grid 1 §4), so the run is laid out as the line
boxes it is at the container's used `line-height`. The three hosts the row
names answer 12, 30 and 24 in Chromium 158.0.8127.0, and 12.5, 12.5 and 24.5
on `main` before. Phase 990's `x5`, `x7`, `x11`, `x12` and `x13` rows carried
a `>` tolerance on the height for exactly this raw-text excess; they are exact
now (54, 60, 83, 53, 53).

**Still open:** a grid container that holds an inline *element* is wrong in the
same way, on the element: `<span style="line-height:40px">x</span>` in it gives
`12.5px` against `40px`. That is not the raw text but the blockification of an
inline item — its computed `display` stays `inline` and it has no rectangle a
script can read — which is the flex item's gap as well
([980](980-an-inline-element-that-is-a-flex-item-has-no-rectangle.md)), and
`main` has it by the same door.

## Files

`src/layout/LayoutTree.cpp` (`normalize_grid_children`), `tests/suites/`

## Described in

CSS 2.1 §9.2.3 (anonymous block boxes), §10.8.1; CSS Grid 1 §4;
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4;
`docs/phases/1135-a-grid-container-lays-its-raw-text-out-at-its-line-height.md`

## Note

Found through the generated box, which is an item beside the text's anonymous
one. Start from the style that item is made with: a bare `TextBox` has no
inline formatting context, so its height is `font-size * 1.25`
(`LayoutBox::layout_text`) whatever `line-height` says.

**Struck in the table.** The row is struck through in `AGENTS.md` on 28 December
2026 (#1562), when the file had room under its budget again: nothing is left. Phase 1135 wrapped the container's raw text in an anonymous
block item; the inline *element* this file's "Still open" clause named was
blockified by Phase 1276. Verified on 28 December 2026 on `fe1c678`:
`<div style="display:grid"><span style="line-height:40px">x</span></div>` at
`font: 10px/12px monospace` answers `800x40`, `display: block`, `offsetWidth`
800 — Chromium 158's 40.
