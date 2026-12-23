# `overflow: clip` is not a value, so a box that says it clips nothing

**`overflow: clip` is an invalid declaration here, since Phase 1363** ([`docs/phases/1363-a-scroll-offset-moves-the-paint.md`](docs/phases/1363-a-scroll-offset-moves-the-paint.md), finding 1363): `ComputedStyle::overflow` is an `Overflow` of `Visible`, `Hidden`, `Auto` and `Scroll`, and the lexicon in `src/css/CssParser.cpp` offers the property those four words, so a page that writes `overflow: clip` gets `visible` — no clip at all — where Chromium 158 clips at the padding box. Measured on a 200x100 box with 400px of content: Chromium's ink stops at the padding box (rows 25..124), this engine's runs to 424.

**What it needs:** a fifth value. CSS Overflow 3 §3 makes `clip` a clip and *not* a scroll container — `scrollTop` stays 0 and `scrollLeft`/`scrollTop` cannot be set, which is the opposite of `hidden` and the reason it cannot be folded into it. The property also has `overflow-x`/`overflow-y`, and §3's computed-value rule is worth having with it: a `visible` paired with a non-visible one computes to `auto`, `clip` paired with any other value computes to `hidden`, and `visible`/`clip` pair with each other and nothing else. Places to touch: `include/litebird/css/StyleResolver.hpp` (`Overflow`), the lexicon and the two longhands in `src/css/CssParser.cpp`, `box_clips()` and `paint_atom` in `src/render/PaintCommand.cpp`, `set_layout_clips` in `src/layout/LayoutTree.cpp` (which decides what is a scroll container for `scrollWidth`), and the setters in `src/js/DomElementBindings.cpp`, which must leave a `clip` box at 0.

## Files

`include/litebird/css/StyleResolver.hpp`, `src/css/CssParser.cpp`, `src/render/PaintCommand.cpp`, `src/layout/LayoutTree.cpp`, `src/js/DomElementBindings.cpp`

## Described in

`docs/phases/1363-a-scroll-offset-moves-the-paint.md`, `docs/findings/1363-the-offset-nobody-painted.md`
