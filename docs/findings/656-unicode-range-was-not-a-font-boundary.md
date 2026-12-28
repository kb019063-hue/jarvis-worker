# Finding 656 — unicode-range was not a font boundary

`@font-face` accepted descriptor names but never parsed/stored `unicode-range`.
The latest rule for a family could therefore supply every glyph in its cmap,
even when its CSS declaration allowed only X. Other subsets of that same
composite font were never tried, and metric/paint paths could download an
unrelated face. This was the explicit open Tier 1 font-selection gap in
ROADMAP.md, not a WOFF-container failure.

Phase 656 carries normalized codepoint intervals through stylesheet parsing,
font registration and lazy matching. Style/weight selection precedes coverage;
only matching composite members are tried, newest first, and actual cmap is
intersected with the declared range. A miss in a restricted family list can
reach its next family. Characterless metrics use U+0020 eligibility. Family
font owners survive growth/eviction of the eight-entry cache while their
shaped glyphs still exist; legacy kerning checks both characters' faces.

The standalone suite checks parsing, boundary/precedence rules, fetch counts,
composite/source/cmap fallback, weight isolation, next-family selection,
metrics/paint, cache eviction and CSS fragment width. Independently generated
fontTools 4.69.1 Ahem-derived fonts provide known advances, outlines and cmap
holes. The real CLI pixel check improves **1/8 → 8/8** on identical fixtures.
The independent PNG reader measures expected extent and 1,200 black pixels,
not simply equality between two engine paths. No external-browser screenshot
parity is claimed. Full commands, counts, validation status and cost are in
[Phase 656](../phases/656-unicode-range-webfonts.md).

**Still open:** general fallback for family lists without restricted webfonts,
cluster/variation-sequence fallback, asynchronous font-loading lifecycle,
negative caching and the remaining WOFF2/CFF/variable-font/CSS font-control
roadmap gaps. A unicode-range descriptor restricts eligibility; it does not
create a new binary font subset or implement all CSS Fonts matching.
