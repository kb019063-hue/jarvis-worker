# `:is()` and `:where()` do not forgive: one argument that is no selector makes the whole selector invalid

**Done in Phase 1144** ([phase](../phases/1144-is-and-where-forgive.md), [finding](../findings/1144-is-and-where-forgave-nothing-and-serialized-raw.md)): `SelectorParser::parse_forgiving_list()` and `split_forgiving_item()` now parse `:is()` and `:where()` as `<forgiving-selector-list>`, dropping invalid, empty, nested-`:has()`, or pseudo-element arguments (`Compound::has_pseudo_element` across all `::...` and legacy `:before`/`:after`/`:first-line`/`:first-letter`, while keeping `:not()`, `:has()`, `:host()`, and `:host-context()` strict) and keeping valid empty lists that match nothing (`div:not(:is(:bogus))` matches `div`); `in_has` now propagates into `:nth-[last-]child(… of …)`; `CssParser::parse_simple_selector()` tracks `()`/`[]`/`{}`/escape/bad-string balance, comment boundaries, and empty `:is()`/`:where()`; and `serialize_selector_attribute_values()` canonicalizes surviving branches in `selectorText` with `@namespace` context. On Chromium `158` trials: `hhc` (`155` lines / `23` cases) drops from `97` differing lines to **`0`** (`mended 97, LOST 0`), `hhd` (`127` lines / `19` cases) drops from `78` differing lines to **`0`** (`mended 78, LOST 0`), `hh` (`309` lines / `45` cases) drops from `74` to `18` (`mended 56, LOST 0`, including `:nth-child(… of :has(…))`), `cs` (`2715` lines) drops from `811` to `711` (`mended 100, LOST 0`), and `make diff-selectors` passes `5542 / 5542` with `0` cascade drift.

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

**Still open:** nothing from this row (forgiving `:is()` and `:where()` lists, empty-list matching and specificity, `selectorText` serialization, and `:nth-[last-]child(… of …)` nested-`:has()` refusal are done in Phase 1144). `CSS.supports('selector(…)')` is row [922](922-the-supports-property-list-is-kept-by-hand.md)'s surface.
