# Finding 779 — the remainder was asserted, and the formula was pinned

Status: **resolved** by Phase 779
(`docs/phases/779-a-rotated-or-sheared-drawimage-samples-at-the-quality-its-footprint-asks-for.md`):
the rotation/shear drawImage filters at the quality its footprint asks for,
and the suite that asserted otherwise now asserts the new state. Two things
the phase found besides the repair.

## The finding, first part: the suite that closed half the row asserted the other half

Phase 701's suite — the one that made the *axis-aligned* transformed
`drawImage` follow the quality — carried this assertion: "rotations and
shears keep the old bilinear path", encoded as `draw('low') ===
draw('high')` for a quarter turn and a shear. The task row said the
rotation/shear path was still open, but the suite watching the area had
pinned the open gap as expected behaviour, so the gap could not have been
caught by anything that trusted the suite. This is finding 764's shape
again, one phase later: a suite written against a divergent implementation
is a characterisation of the divergence, and when the divergence is the
thing under repair, its expectations move with the repair. The assertion now
reads `!==`, and Phase 779's suite pins the actual values.

## The finding, second part: a mathematically identical refactor is not identical

The unified footprint expression `hypot(jx·inv.a, jy·inv.b)` — which reduces
to Phase 701's `|inv.a| · W / dest_w` for an axis-aligned transform — changed
701's recorded pixel answers when written in the reduced form's
association: `jx·inv.a` computes `(W/dest_w)·inv.a`, where 701 computed
`(inv.a·W)/dest_w`. Floating-point multiplication does not associate, the
two differ by an ulp, and an ulp at a box edge moves a pixel's inclusion:
701's checkerboard averages shifted by one count and its suite failed. The
phase keeps 701's original expression bit for bit for the axis-aligned case
and uses the column-length form only where 701 had no case. The lesson: in
this engine, a filter's recorded pixel answers pin not just the mathematics
but the expression's rounding — a refactor of a footprint formula must
either preserve the old association where old assertions stand, or move the
assertions with it and say so.

## The rule it breaks

None of the language's; the repo's own caution extended — hand-written
expectations were wrong where the engine was right (the task row), and
suites encode the divergences they watch (finding 764); to that this phase
adds that recorded answers also encode a formula's rounding.

## The fix

Phase 779, section 2: the gate is gone from the filter choice, the
axis-aligned expression is preserved bit for bit, 701's assertion is
rewritten, and 779's suite pins the rotated, sheared, 1:1-turned and
bounded cases. Verified by `make -j2 suite
SUITE=tests/suites/779-a-rotated-or-sheared-drawimage-samples-at-the-quality-its-footprint-asks-for.cpp`
— it prints `PASSED`, and on the tree before the change it fails at the
turned `medium` case.

## What it still costs

The over-64 footprints still clamp instead of mipping, and the shear's box
over-measures a parallelogram no axis-aligned filter covers exactly. Any
future unification of the two samplers' code (the pattern sampler and the
image sampler now take the same measure through two parallel
implementations) inherits the rounding-pinning lesson above.
