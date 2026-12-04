# Finding 730 — every error had a message the script never gave it

**Severity:** a wrong answer from a valid program, and one that changes what it
prints. `new Error().hasOwnProperty('message')` was `true` where Node answers
`false`, and a value a script put on a subclass's prototype was erased by the
constructor.

**Found by:** a fresh full test262 run on `main` (`5bcce9f2`): 15,686 tests,
15,423 pass, 263 fail. Eight of the 81 failures that named no known gap shared
one line — `Expected SameValue(??true??, ??false??)` on
`err2.hasOwnProperty('message')` — across `built-ins/Error` and the six
`NativeError` message tests in
`language/statements/class/subclass/builtin-objects/`.

**Evidence, engine against Node v22.22.3:**

| statement | Node | engine before | engine after |
|---|---|---|---|
| `new Error().hasOwnProperty('message')` | `false` | `true` | `false` |
| `Error().hasOwnProperty('message')` | `false` | `true` | `false` |
| `new Error(undefined).hasOwnProperty('message')` | `false` | `true` | `false` |
| `Object.keys(new Error()).length` | `0` | `0` (a hidden property still filters out) | `0` |
| `Object.getOwnPropertyNames(new Error()).indexOf('message')` | `-1` | `0` | `-1` |
| `class M extends Error {}; M.prototype.message = 'PM'; new M().message` | `"PM"` | `""` | `"PM"` |
| `new M('own').message` | `"own"` | `"own"` | `"own"` |
| `new Error('m')` descriptor | `m,true,false,true` | same | same |
| `new Error(null).message` | `"null"` | `"null"` | `"null"` |
| `try { null.x } catch (e) { e.hasOwnProperty('message') }` | `true` | `true` | `true` |
| `new Error().toString()` | `"Error"` | `"Error"` | `"Error"` |
| `new TypeError('bad').toString()` | `"TypeError: bad"` | same | same |
| `new AggregateError([]).hasOwnProperty('message')` | `false` | `false` | `false` |

**The defect.** §19.5.1.1 step 4 is a branch — *if message is not undefined* —
and the engine collapsed it into a value. The constructor read

```cpp
JsValue error = js_make_error(kind, message.is_undefined() ? std::string() : js_to_string(message));
```

and `js_make_error` always did `error.define_property("message", …)`. So an
error with no argument and an error with `""` became the same object, which is
indistinguishable until something asks `hasOwnProperty` — or until the
prototype chain is supposed to answer instead, which is the case that changes a
program's output rather than a test's.

**The fix** splits the maker rather than adding a flag to it:
`js_make_bare_error(kind)` allocates the error with no own `message`, and
`js_make_error(kind, message)` is that plus one define, so every existing engine
throw keeps its text unchanged. The constructor asks for the bare error and
defines `message` itself when the argument is not `undefined`. §19.5.6.1.1
repeats §19.5.1.1 for the six native kinds and they go through the same loop, so
one change covered all seven.

An `std::optional` parameter was the first attempt and was rejected by the
compiler: a call site passing a `const char*` is ambiguous between
`std::optional<std::string>` and `const std::string&`. Two named functions say
what the two cases are, and the ambiguity cannot come back.

**Measured after:** the full run 15,423 → **15,431**, 0 lost — the eight being
`built-ins/Error/the-initial-value-of-errorprototypemessage-is-the-empty-string.js`,
`Error/message-property-assignment.js`, and the six `NativeError/*-message.js`.
`built-ins/Error` 80 → **81** of 93, and
`language/statements/class/subclass/builtin-objects` 61 → **68** of 70;
`built-ins/AggregateError` 22 of 25 and both `subclass-builtins` directories
unchanged.

**What could not be measured.** §19.5.1.1 orders `GetPrototypeFromConstructor`
(step 3) before `ToString` and the define (step 4), and the way to watch that
order is a `Proxy` on the constructor. This engine has no `Proxy`, so the three
orderings it would separate are asserted only by their observable part: a
prototype `message` that is a setter is not called, a non-writable data one does
not refuse the define, and the result inherits the prototype it was given. All
three agree with Node.
