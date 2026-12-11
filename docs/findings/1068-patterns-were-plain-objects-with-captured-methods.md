# Finding 1068 (WIP): patterns were plain objects with captured methods

## What was wrong

HTML canvas `createPattern` returned an object with an own closure capturing
its original native pattern. `CanvasPattern` was undefined, so prototype/tag /
instance checks and receiver borrowing were wrong. The method took a
nonstandard six-number matrix instead of the DOMMatrix2DInit dictionary.

## Repair

The draft installs the realm-local nonconstructible interface and shared
receiver-checked method, retaining the existing native payload and snapshot.
Intrinsic host state keeps both clone paths nonserializable even after own
properties or the prototype are changed. Worker/global exposure is included.
Dictionary conversion is atomic and scalars saturate at the float boundary.
A bounded native nearest-pattern fix wraps continuous coordinates before
integer conversion, preserves the finite axis through overflow of the other,
and returns transparent for NaN inverse matrices. Other filtering/inversion /
compositing algorithms are unchanged.

## Verification and the remaining judgment

Baseline `f5b9dbd` genuinely fails the new native constructor assertion.
The expanded suite covers brands, workers, conversions/atomicity, clone
refusal, paint lifetime and native pixels. Earlier source passed 979 suites +
114 cross-origin checks; final-tree broad validation is still being recorded.

A first 188-line joined-row trial concealed individual pixel regressions.
The finer committed 1531-line page found 36 LOST; 24 were real repeat-seam /
overflow regressions, now repaired. The remaining 12 are exactly equidistant
nearest-neighbour texel choices under shear, for which Lander judgment is
pending. The independent Fraction-based verifier and Chromium twin each
validate 128 unique samples +64 exact ties, without numerical tolerance.
No waiver is assumed and the remaining lines are not removed or hidden.

On engine/suite source `ad034414`, the own 188-line page now has 110 mended,
zero LOST. The 4591-line smoothing cross-product has 2094 mended, zero LOST.
The actual whole 800x600 PNG matches Chromium at 480000/480000 pixels
(main 464640/480000), with 15360 mended and zero LOST; opaque neighbour
controls are unchanged. Reproduction and commands are in
[Phase 1068](../phases/1068-canvas-patterns-have-their-interface.md).

## Still open

The 12 tie disagreements still require a landing-session decision before
readiness. Final sanitizer, broad gates, strict surrounding PNGs, fuzz and
isolated costs remain to be recorded. Singular/noninvertible sampling,
source/repetition factory conversions, missing offscreen pattern factories
and every other interface in the original task remain open. No test floor or
browser expectation has been weakened.
