# Phase 1120 — an `@import` is a rule of the sheet

Task 947 ([task](../tasks/947-a-sheets-rule-list-has-no-import-namespace-or-layer-statement.md))
was opened on 8 December beside Phase 928, which could name a misplaced
`@import` and nothing more. Phases 1075, 1109 and 1007 took the rest of the
row's list a piece at a time: an `insertRule` with no index goes first, a
`@layer` statement and the group rules are rules of the sheet, and a
recognised `@import` stands in the list. What was left was what an `@import`
*is*: `sheet.cssRules[0]` of `@import url("x.css") screen;` was a
`CSSStyleRule` with the text as its `key_text`, its `href` `undefined`, its
`media` a `TypeError`, and its `type` 1 — and the three orders an import obeys
against a `@namespace` and a style rule were not kept at all.

## What this changes

**An `@import` is a `CSSImportRule` (type 3).** `href` is the URL as written
inside `url(...)` or as a quoted string, unquoted; `media` is the query after
it, as a `MediaList` the rule itself holds — a write to `mediaText` goes back
to the rule, not to the sheet. `cssText` is `@import url("x.css") screen;`,
the URL a quoted string because that is how CSS Syntax serializes a `<url>`
token, with the query after it when there is one. `styleSheet` is `null`:
nothing here fetches a sheet, and `null` is also the browser's answer for an
import that failed to load.

**Where it may stand, in a sheet's text.** At the top, or after another
`@import` or a `@layer` statement. One after a style rule is dropped — the
sheet then holds one rule fewer, which is the browser's answer.

**Where `insertRule` puts one.** With no index, at 0, like every other rule:
Chromium 158 answers 0 and puts it in front of the style rules it could not
have followed. The bridge that sent an import to the end of the sheet
(Phase 1075) existed only because the engine could not store one, and it is
gone. With an index, it may follow only another `@import`, and only counting
what stands *before* the index: a `@layer a, b;` at 0 does not let an import
at 1 stand, even though CSSOM says a statement may precede one. Behind
anything else it is a `HierarchyRequestError`. A constructed sheet takes none
at all — `SyntaxError`, because CSSOM §6.4.3 has no loader for one — and a
group rule refuses one with `HierarchyRequestError`. The index and the syntax
keep their precedence over the position (Phase 928).

**A `@namespace` is a rule of the sheet too, and its order is stricter.** It
follows an `@import` or another `@namespace`; a `@layer` statement may precede
it; anything else before it — a style rule, a group rule, a `@font-face` — is
a `HierarchyRequestError` where the browser gives one. It may not be
*inserted* where a style rule stands anywhere in the list
(`InvalidStateError`), nor before an `@import` at or after the index; nothing
but an `@import`, another `@namespace` or a `@layer` statement may be
inserted in front of one; and `deleteRule` of a namespace is an
`InvalidStateError` while a style rule follows it. A prelude with anything
after the URL — `@namespace svg url(x) screen;` — is no rule at all in a
sheet's text and a `SyntaxError` in `insertRule`.

**A latent fault in `parse_namespace_prelude`.** The prefix test looked four
characters ahead from the current position to decide whether the prelude
already began with `url(`, which is right at the start and wrong everywhere
else — and the URI reader then consumed a token that was not there. A
`@namespace` with an empty URI was being read as the default namespace with
no URI, which `scan_namespaces` then swallowed whole. That is fixed. It was
also what kept the new `@import` reading from working: `parse_import_prelude`
is the same shape, and the first version of it inherited the same cut.

## How it was measured

`tools/watch/try.sh` against Chromium 158, on `main` `a8b486b`. Every page is
mine, so this is evidence about the forms the task names and not a survey; the
browser is the reference for every string in it.

| page | lines | `main` differing | with this | mended | lost |
| --- | --- | --- | --- | --- | --- |
| `p` — seven sheet texts with an `@import` in them | 21 | 17 | **0** | 17 | 0 |
| `q` — 14 `insertRule` texts at three indices, and the object model | 180 | 53 | **0** | 53 | 0 |
| `n` — the `@namespace` statement, and its interface | 15 | 7 | **0** | 7 | 0 |
| `n2` — who may stand in front of a `@namespace`, and who behind | 21 | 21 | **0** | 21 | 0 |
| `n3` — the same order for every other kind of rule | 10 | 8 | **0** | 8 | 0 |

Nothing regressed on the landing session's own pages: `ins` (526 lines) moves
from 36 differing to 35 — the one line is `what stands there` for an
`@import`, now `CSSImportRule @import url("x.css");` where the engine held
the text — and `grp` (459 lines) stays at 27, with **0 lost on both**. What
the 35 and the 27 are is in Phase 1109's write-up: faults of `main` that a
rule inserted or deleted does not reach the layout.

The lanes that could regress:

* `make diff-rules` 7,706 graded answers, **0 disagreements**, ledger exact.
* `make diff-style-api` 4,340/0, `make diff-declarations` 5,937/0,
  `make diff-computed` 2,646/0, `make diff-values` 5,626/0 — all exact.
* `make diff-rules-mutation`: 177 cases perturbed, 163 moved, ok.
* 1,011 engine suites, 0 failures.

Two suites asserted this engine's old answers and are updated to the
browser's: `1075-insert-rule-without-an-index-goes-first.cpp` (an `@import`
with no index sent to the end) and `928-misplaced-import-errors.cpp` (a legal
import at the top of a sheet was a `SyntaxError`).

## Still open

* **Nothing is fetched.** `styleSheet` is `null` for every import, and an
  import inside a sheet's text is read as the rule it is and then ignored by
  the cascade. A linked sheet is still a `<link>`.
* **`href` is not resolved against the document.** `insertRule('@import
  url(a.css);', 0).href` answers `a.css` here and an absolute URL in a
  browser; the reference pages were written so that both read the same.
* **A prelude that ends in a comment is not trimmed from the rule's media
  list.** `@import url(x.css) screen /*a*/;` keeps the comment; the browser
  reads `screen`. The trailing comment *after* the `;` is trimmed, which is
  the shape the probes had.
* **A `@namespace` with a `#` in its prelude, and two with the same prefix**,
  are not matched against the browser's drop rule. `#` is refused (one of the
  two shapes), and the second is kept.
* **`CSSImportRule` has no `layerName` or `supportsText`** — the
  `layer(...)` and `supports(...)` preludes of CSS Cascading 5 — and no
  `CSSImportRule` in a constructed sheet, which is the browser's answer too.
