# Phase 838 — computed text-decoration omits initial components

Phase 806 found seven `text-decoration` answers that both Chromium 158 and
jsdom 31 reject. This engine answered `none solid rgb(0, 0, 0)` for `none`,
and appended `solid` and the resolved current color to `line-through`. The
longhands still have initial values; removing them from the shorthand does
not mean that the longhands are absent.

## Measurement and change

Both references answer `underline` for `underline solid currentcolor`, but
`underline rgb(255, 0, 0)` for `underline red; color:red`. Comparing the
*resolved* decoration color against the text color would wrongly omit the
explicit red. Explicitly inherited `currentcolor` also resolves against the
child's color and is omitted from the shorthand; inherited explicit blue is
included. The serializer now follows the winning declaration and explicit
inheritance to retain that distinction. It omits `none` line, `auto` thickness,
`solid` style and semantic `currentcolor`, returning `none` if all are omitted.
Other parts serialize in line, thickness, style, color order. Both references
answer `underline 2px wavy rgb(255, 0, 0)` for `underline wavy 2px red`.

Thickness was needed to represent the shorthand without dropping a real
component. The inline and computed expansion now reset all four longhands,
including thickness to `auto`, and share parsing and line-keyword ordering.
This also heals three declaration-API length answers, the issue described in
[the Phase 814 thickness task](../tasks/814-text-decoration-misses-its-thickness.md);
that separate task remains open for its own full review. This change does not
implement general custom-property substitution or alter decoration painting.
Unknown shorthand values still produce an unanswered computed longhand rather
than being treated as initial. The existing CSS-wide `revert` handling is not a
complete cascade rollback and is not changed here.

## Checks

* `make suite SUITE=tests/suites/838-text-decoration-computes-its-shortest-shorthand.cpp`
  reproduces the initial failure and passes after the fix. It covers semantic
  currentcolor, an explicit same-as-text color, inheritance, stylesheet cascade,
  reset, line order, thickness, and the original combinations.
* `make diff-computed` grades 2,646 answers in 200 cases, with 36 excluded;
  disagreements went from 83 to 76, exactly the seven shorthand entries, with
  zero unanswered and refusals. After merging Phase 848 from main, the same
  seven removals take its 74 disagreements to 67. After merging Phases 817
  and 837 from main, the exact ledger is 47, down from 54 on that main.
  `make diff-computed-mutation` detected every changed answer in 173 perturbed cases.
* `make diff-style-api` grades 4,340 answers, 73 excluded; disagreements went
  from 69 to 66, exactly three stale length entries, with no regressions. After
  merging Phase 837 from main, the exact ledger is 25, down from 28.
  `make diff-style-api-mutation` detected every changed answer in 200 cases.
* The declaration-list lane added on main in Phase 847 has 5,937 graded
  answers, 188 excluded. The merge reported exactly 16 stale length entries,
  all for `text-decoration: underline dotted red`; its ledger went from 498
  to 482, with no new disagreement, unanswered answer or refusal.
* An outside-corpus comparison via `tools/conformance/compare_with_jsdom.py`
  gave 6/6 matching lines across stylesheet overrides, initial values, explicit
  color, thickness and inherited currentcolor. Chromium and jsdom were also
  probed directly for these and the shorthand combinations above.
