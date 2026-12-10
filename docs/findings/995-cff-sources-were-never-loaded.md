# Finding 995 — CFF sources were never loaded

## What was wrong

The engine admitted `format("opentype")` — and also `format("otf")` and
`format("ttf")`, keywords no browser accepts — and Phases 652 and 801
taught the WOFF and WOFF 2 container decoders to reconstruct an SFNT of any
flavor — but the outline layer behind them was TrueType-only. `TrueTypeFont::load_memory` required `glyf`
and `loca`, which an OTTO SFNT does not carry, so every CFF/OTTO webfont
failed the SFNT acceptance and the face fell back. A page's perfectly valid
`@font-face` source, in the packaging most professional webfonts ship in,
painted the fallback glyph; and because the CSS hint was already admitted,
nothing in the CSS layer flagged the loss — the failure was entirely inside
the font loader. The task (`docs/tasks/652-woff2-and-cff-webfonts.md`) had
recorded since Phase 652 that a generic container decoder is not an OpenType
sanitizer or a CFF renderer: the missing piece was the CFF outline
interpreter, not another container.

## What changed

Phase 995 adds a bounded CFF reader and a Type 2 charstring interpreter at
the same font loading boundary, and an OTTO face now loads when a `CFF `
table is present: `glyf`/`loca` are skipped, glyph lookup and advances keep
coming from `cmap`/`hmtx`, and the charstrings are executed into the same
edge vectors the TrueType interpreter feeds, so rasterization, layout,
painting and caching are the existing machinery. The reader pins the CFF
table shape (header/Name/Top DICT/String/Global Subrs in header order,
table-relative Top DICT offsets, CharStrings count equal to `numGlyphs`,
Private DICT possibly empty at table end, Subrs relative to the Private
DICT) and the interpreter pins Type 2 semantics (the full operator set
including escapes and flex, argument+bias callsubr with the 107/1131/32768
bias, hintmask sizing latched on the first mask operator, advances from
`hmtx`), with stack/depth/op/contour caps and a refusal-with-reason list:
CFF 2 headers, CID-keyed CFF, count-disagreeing CharStrings, out-of-table
Private or Subrs, and seac composition draws nothing. The CSS hint set
narrowed to the keywords browsers accept (`woff2`, `woff`, `truetype`,
`opentype`, `collection`): while the CFF face could not load, the engine's
nonstandard `otf`/`ttf` admissions were masked — the face failed and the
next source was taken, which looked like the browser's skip — and making
the face loadable turned them into a real divergence the landing session's
face tour measured at 55 lost answers; with the hint set fixed, a
`format("otf")` source is skipped unfetched and a source list falls through
it exactly as Chromium does. WOFF and WOFF 2
needed no change — the OTTO flavor passes through `assembleSfnt` and the
face behind it is now accepted.

## Verification

Independent fixtures written by fontTools 4.69.1, an oracle that is not the
engine, a browser-level pixel check and a unit suite:

```sh
python3 tests/font/995-make-cff-fixtures.py          # 15 fixtures + oracle
python3 tests/font/995-check-otf-render.py --binary build/litebird
# Ahem as TrueType, as format('opentype') OTTO, as WOFF and as WOFF2:
# all four pages paint identical RGBA pixels (exit 0)
make suite SUITE=tests/suites/995-cff-otto-webfonts.cpp
```

The render check also pins the hint door: `format("otf")` and
`format("ttf")` sources paint the fallback, and a source list with a
skipped hint falls through to its next source, as the browser's does.

The suite grades Ahem CFF against Ahem TrueType byte for byte (95
codepoints, coverage vectors equal), the WOFF/WOFF 2 containers against the
unwrapped face, a curve face against fontTools' own reading of its
charstrings and against its own TrueType twin byte for byte at 20 px and
40 px, a subroutine face against the same outlines drawn without a
subroutine, a self-calling subroutine bomb against the depth guard, and a
four-file refusal corpus against refusal. The byte parity on curves is by
construction: a quad is exactly a cubic, the fixtures elevate each quad
individually and unrounded, and the renderer recovers the quad control from
that form and flattens it with the quad flattener the glyf path uses. The
landing session's Chromium screenshot trial of the first cut found eight
individual pixels lost to two defects — a fixture face whose declared
`hmtx` bearing its points did not honour (so the CFF twin sat half a pixel
off the TrueType twin) and a cubic flattening tolerance a sixth of a pixel
wide — both fixed here; 9,248 of the trial's 10,333 differing pixel
answers were already mended by the first cut, and the eight lost ones now
paint what the TrueType face paints. Before this phase's acceptance
existed, all fifteen fixtures — valid and malformed alike — failed
`load_memory` and drew the fallback glyph; that base-binary behavior was
demonstrated on the branch before the fix and is recorded in the phase
write-up.
