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

## Independent verification and landing return

Baseline `f5b9dbd` genuinely fails the new native constructor assertion.
The expanded suite covers brands, workers, conversions/atomicity, clone
refusal, paint lifetime and native pixels. Prior-cut engine/suite source `ef8920bf`
passes 979 suites +114 cross-origin checks, canonical focused ASan/UBSan, all
eight broad targets and strict 78+41-page PNG comparison. Exclusive seven-lane
fuzz also passes on this final cut. Surrounding jsdom controls stay 80/80 on both binaries. No floor changes.

A first 188-line joined-row trial concealed individual pixel regressions.
The finer committed 1531-line page found 36 LOST; 24 were real repeat-seam /
overflow regressions, now repaired. The remaining 12 are exactly equidistant
nearest-neighbour texel choices under shear, accepted by Lander after his
independent rational-coordinate trial (7663581200). The independent Fraction-based verifier and Chromium twin each
validate 128 unique samples +64 exact ties, without numerical tolerance.
No waiver is assumed and the remaining lines are not removed or hidden.

A stronger 2296-line four-colour page then found 192 additional real NaN
regressions hidden by a vertically constant tile. Those are repaired and
native-guarded; that page now has 1098 mended and only the same 12 exact ties.
Its 48 tie samples independently pass the correct row-dependent colour pair.
Lander first instructed ready/handoff without a `.standard` file, then
independently checked the twin/verifier and wider transforms and accepted the
tie pattern (7663581200/7663611177).
The requested pattern is `^matrix/[012]/10/pixel/`, all 48 exact ties in
either direction; other 1483 (or 2248 four-colour) lines stay strict.

On engine/suite source `ef8920bf`, the own 188-line page now has 112 mended,
zero LOST. The 4591-line smoothing cross-product has 2382 mended, zero LOST.
The actual whole 800x600 PNG matches Chromium at 480000/480000 pixels
(main 464640/480000), with 15360 mended and zero LOST; opaque neighbour
controls are unchanged. Reproduction and commands are in
[Phase 1068](../phases/1068-canvas-patterns-have-their-interface.md).

## Still open

The exact ties are accepted; the returned nearest-fill timing is repaired below.
Prior-cut isolated nine-round main/copy/candidate measurements show -16.11%
pattern creation, +37.46% dictionary/reset pairs (new work versus main's no-op)
and +47.39% nearest raster time, about 31.9 ns extra per pixel; all peak-RSS
medians are 34460 KiB. No general speedup is claimed. See the phase for raw
commands and copy-drift controls. Those are historical costs, rejected for raster time, not current acceptance.
The phase records the old baseline-provenance limitation and the exact new
baseline and repaired-cut timings separately.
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
smoothing footprint. Pushed source/suite `7dd38fa46` freshly passes canonical
focused ASan/UBSan,979suites+114cross-origin,all8broad,strict119PNGpages,
jsdom80/80both,old canvas/restore/gradient/clone controls and exclusive7lane
fuzz,0findings. The broad oracle verifies4864unique+3072exact ties legal;
all4865non-set-apart lines have0LOST/1854mended. The own matrix/quad pages
have0LOST on1483/2248strict lines,48legal ties each; smoothing2382mended/0LOST;
actualPNG480000/480000,0LOST.

Exact `89bd0c6` main, pinned CPU0,9rounds with identical-copy control: the
800px nearest identity/scale/shear/tile64 medians are main293/354/350/317ms,
copy292/392/364/318ms, candidate286/344/339/262ms. Smaller rows are in the
phase, including positive differences and substantial timing dispersion;
no difference exceeds the observed baseline/control variability. A separate
same-other-objects control replacing only the returned sampling translation
unit has old587→repaired279ms for800px identity, smoothed671→651ms.
Bounded creation/matrix/raster controls have -14.51%/+33.88%/-9.29% medians
(matrix conversion is real new work); all peak-RSS medians34744KiB. No
general speedup is claimed. Full hashes, raw-log names, committed oracle and
exact timing harness commands are in the phase. Head CI and the landing
session's independent retest follow the final docs push.
