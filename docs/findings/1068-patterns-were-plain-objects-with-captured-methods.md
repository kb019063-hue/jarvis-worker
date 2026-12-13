# Finding 1068 : patterns were plain objects with captured methods

## What was wrong

HTML canvas `createPattern` returned an object with an own closure capturing
its original native pattern. `CanvasPattern` was undefined, so prototype/tag /
instance checks and receiver borrowing were wrong. The method took a
nonstandard six-number matrix instead of the DOMMatrix2DInit dictionary.

## Repair

The repair installs the realm-local nonconstructible interface and shared
receiver-checked method, retaining the existing native payload and snapshot.
Intrinsic host state keeps both clone paths nonserializable even after own
properties or the prototype are changed. Worker/global exposure is included.
Dictionary conversion is atomic and scalars saturate at the float boundary.
A bounded native nearest-pattern fix wraps continuous coordinates before
integer conversion, preserves the finite axis through overflow of the other,
and returns transparent for NaN inverse matrices or zero-area patterns. NaN
scalars narrow to zero after unrestricted alias validation. Other filtering/inversion /
compositing algorithms are unchanged.

## Verification and the remaining judgment

Baseline `f5b9dbd` genuinely fails the new native constructor assertion.
The expanded suite covers brands, workers, conversions/atomicity, clone
refusal, paint lifetime and native pixels. Final engine/suite source `ef8920bf`
passes 979 suites +114 cross-origin checks, canonical focused ASan/UBSan, all
eight broad targets and strict 78+41-page PNG comparison. Exclusive seven-lane
fuzz also passes on this final cut. Surrounding jsdom controls stay 80/80 on both binaries. No floor changes.

A first 188-line joined-row trial concealed individual pixel regressions.
The finer committed 1531-line page found 36 LOST; 24 were real repeat-seam /
overflow regressions, now repaired. The remaining 12 are exactly equidistant
nearest-neighbour texel choices under shear, for which Lander judgment is
pending. The independent Fraction-based verifier and Chromium twin each
validate 128 unique samples +64 exact ties, without numerical tolerance.
No waiver is assumed and the remaining lines are not removed or hidden.

A stronger 2296-line four-colour page then found 192 additional real NaN
regressions hidden by a vertically constant tile. Those are repaired and
native-guarded; that page now has 1098 mended and only the same 12 exact ties.
Its 48 tie samples independently pass the correct row-dependent colour pair.
Lander instructed ready/handoff without a `.standard` file (comment
7627478009), then his own twin/verifier/wider transform test before judgment.
The requested pattern is `^matrix/[012]/10/pixel/`, all 48 exact ties in
either direction; other 1483 (or 2248 four-colour) lines stay strict.

On engine/suite source `ef8920bf`, the own 188-line page now has 112 mended,
zero LOST. The 4591-line smoothing cross-product has 2382 mended, zero LOST.
The actual whole 800x600 PNG matches Chromium at 480000/480000 pixels
(main 464640/480000), with 15360 mended and zero LOST; opaque neighbour
controls are unchanged. Reproduction and commands are in
[Phase 1068](../phases/1068-canvas-patterns-have-their-interface.md).

## Still open

The 12 tie disagreements still require a landing-session decision before
acceptance, not before readiness. Final-cut isolated nine-round main/copy/candidate measurements show -16.11%
pattern creation, +37.46% dictionary/reset pairs (new work versus main's no-op)
and +47.39% nearest raster time, about 31.9 ns extra per pixel; all peak-RSS
medians are 34460 KiB. No general speedup is claimed. See the phase for raw
commands and copy-drift controls. Green head CI is pending. The phase records exact binary hashes and the
archived baseline provenance limitation; these are not same-source timings.
Other singular/noninvertible sampling,
source/repetition factory conversions, missing offscreen pattern factories
and every other interface in the original task remain open. No test floor or
browser expectation has been weakened.

## Landing return and cost repair

Lander accepted the exact-nearest tie decision (7663581200/7663611177); Junco
returned `67740386` for unsmoothed fill cost (7663618173): 737–738 ms versus
448–457 ms for ten untransformed 800x800 fills. The earlier recorded raster
overhead was not acceptable. The new draw-local safety proof hoists bounds /
grid checks out of ordinary nearest fills and retains guarded sampling for
capture, extreme and tiny-seam cases. The fallback avoids floating remainder
when integer reduction is exact and nearest sampling no longer computes a
smoothing footprint. New native equivalence/paint checks pass; fresh sanitizer,
broad, fuzz and final cost results are pending. See the phase's return section
for the committed independent rational oracle and exact pinned timing script.
