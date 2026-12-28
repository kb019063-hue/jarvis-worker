# The layout reads `aspect-ratio`: the row's verification, and what the probes found beside it

**Phase 1335, [finding 1335](../findings/1335-a-row-s-verification-found-a-flow-root-gap-and-a-collapse-through-answer.md).**
The row "The layout never reads `aspect-ratio`: a box with a definite width
takes no height from its ratio"
([task](../tasks/1267-the-layout-never-reads-aspect-ratio.md)) — struck by
Phase [1279](../phases/1279-the-layout-reads-aspect-ratio.md), whose claim
of the same task's layout half landed in the watch that came through while
this one was being worked.

## What happened

The claim measured the task's whole measure-first list against Chromium
158.0.8127.0 before any code was written, and wrote a layout half of its own;
Phase 1279 landed its own first, struck the row, and carried the layout. The
two could not both stand in the engine, so this phase's code came out and
what the claim had that the landing did not stayed: the measurement, and the
suite.

## What changed

- **`tests/suites/1335-the-layout-reads-aspect-ratio.cpp`**: the row's page,
  twenty answers pinned on `main`'s tree — the fifteen probe boxes, the
  percentage and the shrink-to-fit pair, and the four computed
  `aspectRatio` read-backs — every one Chromium 158.0.8127.0's own,
  measured beside the file (`tools/watch/chrome.sh`) and answered by the
  engine to the tenth. The four pictures stand in the page's markup and are
  displayed `block` in their wrappers: a script-built picture is not decoded
  at measure time in either browser, and the inline line-box descent under a
  picture put the page's `y`s a few pixels apart for a reason that is not
  the ratio's. The suite is the independent record that the transfer,
  `box-sizing`, the clamps, the replaced road and the computed read-backs
  answer the browser together — it ran green on `main` before it was
  committed here.
- **`docs/tasks/1335-a-flow-root-box-does-not-contain-its-floats.md`** and
  its row in AGENTS.md, under the row it is akin to: the fault the probes
  found beside the row (below).
- The probes of the claim, kept beside this phase
  ([probe-1335](../probe-1335/)): the row's fifteen-element page, the
  suite's page, the `calc()` and float-containment probes and the controls
  that isolate what is not the ratio's.
- No engine object changed on this head — `src/` and `include/` are
  `main`'s, and the suite pins what is there.

## The measurements

- **The suite's page** (twenty answers): the browser's on `main`
  `2be59339b`, run against that binary before the fold as well as here.
- **`aspect-ratio: calc(16/9)`**: 200x112.5 on `main`, the browser's — the
  phase's own probe page had measured 200x0 on the claim's tree, where the
  calculation was not resolved; Phase 1279's resolves it, and the case
  needs no row.
- **A `flow-root` box's auto height around a 300px float**: 0 here, 300 in
  the browser; the definite-height control 10 on both sides — the finding's
  first open piece, with its row.
- **The battery**, on this head: the two shards of the one suite list, all
  1,170 pass (this suite's own run pinned twice, on `main`'s binary and
  here); the cross-origin suite, 114 checks, 0 failures.
- **Time**: nothing to measure — no engine object changed on this head.

## What is still open

- **A `flow-root` box's auto height does not grow to its floats** (0 where
  the browser answers 300): its own row, under the row it is akin to.
- **A zero-height box followed by a paragraph of margin** stands 16px down
  where the browser collapses through it and places both at the top: not
  the ratio's, recorded in the finding, left where it stands.
