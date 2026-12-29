# Finding 1481 — the body colour the two cascades disagreed on

The engine keeps two user-agent sheets: the one the paint cascade reads
(`StyleResolver::resolve_style`, `src/css/StyleResolver.cpp`) and the one
the object model reads (`compute_block`, `src/js/DomStyleBindings.cpp`).
Phase 1388's probe pages caught them answering differently: a plain
`border-width: 7px; border-style: solid` ring — a `currentcolor` edge, the
colour no declaration gives — painted `(34, 34, 34)` where the browser
painted `(0, 0, 0)`, while `getComputedStyle` answered `rgb(0, 0, 0)` in
this engine as in Chromium 158.0.0. The sheet the paint reads carried
`body { color: #222222; }`; the sheet the script reads did not; the
browser's sheet has no body colour at all. The painted floor was the
engine's own invention, and the two cascades of one engine kept two
different answers for the body's text — the suite that had met the
divergence (1275, container queries) pinned it as known and let each reader
keep its own.

The measure that decided which side is wrong: the probe page's 1,920
differing pixels of 480,000 against `build/reference`, every one of them
either the ring's band or the text's ink; the computed reads agreeing
before, during and after. The mend is the line's removal, and the four
suites that had pinned the floor as the unmatched colour — 1275's
two-reader accommodation, 845, 876 and 906 — now hold one answer, the
browser's: `rgb(0, 0, 0)` painted and read alike. The row's own suite pins
the ring's four bands and the two readers' agreement on the probe page's
geometry; 1,272/1,272 suites, 95/95 reftest pages, 36/36 reference-diff
pages green.

What the removal does not reach, named: the glyph anti-aliasing of the
text — 422 pixels of the probe page still differ from the browser, every
one inside the text band, none on the ring, because the rasterizers cover
differently, not because the ink differs. That is a text-paint matter of
its own, and the `dialog` rule's `#222222` stays: the standard's own sheet
carries it.
