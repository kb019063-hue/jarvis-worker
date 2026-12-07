# An uncaught Symbol is reported without its description, and `ErrorEvent.message` is empty for a thrown object

Since Phase 816 the report of an uncaught value is the value's own string
conversion. Tried on 7 December 2026 by the landing session, `main` at
`966c74d`: fourteen values thrown from a page's scripts, the line of the
report, and what `window.onerror` and the `error` event are given, beside
jsdom 31 on the same page. Thirteen report lines are the value's `String()`
(`[object Object]` where the conversion throws). Two things are open.

**A Symbol loses its description.** `throw Symbol('sym')` reports
`Uncaught Symbol()`, and `onerror`'s message is `Symbol()`. In the same page
`String(Symbol('sym'))` is `Symbol(sym)` and a `catch` sees the description;
jsdom reports `Uncaught Symbol(sym)`.

**The event's message is empty where the report has words.**

| thrown | the report | `onerror`'s message and `event.message` | jsdom 31's message |
| :--- | :--- | :--- | :--- |
| `{a: 1}` | `Uncaught [object Object]` | the empty string | `uncaught exception: { a: 1 }` |
| `{toString() { return 'custom' }}` | `Uncaught custom` | the empty string | `uncaught exception: { toString: [Function: toString] }` |
| `[1, 2]` | `Uncaught 1,2` | the empty string | `uncaught exception: [ 1, 2 ]` |
| `function named() {}` | `Uncaught function named() {}` | the empty string | `uncaught exception: [Function: named]` |
| `Object.create(null)` | `Uncaught [object Object]` | the empty string | `uncaught exception: [Object: null prototype] {}` |
| `'a string'`, `42`, `null`, `undefined` | `Uncaught a string` and so on | `a string`, `42`, `null`, `undefined` | `uncaught exception: 'a string'` and so on |
| `new TypeError('bad')`, `{name: 'MyError', message: 'mine'}` | `Uncaught TypeError: bad`, `Uncaught [object Object]` | `bad`, `mine` | `bad`, `mine` |

The standard leaves the words to the implementation, so jsdom's are not the
only right ones; no words at all is what a page cannot use. An error logger
that sends `message` sends nothing for a thrown object. For an error, and for
an object with a `message`, both give the message alone. `event.error` is the
thrown value in all fourteen, and `lineno` is a number, as in jsdom.

**Still open:** both: the description of a Symbol in the report, and a
message for the event that is never empty.

## Files

- `src/js/`: the host's uncaught-exception report (Phase 816's conversion at
  the reporting boundary), and where the `ErrorEvent` for `window.onerror` is
  made.
- `tests/suites/816-uncaught-thrown-object-report.cpp`: it throws no Symbol
  and reads no event.

## Described in

- `docs/phases/816-uncaught-thrown-object-report.md`.

## Note

Found by the landing session's trial of #816, which was merged with no watch
on. What #816 is for holds in thirteen of the fourteen report lines.
