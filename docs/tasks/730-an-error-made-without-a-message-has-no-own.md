# An Error made without a message has no own `message` property

**An Error made without a message has no own `message` property, since Phase 730** ([`docs/phases/730-an-error-with-no-message.md`](docs/phases/730-an-error-with-no-message.md), [finding 730](docs/findings/730-the-error-always-had-a-message.md)): §19.5.1.1 (and §19.5.6.1.1 for the six native kinds) defines `message` **only** when the argument is not undefined, so `new Error()`, `Error()` and `new Error(undefined)` have none — `hasOwnProperty('message')` is false, and `.message` answers the prototype chain. The engine's constructor always called `js_make_error(kind, "")`, which always defined the property, so every error had one:

```
new Error().hasOwnProperty('message')                       // Node false, engine true
class M extends Error {}; M.prototype.message = 'PM'
new M().message                                             // Node "PM",  engine ""
```

The second line is the one that changes what a program prints: a value a script puts on a subclass's prototype before constructing was erased by the constructor's invention of `""`. `js_make_error` became `js_make_bare_error` (no property) plus a wrapper that defines one, and the constructor asks for the bare error and defines `message` itself only when the argument is not undefined. What does not move: an error made *with* a message still carries it with §19.5.1.1's descriptor, `Error(null)` is `"null"` (it was passed), `cause` is still defined only when given, and an error the **engine** throws keeps its own text.

**Still open:** `getOwnPropertyDescriptor` on an error's `stack` and the ordering §19.5.1.1 step 4 versus `GetPrototypeFromConstructor` (step 3) could not be measured: the first needs a `Proxy` for the constructor to watch the prototype read, and this engine has none. Measured without one, and identical to Node: `Reflect.construct(Error, [msg], P)` reads `P.prototype` before defining `message`, so a prototype `message` that is a setter is not called and a non-writable data one does not refuse the define. `AggregateError` (§20.5.7.1) forwards to §19.5.1.1, so an empty one also has no own `message`; that was checked and was already right.

## Files

`src/js/BuiltinsObject.cpp` (`install_error_builtins`), `src/js/JsOps.cpp` (`js_make_bare_error`, `js_make_error`), `include/litebird/js/JsOps.hpp`, `tests/suites/730-an-error-without-a-message-has-no-own-message.cpp`

## Described in

ECMA-262 §19.5.1.1, §19.5.6.1.1, §20.5.7.1, §10.1.14 `OrdinaryDefineOwnProperty`; `tests/suites/730-an-error-without-a-message-has-no-own-message.cpp`

## Note

**"If message is not undefined" is a branch, not a value.** Passing `""` for a missing argument produces the same string and a different object. The tell is `hasOwnProperty`, and the damage is a prototype value the script set and the constructor overwrote.

## Struck in Phase 1225

`make verify-done-rows` asks this row's question of the engine — `false true []` — `new Error()` has no own `message`, `new Error('x')` has one — and that is
Node v22.22.3's answer. The row of `AGENTS.md` is struck through ([phase](../phases/1225-rows-done-again.md), [finding](../findings/1225-rows-done-again.md)).
