# Finding 1278 — parsing replaced the value but not its position

## What was wrong

A duplicate normal declaration kept its first collection index even though its
winning occurrence was later. Both jsdom 31.0.0 and Chromium 158.0.0 use the
winning place, including identical values and concrete shorthand expansions.
Main `b4492495ee7f87ec875dd8d818dc7a41ac3963f4` returned `width,color,height`
for `width:10px; color:red; width:30px; height:20px;`, not `color,width,height`.

## What changed

[Phase 1278](../phases/1278-duplicate-declarations-follow-the-winning-order.md)
orders completed inline and ordinary-rule parses by the already recorded
application order of surviving entries. Direct script writes, value validation
and importance's winning-value protection are unchanged. A dedicated suite
covers ten inputs at three parse doors plus priority-value/script controls.
The browser fixture retains known unresolved boundary cases for honest trials.

## Verification

- `make suite SUITE=a_parsed_duplicate_occupies_its_winning_position`: fails on
  the first duplicate assertion with the base implementation, passes with the
  fix restored. Existing priority regression suite 879 passes unchanged.
- `make -j2 test`: **1,139 suites**, plus **114 cross-origin checks**, all pass.
- Committed 68-snapshot browser fixture: base **64** differences, fixed **37**;
  **27 mended, LOST 0**. No browser exceptions were used.
- Existing declaration/style-API/rule/computed/collection differential lanes
  all pass unchanged ledgers, with zero disagreements/unanswered/refusals.
- Plain conformance and tree/XML differential checks pass. The phase records
  the precise counts and a narrow two-control parser cost measurement.

No floor, expectation entry or README suite count changes. This is a concrete
normal-declaration ordering fix, not full CSSOM parse-order convergence.

## Still open

The task row remains open for priority-list ordering (the references disagree)
and pending-variable shorthand index representation. The newly observed
`word-wrap` alias failure has
[its own task](../tasks/1278-word-wrap-and-overflow-wrap-have-separate-slots.md).
