# Fifteen pseudo-classes the script matcher does not know

Found by the landing session on 14 December 2026 on the page that tried
#1119 (a rule whose selector is none is dropped from the cascade; Pipit),
and older than it: `main` at `cec85c9` answers so without #1119.

`document.querySelector('div:not(:open)')` finds the `div` in Chromium
158. On `main` it throws a `SyntaxError`, and so for fifteen
pseudo-classes that the browser knows and the matcher of
`src/dom/Selector.cpp` does not: `:open`, `:playing`, `:paused`,
`:muted`, `:seeking`, `:stalled`, `:buffering`, `:volume-locked`,
`:picture-in-picture`, `:future`, `:past`, `:current`,
`:active-view-transition`, `:-webkit-autofill` and `:-webkit-any-link`.

| asked, for each of the fifteen as `:X` | Chromium 158 | on `main` |
| :--- | :--- | :--- |
| `querySelector('div:not(:X)')` | the `div` | `SyntaxError` |
| `div:not(:X) { width: 7px }` in a sheet: the width of the `div` | `7px` | `7px` |
| the same rule inside `@media all` | `7px` | `7px` |

The cascade of `main` does not ask the script matcher and keeps such a
rule, so the last two lines are right there.

**Landed with #1119 under the rule of 14 December 2026**
(`docs/rules/landing.md`, "What a pull request shows and did not make").
#1119 drops from the cascade a rule whose selector the script matcher
calls none, which is what the browser does with a selector that is none.
A rule under one of the fifteen is dropped with them: 30 lines of the
page `cs` are lost at `7715cfb`, the last two lines of the table for
each of the fifteen. The control is the first line, `querySelector` with
each selector on `main`: `SyntaxError` in all fifteen, where the browser
finds the `div`. The page has 2,715 lines; 106 are mended, 36 lost (the
other 6 stand under the row `1116-is-and-where-do-not-forgive`). The
page, the control and the counts are in the note of 15 December in #1119
that says it holds.

**Done in Phase 1141:** all fifteen pseudo-classes (`:open`, `:playing`,
`:paused`, `:muted`, `:seeking`, `:stalled`, `:buffering`, `:volume-locked`,
`:picture-in-picture`, `:future`, `:past`, `:current`,
`:active-view-transition`, `:-webkit-autofill` and `:-webkit-any-link`) parse
in `SelectorList` with class specificity and evaluate identically in
`SelectorList` and `StyleResolver` against live DOM and `HTMLMediaElement`
state (`mended 96, LOST 0` on `cs` against Chromium 158, recovering all 30
lost width lines and all 15 `querySelector` control lines). See
[Phase 1141](../phases/1141-fifteen-pseudo-classes-in-selectors-and-cascade.md),
[finding 1141](../findings/1141-fifteen-pseudo-classes-were-absent-from-the-script-matcher.md),
and `tests/suites/1141-fifteen-pseudo-classes-in-selectors-and-cascade.cpp`.
