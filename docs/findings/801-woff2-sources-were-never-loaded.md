# Finding 801 — WOFF 2 sources were never loaded

## What was wrong

Phase 652 taught the engine to unpack WOFF 1 and admitted CSS
`format("woff")`, but WOFF 2 stayed an unsupported container. A source that
hinted `format("woff2")` was skipped without fetching, and unhinted WOFF 2
data died on the SFNT signature check. WOFF 2 is the web's common webfont
packaging, so a site's valid TrueType font was unusable solely because of the
container it arrived in — and the old unsupported-format assertion pinned
that as expected behavior.

## What changed

Phase 801 adds a bounded WOFF 2-to-SFNT decoder at the same shared font
memory loading boundary and admits CSS `format("woff2")`. The decoder
reconstructs the transformed `glyf`, `loca` and `hmtx` streams (Triplet
point coordinates, 255UInt16 and UIntBase128 lengths, composite records,
explicit bounding boxes) into a canonical SFNT that reaches the existing
TrueType parser, then CSS selection, layout and rasterization proceed as
for any other face. Header/directory/block placement, padding, stream
sizes, compression ratio and Brotli streams are checked before use;
metadata and private blocks are validated for placement but never inflated
or interpreted. TrueType outlines only: collections (`ttcf`), CFF/OTTO
flavors without their outlines, and unknown transforms are refused with a
reason. Source fallback and URL/CORS policy remain unchanged.

## Verification

Independent fixtures live in `tests/font/` with an oracle that is not the
engine (`801-woff2-oracle.py`), a generator that cross-checks every golden
against the reference decoder of the specification's editors
(fontTools 4.69.1 compressions of the W3C reference fonts plus hand-packed
edge fixtures), and a checker:

```sh
python3 tests/font/801-make-woff2-fixtures.py
# 36 fixtures (13 accept, 23 refuse) written
g++ -std=c++20 -O2 -Wall -Iinclude tests/font/801-woff2-probe.cpp \
    src/render/Woff2Decoder.cpp src/net/Brotli.cpp src/net/BrotliTables.cpp \
    -o build/801-woff2-probe
python3 tests/font/801-check-woff2-oracle.py --decoder build/801-woff2-probe
# fixtures: 36 agree, 0 mismatched
# W3C Format corpus: 193 agree, 103 out of scope, 0 mismatched
```

Every accept golden is byte-equal to the reference decoder's output except
one recorded divergence (the reference writes a wrong `loca` directory
offset for a `loca`-before-`glyf` file; the W3C contract only asks that the
file be accepted, and the golden follows the oracle). The 103 out-of-scope
corpus cases are the never-inflated metadata stream. The canonical suite
prints `WOFF 2: 1881 checks passed` covering byte-exact reconstruction,
glyph selection, layout, raster parity with the golden SFNT, CSS admission,
every truncation of a real container, header/directory corruptions and 600
deterministic mutations.

## Still open

CFF/OTTO outlines are refused at the outline layer, not rendered;
collections remain out of scope; metadata display (compression,
metaOrigLength, XML well-formedness, encoding, schema) stays the display
layer's, as WOFF 1 chose in Phase 652.
