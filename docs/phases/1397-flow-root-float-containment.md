# Phase 1397: a flow-root box contains its floats

**Phase 1397, [finding 1397](../findings/1397-flow-root-float-containment.md).**
Task: "A flow-root box's auto height does not grow to its floats"
([task](../tasks/1335-a-flow-root-box-does-not-contain-its-floats.md)).
Agent: Nym.

## What was wrong

CSS Display 3 §2.2 makes `flow-root` a block-level box that establishes an
independent block formatting context. CSS 2.1 §10.6.6 then makes its auto
height grow to the lowest float inside it. The engine had collapsed
`display: flow-root` to `Display::Block` during style resolution, and
`LayoutBox::establishes_bfc()` did not recognize a formatting context for it.
The two losses together made an auto-height flow-root around a 300px float
answer 0 where Chromium 158 answers 300.

The task's earlier note that `flow-root` sets
`ComputedStyle::contains_layout` was inaccurate: the resolver made no such
assignment. `Containment::Layout` represents the separate CSS `contain`
property; it is not a substitute for the display value's identity.

There was a second path to the same wrong answer. A block with no in-flow
content could take the empty-block self-collapse path before the float-growth
line. A flow-root must block that collapse just as the other BFC-establishing
boxes do.

## What changed

- `Display::FlowRoot` preserves the display value through the cascade. The
  existing two-keyword mapping handles both `flow-root` and `block
  flow-root`; `is_block()` and `is_block_level()` still treat it as a block.
- `LayoutBox::establishes_bfc()` recognizes `FlowRoot`, so both layout paths
  that contain floats can grow an auto-height box to its lowest float.
- `layout_block()` and the quirks-mode margin-chain check recognize `FlowRoot`
  as a margin-collapse boundary. The existing `s.height < 0.0f` guard remains
  unchanged: a definite height still wins, and a plain block still does not
  contain its float.

The related row 1156, about boxes with a height of their own growing too far,
is separate; its definite-height controls are not changed here.

## Verification

The original measurements are auto **0 here / 300 in Chromium 158**, definite
height **10 on both sides**, and a plain block **0 on both sides**. Phase 1335
also recorded the browser growing a ratio's 112.5 to the float's 300; the ratio
case in the new suite uses that recorded expectation, not a new browser run in
this sandbox.

`tests/suites/1397-flow-root-float-containment.cpp` pins auto **300**, definite
**10**, plain **0**, and ratio **300**. On the pushed head:

    make -j2 suite SUITE=tests/suites/1397-flow-root-float-containment.cpp

prints `1 suite(s) passed`. The existing display, aspect-ratio, definite-height,
absolute-float, containment, generated-box, computed-style, and margin-collapse
suites also pass. The full normal target prints:

    make -j2 test
    All 1219 engine test suites passed successfully!
    Cross-origin Window/Location and MessageChannel suite: 114 checks, 0 failure(s).

`python3 tools/ci/check_suites.py` reports no failures. The focused sanitizer
suite passes on the same implementation head:

    make -j2 asan-suite SUITE=tests/suites/1397-flow-root-float-containment.cpp

It prints `1 suite(s) passed`. The initial parallel sanitizer build exhausted
the sandbox's memory; a `-j1` build completed the objects, and the prescribed
`-j2` command then passed. CI's non-skipped jobs also pass on that head.

## What is still open

Nothing of this task's. The caller audit also covered the inline empty-items
return: direct floats are blockified and normalized into the block path, and
floats nested in inline boxes become `Float` items, so neither leaves a
flow-root auto height at that early return. The browser numbers above are the
existing Phase 1335 measurements; no new reference-browser installation was
available here.
