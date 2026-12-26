# A flow-root box's auto height does not grow to its floats

**Done in Phase 1397** ([phase](../phases/1397-flow-root-float-containment.md),
[finding](../findings/1397-flow-root-float-containment.md)).

Found by Phase 1335 while probing what a ratio's height is the box's own
against
([finding](../findings/1335-the-layout-sized-a-ratio-box-as-if-the-property-were-not-there.md)):
`display: flow-root` around a 300px float is **0px** high here, where
Chromium 158.0.8127.0 answers **300** — the box contains its floats and its
auto height grows to the lowest one (CSS 2.1 §10.6.6, CSS Display 3 §2.2's
`flow-root`), and this engine's auto height answers the content only. The
definite-height control agrees on both sides: `display: flow-root;
height: 10px` around the same float is 10 high here and in the browser. A
plain block with the same float child is 0 high on both sides — a float
does not grow a non-BFC parent — so it is `flow-root`'s containment that is
missing, and
`LayoutBox::establishes_bfc()` (`src/layout/FloatTableLayout.cpp`) is where
the road looks: it names floats, out-of-flow boxes, non-visible `overflow`,
flex and grid containers, table boxes and cells, inline-blocks and flex
items, and did not recognize `flow-root`. The parser had also collapsed
`flow-root` to `Display::Block`, so layout could not recover that identity.
The probe is kept beside Phase 1335
([probe-1335](../probe-1335/flow-root-auto.html), with
`flow-root-definite.html` the control).

The same gap is why a ratio's flow-root box holding a float could not be
pinned on that phase's page: the browser grows the ratio's 112.5 to the
float's 300, here the ratio's answer stands alone at 112.5.

**Done:** Phase 1397 preserves `flow-root` as `Display::FlowRoot`, makes it
establish a BFC, and stops the empty-block self-collapse path from bypassing
float growth. The earlier note that it set `ComputedStyle::contains_layout`
was inaccurate; CSS layout containment is separate. The row this one is akin
to ([task 1156](1156-a-box-with-a-height-of-its-own-grows-to-its-lowest-float.md))
is about the opposite over-answer, and its definite-height controls remain
unchanged. Nothing of this task's is still open.

## Files

`include/litebird/css/StyleResolver.hpp`, `src/css/StyleResolver.cpp`,
`src/layout/FloatTableLayout.cpp` (`establishes_bfc`),
`src/layout/LayoutBox.cpp`, and
`tests/suites/1397-flow-root-float-containment.cpp`.

## Described in

Phase 1397 ([phase](../phases/1397-flow-root-float-containment.md),
[finding](../findings/1397-flow-root-float-containment.md)); CSS Display 3 §2.2 (`flow-root` establishes an independent formatting
context); CSS 2.1 §10.6.6 (the auto height of a block formatting context
grows to the lowest float); Chromium 158.0.8127.0 through
`tools/watch/chrome.sh`.
