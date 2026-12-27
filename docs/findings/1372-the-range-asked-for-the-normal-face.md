# The range asked for the normal face, and got nothing at all

**Finding 1372.** Two defects on one path, and the second was hidden by the
first. `Range.getClientRects()` and `Range.getBoundingClientRect()` were stubs
registered in `setup_range` — an empty array and a bare `DOMRect` — so no
measurement happened, and no test could see that the measurement would have
asked for the wrong face. The text metrics the rest of that file computes for
carets did run, and asked `measure_text` for the **normal** width class whatever
`font-stretch` the page had set, because Phase 1325's pass through the cascade,
layout and paint stopped at the `Selection`-side consumer. Phase 1346 fixed
those six calls (the caret columns behind `Selection.modify`'s line motion) and
found that the range's own geometry was still a stub; the rect this phase adds
inherits the same rule — `text_box` and `piece_x` take the fragment's width
class with the rest of its style.

The stub is old and cheap to date: `git log -S` on the unshallowed clone finds
the `js_construct(r.ctor("DOMRect"), {})` line in the commit that first exposed
`Range`'s geometry, and the line never changed. Every page that asked a range
for its size got `0,0,0,0` — a plausible-looking answer, which is why it went
unnoticed: a selection highlight drawn from it is invisible, not wrong.

The face defect is the interesting one, and it was found by the phase's fixture,
not by the stub. A range's rect is *the face's* box, not the line's: with a 20px
face in a 30px line, Chromium 158 answers `y 5, height 20`, and the same page
with a condensed face answers a width four pixels a glyph narrower than the
normal one. An engine that measures at the normal width answers a rect that is
the width of text layout did not draw, and `Selection.modify`'s line motion
maps a caret onto glyph edges that the line does not have — a caret that moved
backward when the user pressed forward.

## What was measured

Chromium 158, on the oracle page (`tests/computed/1372-range-rects.html`), a
800×600 viewport, DejaVu Sans Mono at 20px in 30px lines:

| case | rects | union |
| :--- | :--- | :--- |
| three glyphs of one line | one | `12.031,96,36.125,24` |
| a range that wraps | two, line order | `0,24,60.219,48` |
| across a `<span>` boundary | four (a duplicated seam) | `0,3,800,57` |
| the whole of a block | one, its border box | `0,30,800,30` |
| a collapsed range | one, zero wide | `36.109,0,0,24` |
| an empty element, a detached tree | none | `0,0,0,0` |
| RTL, offsets 0–3 | one | `115.703,96,36.125,24` |

and a range whose end covers no text earns a zero-width rect at its end in
`getClientRects()` — `0,63,0,24` — which `getBoundingClientRect()` does **not**
include: its union stops at the previous line's bottom. That asymmetry is the
one place the two methods disagree, and it cost a round of chasing: the first
version added the end caret to the union and disagreed with Chromium on the
wrapped case only.

With the three patched faces (26, 30, 34 px a glyph at 20px), the wrong-class
answer is loud: `0,5,104,20` becomes the host's face for all three spans.

## What the next reader should take

- A geometry API that answers a *plausible* empty value is invisible to a page
  and to a test that only checks it does not throw. Pin one number.
- The fixture from Phase 1325 — three faces whose advances cannot coincide —
  was the thing that made the face defect visible. A single-face fixture would
  have passed with the wrong class.
- The two methods share one implementation and a flag. The first version
  measured the union by unioning the list; Chromium's rule is not "the union of
  the list", it is "the list, without the end caret".
