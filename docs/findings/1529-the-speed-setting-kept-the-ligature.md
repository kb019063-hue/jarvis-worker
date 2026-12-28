# Finding 1529: the speed setting kept the ligature

Phase: [1529](../phases/1529-canvas-optimizespeed-drops-the-ligatures.md).

## The finding

`ctx.textRendering = "optimizeSpeed"` is SVG 2 §11.3's "disable kerning and
optional ligatures", and the canvas obeyed half of it. `AV` unkerned; `AB`, a
pair the face has a ligature for, was still the ligature, measured 32px where
the two letters are 20 + 24 = 44. The engine had the flag that says exactly
this — `TrueTypeFont::kLigContextual`, which is `calt` and no `liga`/`clig` —
and phase 717, which wired the kerning half, reached for the flag that switches
*all* GSUB ligature groups off and concluded the setting could not be honoured
without unjoining Arabic.

That conclusion was written into the row as the reason the work was blocked:
"`optimizeSpeed`'s ligature half waits for a shaper parameter (the canvas layer
cannot gate GSUB without breaking combining marks)". The parameter existed. What
did not exist was the knowledge that the ligature bits are per group and that
the required features — `rlig`, `ccmp`, the Arabic joining forms, the Hangul
jamo features — sit in `kGsubFeatGlobal` and never consult them. So a blocked
row was blocked by a misreading of the shaper's own enum, and the enum had a
comment beside it saying which bit was which.

What makes this the second shape of the same mistake in this corner of the tree:
Phase 1506 was a painter handed a size it had already measured correctly, and
this is a measurement handed a flag the setting had already named. In both cases
the piece that knew the answer was one call away and the call passed something
else, and in both cases the surface looked finished because the half that was
wired worked.

## What it is not

- It is not a claim that `optimizeSpeed` should switch all ligature groups off.
  It must not: `calt` stays on, and so does everything the shaper treats as
  required. The suite holds an Arabic word and `e` + `U+0301` at the same
  advance under both values, and a canvas that unjoined them would be a worse
  bug than the one this phase closed.
- It is not about the other three values. `auto`, `optimizeLegibility` and
  `geometricPrecision` keep the ligature, as Chromium does; only
  `optimizeSpeed` drops it.
- It is not a kerning change. Phase 717's half is checked beside the new one —
  an explicit `fontKerning` still wins in both directions — and `AV` answers
  the same number before and after.
- It is not CSS. `text-rendering` on an element is parsed, stored and read by
  nothing at all, in either half; that is a layout-side row of its own.

## The number that made it visible

`AB` at 20px on `tests/font/977-space.ttf`: 32px under `optimizeSpeed` before,
44px after, 44px in Chromium 158 — and 20 and 24 for the two letters measured
alone. A setting that says "fewer glyphs" answering the width of one glyph is
one page and one line of a script away from being seen, which is why the row's
own note that it was blocked was the only thing keeping it open.
