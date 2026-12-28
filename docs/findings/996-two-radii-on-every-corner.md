# Finding 996 — two radii on every corner

Status: **closed**. Phase 996
(`docs/phases/996-a-two-axis-border-radius-is-kept.md`) closed cause 2 of finding 973.

## What it was

`border-radius: 50% / 25%` was dropped by every door, and inside a rule the
declaration was **deleted** — `insertRule('x { border-radius: 50% / 25% }')` gave
`x { }` — because the shorthand's expander refused any value holding a slash and the
corner's grammar was a single length. The computed value was `0px`, so a page was
told its corner was square rather than that the value was not understood.

Measured by Phase 973 at **402 graded answers**: seven questions across the four
declaration doors and two computed values.

## The number

```
before   200 cases, 4626 graded answers, 0 excluded, 602 disagreements
after    200 cases, 4626 graded answers, 0 excluded, 200 disagreements
```

The 402 are the row, to the answer: 51 + 58 + 64 + 68 + 56 + 60 + 45. The ledger
`tests/computed/values-ledger.txt` is 200 lines, rewritten by `--write` and exact on
a plain run; the mutation control moved 200 of 200 with 0 silent.

## What it leaves

One cause of finding 973 stands — the unclosed `calc(` (200 answers), where the
specification is on this engine's side, so it waits for the references or for a
written note in the corpus rather than for a change here. The ledger may only fall.
