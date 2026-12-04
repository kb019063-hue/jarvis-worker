# Finding 761: flex growth passed the maximum

The row-flex growth pass shared positive free space once and wrote the result
without a post-growth maximum clamp. It now freezes maximum violations and
redistributes to the remaining unfrozen items, respecting partial grow sums.

`make reference-diff` measures 29 pages and 151 boxes against Chromium 158,
with zero differences; the new page previously gave 200/200 where the browser
gave 100/300. `make suite SUITE=tests/suites/761-flex-growth-honors-maximums.cpp`
passes 1/1. This covers row growth, not column flex, shrink or descendant
re-layout. A single reference browser is not a standards oracle.
