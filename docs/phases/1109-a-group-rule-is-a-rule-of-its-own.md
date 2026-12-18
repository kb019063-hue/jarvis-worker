# Phase 1109 — a group rule is a rule of its own

Row 7 of the table, `docs/tasks/853-a-group-rule-is-serialised-on-one-line.md`,
and the part of it this phase takes: **the group-rule object models for
`@supports` and `@layer`, which flattened their children**, and the
`@keyframes` formatting. The `@media`/`@container` text was Phase 882's and is
not touched; the layer cascade order is nobody's yet and is named below.

## What was wrong

A group rule was not a rule. `parse_rules` looked at the prelude, saw
`@supports` or `@layer`, and **parsed the block's rules into the parent's
list** — the sheet's own. So

```css
@supports (display: grid) { p { color: red } }
```

had `sheet.cssRules.length === 1`, and that one rule was the `p`, a
`CSSStyleRule`. There was no `CSSSupportsRule` at all. The text followed: the
block's header and braces were never written, because nothing held them.

The engine had half the interface for it already — `CSSRule.SUPPORTS_RULE ===
12` was among its constants, and `CSSKeyframesRule` and `CSSMediaRule` had
their own interfaces — and the shape of the fix was `CSSMediaRule`'s, five
lines away.

## What this changes

Three `Kind`s, and `is_group()` for a rule whose block holds rules:

* `SheetRule::Kind::Supports` — `CSSSupportsRule`, `type` 12, with
  `conditionText` and a `cssRules` of its own;
* `SheetRule::Kind::LayerBlock` — `CSSLayerBlockRule`, with `name` (empty for
  `@layer { … }`) and a `cssRules`;
* `SheetRule::Kind::LayerStatement` — `CSSLayerStatementRule`, for the other
  `@layer` form, `@layer a, b;`, which never reaches the block parser because
  it ends at its `;`, with `nameList`.

`@container` gained its own `CSSContainerRule` too (`containerName`,
`containerQuery`, `conditionText`, `cssRules`). The row calls that a separate
thing and it is: the text was Phase 882's, the *object* is this phase's, and it
was three lines because the group machinery was already there.

Two things came with them because the reference asks for them and the engine
lacked them:

* **`CSSStyleRule.cssRules`**, empty. CSSOM §6.4.7 makes `CSSStyleRule` a
  `CSSGroupingRule`; nested style rules (CSS Nesting) are not parsed here, so
  the list is always empty. Chromium 158 answers it, and a page that walks
  `cssRules` recursively — the natural way to write a rule dumper — throws a
  `TypeError` on the first style rule without it.
* **`CSSMediaRule.conditionText`**, the media query as written, which CSSConditionRule
  gives it and Phase 882 left out.

The cascade still looks into a `@supports` block and a `@layer` block
unconditionally, as it did when the block's rules were the sheet's own. That is
deliberate and it is a limit: `@supports`'s condition is `CSS.supports`' row's
(922) to ask, and the layer order is no row's yet. Moving where a rule lives
must not move what it does, and the suite asserts both blocks' declarations
still reach `getComputedStyle`.

## `@keyframes` formatting

CSSOM §6.4.9 and §6.4.10, all of it measured against Chromium 158:

* a frame per line, two spaces in, the closing brace on its own line —
  `@keyframes k {\n  0% { opacity: 0; }\n  100% { opacity: 1; }\n}`;
* an empty block is `@keyframes k {\n}` — a line break and nothing in it;
* an empty frame is `{ }`, one space, as every empty block here is written;
* **`from` and `to` serialize as `0%` and `100%`**, and `.keyText` reads them
  back that way. `50.5%` keeps the text it was written with, and a list keeps
  its order and its commas;
* `@-webkit-keyframes` keeps its prefix, `@keyframes` does not;
* a name the page quoted — `@keyframes "quoted name"` — is serialized as an
  **identifier**, with CSS Syntax §3.3's escape: `quoted\ name`.

The `from` → `0%` change is the one that touched an existing suite, and it is
worth writing down why. `tests/test_suite.cpp`'s `keyframes_are_rules_of_the_cssom`
asserted `from|to` for `.keyText` under the comment *"from and to are kept as
written"*. That is not what CSSOM says and not what any browser does — asked
directly, Chromium 158 answers `0%` and `100%` — so the assertion had been
written against this engine's own behaviour and never measured. It is updated
to the reference, and the comment with it. Two assertions in the same suite
that expected the block on one line are updated the same way.

## How it was measured

`tools/watch/try.sh` against Chromium 158, three pages written for this phase:

| page | lines | `main` differing | with this | mended | lost |
| --- | --- | --- | --- | --- | --- |
| `g` — one case per group form | 61 | 29 | **0** | 29 | 0 |
| `g2` — nesting, names, empty blocks | 66 | 36 | **0** | 36 | 0 |
| `g3` — 38 texts walked recursively | 256 | 201 | **0** | 201 | 0 |

Every line agrees with the browser; `main` differs on 266 of the 383. The
pages were written by me, so they are correlated evidence and not a survey:
they ask the forms the row names, and the nested combinations of them.

The lanes that could regress:

* `make diff-rules` — 7,706 graded answers, **0 disagreements**, ledger empty.
  That is the rule-list differential this row came from (Phase 853), and the
  66 answers the row named are among them.
* `make diff-style-api` 4,340/0, `make diff-declarations` 5,937/0,
  `make diff-computed` 2,646/0, `make diff-values` 5,626/0 — all exact.
* `make diff-rules-mutation`: 177 cases perturbed, 163 moved, ok.
* 1,001 engine suites, 0 failures.

## Still open

* **The layer cascade order is not implemented.** A layer's declarations reach
  the cascade, and in what order relative to one another is not decided by the
  layer names: `@layer a { p { color: red } } @layer b { p { color: blue } }`
  and the reverse answer the same here. That is a cascade question, older than
  this row, and it is not claimed.
* **`@supports`' condition is never asked.** The block's rules always apply,
  as they did when they were the sheet's own. `CSS.supports` is row 922's.
* **`CSSLayerStatementRule.nameList` is a plain `Array`, not a frozen
  `ObservableArray`** (CSSOM §6.4.13). Every element reads the same; freezing
  and observation differ, and this engine has no `ObservableArray`.
* **`CSSGroupingRule` is registered as an interface** so the prototype chain
  reads `CSSSupportsRule → CSSGroupingRule → CSSRule`, which is what Chromium
  answers, but its members live on the concrete interfaces rather than on it:
  `CSSGroupingRule.prototype.insertRule` is not a function here.
* **A `@keyframes` name that is neither an identifier nor a string** — an
  escaped identifier, or one starting with a digit — is not re-serialized with
  full CSS Syntax §3.3 care; only the quoted-string case is.
* **`CSSMediaRule`'s `conditionText` is the text as written**, not normalized
  by CSS Syntax's serialization of a media query, which Phase 882 also left.
