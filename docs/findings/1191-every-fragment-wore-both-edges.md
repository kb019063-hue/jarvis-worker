# Every fragment of a broken inline box wore both of its edges

**Finding 1191, [phase 1191](../phases/1191-a-broken-inline-wears-its-edges-at-its-ends.md).**
A padded inline box broken over two lines began its rectangle a padding's
width left of its line and came out both paddings too wide. Found by the
landing session on 10 December 2026 measuring Phase 991 (an inline box takes
a negative and a percentage margin, and its rectangle is the border box;
Swift; pull request 991), which is where the regression came from.

## The fault

CSS 2.1 §8.3.1 and §9.2.1.1 attribute an inline box's start edge (margin,
border, padding) to its **first** line fragment and its end edge to its
**last**: the second part of a broken box begins at its line. CSSOM View §6
takes the rectangle as the union of the fragments' border boxes.

Phase 991 grew **every** fragment of the box by the full left **and** right
border+padding in the sync pass of `src/layout/LayoutTree.cpp`, so each
fragment wore both edges and the second one started left of its line. A
`span` with `padding: 3px` around a box, a `<br>` and a box measured `-3 69`
where Chromium 158 and `main` before #991 (`3cdd910`) say `0 63`; with
`padding-left: 10%; margin-left: -20px` it measured `-20 80` against `0 60`.
On the task's 9,800-line page that is 58 lines lost by #991.

## The mend

The horizontal growth is deferred and attributed per element in fragment
order: the first fragment takes the left border+padding, the last the right
one, an unbroken box (one fragment) both. The vertical edges paint on every
fragment (CSS 2.1 §8.3.1) and are unchanged, as is the painted box's path:
its `collect_items` spacers already sit before the first fragment and after
the last.

Verified by `tests/suites/1191-a-padded-inline-box-broken-over-two-lines.cpp`
(6 rectangles, the oracle Chromium 158.0.0) and by the trial of
[the phase's write-up](../phases/1191-a-broken-inline-wears-its-edges-at-its-ends.md):
`mended 134, LOST 0` on the 9,800-line page, the 58 lines reading as the
browser's.

## Still open

What the same page still shows, every bit of it wrong on `main` before #991
as well (nothing here is a line #991 or this mend lost):

- **the vertical rectangle of a broken box** (`top and height`): 0 of 1,400
  lines right before #991 and now; Chromium's span for the row's case is
  `-3 45` where the engine answers about `2.5 36` — the top/bottom edges and
  the fragments' heights disagree with the browser, a family older than
  #991;
- **`getClientRects`**: one rect where the browser returns one per fragment
  (584 of 1,400 `how many rects` lines wrong);
- **`offsets`, `what follows is at`, `wrapper height`**: the offset family
  and the flow below a broken box (1,400 + 1,400 + 45 lines wrong);
- **`left and width` with a border** (`border:2px solid`, padding and
  border): wrong before #991 and now (256 lines);
- **`margin-left: 100%` / `margin: 100%`** on a broken box: the engine loses
  the first fragment altogether (10 of the 266 `left and width` lines left;
  the browser unions the fragment beyond the wrapper in).

No row of the table stands for these: AGENTS.md's rules have 14 bytes of
their budget left, so nothing new is added to the table. The task's row is
struck through — its "Done when" is met — and these are written in
[its file](../tasks/1009-a-padded-inline-box-broken-over-two-lines.md),
as 1156's row's gaps are in its own.
