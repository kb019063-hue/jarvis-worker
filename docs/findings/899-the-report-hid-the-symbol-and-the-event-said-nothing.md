# Finding 899 — the report hid the symbol and the event said nothing

**Severity:** a page told nothing where the console says something. Every
thrown object without a `message` of its own — `{a: 1}`, an array, a
function, a null-prototype object, an object with only a custom `toString`
— reached `window.onerror` and `event.message` as the empty string, so an
error logger that sends `message` logged nothing for the commonest throws;
and `throw Symbol('sym')` was reported `Uncaught Symbol()`, the
description — the thing that was thrown — gone, where `String(symbol)` and
a `catch` both see `Symbol(sym)` and jsdom reports `Uncaught Symbol(sym)`.

**Found by:** the landing session's trial of #816, merged with no watch on
(`docs/tasks/873-an-uncaught-symbol-is-reported-without-its-description.md`
carries the full fourteen-value table it took against jsdom 31 on
7 December 2026, `main` at `966c74d`). Thirteen report lines were the
value's String conversion and right; the two rows above were open, and the
task file said so: "Still open: both."

**What changed:** `js_describe_thrown` answers a symbol with
`value.to_string()` — `Symbol(sym)`, the text `String()` gives — instead of
the inert `"Symbol()"` it hard-coded where `primitive_text` has no symbol
case; the report had been routing symbols past the conversion (so the
throwing `ToString` would not run) straight into that hard-coded text, so
one line moves the report, the event's primitive branch, `JsThrow`'s
description and every contextual message that names a symbol. The report's
own words get a name and a declaration — `js_describe_uncaught` in
`JsOps.hpp`, the old `describe_uncaught_value` moved out of the anonymous
namespace — and `report_exception` reads them when a thrown object's
`message` property is absent, not a string, or empty: the event's message
becomes the report's words rather than the empty string. An error, or an
object with a `message`, still gives that message alone (`bad`, `mine`),
which both implementations agreed on before and still do; `window.onerror`'s
first argument is the same field, so handler and event move together
(Phase 899).

**What this does not fix:**

- The words are this implementation's. The standard leaves them to the
  implementation, and jsdom's differ by choice (`uncaught exception:
  { a: 1 }` against `[object Object]`); what was wrong was *no* words,
  not their phrasing.
- `filename` and `lineno` for a page error stay the document URL and `0` —
  measured as agreed with jsdom by the landing session, and untouched.
- The structured-clone refusal's `Symbol() could not be cloned.` (suites
  414, 670, 862) is its own wording, built from the symbol's description
  field, and is not this report path.
