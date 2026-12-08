# Non-Indic default ignorables paint notdef when the font has no space glyph

**Still open:** surviving default-ignorable slots become the selected face's
space glyph with zero advance. If that face has no U+0020 cmap glyph, the
fallback glyph ID is zero and the renderer paints its visible `.notdef`.
HarfBuzz instead removes these default-ignorable outputs when space is
unavailable. Advance/DOM width alone does not expose the extra ink.

Phase955 found this while protecting its new Indic CGJ context preservation.
It repairs the Indic output path only, after GSUB/GPOS so normalization
barriers and attachment indices survive. It deliberately leaves non-Indic
normalization and ignorable-output policy unchanged.

A retained deterministic witness uses `tests/font/955-no-space.ttf` and
Latin `A` followed by U+E0100, with **no trailing X** (a sentinel glyph could
cover the spurious ink). HarfBuzz12.1.0 returns glyph59/Y, advance2000 and
no selector glyph. At20px the bare Ahem-derived Y is400 black pixels over
20px. The configured real CLI paints **504 black pixels over57px**: the
zero-advance notdef appears at the end of the run. This is pre-existing,
not a Phase955 regression, and is unchanged by its bounded Indic fix.

## Reproduce

Build the public-API configured host with
`python3 tests/font/927-build-cli-fixture.py --output build/955-cli`.
Embed `tests/font/955-no-space.ttf` in an `@font-face`, set a div's font to
20px of that family, white background/black ink, and put `A&#xE0100;` alone
in it. Run `build/955-cli 0 --render-png OUT.png PAGE.html`. Independently
read the black pixels with `tools/conformance/render_check.py`'s PNG reader.

Broaden controls to selectors/joiners/CGJ and other supported scripts,
missing/default/nondefault coverage, source clusters, source-face ownership,
GSUB-consumed ignorables and GPOS mark/ligature attachment. Preserve the
ordinary zero-advance space slot when a real space glyph exists. Do not
suppress glyph zero globally: a genuine missing visible character still
needs its notdef. A real Chromium/main/candidate trial must lose nothing;
include ink assertions, not just widths.

## Files

`src/render/FontRenderer.cpp`, `tests/font/955-no-space.ttf`, `tests/font/`,
`tools/shaping/`.

## Described in

[Phase955](../phases/955-font-aware-devanagari-nukta-normalization.md),
[finding955](../findings/955-covered-indic-composites-skipped-normalization.md).
