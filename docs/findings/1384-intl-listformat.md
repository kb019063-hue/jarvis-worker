# Finding 1384: `Intl.ListFormat` was absent

**Date:** 2026-12-23
**Phase:** [`1384`](../phases/1384-intl-listformat.md)

`Intl.ListFormat` was listed open in
[`docs/tasks/1311-the-rest-of-intl.md`](../tasks/1311-the-rest-of-intl.md) and
undefined on `globalThis.Intl`, causing any page calling `new Intl.ListFormat(...)`
to fail with `TypeError`.

## What was measured against Node v22.22.3

Every pattern across the four locales (`en-US`, `en-GB`, `fr-FR`, `de-DE`), three
types (`conjunction`, `disjunction`, `unit`), and three styles (`long`, `short`,
`narrow`) was measured directly in **Node v22.22.3** (2,208 differential checks):

| locale | conjunction (`long` / `short` / `narrow`) | disjunction (all widths) | unit (`long` & `short` / `narrow`) |
| :--- | :--- | :--- | :--- |
| `en-US` | ` and ` / `, and ` · ` & ` / `, & ` · `, ` / `, ` | ` or ` / `, or ` | `, ` · ` ` |
| `en-GB` | ` and ` / ` and ` · ` and ` / ` and ` · `, ` / `, ` | ` or ` / ` or ` | `, ` · ` ` |
| `fr-FR` | ` et ` / ` et ` · ` et ` / ` et ` · `, ` / `, ` | ` ou ` / ` ou ` | ` et ` / ` et ` · ` ` |
| `de-DE` | ` und ` / ` und ` | ` oder ` / ` oder ` | `, ` pair, ` und ` end (all three styles) |

Four specification details verified against both Node v22.22.3 and
`tc39/test262` (`intl402/ListFormat`, **76 / 81** passing; the remaining 5 test
`es-ES` and bare `"en"` locale string preservation outside this engine's
four-locale table):

1. `formatToParts` omits empty (`""`) element parts and merges adjacent
   `"literal"` parts (`['', 'B', '']` and `['A', '', 'C']` produce a single
   `", , and "` literal between `"A"` and `"C"` in `en-US`).
2. `Intl.ListFormat.supportedLocalesOf` applies `ToObject(options)` (ECMA-402
   §9.2.9), boxing primitive values rather than throwing `TypeError` as
   `new Intl.ListFormat` does via `GetOptionsObject`, and strips BCP-47
   `-u-`/`-t-`/`-x-` extensions before checking locale availability.
3. Unlike `NumberFormat.prototype.format` and `DateTimeFormat.prototype.format`,
   `ListFormat.prototype.format` is an unbound prototype method, so detaching it
   and calling it with `undefined` receiver throws `TypeError`.
4. `en-US` keeps an Oxford comma before `and`/`&`/`or` (`A, B, and C`), while
   `en-GB` omits it (`A, B and C`), and `de-DE` `unit` uses `, ` for two items
   and `, ` + ` und ` for three or more across all three widths.
