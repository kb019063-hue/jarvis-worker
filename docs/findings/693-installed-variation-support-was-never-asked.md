# Finding 693: installed variation support was never asked

## What was wrong

After Phase 686, a named-family sequence miss entered nominal base matching.
A font covering `X` could therefore prevent an installed face supporting
`X + FE0F` from ever being loaded. Simply keeping the selector with the base
could not fix the initial face choice. The installed vector also invalidated
prior raw face pointers when lazy loading grew it; clearing bitmap caches
was not enough to make emitted face runs safe.

## Resolution — Phase 693

Try complete FE0E/FE0F coverage in primary, loaded and lazily discovered
installed faces after named sequence matching but before nominal fallback.
Keep the existing discovery order/cap and bold primary choice. Use stable
shared owners for installed faces and retain them in emitted shaped glyphs,
so further loading and fallback-list resets do not invalidate them. Other
selectors remain within-selected-face only.

## Evidence

Independent fontTools readback and HarfBuzz expected-run shaping,
known-outline render checks through a configured real CLI entry point,
and primary/order/lazy/cap/ownership/layout tests are described in
[Phase 693](../phases/693-installed-variation-sequence-fallback.md).
Configured CLI **4/14 → 14/14**, **526 plain + 526 canonical ASan/UBSan
checks**, no report; full **722/722 + 114 cross-origin**. Controlled native
costs and their substantial run-to-run variability are recorded there; no
speed or RSS gain is claimed.
Run `python3 tests/font/693-check-installed-render.py` after building its
fixture host with `693-build-cli-fixture.py`.

## Still open

The search is limited to the existing discovered paths and 24 valid active
fallbacks. It is not full platform font discovery, general grapheme matching,
normalization-aware eligibility or emoji/color policy. Async loading,
installed-file failure caching and successful-source refetch after webfont
eviction remain separate in
[the fallback task](../tasks/656-general-family-list-fallback.md).
