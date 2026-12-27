# The strut's descent under a picture on the baseline was lost

**Finding 1386.** The line box of a plain inline picture on the baseline was its own
height: the strut's descent below the baseline was not counted. In Chromium 158 it is.

The reason is in `fragment_baseline`. A replaced inline box that
`replaced_inline_needs_baseline` does not select returned `std::nullopt`, so
`finish_line` took only the picture's height into `max_h`, and the strut's descent
was not counted below the baseline. An `<img>` and an `<iframe>` in a line of text both
showed it: a 20px picture in a `16px/20px` line is 20px high here and 25px in Chromium.

The rule is CSS 2.1 §10.8.1: an inline replaced box is aligned by its bottom margin
edge with the baseline, so it has no descent of its own and the strut's descent stays
under it. The fix treats a non-block-level `ImageNode` on the baseline like an
inline-block with no line of its own (its height goes into the ascent).

Two things were not what the earlier suite said. `tests/suites/1197-…` had an iframe
in a block expected at `fit=>300x200`, the height without the descent; Chromium 158
gives 204 (checked with the same expression, every other row of that suite matching).
The suite is corrected to 204, and the row is recorded in Phase 1386. The same probe
also shows that `middle` and `text-bottom` differ from Chromium by half a pixel, and a
`text-bottom` picture taller than its text by one pixel. Those are open and are in
`docs/tasks/1386-…md`.
