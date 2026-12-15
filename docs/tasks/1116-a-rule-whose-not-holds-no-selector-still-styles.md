# A style rule whose `:not()` holds what is no selector is dropped from the sheet and styles the page all the same

Found by the landing session on 14 December 2026 on the pages that tried
#1007 (Quorvel), and older than it: `main` at `616a750` answers so
without #1007. In Chromium 158 such a rule is no rule: it is not in
`cssRules` and it styles nothing.

`<div id="a"><p><span></span></p></div>` and a style element with
`S { width: 7px } #d { width: 3px }`:

| S | | Chromium 158 | here |
| :--- | :--- | :--- | :--- |
| `div:not(:bogus)`, `div:not(:has())`, `div:not(:has(p::before))`, `div:not(:has(:bogus))` | `sheet.cssRules.length` | 1 | 1 |
| | `getComputedStyle(a).width` | not 7px | 7px |

So the sheet a script reads and the cascade that styles disagree: the
rule is gone from the first and applied by the second, to every `div`.
`querySelector`, `matches` and `closest` throw `SyntaxError` for these
four, as in the browser. The control page `hhc`: 4 selectors, 28 lines,
4 of them wrong here.

**Landed with #1007 under the rule of 14 December 2026**
(`docs/rules/landing.md`, "What a pull request shows and did not make"):
#1007 makes a `:has()` in the argument of a `:has()` no selector, and so
`div:not(:has(:has(span)))` is such a rule: 7px, where `main` took the
nested `:has()` for a selector, kept the rule, and had the width right
because the `div` does hold such a `p`. One line of the page `hh`. Both
pages are in the note of that day in #1007 (7690425774).

**Still open:** the cascade drops a rule whose selector the sheet
dropped. Whether the same holds for other arguments that are no
selector (in `:has()`, in `:nth-child(… of …)`) was not asked.
