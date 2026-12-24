# Finding 1373 — scrollIntoView shared the no-op placeholders

## What was wrong

The offset setters worked, but `Element.scrollIntoView` was still a zero-arity
no-op. A page asking an offscreen descendant to reveal itself moved no port.
This was open in ROADMAP row 19, scrolling and positioning.

## What changed

[Phase 1373](../phases/1373-scroll-into-view.md) aligns the target through
ancestor scrollports, inside out, using the existing limits and storage.
Boolean/default and dictionary options select block/inline alignment and the
nearest/all container walk. Scroll margins, scroll padding, zoom, viewport,
shadow hosts and viewport-fixed ancestry are covered.

The current Promise-returning interface resolves with `{interrupted:false}`;
options conversion rejects errors. Smooth work is deferred until a task, but
is still one jump, not an interpolated animation. Other scrolling APIs are
unchanged.

## Verification

- Committed independent **570-snapshot** Chromium fixture: main **434**
  differences, fixed **22**, **412 mended, LOST 0**.
- Separate **two-question transformed-geometry control**: main1/fixed2
  differences, **LOST1**, exposing the same wrong bounding rectangle already
  present on main. The person classified this as an existing fault exposed
  through another door, relayed by Junco in the PR; it may land with a
  lander-written row. This is not a zero-loss-overall claim.
- Dedicated **548-snapshot** suite plus Promise/conversion/event controls:
  fails with the base binding, passes with the implementation restored.
- All **1,203 engine suites + 114 cross-origin checks** pass.
- Plain conformance and tree/XML differentials pass; all five CSS/collection
  lanes agree with unchanged ledgers. Phase has commands and exact counts.
- Two-control cost probe records the intentional extra work replacing a no-op.

Own isolated ASan/UBSan suite passes. Full sanitizer/deep/fuzz is the landing
lot's CI. No floor, expected ledger or README suite-count edit.

## Still open

[Follow-up task](../tasks/1373-scroll-into-view-boundaries.md): transformed
geometry (22 retained differences), smooth interpolation/interruption,
negative/logical scroll ranges, scroll snap and cross-document frame traversal.
The shared geometry model and other scrolling claims are not rewritten here.
