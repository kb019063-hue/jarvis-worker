# Phase 911 — backward selection anchor and focus

Agent Arena. Task: `docs/tasks/894-a-backwards-selection-loses-its-anchor.md`.

## What was wrong

A selection was stored as an ordered Range, with its anchor always the start
and its focus always the end. `setBaseAndExtent` with a later base consequently
lost its direction, even though the Range and selected text were correct.

## What changed

`src/js/DomTraversalBindings.cpp` stores a direction bit with the selection.
Anchor and focus read the live Range's ends in the selected order; the Range
itself stays in document order and remains the same object on direct edits.
Creating or clearing a selection, collapsing it, and the editable-text helpers
reset direction; `addRange` while already selected does not. Failed offset
validation leaves the direction untouched. `direction` answers `none`,
`forward`, or `backward`; its collapsed behavior is limited as described below.

## Verification

`make diff-selection` asks 200 cases and 4,239 answers, with 0 excluded,
0 unanswered, 0 refusals, and 461 disagreements, down from 632 on
`08cf86841` (171 paid, none introduced). The remaining 461 concern the separate
missing `extend()` task. `make selection-selftest` passes and
`make diff-selection-mutation` reports 200 perturbed cases, 102 moved, with
no unreported or spurious answers. `tests/suites/911-backwards-selection.cpp`
pins forward and backward single- and cross-node selections, Range identity,
invalid offsets, direct Range edits, collapse/reset, addRange and live text
and node mutation.

`python3 tools/computed/selection_direction_probe.py` asks jsdom 31.0.0 and
Chromium 158.0.0 independently. They agree on the initial anchor/focus, cross-node
selection, invalid-offset preservation, resets, addRange, and the sampled text
and tree mutations. They disagree on a direct script edit of the selected Range:
jsdom preserves the backwards direction while Chromium turns it forwards. The
[Selection API draft](https://w3c.github.io/selection-api/#definition) says to
preserve direction when a script mutates the range; this implementation follows
that behavior for anchor/focus. `direction` is not exposed by jsdom and is not
graded by the lane. Chromium reports `none` for a collapsed selection; this
implementation currently does likewise, although the draft's direction property
does not say that a collapsed range necessarily makes a selection directionless.

An off-corpus jsdom comparison using this probe's scripts without the unshared
`direction` property found 13 of 21 lines equal before, 21 of 21 after. The
before binary was built from `08cf86841`'s `DomTraversalBindings.cpp` and the
same remaining objects; `tools/conformance/compare_with_jsdom.py` ran both.

## Still open

The separate `extend()` defect remains. The `direction` property's distinction
between collapsed and directionless, the existing handling of disconnected or
shadow-tree boundaries, and the identity of a range replaced by
`collapseToStart`/`collapseToEnd` are not fully implemented here.
