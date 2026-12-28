# Phase 1121 — an `@import` is a rule of the sheet

Task 947 ([task](../tasks/947-a-sheets-rule-list-has-no-import-namespace-or-layer-statement.md))
was opened on 8 December beside Phase 928, which could name a misplaced
`@import` and nothing more. Phases 1075, 1109 and 1007 took the rest of the
row's list a piece at a time: an `insertRule` with no index goes first, a
`@layer` statement and the group rules are rules of the sheet, and a
recognised `@import` stands in the list. What was left was what an `@import`
*is*: `sheet.cssRules[0]` of `@import url("x.css") screen;` was a
`CSSStyleRule` with the text as its `key_text`, its `href` `undefined`, its
`media` a `TypeError`, and its `type` 1 — and the order an import obeys against
`@layer` statements, `@namespace`, and style rules was not kept.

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

**Where `insertRule` puts one.** With no index, at 0, like every other rule.
The bridge that sent an import to the end of the sheet (Phase 1075) existed
only because the engine could not store one, and it is gone. A leading run of
`@layer` statements must remain before a newly inserted import: with
`@layer a; @namespace url(http://x/); .a {}`, the default index 0 throws
`HierarchyRequestError`, while index 1 after the layer statement is taken.
Before the insertion point, only imports and layer statements may stand; a
namespace or style rule there refuses it. A layer statement later in a sheet
that already starts with imports does not block insertion before those
imports. A constructed sheet takes no imports: `insertRule` throws
`SyntaxError`, and `replaceSync` drops an import while keeping the other
rules. A group rule refuses an import with `HierarchyRequestError`. The index
and syntax keep their precedence over the position (Phase 928).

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

Two suites asserted old answers and were updated to the browser's:
`1075-insert-rule-without-an-index-goes-first.cpp` (an `@import` with no index
sent to the end) and `928-misplaced-import-errors.cpp` (a legal import at the
top of a sheet was a `SyntaxError`). The new suite
`1121-a-sheets-import-rule.cpp` now also covers the leading-layer positions
and `replaceSync` behavior below.

## Landing-session review and correction

The landing session's first review of head `1e871c2` ran its `imp` page in
Chromium 158: 2,874 questions, 2,237 differing on `main` `808034d`, 562 with
the PR, 1,680 mended and 5 lost. The five losses were two mistakes in the
initial position model:

* Four no-index `insertRule('@import …')` calls on
  `@layer a; @namespace url(http://x/); .a { … }` put the import before the
  layer statement. The browser throws `HierarchyRequestError` at the default
  index 0 and accepts the import at index 1 after the layer statement.
* `replaceSync` on a constructed sheet kept an import, where Chromium drops
  it and retains the following style rule.

Both behaviors are now covered in the phase suite and fixed in the CSSOM
implementation. I reran the review's exact 2,874-question page in Chromium
158 and the current build: all five reviewed lost answers now match; the full
page still has 541 differing answers, mostly the pre-existing differences
listed by the review. Of the 80 `@import` insertion questions on sheets with
`@layer`, rule order and thrown errors match; three line differences remain
in the width suffix (`10px` here versus `400px` in Chromium), an existing
namespace/cascade mismatch. The engine answered the page in 0.58 seconds. The
review's full main-relative diff and timing remain for the landing watch to
recheck on the pushed head.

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
