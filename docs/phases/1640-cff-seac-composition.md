# Phase 1640 — CFF Type 2 seac composition

Task: the remaining seac slice of
[WOFF2 and CFF webfonts](../tasks/652-woff2-and-cff-webfonts.md). This phase
covers **name-keyed CFF 1** `endchar` composition only. CID-keyed CFF and CFF2
keep their previous behavior; this is not a claim of seac support for either.

## What was wrong

A Type 2 `endchar` with the seac operands failed in the interpreter, so an
accented glyph drew nothing even though its base and accent charstrings were
present. The Top DICT's `charset` operator (15) was ignored. That mattered:
seac's `bchar` and `achar` are **StandardEncoding character codes**, not glyph
IDs, and resolving one requires both the StandardEncoding name and the font's
own charset.

## Contract and implementation

TN 5177 appendix C defines the operands as `adx ady bchar achar`, with an
optional leading advance width. Phase 1640 implements that form in the
existing bounded Type 2 interpreter:

- The standard-code table maps each assigned StandardEncoding code to its
  standard string ID. The font's charset then maps that SID to a glyph ID.
  Custom charset formats 0, 1 and 2 are bounds-checked, including their
  consecutive-SID ranges; the predefined ISOAdobe, Expert and ExpertSubset
  charsets are represented as SIDs too. The tables in
  `include/litebird/render/CffSeacTables.hpp` were generated from fontTools
  4.69.1's independent StandardEncoding and CFF standard-string data.
- Both components are resolved before either is drawn. The base executes at
  the origin; the accent executes with `(adx, ady)` added in charstring
  coordinates, before the existing FontMatrix and outer glyph transform.
  Their contours then go through the same edge emission and rasterizer as any
  other CFF glyph. A five-operand form consumes its leading width before the
  four seac operands.
- A component is a fresh bounded charstring execution with its own subroutine
  and operator limits, but it cannot start another seac. Self-references,
  nested seac, missing names, and fractional or out-of-range codes draw
  nothing rather than recursing or leaving a partial composite. StandardEncoding's
  unassigned slots name `.notdef`/SID 0 (including code 255), so they resolve
  through the font's `.notdef` glyph rather than being treated as missing names.
  CID-keyed and CFF2 seac remains the old draw-nothing path.
- Charset parsing is best-effort for ordinary outlines: a malformed or
  unsupported charset disables seac lookup without invalidating glyphs that
  never needed names. Hinting and metadata presentation are unchanged.

## Verification

The fixtures are written and read by fontTools 4.69.1, not by Litebird's
parser. The generator asserts the actual charset format bytes and reads the
seac programs back, then uses fontTools' `BoundsPen` as the independent
outline oracle:

```sh
python3 tests/font/1640-make-seac-fixtures.py
make -j2 suite SUITE=tests/suites/1640-cff-seac.cpp
make suite SUITE=tests/suites/995-cff-otto-webfonts.cpp
make suite SUITE=tests/suites/1042-cid-cff-webfonts.cpp
make suite SUITE=tests/suites/1097-cff2-webfonts.cpp
```

The generator prints fontTools bounds `eacute = (50, 0, 450, 900)` for the
format-0 and ISOAdobe faces and `AB = (0, 0, 725, 950)` for formats 1 and 2;
the four-operand and width-bearing forms have identical bounds. The new suite
passed with `one_suite: 1 suite(s) passed, each alone:
cff_seac_composes_base_and_accent`. It checks the oracle-scaled ink box and
bearings at 20 and 40 px, exact coverage parity of the two endchar arities,
all three custom charset formats, the predefined charset, and the negative
controls, plus visible-`.notdef` compositions for StandardEncoding codes 1 and
255. The 995, 1042 and 1097 suites also passed, covering ordinary CFF,
CID-keyed CFF and CFF2 loading and rendering.

## Files

`src/render/FontRenderer.cpp`,
`include/litebird/render/FontRenderer.hpp`,
`include/litebird/render/CffSeacTables.hpp`,
`tests/font/1640-make-seac-fixtures.py`, the `1640-seac-*.otf` fixtures and
`1640-seac-oracle.json`, and `tests/suites/1640-cff-seac.cpp`.

## What this does not claim

This is not CID-keyed or CFF2 seac support, recursive seac expansion, a
hinting implementation, metadata presentation, or a browser screenshot
comparison. The independent oracle is fontTools' outline bounds; the suite
additionally checks the engine's raster geometry and the unchanged font
suites, but does not claim pixel parity with a browser for every font.
