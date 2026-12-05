# Finding 809 — logical margin and padding aliases share computed sides

Status: **resolved**. The Phase 806 computed-style lane found margin and
padding logical longhands whose physical partners were left at their `0px`
initial values. The first implementation added the partner lookup for
`horizontal-tb`, but it did not yet measure vertical writing modes or reconcile
a simultaneously declared physical and logical spelling.

Phase 809 measured the five modern writing modes in both references. Both
references return the same value through either spelling, in both mapping
directions, with inline sides also following `direction`. They also select one
cascade winner for both spellings: source order at equal priority, with
specificity and `!important` retaining their usual precedence. The engine now
uses the same mapping and winner for CSSOM computed values. The longhand task
is closed; no layout behavior is changed.

The historical Phase 806 lane remains open for its other seven causes. The
current ledger records 95 disagreements, rather than the original 193. A
separate, adjacent failure to expand `margin-block`, `margin-inline`,
`padding-block` and `padding-inline` is tracked in
[`docs/tasks/809-logical-margin-padding-shorthands-do-not-expand.md`](../tasks/809-logical-margin-padding-shorthands-do-not-expand.md);
it is not part of this finding's longhand fix.

## Evidence

- jsdom 31.0.0 and Chromium 158.0.8127.0 agree on logical-only and
  physical-only margin/padding declarations in `horizontal-tb`, `vertical-rl`,
  `vertical-lr`, `sideways-rl` and `sideways-lr`, each with `ltr` and `rtl`.
- Both references make source-order, specificity, and importance probes return
  one winner for both the physical and logical property names. Physical
  `margin`/`padding` shorthands also conflict with the corresponding logical
  longhand by normal cascade order.
- Chromium maps the accepted legacy `lr`, `lr-tb`, `rl`, `rl-tb`, `tb` and
  `tb-rl` writing-mode values to the measured modern side mappings. jsdom
  refuses those legacy computed-style probes with a TypeError; they are not
  represented as a two-reference agreement.

[Phase 809](../phases/809-logical-margins-and-padding-map-to-physical-computed-sides.md)
records the measurement, implementation, and focused test command.
