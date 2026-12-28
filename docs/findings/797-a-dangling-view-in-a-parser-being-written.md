# Finding 797 — a dangling view in a parser being written

Status: **resolved** by Phase 797
(`docs/phases/797-a-radial-gradient-background-paints-its-ending-shape.md`):
radial-gradient backgrounds paint, and the dangling view is gone. Two things
the phase found besides the repair.

## The finding, first part: the bug was in the new code, not the engine

The first build of `parse_radial_gradient` tokenised the shape/size/position
argument into a `std::vector<std::string_view>` whose elements were pushed
from a local `std::string lower` constructed per token — each view pointed
into a temporary that died at the end of its iteration, and every later read
of a token was undefined behaviour. The symptom was not a crash but a
silently refusing parser: garbage tokens match no grammar word, so the
function returned false, the longhand kept nothing, and the box showed its
background colour — the exact "accepted but unpainted" silence finding 787
recorded, this time self-inflicted. What diagnosed it was the suite's habit
of pinning actual pixels: a parser failure and a painter failure look
identical from outside, and only the pinned value said the box had *nothing*
rather than the wrong gradient. The tokens are owned strings now.

## The finding, second part: the sampler rule that was read, not assumed

Baking a repeating gradient's tiles makes same-position stop pairs, and the
shared stop lookup resolves them to the *later* stop's colour — which is the
hard edge a tile boundary wants. The rule was read in the extracted
`color_at_stops` before the radial sampler relied on it, and the repeating
suite case pins a pixel exactly on a tile boundary (t = 0.5 lands on a red
stop after a blue one) to hold it there.

## The rule it breaks

None of the language's; and the repo-level lesson is one more angle on the
findings-787 shape: a value that parses, resolves and paints nothing is
indistinguishable from a value that paints wrong unless the pixel is pinned
— and a parser under construction can wear the same silence from a lifetime
bug of its own, which no engine test would have caught because the bug was
born and died inside this pull request.

## The fix

Phase 797, section 2: owned tokens in the parser, the shared stop lookup
extracted verbatim, and the pinned boundary pixel. Verified by `make -j2
suite SUITE=tests/suites/797-a-radial-gradient-background-paints-its-ending-shape.cpp`
— it prints `PASSED` (after the fix it failed at the circle row printing the
page's white); `make -j2 test` prints **798 engine test suites passed**.

## What it still costs

The conic branch is still accepted-but-unpainted, with the same silence, and
`parse_radial_gradient`'s grammar is narrower than CSS Images 3 §3.5's — no
`<extent>` synonyms beyond the four keywords (they are the same words), no
`calc()` in radii or positions, no double-position stops. Each refusal is a
return to false, which paints nothing: visible only to a pinned pixel.
