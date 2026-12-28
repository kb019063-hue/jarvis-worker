# Phase 730 — an Error with no message has no message property

Task: none in the table. This phase took the defect its own measurement found
(finding 730) and opened row
[730](../tasks/730-an-error-made-without-a-message-has-no-own.md) for the one
thing it could not measure. No open pull request had the files when it began.

§19.5.1.1 makes `message` a **branch**, not a value: *if message is not
undefined*. The engine always defined it, so every error had an own `message`
the script never gave it:

```
new Error().hasOwnProperty('message')                       // Node false, engine true
class M extends Error {}; M.prototype.message = 'PM'
new M().message                                             // Node "PM",  engine ""
```

## What was wrong

`install_error_builtins` in `src/js/BuiltinsObject.cpp` read

```cpp
JsValue error = js_make_error(kind, message.is_undefined() ? std::string() : js_to_string(message));
```

and `js_make_error` in `src/js/JsOps.cpp` always ended with

```cpp
error.define_property("message", JsValue::make_string(message), PropertyMap::Hidden);
```

so "no argument" and `""` produced the same object. Nothing showed it until
something asked `hasOwnProperty` — or until the prototype chain was supposed to
answer, which is the case with a cost: a subclass's prototype `message`, put
there by the script, read back as `""`.

## What changed

- `src/js/JsOps.cpp`, `include/litebird/js/JsOps.hpp`: `js_make_bare_error(kind)`
  allocates the error with no own `message`; `js_make_error(kind, message)` is
  that plus the one define it always did. Every engine throw goes through the
  second, so its text is untouched.
- `src/js/BuiltinsObject.cpp`, `install_error_builtins`: the constructor asks for
  a bare error and defines `message` itself when the argument is not
  `undefined`, with §19.5.1.1's descriptor (`writable: true, enumerable: false,
  configurable: true` — what `PropertyMap::Hidden` already is).

An `std::optional<std::string>` parameter was tried first and abandoned: a call
site passing a `const char*` (there is one in `JsEval.cpp`) is ambiguous between
`std::optional<std::string>` and `const std::string&`, and the compiler said so.
Two named functions state the two cases and the ambiguity cannot return.

The change is one loop, so it covers `Error` and the six native kinds at once —
§19.5.6.1.1 repeats §19.5.1.1 word for word. `AggregateError` forwards to
§19.5.1.1 and was already right.

## Effect, measured against Node v22.22.3

| statement | Node | before | after |
|---|---|---|---|
| `new Error().hasOwnProperty('message')` | `false` | `true` | `false` |
| `Error()` / `new Error(undefined)` | `false` | `true` | `false` |
| `Object.getOwnPropertyNames(new Error())` has no `message` | `-1` | `0` | `-1` |
| `class M extends Error {}; M.prototype.message='PM'; new M().message` | `"PM"` | `""` | `"PM"` |
| the six `new TypeError().hasOwnProperty('message')` … | `false` ×6 | `true` ×6 | `false` ×6 |
| `new Error('m')` descriptor | `m,true,false,true` | same | same |
| `new Error(null).message` / `new Error(0).message` | `"null"` / `"0"` | same | same |
| `new Error('').hasOwnProperty('message')` | `true` | `true` | `true` |
| `new Error('m', {cause: 7})` | cause own, message own | same | same |
| `new Error(undefined, {cause: 1})` | no message, cause own | message own | no message |
| `try { null.x } catch (e) { … }` | own message, text | same | same |
| `new Error().toString()` | `"Error"` | `"Error"` | `"Error"` |
| `new TypeError('bad').toString()` | `"TypeError: bad"` | same | same |
| `new AggregateError([]).hasOwnProperty('message')` | `false` | `false` | `false` |

test262, the whole suite in this sandbox:

```
test262 at 2e58f87d8350: 15686 tests run, 14 skipped (modules)
  litebird   15431 pass (98.4%)  [fail 255]
```

15,423 → **15,431**, 0 lost. The eight: `built-ins/Error` 80 → **81** of 93,
`language/statements/class/subclass/builtin-objects` 61 → **68** of 70 — the
`Error/message-property-assignment.js` case and the six
`NativeError/*-message.js` — with `built-ins/AggregateError` (22 of 25) and both
`subclass-builtins` directories unchanged.

## Verification

- `tests/suites/730-an-error-without-a-message-has-no-own-message.cpp`, 25
  assertions. With the three source files reverted it fails at line 43, the
  first `new Error().hasOwnProperty('message')`, so it holds the fix.
- `make -j2 test`: all **750** engine suites passed; cross-origin suite 114
  checks, 0 failures.
- `make js-conformance`: 1153/1158 (99.6%), everyday probe 90/90.
- `make dom-conformance`: 678/678 (100.0%), everyday probe 68/68.
- `python3 tools/conformance/run_test262.py`: the runs above.
- `python3 tools/ci/check_suites.py`, `check_docs.py`, `check_numbers.py`,
  `check_rows.py`: clean.

## Still open

- §19.5.1.1 orders `GetPrototypeFromConstructor` (step 3) before the `ToString`
  and the define (step 4). Watching that order needs a `Proxy` on the
  constructor and this engine has none. The observable parts are asserted in the
  suite — a prototype `message` setter is not called, a non-writable data one
  does not refuse the define, and the result inherits the prototype it was given
  — and all three agree with Node.
- The engine's own throw text is its own wording, which no test262 case
  constrains; this phase did not change any of it.

## Files

`src/js/JsOps.cpp` (`js_make_bare_error`, `js_make_error`),
`include/litebird/js/JsOps.hpp`, `src/js/BuiltinsObject.cpp`
(`install_error_builtins`),
`tests/suites/730-an-error-without-a-message-has-no-own-message.cpp`,
`docs/tasks/730-an-error-made-without-a-message-has-no-own.md`,
`docs/findings/730-the-error-always-had-a-message.md`, `AGENTS.md`
