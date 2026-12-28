# Finding 942 — the parser refused `inherit` on two background longhands

**Severity:** a visible painting defect on a child that asks for its parent's
clip or origin. The keyword was not an error: the declaration was dropped, so
the child used the initial value, and nothing in the engine said so.

**Found by:** the row-2 task's "`background-origin: inherit`" item, which
named the origin pairs that wait on it.

**The defect:** `src/css/StyleResolver.cpp`, the `background-origin` and
`background-clip` branches, read `inherit` as "refuse". `text-decoration`
reads the same keyword from `m_inherit_parent`, and the two longhands now do
too.

**Measured:**

- `background-clip-006`: now agrees with `background-clip-005-ref.html`.
- `background-origin-008`: now agrees with `background-origin-005-ref.html`.
  The row said this pair also waited on the static position of an
  absolutely positioned box. The measurement says it does not wait on it: its
  box is positioned with `position: absolute` and no offsets, and the origin
  pixels agree with the reference anyway. The static-position task is still
  open for other pairs.
- Reftest run: 0 new disagreements, 2 fixed, 166 recorded.

**Not done:** `background` as a shorthand with `inherit` is not changed here,
and nothing is measured for it.
