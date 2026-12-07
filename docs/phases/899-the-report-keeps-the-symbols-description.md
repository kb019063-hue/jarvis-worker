# Phase 899 — the report keeps the symbol's description, and the event is never told nothing

**Finding:** [`docs/findings/899-the-report-hid-the-symbol-and-the-event-said-nothing.md`](../findings/899-the-report-hid-the-symbol-and-the-event-said-nothing.md)

Phase 816 made the report of an uncaught value its String conversion, and
the landing session's trial of #816 (7 December 2026, `main` at `966c74d`)
found thirteen of fourteen report lines right and two things open: a thrown
Symbol lost its description at both ends, and `ErrorEvent.message` — what
`window.onerror` is given — was the empty string for every thrown object
that has no `message` of its own. An error logger that sends `message`
sends nothing for `{a: 1}`; the console says `Uncaught [object Object]`
beside it. Both halves are this phase.

## What changed

- **`src/js/JsOps.cpp` — `js_describe_thrown`:** a symbol no longer
  answers the inert `"Symbol()"`; it answers `value.to_string()`, the same
  text `String(symbol)` gives — `Symbol(sym)` for a named one, `Symbol()`
  for one with none (and for `Symbol('')`, whose description prints
  empty). The inert form was hard-coded where `primitive_text` has no case
  for a symbol, and `describe_uncaught_value` routed symbols past the
  conversion precisely so the throwing `ToString` would not run — to land
  on that hard-coded text. One line fixes the report, the `error` event's
  primitive branch, `JsThrow`'s description and every contextual message
  that names a thrown symbol.
- **`src/js/JsOps.cpp` / `include/litebird/js/JsOps.hpp` —
  `js_describe_uncaught`:** the report's own words (the String value of an
  object, rooted while a user-defined `toString` runs, the inert
  description if that conversion throws) move out of the anonymous
  namespace and get a name, so a second caller can read them. The report
  and the rejection report call it under their old behaviour.
- **`src/js/DomEventBindings.cpp` — `report_exception`:** when the thrown
  object's `message` property is absent, not a string, or itself empty,
  the event's `message` falls back to `js_describe_uncaught` instead of
  staying the empty string. An error, or an object with a `message`, still
  gives that message alone — `bad` for `new TypeError('bad')`, `mine` for
  `{name: 'MyError', message: 'mine'}` — which is what both
  implementations gave before and still give. `window.onerror`'s first
  argument reads the same field, so the handler and the event move
  together. The words are this implementation's: the standard leaves them
  to it, and jsdom's (`uncaught exception: { a: 1 }`) differ by choice,
  not by measurement.

## What was measured

Both defects reproduced on `main` before the change, with a page whose
`window.onerror` records its first argument:

| thrown | before (event's `message`) | after | the report line (before → after) |
| :--- | :--- | :--- | :--- |
| `{a: 1}` | the empty string | `[object Object]` | `Uncaught [object Object]` (unchanged) |
| `Symbol('sym')` | `Symbol()` | `Symbol(sym)` | `Uncaught Symbol()` → `Uncaught Symbol(sym)` |
| `[1, 2]` | the empty string | `1,2` | unchanged |
| `function named(){}` | the empty string | `function named(){}` | unchanged |
| `Object.create(null)` | the empty string | `[object Object]` | unchanged |
| `{toString(){ return 'custom' }}` | the empty string | `custom` | unchanged |
| `'a string'`, `42`, `null`, `undefined` | themselves | unchanged | unchanged |
| `new TypeError('bad')`, `{name, message}` | `bad`, `mine` | unchanged | unchanged |

`event.error` is the thrown value in every case, and `lineno` is a number,
as the landing session found on `main` — neither moved.

## Verification

- `tests/suites/816-uncaught-thrown-object-report.cpp` (Phase 816's own
  suite, extended): both symbols at the report — the five original lines
  plus `Uncaught Symbol(sym)` and `Uncaught Symbol()` — and thirteen
  values at the event, every `message` pinned, the empty string asserted
  impossible, `event.error`'s identity checked on the first case, and the
  count of handler calls checked. Every expected word above was read from
  the engine after the change; the "before" column is the landing
  session's table plus this phase's own probes of `main`'s behaviour.
- `./build/test_suite`: **867/867** suites.
- `security-worker`, `dom-conformance`, `check_suites`, `check_numbers`:
  green.

## What is left

Nothing in this row: both halves the landing session recorded are fixed
and pinned. What the row never covered and this phase does not change:
the report's `filename` and `lineno` for a page error stay the document
URL and `0`, which the landing session measured as agreed with jsdom, and
jsdom's exact event wording stays its own — a word choice, not a defect.
`JsThrow`'s inert description (`m_description`) is what a contextual
message like "X is not a function" uses; it now names a symbol with its
description too, which no test pinned either way and every such message
benefits from.
