# A sheet's rule list has no `@import`, `@namespace` or `@layer` statement, `insertRule` refuses the ones a browser takes, and with no index it appends

What is left beside Phase 928, measured on 8 December 2026 by the landing
session against Chromium 158, on `main` at `d0c8f7a` with #928 (61 questions
about `insertRule` and `deleteRule`: 20 as Chromium has them before it and
30 with it, none lost; a misplaced `@import` now throws
`HierarchyRequestError`). `kinds` is the list of the rules' kinds after the
call.

| the sheet's text | the call | here, with #928 | Chromium |
| :--- | :--- | :--- | :--- |
| empty | `insertRule('@import url(x.css);', 0)` | throws `SyntaxError`; no rule | returns 0; `Import` |
| `p { color: red }` | `insertRule('@import url(x.css);', 0)` | throws `SyntaxError` | returns 0; `Import, Style` |
| `@import url(a.css); p { color: red }` | none: `cssRules` | `Style` | `Import, Style` |
| the same | `insertRule('q { color: blue }', 0)` | returns 0; `Style, Style` | throws `HierarchyRequestError` |
| empty | `insertRule('@namespace svg url(http://www.w3.org/2000/svg);', 0)` | throws `SyntaxError` | returns 0; `Namespace` |
| `p { color: red }` | the same `@namespace` at 0 | throws `SyntaxError` | throws `InvalidStateError` |
| `@import url(a.css);` | `insertRule('@layer a;', 0)` | throws `SyntaxError` | returns 0; `LayerStatement, Import` |
| `p { color: red }` | `insertRule('@supports (display: grid) { a { color: red } }', 0)` | throws `SyntaxError` | returns 0; `Supports, Style` |
| `p { color: red }` | `insertRule('q { color: blue }')`, no index | returns 1; `p` is still first | returns 0; `q` is first |
| `@namespace svg url(x); p { color: red }` | `deleteRule(0)` | deletes the style rule | throws `InvalidStateError` |

So: an `@import`, an `@namespace` and an `@layer` statement in a sheet's
text make no rule in `cssRules` (`sheet.cssRules[0]` of `@import
url("x.css") screen;` is not there, where Chromium has a `CSSImportRule`
with `href`, `media` and `cssText`); `insertRule` refuses a well-placed
one, and an `@supports` block, as a syntax error; and an `insertRule` with
no index puts the rule last, where Chromium puts it first.

Phase 928's own row says that it reports the wrong place of an `@import`
and keeps the loading of a valid one out. This is the rest.

**Done in Phase 1121.** The rest of it, measured against Chromium 158 on
`main` `a8b486b` with five pages (21, 180, 15, 21 and 10 lines: `main` differs
on 17, 53, 7, 21 and 8, and 0 after the change, none lost):

* **`@import` is a `CSSImportRule`.** `type` 3, `href` the URL inside
  `url(...)` or the string, unquoted; `media` the query after the URL as a
  `MediaList`; `cssText` `@import url("x.css") screen;` with the URL a quoted
  string, as CSS Syntax serializes one; `styleSheet` `null`, because nothing
  here fetches a sheet. In a sheet's text it is a rule only at the top — one
  after a style rule is dropped, as the browser drops it — and `insertRule`
  takes it at 0, behind only another `@import`. With no index it now goes to
  0 like every other rule; the bridge that sent it to the end existed only
  because the engine could not store one.
* **A constructed sheet refuses an `@import` with `SyntaxError`** (§6.4.3 has
  no loader), and a group refuses one with `HierarchyRequestError`.
* **`@namespace` is a rule of the sheet** and a statement, and its order is
  stricter than an import's: it follows an `@import` or another `@namespace`,
  a `@layer` statement may precede it, and anything else — a style rule, a
  group rule, a `@font-face` — before it is a `HierarchyRequestError`. It may
  not be *inserted* where a style rule stands anywhere in the list
  (`InvalidStateError`), nor before an `@import` at or after the index, and
  `deleteRule` of one is an `InvalidStateError` while a style rule follows
  it. A prelude with anything after the URL — `@namespace svg url(x) screen;`
  — is no rule at all, and `insertRule` of it is a `SyntaxError`.
* A `@namespace` whose URI is empty was being read as the default namespace
  with no URI: `parse_namespace_prelude` tested the prefix with a lookahead
  that never fired for the prefix `url`, so the whole prelude was read as a
  prefix and then as a URI. That is fixed, and it was masking the `@import`
  reading that followed it.

**Still open:** nothing from this row but a real loader. A `@namespace` with a
`#` in its prelude, and one written twice with different URIs, are not
matched against the browser's drop rule (`#` is refused, which is one of the
two shapes); an `@import`'s `href` is not resolved against the document, and
`layerName`/`supportsText` are not on the rule.

**Still open:** all of it but the position of a rule with no index.

**Done in Phase 1075:** an `insertRule` with no index inserts at 0 (CSSOM), except an `@import`, which keeps the end of the sheet until the statements are stored (a bridge; see the phase); the item of the table that has no index (`p { color: red }`, `insertRule('q { color: blue }')`) now returns 0 and `q` is first, as in Chromium 158 and jsdom 31. See [phase 1075](../phases/1075-insert-rule-without-an-index-goes-first.md). Still open: `@import`, `@namespace` and `@layer` statements in `cssRules`, the `insertRule` of them, and `@supports` (a rule kind the sheet does not hold yet).
