# Computed `background` serialization remains partial

Phase 934 fixes the color-only read for a supported single-layer `background`
containing a URL or none image and a numeric two-part position: it composes the
winning computed longhands in Chromium's order. A later `background-color` no
longer discards the URL and other components in that slice. Chromium and jsdom
do not agree on the exact shorthand string; the reference probe and the limit of
this choice are in `docs/phases/934-computed-background-after-a-color-override.md`.

Phase 1000 answers the rest of that list. A computed `background` now composes
every longhand layer by layer -- multiple layers, gradients with computed
colours, keyword positions computed to percentages, a background declared only
as longhands, and the all-default/color-only case -- and the eight longhands
that have no shorthand of their own layer are cut to the image count
(CSS Backgrounds 3 §2.10.1), so a stored list longer than its images answers
one entry per image rather than its whole text.

Its send-back is answered too. A layered `background` written through
`setProperty` and then cut by a later `setProperty('background-image', 'none')`
used to leave a collapsed shorthand in the attribute with more layers than
images; that text re-parsed as one invented `none` per layer and the element
answered `none, none` for the image and two entries for every list where
Chromium answers one. The collapse now refuses to write text that would not
read back as the same longhands, and a list cut down to one entry computes like
a single value (`left top` reads `0% 0%`). Measured on a 600-case board
(10 background values x 10 overrides x 3 doors x importance, 13 answers each)
and on the Lander's `bgc` page (864 declarations asked 12 ways, 10,369 lines):
**2,969 answers the base got wrong now agree with Chromium 158 on `bgc`, and
none the base got right disagree**; the wide page reads 502 mended and none
lost. Four shape faults were found and fixed on the way: a slash inside a
colour function (`rgb(1 2 3 / 50%)`) taken for the position/size separator, an
`image-set()` refused as an image, a two-keyword `background-repeat` refused,
and `auto auto` not folded to `auto`.

Still to do: the *computed shorthand text* Chromium writes for a multi-layer
`background` is not the shape this reads back when a computed `url()` is in
it (Phase 963's absolute-address rule, recorded in
`docs/phases/934-computed-background-after-a-color-override.md`); CSS-wide
shorthand inheritance and a `var()` the grammar cannot look through still need
general treatment.

Originally identified in Phase 910: `docs/phases/910-a-shorthand-read-back-answers-for-its-longhands.md`, section 4.

From the row of `AGENTS.md`, moved into this file by the landing session on 18 December 2026: answered: every longhand composed, lists cut to the image count, and a cut list computes like one value; 873 answers the base got wrong now agree with Chromium 158 and 0 it got right disagree

Phase 1779 (claiming this row to re-measure the Phase 963 residual above):
the multi-layer computed shorthand text is whole on current main — the
layered form with absolute urls, pinned in suite 1779 beside the mask fix
that PR actually landed ([phase](../phases/1779-a-computed-mask-url-is-made-absolute.md)).
The CSS-wide shorthand inheritance and `var()` remainder below stays open.
