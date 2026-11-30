# Canvas text styles exist since Phase 417

**Canvas text styles exist since Phase 417** ([`docs/phases/417-canvas-text-properties.md`](docs/phases/417-canvas-text-properties.md), [finding 417](docs/findings/417-the-spacing-nobody-could-ask-for.md)): seven of §4.12.5.1's nine `CanvasTextDrawingStyles` attributes were **`undefined`** — `letterSpacing`, `wordSpacing`, `direction`, `fontKerning`, `fontStretch`, `fontVariantCaps`, `textRendering` — so `ctx.letterSpacing = '5px'` was an ordinary **expando**: no throw, no picture, and `measureText('ab')` unchanged at 12.4755859375. Seven live accessors; a CSS `<length>` parser (`px`/`em`/`ex`/`rem`, a bare number only for zero, `5`/`5%`/`5pt`/`calc()`/`inherit` rejected and the old value kept); `apply_text_spacing`, in `layout_text` so the measurer and the painter **cannot** disagree — spacing follows every character but the first, the space goes after the last glyph of a cluster, and a `U+0020` takes the word spacing too. `direction` chooses what `start`/`end` mean (`inherit` walks the element's ancestors for `dir`, wired by `set_owner_element`), and `fontKerning: "none"` reaches the shaper (`AV` at 40px: 55.78 → 57.77).

**The near-regression:** the shaper's `visual_rtl` defaults to `true` and orders Hebrew/Arabic runs already — routing `direction` into it turns that **off** for every page that never set `direction`, which is all of them; written, measured (the Hebrew box moved 20px) and reverted.

**Still open:** `fontStretch`/`fontVariantCaps` are stored and select no face; `textRendering` does nothing; `ex` is half an em, not `sxHeight`; a ligature takes one spacing, not one per character.

## Files

`src/render/Canvas2D.cpp`, `include/litebird/render/Canvas2D.hpp`, `src/js/DomHtmlBindings.cpp`, `tests/suites/417-canvas-text-properties.cpp`

## Described in

[`docs/phases/417-canvas-text-properties.md`](docs/phases/417-canvas-text-properties.md), [`docs/findings/417-the-spacing-nobody-could-ask-for.md`](docs/findings/417-the-spacing-nobody-could-ask-for.md); HTML §4.12.5.1.5

## Note

A spacing after the **last** character widens the advance and not the ink, so `"ab"` at 6px paints the same box — use three characters to prove the painter sees it. Ink width is not advance width: a run moved by half a pixel rasterises to a box one pixel different, so assert `measureText` for a width. And a bite proof that does not fail may be the **injection's** fault: `max_width` is passed by the painter and the measurer both
