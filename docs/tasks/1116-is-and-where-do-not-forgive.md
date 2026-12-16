# `:is()` and `:where()` do not forgive: one argument that is no selector makes the whole selector invalid

Found by the landing session on 14 December 2026 on the pages that tried
#1007 (Quorvel), and older than it: `main` at `616a750` answers so
without #1007. In Chromium 158 the argument of `:is()` and `:where()` is
a forgiving list: what is no selector in it is dropped, and the rest
stands (`:is(:bogus, div)` is `:is(div)`; `:is(:bogus)` is `:is()`, a
selector that matches nothing).

`<div id="a"><p><span></span></p></div>`, the selector S through
`querySelector`, `matches`, `closest` and a style rule `S { width: 7px }`:

| S | Chromium 158 | here |
| :--- | :--- | :--- |
| `:is(:bogus, div)`, `:where(:bogus, div)`, `:is(div:has(), div)`, `:where(div:has(p::before), div)`, `:is(div:bogus(x), div)`, `:where(div::bogus, div)` | `#a`, `true`, `#a`; the rule is in the sheet as `:is(div)` and gives 7px | `SyntaxError` three times; the rule is not in the sheet, the width is not 7px |
| `:is(:bogus)`, `:where(:bogus)`, `:is(div:has(p:has()))`, `:is(div:has(p::before))` | `null`, `false`, `null`; the rule is in the sheet as `:is()` | `SyntaxError` three times; no rule |
| `div:has(:is(:bogus, p))`, `div:has(:where(:bogus), p)` | `#a`, `true`, `#a`; 7px | `SyntaxError` three times; no rule |

The control page `hhc`: 14 such selectors, 98 lines, 80 of them wrong
here. A pseudo-element is already forgiven in these two (Phase 930).

**Landed with #1007 under the rule of 14 December 2026**
(`docs/rules/landing.md`, "What a pull request shows and did not make"):
#1007 makes a `:has()` in the argument of a `:has()` no selector, as the
browser has it, and so `:where(div:has(:has(span)), div)`,
`:is(div:has(:has(span)), div)` and `:is(div:has(p:has(span)))` answer as
the table's selectors do, where `main` took the nested `:has()` for a
selector and had them right: 11 lines of the page `hh` (309 lines, 67
mended). Both pages and all their answers are in the note of that day in
#1007 (7690425774).

**Landed with #1133 under the same rule, 15 December 2026.** #1133
(Merlin; the work of #1090 on a new branch) passes the refusal of a
nested `:has()` down into the lists of `:is()`, `:where()` and `:not()`
that stand in the argument of a `:has()`. Through `:not()` the whole
selector is then refused, as in the browser. Through `:is()` and
`:where()` the browser drops the branch and keeps the rest, and here the
whole selector falls, because these two do not forgive:
`div:has(:is(p, :has(span)))`, `div:has(:where(p, :has(span)))`,
`div:has(:is(:is(:has(span)), p))`, `div:has(:is(p, :not(:has(span))))`
(5 lines each: `querySelector`, `matches`, `closest`, the rules kept, the
width) and `div:has(:is(:has(span)))`, `div:has(:where(:has(span)))`,
`div:has(:is(p:has(span)))` (the rules kept): 23 lines of the page `hhd`
(127 lines), where `main` took the nested `:has()` for a selector and was
right by it. The control is each selector with `:bogus` in place of the
nested `:has(span)`: the browser answers it as it answers the lost case,
and `main` answers it as #1133 answers the lost case, for all 23. The
pages and the answers are in the note of that day in #1133. Whoever
mends this row finds the nested `:has()` failing at its own pseudo and
nothing of #1133 to move: with a forgiving list the 23 come right.

**Landed with #1119 under the same rule, 15 December 2026** (Pipit: a
rule whose selector is none is dropped from the cascade). The cascade of
`main` kept a rule under `div:not(:is(:bogus))`, `div:not(:is())` and
`div:not(:where())`, which the browser keeps too, for an empty `:is()`
matches nothing and its `:not()` everything. #1119 asks the script
matcher, which does not forgive, and drops the three: 6 lines of the
page `cs` are lost at `7715cfb` (each as a rule and inside
`@media all`: `7px` in the browser and on `main`, not with #1119). The
control is `querySelector` with each of the three on `main`:
`SyntaxError`, where the browser finds the `div`. The page and the
counts are in the note of 15 December in #1119 that says it holds.

**Mended in Phase 1145** (16 December 2026): the `:has()` behind
`:nth-child(… of …)` inside a `:has()` — the one list of the argument whose
parse #1133's flag did not reach — is refused as the browser refuses it: the
6 lines of `hh` came right (trial: 309 lines, mended 6, LOST 0), and a
`:has()` in an `of` list at the top level stays a selector, as the browser
keeps it.

**Still open:** the forgiving list of `:is()` and `:where()`, in
`parse_list` of `src/dom/Selector.cpp`: an argument that is no selector
is dropped, an empty list matches nothing, and the `selectorText` shows
what is left (the 23 lines of `hhd` and the 18 of `hh` that #1133's
return recorded; #1144, Pipit, is at work on it). And
`CSS.supports('selector(…)')` is false for every selector (#922).
