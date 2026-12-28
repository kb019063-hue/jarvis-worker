# A row's verification found a flow-root gap and a collapse-through answer

**Finding 1335.** The claim of row 153
([task](../tasks/1267-the-layout-never-reads-aspect-ratio.md)) raced with
Phase [1279](../phases/1279-the-layout-reads-aspect-ratio.md), which claimed
the same task's layout half in the watch that landed while the claim was
being worked, landed first, and struck the row. This phase's probes were
measured against Chromium 158.0.8127.0 before either landed, and the whole
table answers the browser on `main` `2be59339b` — Phase 1279's tree — to the
tenth of a pixel, on all twenty of the row's page's answers, sizes, `y`s and
computed `aspectRatio` read-backs
([probe-1335](../probe-1335/suite.html), pinned by
`tests/suites/1335-the-layout-reads-aspect-ratio.cpp`). The suite holds the
cases the task asked for that no probe of the trial named besides: the
definite height's transfer to the auto width (`height: 90px; aspect-ratio:
16/9` is 160 wide, not the containing block's 800), the fill of a containing
block over the ratio (800 by 450), `auto 16/9` and `auto` alone, the
border-box ratio with padding and border inside it (200x112.5, where a
content-box reading gives 200x30), a percentage width against a shrink-to-fit
parent (400x200) and the cyclic one (0x0), and the picture of 120 by 60 with
the property's `4/1` (120x30), `auto 4/1` (120x60) and `width: 200px` (200x50).
`aspect-ratio: calc(16/9)` is the browser's 200x112.5 on `main` too —
Phase 1279 resolves the calculation the read-back folds.

Two things the same probes found, and did not do:

- **A `flow-root` box's auto height does not grow to its floats** —
  `display: flow-root` around a 300px float is 0 high where the browser
  answers 300, with a definite-height control both sides keep at 10. A
  ratio's flow-root box holding a float is why that gap had to be found
  here: the browser grows the ratio's 112.5 to the float's 300, and this
  engine answers 112.5 for the same reason. It has a row of its own
  ([task 1335](../tasks/1335-a-flow-root-box-does-not-contain-its-floats.md)),
  under the row it is akin to.
- **A zero-height box followed by a paragraph of margin** is placed 16px
  down where the browser collapses the paragraph's top margin with the empty
  box's and places both at the wrapper's top. `aspect-ratio: auto` has no
  part in it — the same page without the property answers the same — and
  margin collapse through a self-collapsing box is another row's work, left
  where it stands ([probe-1335](../probe-1335/collapse-through.html)).
