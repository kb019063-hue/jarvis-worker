# Finding 764 — the suites had encoded the divergence they watched

Status: **resolved** by Phase 764
(`docs/phases/764-a-patterns-tile-follows-the-ctm.md`): the tile follows the
CTM, and the suites that had encoded the device-space placement now assert
the spec's semantics. No engine defect beyond the placement itself (finding
752's) was found; what this phase found is how the divergence had become the
tests' own truth, and the two suite-shape traps that come with watching a
filter at all.

## The finding

Phase 752's suite asserted that a fill under `scale(4, 4)` tiles *exactly*
— "the fill under scale(4, 4) tiles exactly as the identity one does" — and
Phase 382's part 5, rewritten when 752 landed, asserted that smoothing
settings agree on a magnified fill. Both encoded the device-space placement
as if it were the specification: the divergence the task row had recorded as
open had already become the expected output of the tests that watched the
area, so the tests could not have caught it, and fixing the placement meant
moving 752's own CTM cases into 764's suite rather than updating two numbers.
A suite written against a divergent implementation is a characterisation of
the divergence; when the divergence is the thing under repair, its
expectations move with the repair.

Two traps came with it, both of which bit while writing 764's suite:

- **Centres on corners make every filter agree.** At `scale(0.5, 0.5)` the
  device centre lands on a tile *corner* — tile (2x + 1, 2y + 1) — where the
  bilinear tent and the 2x2 box weigh the same four pixels equally: a
  balanced checkerboard answers 128 under both, so a quality-selection suite
  built on that tile at that scale cannot tell a box filter from its
  absence. Phase 752's section 3 was first drafted in exactly that shape.
  The split needs a sample point off the corner: a quarter-pixel phase
  (`translate(0.25, 0)` before the scale) puts the centre at tile
  (2x + 0.5, 2y + 1), where the box answers the white pixel's area, 64, and
  the tent answers 128.
- **Partial coverage hides the filter.** A transformed fill rect must cover
  the canvas whole: under `scale(0.5, 0.5)` a rect of (0, 0, 8, 8) covers
  four device pixels, and under the quarter turn (0, 1, −1, 0) a rect of
  (0, 0, 8, 8) covers none of the canvas at all. A partially covered pixel
  blends with the background and no longer shows the filter's answer — the
  readback then reports the blend, and the suite fails in a way that looks
  like a sampler bug. 764's suite takes a rect argument and covers the
  canvas whole every time.

## The rule it breaks

None of the language's; the specification's only in the sense that a test
built on a divergence cannot see the divergence. The repo's own caution —
hand-written expectations in this area were wrong where the engine was right
(Phase 752's task row) — has a complement: the engine's own old behaviour is
not the expectation either when the row names the divergence as open.

## The fix

Phase 764, sections 2–3: the placement is the composite, the CTM cases moved
from 752's suite to 764's, 382's part 5 asserts the settings differ at the
tile edge, and the suite's fills cover the canvas whole with the quality
split sampled off the corner. Verified by `make -j2 suite
SUITE=tests/suites/764-a-patterns-tile-follows-the-ctm.cpp` — it prints
`PASSED`, and on the tree before the change it fails at
`magnified_low == expected_magnified`, printing the device-space tiling the
old suites had encoded.

## What it still costs

The 139 named-and-unread reftest pairs (task row 2) may hold more
divergence-encoded expectations of the same kind; they are read one fix at a
time. And any future filter-selection work — Phase 701's rotation and shear
remainders — inherits the two traps above: sample off the corner, cover the
canvas whole.
