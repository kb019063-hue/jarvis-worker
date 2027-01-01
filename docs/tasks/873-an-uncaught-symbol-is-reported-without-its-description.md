# An uncaught Symbol is reported without its description, and `ErrorEvent.message` is empty for a thrown object

**Done in Phase 899** ([phase](docs/phases/899-the-report-keeps-the-symbols-description.md),
[finding](docs/findings/899-the-report-hid-the-symbol-and-the-event-said-nothing.md)).

Since Phase 816 the report of an uncaught value is the value's own string
conversion. Tried on 7 December 2026 by the landing session, `main` at
`966c74d`: fourteen values thrown from a page's scripts, the line of the
report, and what `window.onerror` and the `error` event are given, beside
jsdom 31 on the same page. Thirteen report lines are the value's `String()`
(`[object Object]` where the conversion throws). Two things were open, and
both are fixed:

**A Symbol keeps its description.** `throw Symbol('sym')` reported
`Uncaught Symbol()` and `onerror`'s message was `Symbol()` — the inert
text `js_describe_thrown` hard-coded — where `String(Symbol('sym'))` is
`Symbol(sym)`, a `catch` sees the description, and jsdom reports
`Uncaught Symbol(sym)`. `js_describe_thrown` now answers a symbol with its
own `to_string()`, so the report, the event and every contextual message
that names a symbol read the same words (Phase 899).

**The event's message is never empty where the report has words.**

| thrown | the report | `onerror`'s message and `event.message` before | after | jsdom 31's message |
| :--- | :--- | :--- | :--- | :--- |
| `{a: 1}` | `Uncaught [object Object]` | the empty string | `[object Object]` | `uncaught exception: { a: 1 }` |
| `{toString() { return 'custom' }}` | `Uncaught custom` | the empty string | `custom` | `uncaught exception: { toString: [Function: toString] }` |
| `[1, 2]` | `Uncaught 1,2` | the empty string | `1,2` | `uncaught exception: [ 1, 2 ]` |
| `function named() {}` | `Uncaught function named() {}` | the empty string | `function named(){}` | `uncaught exception: [Function: named]` |
| `Object.create(null)` | `Uncaught [object Object]` | the empty string | `[object Object]` | `uncaught exception: [Object: null prototype] {}` |
| `'a string'`, `42`, `null`, `undefined` | `Uncaught a string` and so on | `a string`, `42`, `null`, `undefined` | unchanged | `uncaught exception: 'a string'` and so on |
| `new TypeError('bad')`, `{name: 'MyError', message: 'mine'}` | `Uncaught TypeError: bad`, `Uncaught [object Object]` | `bad`, `mine` | unchanged | `bad`, `mine` |

The standard leaves the words to the implementation, so jsdom's are not
the only right ones; no words at all is what a page could not use. An error
logger that sends `message` sent nothing for a thrown object. For an error,
and for an object with a `message`, both give the message alone — that
agreement was kept. `event.error` is the thrown value in all fourteen, and
`lineno` is a number, as in jsdom — both kept.

## Files

- `src/js/JsOps.cpp` (`js_describe_thrown`, `js_describe_uncaught`),
  `include/litebird/js/JsOps.hpp` (the declaration)
- `src/js/DomEventBindings.cpp` (`report_exception`'s message)
- `tests/suites/816-uncaught-thrown-object-report.cpp`: it threw no Symbol
  and read no event; it now does both

## Described in

- `docs/phases/816-uncaught-thrown-object-report.md`,
  `docs/phases/899-the-report-keeps-the-symbols-description.md`,
  `docs/findings/899-the-report-hid-the-symbol-and-the-event-said-nothing.md`

## Note

Found by the landing session's trial of #816, which was merged with no watch
on. What #816 is for holds in thirteen of the fourteen report lines; the
fourteenth and the event's message are Phase 899's.
