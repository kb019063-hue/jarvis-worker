# Phase 1122 — a stored @import is a CSSImportRule

Task 853's remaining rows after Phase 928 fixed the error names: **the
`CSSImportRule` object and what a legal import stands for**, the recognizer's
EOF-closed forms, and **the order of imports relative to the rules of the
sheet**. The loader stays out of scope; so does namespace insertion, which the
task keeps separate.

## What was wrong

A legal import was already *stored* (Phase 928's `Kind::Import`, #1007), but
the rule the object model made for it was a `CSSStyleRule`: the constructor
answer was wrong in both references, `href`, `media` and `styleSheet` did not
exist, and `cssText` read back the text as written rather than the
serialisation the references give. The sheet's own text never stored an
import at all — `parse_rules` dropped every `@import` statement — so a page
whose `<style>` began with one counted one rule where Chromium counts two.
`insertRule` refused an import at any index above 0, which is wrong twice:
Chromium *takes* an import at index 1 when the rule before it is an import,
and the blanket refusal only agreed by accident on sheets that hold no other
import. And the recognizer answered `false` for a string or a `url()`
function that reaches the end of the input, which Chromium accepts as closed
by EOF.

## What this changes

* **`CSSImportRule`** — the interface chain names an import rule, with
  `type` 3, `href` the URL as written (`a.css`, not an absolute address,
  which is what Chromium 158 answers), `media` the query tail on the rule's
  `MediaList`, `styleSheet` `null` — the engine loads nothing, and `null` is
  what the references answer for the missing files these tests name — and
  `cssText` in the one shape Chromium serialises: `@import url("a.css");`,
  `@import url("c.css") screen;` with a query.
* **The sheet's text** — a top-level `@import` statement is stored as a rule
  when the references parse it and it stands where they keep it: ahead of the
  rules it imports before. After a style rule, after a `@namespace`, or
  inside a group it is dropped, as the browser drops it.
* **The order among imports** — `insertRule` puts an import where the rule
  before it is an import: index 0 always, index 1 of `[import]` accepted,
  behind a style rule or a `@namespace` rule `HierarchyRequestError`. The
  bounds check keeps its place ahead of the position check, so index 99 of a
  one-rule sheet is still `IndexSizeError` (suite928's own line).
* **EOF closes a token** — `@import "x.css` and `@import url(x.css` are
  complete imports; a newline inside a string, a stray `)` and a block still
  reject.

## What was measured

The page `p` in this phase's write-up (kept at `/tmp/watch/probe3/`): 22
lines, Chromium 158 against this binary and against `main` — **main wrong on
22, this engine wrong on 0, mended 22, LOST 0**. It covers both EOF forms,
the whole `CSSImportRule` surface, the order among imports and behind a
`@namespace`, the three text-path cases (stored, dropped after a rule, dropped
after a namespace), the constructed sheet's refusal, and a cascade read with
an import in the sheet.

The suite `tests/suites/1122-a-stored-import-is-a-cssimportrule.cpp` holds
the same strings as assertions. The lanes: `diff-rules` — task 853's own,
200 cases, 7706 graded answers — 0 disagreements with the ledger exact;
`diff-selectors`, `diff-computed`, `diff-style-api` 0; `diff-declarations`
5937 graded, 0. `make test` 1011 suites. The differential pages:
probe3 mended 22, eof2 mended 2, ins mended 1, and j264, p625, esc, near,
tokens, grp turned nothing — every one LOST 0.

## Still open

* **Loading.** `styleSheet` is `null` for every import because the engine
  fetches nothing. That matches the references for files that are not there —
  what every test here names — and does not touch the case of a file that
  exists, which needs the loader.
* **The rest of the URL token.** Complex escapes outside the simple forms
  the recognizer walks still need full CSS Syntax parsing, as the task says.
* **Namespace insertion** and its `InvalidStateError`: separate, unimplemented.
* **The no-index bridge.** `insertRule` without an index keeps the end of the
  sheet (Phase 1075), so an import with no index is refused behind a style
  rule here. Chromium 158 takes it — the probe's three `no-index` lines say
  `ok@0` where both this engine and `main` answer
  `HierarchyRequestError`. Wrong on both sides, so it is a tolerated LEFT on
  the probe page, and fixing it means re-deciding suite1075, which is not
  this task's row.
* **A harness note for whoever measures next:** in the unit harness,
  `page.load`'s own sheet answers above sheets appended afterwards, where the
  browser loop orders them as Chromium does. The suite reads computed style
  only from sheets it appends itself, which orders correctly in both.
