# Finding 798 — the clamp ate the sentinel, and the engine out-derived the spread

Status: **resolved** by Phase 798
(`docs/phases/798-a-conic-gradient-background-paints-its-sweep.md`): conic
backgrounds paint, the sentinel survives, and the suite carries the engine's
arithmetic. Two things the phase found while writing it.

## The finding, first part: a clamp that ate the sentinel

The unpinned-stop convention this engine's gradient parsers share is a
negative position meaning "no position" — Phase 662's fixup spreads negatives
evenly between their pinned neighbours. The conic parser's first draft
clamped *every* out-of-range position into [0, 1] before the fixup ran,
including the −1 sentinels: every unpinned stop became 0, the fixup saw a
pinned-degenerate list, and `red, green, blue` painted green at zero and
blue at the end — a silent wrong answer, caught only because the suite pins
pixels (the "painted nothing" and "painted wrong" failure modes are
indistinguishable from outside, finding 797's point, and the pinned pixel is
the only instrument that separates them). The clamp now touches only the
positions past the ending angle, which is the reading css-images-4's finite
conic line gives; the start-side negatives keep their sentinel.

## The finding, second part: the engine out-derived the spread

The suite's first draft asserted that unpinned stops divide the line in
thirds — `red, green, blue` at 0, ⅓, ⅔. The engine painted green at *half*
the line, which is what CSS Images 3 §3.4.3 actually says: unpinned stops
spread **between their pinned neighbours**, and with none pinned the list is
0, ½, 1. The hand-derived expectation was wrong where the engine was right —
the task row's standing caution, vindicated a fourth time (Phase 752's two,
the sweep phase's one, now this), and the mend was to the suite, carrying
the spec's arithmetic in its comment.

## The rule it breaks

None of the language's. The repo-level lessons are the row's caution — count
what the specification says before asserting what it must mean — and one
mechanical corollary: a sentinel value (-1) is a contract with every later
pass over the list, and a clamp is such a pass.

## The fix

Phase 798, section 2: the clamp spares the sentinel, and the suite pins the
engine's spread with the spec's arithmetic in its comment. Verified by
`make -j2 suite
SUITE=tests/suites/798-a-conic-gradient-background-paints-its-sweep.cpp` —
it prints `PASSED`; on the tree before the change it fails at the first
sweep pixel, and the mid-write sentinel bug was caught by the same suite
failing at (0, 255) where the ramp should have begun.

## What it still costs

The grammar is narrower than css-images-4's — no `calc()` in angles or
positions, no double-position stops, no color hints — and every refusal is
return-false, which now makes the declaration invalid rather than painting
nothing: visible, but only as a lost background. `background-attachment`,
multiple layers, the shorthand's position/size pairs and the border-box
painting area remain row 52's.
