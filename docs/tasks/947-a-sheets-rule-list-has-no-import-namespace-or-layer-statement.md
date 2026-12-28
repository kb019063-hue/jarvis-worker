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

**Done in Phase 1121.** The remainder was measured against Chromium 158 on
`main` `a8b486b` with five pages (21, 180, 15, 21 and 10 lines: `main` differed
on 17, 53, 7, 21 and 8; the first trial had no losses). The landing session's
review then found two additional cases on its `imp` page; the phase records
those and their repairs.

* **`@import` is a `CSSImportRule`.** `type` 3, `href` the URL inside
  `url(...)` or the string, unquoted; `media` the query after the URL as a
  `MediaList`; `cssText` `@import url("x.css") screen;` with the URL a quoted
  string, as CSS Syntax serializes one; `styleSheet` `null`, because nothing
  here fetches a sheet. In a sheet's text it is a rule only at the top — one
  after a style rule is dropped. `insertRule` defaults to index 0; a leading
  run of `@layer` statements must remain before it, so index 0 is refused
  when a layer statement stands first, while index 1 after that statement is
  taken. A style rule or namespace before the insertion point still prevents
  it; a later layer statement after existing imports does not.
* **Constructed sheets have no import loader.** `insertRule` of an `@import`
  throws `SyntaxError`, and `replaceSync` drops imports from the replacement
  text while keeping the other rules. A group rule refuses an import with
  `HierarchyRequestError`.
* **`@namespace` is a rule of the sheet** and a statement. It follows an
  `@import` or another `@namespace`; a `@layer` statement may precede it, and
  anything else — a style rule, a group rule, a `@font-face` — before it is a
  `HierarchyRequestError`. It may not be *inserted* where a style rule stands
  anywhere in the list (`InvalidStateError`), nor before an `@import` at or
  after the index, and `deleteRule` of one is an `InvalidStateError` while a
  style rule follows it. A prelude with anything after the URL —
  `@namespace svg url(x) screen;` — is no rule at all, and `insertRule` of it
  is a `SyntaxError`.
* A `@namespace` whose URI is empty was being read as the default namespace
  with no URI: `parse_namespace_prelude` tested the prefix with a lookahead
  that never fired for the prefix `url`, so the whole prelude was read as a
  prefix and then as a URI. That is fixed.

**Still open:** a real loader; resolving an import's `href` against the
document; `CSSImportRule.layerName` and `supportsText`; and matching the
browser's drop rules for a `@namespace` with a `#` in its prelude or a
duplicate prefix with a different URI. The trailing comment inside an
`@import` media query also remains in its text (`screen /*a*/`), where the
browser reads `screen`.

**Phase 1541 closes the row above that says a style rule inserted at 0 of
`@import url(a.css); p { color: red }` is taken.** One forward check in
`insertRule` now refuses any rule but an `@import` or a `@layer` statement where
an `@import` would end up behind it — measured for a style rule, a `@media`, a
`@supports`, a `@keyframes`, a `@font-face` and a `@container` (twenty
insertions, all agreeing with Chromium 158) — see
[phase 1541](../phases/1541-a-rule-may-not-be-inserted-in-front-of-an-import.md).
What is left of the ordering is not ordering: `@page`, `@property`,
`@counter-style`, `@view-transition` and `@scope` are not parsed yet, so the
same insertion still answers `SyntaxError` where Chromium parses the rule and
then answers `HierarchyRequestError`.
