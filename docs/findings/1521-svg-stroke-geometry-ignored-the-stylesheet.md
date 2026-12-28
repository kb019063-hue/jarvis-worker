# Finding 1521 — SVG stroke geometry ignored the stylesheet

**Severity:** conformance, visible in any SVG whose stylesheet sets a
stroke width, cap, join, miter limit, dash offset or fill rule: the
painted result is the presentation attribute's, not the cascade's, so
the same page paints differently here than in Chromium.

Phases 1366–1471 routed SVG font-size, word spacing, fill, stroke,
color and the opacity family through the painter's render-local document
cascade (`SvgRenderer.cpp`'s probe machinery), leaving six properties
behind. `resolve_element_style` read `stroke-width`, `stroke-linecap`,
`stroke-linejoin`, `stroke-miterlimit`, `stroke-dashoffset` and
`fill-rule` from the presentation attributes and the inline `style`
only. Measured on the base (`87cac35`) through BMP renders sampled
pixel by pixel: a stylesheet's `stroke-width:18` over a
`stroke-width="2"` hint left the thin stroke; `stroke-linecap:round`
left the butt cap; `stroke-linejoin:bevel` and `stroke-miterlimit:1`
left the miter tip standing; `fill-rule:evenodd` left the
same-direction overlap filled; `stroke-dashoffset:5` left the dash
unshifted. Inline style already won over the stylesheet — the one door
that worked.

Phase 1521 admits all six to the same cascade machinery: probes,
per-layer buckets, hints below author declarations, `all:` expansion,
winner resolution with inheritance and rollback. Lengths canonicalise
to px in `resolve_paints` through the shared calc evaluator (em/rem,
sibling functions, % of the stored viewport diagonal); the miterlimit
canonicalises as a number; the three keyword properties store their
validated keyword. Evidence: suite 1521 is red on the base at its first
stroke-width assertion and green here, controls included; the CLI
probes flip on all six shapes with attribute-only and inline controls
unmoved; `make test` 1,333 suites + 114 cross-origin checks (count
after the mend's merge of `main`). Suite
1471's two `all:` cases needed `stroke-width:6` pinned after the `all:`
— the honest consequence of `all:` now reaching stroke-width.

The first form of the fix made the deep dumps time out (lot run
52275209005; `svg g` and `svg inside svg` alone past the 90s limit,
the control lot green). The lengths' calc context called
`opacity_context` for every element, whose sibling scan is
O(siblings) — and past the parser's 512 depth cap a 200,000-deep nest
is ~200k siblings under one parent, so resolving paints went
quadratic where the base was linear (221.8s against 6.1s locally,
bisected to the block). The mend evaluates plain numbers, px lengths
and percentages without a context and scans siblings only for values
naming `sibling-index()` / `sibling-count()`; both deep pages run at
~8s against the base's ~6s. The opacity family's own lazy gating kept
it out of this trap; the geometry block now gates the same way.

Left open: `stroke-dasharray` (list canonicalisation), `display` and
`visibility` on SVG elements, and percentage stroke lengths under a
nested `<svg>` (resolved against the root viewport's diagonal).
