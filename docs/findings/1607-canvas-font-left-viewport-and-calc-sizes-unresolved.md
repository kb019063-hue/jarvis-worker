# Finding 1607: canvas font left viewport units, font-relative units and calc() sizes unresolved

## Wrong

Phase 1484's shorthand parser accepted only absolute lengths,
`em`/`rem`/`%`, size keywords, `larger`/`smaller` and system
fonts. Viewport units (`vw`/`vh`/`vmin`/`vmax`, `sv*`/`lv*`/`dv*`,
`vi`, `vb`), the font-relative units `ch`/`ex`/`cap`/`ic`/`lh` and
their root variants (`rch`/`rex`/`rcap`/`ric`/`rlh`), and
`calc()`/`min()`/`max()`/`clamp()` sizes — plus calc() weights and
oblique angles — were rejected whole, retaining the previous
font where Chromium resolves them. A fractional weight also
serialised by its truncated integer (`700.9` read back `bold`
where Chromium keeps the quarter-floored `700.25` and prints
`700`), and the size formatter's `%g` rounded exact ties to even
where Chromium's dtoa rounds half-up.

## Change

[Phase 1607](../phases/1607-both-contexts-font-relative-units.md)
extends the parser with all of the above: viewport units against
the document window (`vi`/`vb` by the element's writing mode);
`ch` from the determinant font's `0` advance, `ic` from its size,
`lh` from its computed line-height, `ex`/`cap` from `x`/`H` ink
tops (hinted-bitmap approximation for connected normal-style
fonts, raw outline ink — new `TrueTypeFont::glyph_ink_top` —
for italic, detached and unset/nonexistent determinants), root
variants against the root element's font; and a typed recursive
calc() evaluator (CSS whitespace rules for `+`/`-`, number×typed
product rules, IEEE division, NaN poisoning min/max/clamp,
saturating infinities, `max(MIN, min(VAL, MAX))` clamp, calc
weight clamping to [1, 1000] and calc oblique angles at any
value). Detached root-relative units read metrics captured once
per document on `Document` — live root at the first connected
assignment, phantom 16px default root if a detached resolution
came first, frozen thereafter. The lone-generic-`monospace`
detached scaling (bare ×13/16) extends into calc(): lengths and
comparisons stay unscaled, a still-pure-percentage result scales.
Weight serialisation uses the quarter-floored value; the size
formatter pre-rounds half-up. Invalid values still retain the
previous font and never throw.

## Evidence

`PYTHONPATH=build/python python3 tests/canvas/check_1607.py
--main MAIN_BINARY --candidate build/litebird` reports 281
readings, 223 mended, 0 LOST and 0 wrong; the predecessor canvas
pages (including Phase 1484's 368-reading font page) are exact
or unchanged with 0 LOST, and the 1019 metrics page's answers are
identical to main. The relative-units pixel page is exact
against Chromium (0 browser differences; 13560 pixels changed
vs main), and the historic pixel pages are pixel-identical to
main apart from pre-existing differences. The C++ suite
`tests/suites/1607-both-contexts-font-relative-units.cpp` passes.
