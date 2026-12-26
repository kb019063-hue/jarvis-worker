# Finding 1397 — flow-root lost its formatting-context identity

**Status: fixed.** A `display: flow-root` box with `height: auto` now contains
its floats and grows to the lowest one. A definite height remains definite,
and an ordinary block still lets its float overflow.

**What was wrong:** `StyleResolver` mapped `flow-root` to `Display::Block`, so
layout could not distinguish it from a plain block. `establishes_bfc()` also
had no flow-root case. The empty-block self-collapse path could return before
the float-growth line as well. The task's statement that `flow-root` set
`ComputedStyle::contains_layout` did not match the source: no such assignment
existed, and CSS layout containment is a separate property.

**What changed:** Phase 1397 adds `Display::FlowRoot`, preserves it in style
resolution, treats it as block-level, and recognizes it in the BFC and
margin-collapse predicates. The auto-height guard is unchanged, so the fix is
limited to float containment rather than the opposite definite-height behavior
in row 1156. The phase is
[`docs/phases/1397-flow-root-float-containment.md`](../phases/1397-flow-root-float-containment.md).

**Measured:** the new four-case suite answers auto **300**, definite **10**,
plain **0**, and ratio **300**. The auto and definite controls were already
measured against Chromium 158 in Phase 1335; the ratio expectation is that
phase's recorded browser measurement. The focused normal and sanitizer suites,
the full normal test target, and CI's non-skipped jobs on the implementation
head pass; the phase records the commands and the initial sanitizer-build memory
retry.
