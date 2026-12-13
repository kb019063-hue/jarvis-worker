# Phase 1073 — a refused write says why it was refused

`[[Set]]` has five ways to answer false, and Node v22.22.3 gives each a
different sentence. This engine gave four of them the read-only sentence —
worded wrong, without the object in it — and gave a strict assignment a
fifth sentence no engine says. `Object.assign` into a getter-only target,
a strict `o.x = 2` over a getter on the prototype, and `push` on a frozen
array all reported `Cannot assign to read only property 'x' of object`,
where the browser says three different things and names the object in each.

`JsValue::set_refusal_text` (`src/js/JsValue.cpp`) reads the cause off the
receiver's chain after the refusal and `set_failure_message` words it as V8
words it. The callers that throw now ask it: `Object.assign`
(`BuiltinsObject.cpp`), `PutValue` and the with-scope and global-record
paths and `super` (`JsEval.cpp`), `push` and the array helpers
(`BuiltinsArray.cpp`).

## The matrix

Measured on Node v22.22.3, the whole page against the same source; the
phases below are the ones that were wrong.

| a write that fails because | Node v22.22.3 | before |
| :--- | :--- | :--- |
| the property is non-writable | `Cannot assign to read only property 'x' of object '#<Object>'` | `Cannot assign to read only property 'x' of object` |
| a getter has no setter | `Cannot set property x of #<Object> which has only a getter` | `Cannot assign to read only property 'x' of object` |
| the object is not extensible | `Cannot add property y, object is not extensible` | `Cannot assign to read only property 'y' of object` |
| an array's `length` may not move | `Cannot assign to read only property 'length' of object '[object Array]'` | `Cannot assign to read only property '1' of object` |
| a strict assignment, any cause | the same four strings | `Cannot set property 'x' of this object` |

## How an object is named

V8's `Object::NoSideEffectsToString`, read from V8's source
(`src/objects/objects.cc`) and checked against Node: an object whose
`toString` is still `Object.prototype.toString` and whose `constructor` is a
named function is `#<Name>`, and everything else is `[object Tag]`. So:

| receiver | name |
| :--- | :--- |
| `{}`, an `arguments`, `Object.create({})` | `#<Object>` |
| `new Map()`, `new Set()`, `new Promise()` | `#<Map>`, `#<Set>`, `#<Promise>` |
| `new Date()`, `/re/`, `new String('a')`, a Boolean or Number wrapper | `[object Date]` and so on |
| `Object.create(null)` | `[object Object]` |
| a class instance | `#<C>` |
| a function | its source: `function f() {}` |
| an error | its own text: `TypeError: boom` |

A read-only property names the **holder** of the descriptor — `#<A>` for a
getter on `A.prototype` even when the object written to is a `B` — and the
receiver for extensibility and for a read-only `length`.

## Verification

* `make suite SUITE=a_refused_write_says_why` — one suite, passed; it fails
  at its first assertion on the engine before this change.
* `make test` — all 979 suites, 114 cross-origin checks, 0 failures.
* `make js-conformance` — 1154/1158, unchanged.
* `make verify-bytecode` — 0 failures.
* test262 at `2e58f87d8350` — 15,453 / 15,686, unchanged (the residuals are
  absent features: Proxy 104, `$262` 55, BigInt 22, and so on).

`tests/suites/425-global-var-fast-path.cpp` pinned the invented string in two
places; both now pin Node's sentence.

## What is left

A typed array's refusal, and the `@@toStringTag` of a typed array or an
iterator, are not matched, because this engine has neither tag — a separate
gap, not a message one.
