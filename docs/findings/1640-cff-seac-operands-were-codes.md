# Finding 1640 — CFF seac operands were character codes, not glyph IDs

## What was wrong

The CFF interpreter treated every non-empty `endchar` operand list as a
failure. Consequently a valid Type 2 seac glyph painted an empty bitmap while
text extraction could still find the character. Looking up the operands as
though they were glyph IDs would have been just as wrong: `101` and `194` in
the fixture name `e` and `acute` through Adobe StandardEncoding, while those
numbers are not the glyph IDs of those names in the font.

The missing second half of the lookup was the Top DICT `charset` operator.
Ignoring it made it impossible to turn a StandardEncoding name into the
font-specific glyph ID, especially when a font used custom charset ranges or
a non-identity glyph order.

## What changed

Phase 1640 reads the CFF 1 charset for name-keyed fonts and resolves each
seac component through StandardEncoding code → standard string ID → the
font's charset SID → glyph ID. It supports custom charset formats 0, 1 and 2
and the predefined charsets. The accent offset is applied in charstring
coordinates before the existing FontMatrix and outer transform, and both
component outlines enter the existing edge pipeline.

The implementation is deliberately one level deep. It resolves both names
before drawing, rejects self and nested compositions, and keeps malformed or
unsupported lookups empty instead of emitting a partial glyph. CID-keyed and
CFF2 behavior is unchanged; no support for those seac forms is claimed.

## Verification

`tests/font/1640-make-seac-fixtures.py` writes the fonts with fontTools
4.69.1 and reads them back with fontTools' independent charstring interpreter.
`tests/font/1640-seac-oracle.json` records its bounds. The generator and the
suite were run with:

```sh
python3 tests/font/1640-make-seac-fixtures.py
make -j2 suite SUITE=tests/suites/1640-cff-seac.cpp
```

The suite passed, as did the existing 995, 1042 and 1097 CFF suites. Its
checks include custom charset formats 0/1/2, predefined ISOAdobe, the optional
width operand, exact raster parity between the two valid endchar arities, and
self, nested, missing, fractional and out-of-range controls. StandardEncoding's
unassigned slots, including code 255, are separately checked as `.notdef`/SID 0
components with a visible `.notdef` outline. The fontTools oracle bounds are
`(50, 0, 450, 900)` for `eacute` and `(0, 0, 725, 950)` for `AB`; the suite
checks the corresponding scaled raster boxes at 20 and 40 px.

See [Phase 1640](../phases/1640-cff-seac-composition.md) for the implementation
and scope boundary.
