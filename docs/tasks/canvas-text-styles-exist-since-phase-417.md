# Canvas text styles exist since Phase 417

**Canvas text styles exist since Phase 417** ([`docs/phases/417-canvas-text-properties.md`](docs/phases/417-canvas-text-properties.md), [finding 417](docs/findings/417-the-spacing-nobody-could-ask-for.md)): seven of §4.12.5.1's nine `CanvasTextDrawingStyles` attributes were **`undefined`** — `letterSpacing`, `wordSpacing`, `direction`, `fontKerning`, `fontStretch`, `fontVariantCaps`, `textRendering` — so `ctx.letterSpacing = '5px'` was an ordinary **expando**: no throw, no picture, and `measureText('ab')` unchanged at 12.4755859375. Seven live accessors; a CSS `<length>` parser (`px`/`em`/`ex`/`rem`, a bare number only for zero, `5`/`5%`/`5pt`/`calc()`/`inherit` rejected and the old value kept); `apply_text_spacing`, in `layout_text` so the measurer and the painter **cannot** disagree — the space goes after the last glyph of a cluster and a `U+0020` takes the word spacing too. Its **count** was wrong until [Phase 1483](../phases/1483-canvas-letter-spacing-counts-every-character.md): the engine spaced every character but the first and dropped the last one's gap, where Chromium 158 spaces every character, the last included, and spaces every `U+0020` unless the string opens with one. `direction` chooses what `start`/`end` mean (`inherit` walks the element's ancestors for `dir`, wired by `set_owner_element`), and `fontKerning: "none"` reaches the shaper (`AV` at 40px: 55.78 → 57.77).

**The near-regression:** the shaper's `visual_rtl` defaults to `true` and orders Hebrew/Arabic runs already — routing `direction` into it turns that **off** for every page that never set `direction`, which is all of them; written, measured (the Hebrew box moved 20px) and reverted.

**Phase 717** ([notes](docs/phases/717-canvas-ex-is-x-height-and-text-rendering-lives.md), [finding 717](docs/findings/717-the-ex-was-half-an-em-and-text-rendering-was-furniture.md)) closes two of the four items: `ex` resolves through `FontRenderer::decoration_lines`'s measured x-height instead of half an em — the spacing parser against `ctx.font` (27px of this face's 48px em, 53 at 96px), the filter parser against the referencing element's computed style (`FilterEnvironment` gains family/weight/slant; `blur(1ex)` on a 48px `sans-serif` element is `blur(27px)`) — and `textRendering` is live: an explicit `fontKerning` wins in both directions, and an `auto` one follows `textRendering`, whose `optimizeSpeed` unkerns (AV at 40px: 52.168 kerned, 54.7266 unkerned; the drawn ink box reaches two pixels farther).

**Phase 902** ([write-up](docs/phases/902-canvas-font-stretch-selects-width-faces.md), [finding](docs/findings/902-os2-width-class-was-not-selected-for-canvas-text.md)) closes the `fontStretch` part: the nine Canvas keywords map to `OS/2.usWidthClass` 1–9, and Canvas measurement, painting and font metrics select the corresponding width-aware face with CSS's directional width search. It does not geometrically scale a face or extend CSS's separate cascade/layout path.

**Phase 1483** ([write-up](../phases/1483-canvas-letter-spacing-counts-every-character.md), [finding](../findings/1483-the-canvas-counted-one-space-too-few.md)) closes the spacing count and the ligature: every character ends with a letter space, the last one's in the advance and not the ink, every `U+0020` takes the word spacing unless the string opens with one, and a non-zero `letterSpacing` shapes with `kLigNone` so `fi` is two glyphs 20px wider than the ligature. 70 of 70 fresh-canvas Chromium readings agree within 0.02px.

**Phase 1529** ([write-up](../phases/1529-canvas-optimizespeed-drops-the-ligatures.md),
[finding](../findings/1529-the-speed-setting-kept-the-ligature.md)) closes
`optimizeSpeed`'s ligature half: the canvas shapes with `kLigContextual` when
the attribute says so — `liga`/`clig` off, `calt` and every required feature
still on — so `AB` on `tests/font/977-space.ttf` at 20px is 44px, the two
letters, where it was 32, one ligature, and an Arabic word is unchanged. The
row's old note that this "waits for a shaper parameter" was wrong: the flag
existed, it just was not asked for.

**Still open:** CSS `text-rendering` is stored and read by nothing — neither its
kerning half nor its ligature half reaches layout, so a page that writes it gets
the text it would have got without it (a row of its own, like Phase 717 was for
the canvas). `font-variant-ligatures` does not exist, so `kLigDiscretionary` and
`kLigHistorical` are reachable only from a test. The caps and width clauses this
file used to carry were stale and are struck: `fontVariantCaps` asks the face
for its six features since [Phase 1392](../phases/1392-canvas-caps-reach-the-shaper.md),
synthesises them since [Phase 1395](../phases/1395-small-caps-a-font-does-not-have-are-synthesized.md)
and paints a synthesised capital at the size it measured since
[Phase 1506](../phases/1506-canvas-synthesised-caps-paint-at-the-size-they-measure.md),
and `fontStretch` selects width faces since [Phase 902](../phases/902-canvas-font-stretch-selects-width-faces.md).

## Files

`src/render/Canvas2D.cpp`, `include/litebird/render/Canvas2D.hpp`, `include/litebird/render/FontRenderer.hpp`, `src/render/FontRenderer.cpp`, `src/js/DomHtmlBindings.cpp`, `tests/suites/417-canvas-text-properties.cpp`, `tests/suites/717-canvas-spacing-ex-is-the-x-height.cpp`, `tests/suites/717-canvas-filter-ex-is-the-element-fonts-x-height.cpp`, `tests/suites/717-canvas-text-rendering-gates-kerning.cpp`, `tests/suites/902-canvas-font-stretch-selects-width-faces.cpp`, `tests/suites/1483-canvas-letter-spacing-counts-every-character.cpp`

## Described in

[`docs/phases/417-canvas-text-properties.md`](docs/phases/417-canvas-text-properties.md), [`docs/findings/417-the-spacing-nobody-could-ask-for.md`](docs/findings/417-the-spacing-nobody-could-ask-for.md); Phase 717: [`docs/phases/717-canvas-ex-is-x-height-and-text-rendering-lives.md`](docs/phases/717-canvas-ex-is-x-height-and-text-rendering-lives.md), [`docs/findings/717-the-ex-was-half-an-em-and-text-rendering-was-furniture.md`](docs/findings/717-the-ex-was-half-an-em-and-text-rendering-was-furniture.md); Phase 902: [`docs/phases/902-canvas-font-stretch-selects-width-faces.md`](docs/phases/902-canvas-font-stretch-selects-width-faces.md), [`docs/findings/902-os2-width-class-was-not-selected-for-canvas-text.md`](docs/findings/902-os2-width-class-was-not-selected-for-canvas-text.md); Phase 1483: [`docs/phases/1483-canvas-letter-spacing-counts-every-character.md`](../phases/1483-canvas-letter-spacing-counts-every-character.md), [`docs/findings/1483-the-canvas-counted-one-space-too-few.md`](../findings/1483-the-canvas-counted-one-space-too-few.md); HTML §4.12.5.1.5

## Note

A spacing after the **last** character widens the advance and not the ink, so `"ab"` at 6px paints the same box — use three characters to prove the painter sees it. Ink width is not advance width: a run moved by half a pixel rasterises to a box one pixel different, so assert `measureText` for a width. And a bite proof that does not fail may be the **injection's** fault: `max_width` is passed by the painter and the measurer both
