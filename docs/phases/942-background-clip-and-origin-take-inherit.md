# Phase 942 — `background-clip` and `background-origin` take `inherit`

**Finding:** [`docs/findings/942-the-parser-refused-inherit-on-two-background-longhands.md`](../findings/942-the-parser-refused-inherit-on-two-background-longhands.md)

The parser refused `inherit` for `background-clip` and `background-origin`
(a list property, one entry per layer), so a child that said `inherit` kept
the initial value. Two reftest pairs named it: `background-clip-006` (the
child's background painted over its border) and `background-origin-008` (the
image positioned in the padding box).

Both longhands now take the parent's list when they are given `inherit`, as
`text-decoration` already does, through the resolver's `m_inherit_parent`. The
`initial` and `unset` handling is unchanged. The suite
`tests/suites/942-background-clip-and-origin-inherit-the-parents-value.cpp`
holds each `inherit` page to the same page with the parent's value written
out (every pixel identical), with `initial` as the control that must differ.

The reftest run on this branch shows both pairs fixed and 0 new disagreements.
The two lines are removed from `tests/wpt-reftests/ledger.txt` by `make
reftests-write`.
