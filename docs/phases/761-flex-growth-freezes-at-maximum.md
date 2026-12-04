# Phase 761: a growing flex item stops at its maximum

The row-flex positive free-space path distributed all of its space once,
without reapplying `max-width`. In a 400px line an item capped at 100px
and an uncapped sibling were 200px each, where Chromium gives 100px and
300px. The same path normalized grow factors even when their sum was below
one, and grew from the clamped hypothetical size rather than the flex base.

For row lines with positive free space, initialize target sizes from flex
bases, freeze inflexible items, distribute by grow factor, clamp against the
content-box min/max, freeze violations of the appropriate sign and repeat.
Factor sums below one can leave space unallocated. Padding, borders, margins
and gaps are taken out before sharing. A minimum greater than a maximum wins.
This does not replace the separate shrink and column algorithms.

`make reference-diff` compares the new `flex-grow-max-width` page and the
existing reference corpus against Chromium 158: 29 pages, 144 named boxes,
zero disagreements. On the old engine the first pair was 200/200 against
100/300. `make suite SUITE=tests/suites/761-flex-growth-honors-maximums.cpp`
passes 1/1; its assertions include repeated caps, factors below one, gaps,
base clamping and border-box width. `make suite SUITE=tests/suites/710-flex-grow-is-a-weight-and-flex-basis-is-a-size.cpp` passes 1/1.

Column flex sizing, shrink-side maximum violations, percentage bases, and
re-layout of descendants after sizing remain outside this change. Reference
agreement is against one browser and is not itself a specification proof.
