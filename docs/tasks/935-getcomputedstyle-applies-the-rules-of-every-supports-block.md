# `getComputedStyle` applies the rules of every `@supports` block, whatever its condition

Measured on 8 December 2026 by the landing session against Chromium 158,
`main` at `3b6e1d5`. Twelve paragraphs, each with one rule in an `@supports`
block of its own. What is painted follows the condition; what
`getComputedStyle` reads does not.

| the block | painted here | `getComputedStyle(p).color` here | Chromium |
| :--- | :--- | :--- | :--- |
| `@supports (display: grid) { #s1 { color: rgb(1, 1, 1) } }` | `rgb(1, 1, 1)` | `rgb(1, 1, 1)` | `rgb(1, 1, 1)` |
| `@supports (display: nonsense) { #s2 { color: rgb(2, 2, 2) } }` | the default | `rgb(2, 2, 2)` | `rgb(0, 0, 0)` |
| `@supports selector(:nonsense) { #s5 { color: rgb(5, 5, 5) } }` | the default | `rgb(5, 5, 5)` | `rgb(0, 0, 0)` |
| `@supports (display: grid) and (not (display: inline-grid)) { #s6 { … } }` | the default | `rgb(6, 6, 6)` | `rgb(0, 0, 0)` |

All twelve are read as applied. And `document.styleSheets[0].cssRules[k]`
of such a block has no `conditionText` (`undefined`; the condition's text in
Chromium).

Beside it, and not counted against this engine: a paragraph whose block is
`@supports (anchor-name: --a)` or `font-tech(color-COLRv1)` is not painted
in the block's colour here and is in Chromium, which has those features.
That is the right answer for an engine that does not have them.

**Done in Phase 1007** ([phase](../phases/1007-getcomputedstyle-asks-the-supports-condition.md),
[finding](../findings/1007-what-the-two-cascades-asked.md)): the cascade
behind `getComputedStyle` asks the condition through the same evaluator the
paint cascade asks it, and a `@supports` block is a `CSSSupportsRule` of the
sheet with its `conditionText`, its children and its `cssText` — all sixteen
answers of the four-block probe now identical in this engine, Chromium 158
and jsdom 31, pinned by
`tests/suites/1007-getcomputedstyle-asks-the-supports-condition.cpp`.

**Landing session, 10 December 2026:** the pull request came back as a
draft with a forty-one-condition page of its own (`tools/watch/try.sh`,
Chromium 158): eight of 258 answers lost. All eight are mended — the
three conditions the grammar refuses now drop the whole at-rule (the
block absent, `cssRules[1]` a TypeError, as both references),
`not(display: nonsense)` is kept as the function it is and answered
false, `((display: grid) and (color: red))` is kept as the chain it is
and answered true, and `supports_declaration` takes `(--x:)` and
`mask-repeat` — **the page now answers 182 of 258 with the browser,
none lost** (the eight still differing are row 922's leniency, where
main is wrong too). The page's sheet-length, `type`, `conditionText`
and `cssRules[1]`-TypeError answers are pinned in the suite beside the
row's own reads. A second, generated page of 420 conditions then lost
ten, all agreed by Chromium 158 and jsdom 31: the row-922 leniency
inverts under `not`/`and` (`color: nonsense`, `width: nonsense` are
false, so their negations are true — `supports_declaration` now parses
both grammars), and `selector()` takes one complex selector, where a
top-level comma refuses the condition (`selector(div, span)` false,
`selector(:is(div, span))` true). Both pages answer **LOST 0** after
the mend — 1,494 of 2,520 and 186 of 258 mended — and the ten are
pinned in the suite. A third page, generated from the grammar itself
(625 conditions asked through a style sheet, `insertRule`,
`CSS.supports` and `@media`), then lost 169 answers and mended to
**LOST 0, 2,660 of 5,007**: whitespace after the `and`/`or` operator,
any balanced parentheses kept and judged by the evaluator, `not` read
once at the front (`not not` and `and not` throw from `insertRule`),
`!important` in a declaration, `-webkit-appearance`, the `font-tech()`
and `font-format()` productions, and a calculation that does not parse.
Its shapes are pinned in the suite beside the earlier pages'.

**Still open:**

* `@layer` blocks stay flattened into the sheet — the group-rule object
  model (`CSSLayerBlockRule`, its `conditionText`-style prelude reads) is
  row 8's work, and the engine's `cssRules` answers the child style rule's
  type 1 where Chromium answers the layer rule's type 0.
* `CSSConditionRule` is not a shared interface: `conditionText` exists on
  `CSSSupportsRule` only, is read-only (a write leaves the parsed
  condition, which is what both references answered when probed, though
  the spec's attribute is writable), and `CSSMediaRule.conditionText` is
  unmeasured and unclaimed.
* A condition whose value the engine's `supports_declaration` judges
  wrongly (row 922's open `CSS.supports` leniency) is judged wrongly in
  both cascades together — the read and the paint agree, but they agree on
  the wrong answer until #922 lands.
* The sheet-level `insertRule` default index (this engine appends, both
  references insert at 0) predates this row and is not `@supports`-specific.
* Three rows of the landing session's last page — `(size: a4)`,
  `(-webkit-box-flex: 1)`, `(width: attr(x))` — are true in Chromium
  and were false in `supports_declaration` (a registered page property,
  a registered `-webkit-` alias, `attr()` refused by the length grammar
  that `min-width` does not run). The person decided them to the
  browser's list: the two properties joined the known set and `attr(`
  joined the length grammar's function shapes, and the page answers
  LOST 0.

## Files

`src/js/DomStyleBindings.cpp`, `include/litebird/css/CssParser.hpp`,
`src/css/CssParser.cpp`

## Described in

CSS Conditional Rules 3 §3.1, CSSOM (`CSSConditionRule`),
docs/findings/1007-what-the-two-cascades-asked.md
