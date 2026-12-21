# Finding 1296 — the legacy wrapping name had its own slot

## What was wrong

Main `2b9a8acdf182137ea7c04eea8f82d01a7221969d` stored `word-wrap` and
`overflow-wrap` as different declarations, although CSS Text makes the former
a legacy alias of the latter. A parsed duplicate listed both names; script
writes, removal, validation and computed reads could disagree by spelling.

## What changed

[Phase 1296](../phases/1296-word-wrap.md) adds the legacy name to the existing
CSSOM canonical-property map. Parse, method-argument and IDL-name paths now
use `overflow-wrap`'s storage and grammar. Parsed winners keep Phase 1278's
ordering, script replacements stay in place, and custom/unrelated prefixed
names are unchanged. The renderer is untouched.

## Verification

- The dedicated suite fails at its first alias parse assertion with the base
  implementation and passes with the alias entry restored.
- `make -j2 test`: **1,152 suites plus 114 cross-origin checks**, all pass
  after merging main `0434ed303` (1,151 suites before that merge).
- `tests/computed/1296-word-wrap-alias.{html,js}`: **77 snapshots**, jsdom
  31.0.0 and Chromium 158.0.0 agree on all; **73 mended, LOST 0**, zero remaining
  differences from either reference. The phase gives replay commands.
- Existing declaration, style-API, rule, computed and collection differential
  lanes pass unchanged ledgers with zero disagreements/unanswered/refusals.
- Plain conformance and tree/XML differential checks pass. The focused
  sanitizer `asan-suite` passes too. The phase records exact counts, baseline
  evidence and two-control cost measurements.

No floor, expectation entry or README suite-count changes.

## Still open

Nothing in the [alias task](../tasks/1278-word-wrap-and-overflow-wrap-have-separate-slots.md).
Phase 1278's separate priority-order and pending-variable shorthand questions
remain open; this is not a general alias or layout change.
