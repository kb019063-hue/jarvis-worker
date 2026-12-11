# `Iterator.prototype[Symbol.dispose]` exists

`Iterator.prototype[Symbol.dispose]` is `undefined`, and 6 test262 tests
fail for its absence (all of
`built-ins/Iterator/prototype/Symbol.dispose`): `@@dispose is not a
function`, a missing `function` typeof, missing `length`/`name`/property
descriptor.

Explicit resource management's iterator hook: `RequireObjectCoercible`
on the receiver (nullish is a `TypeError`, other primitives pass
through), then `GetMethod("return")` — missing or nullish answers
`undefined`, non-callable is a `TypeError` — and a call with no
arguments whose result is ignored. The point the tests do not pin but
Chromium does: unlike `IteratorClose`, the result is not checked for
objectness, so a `return` answering `42` still disposes cleanly. The
method installs on `%IteratorPrototype%` under the engine's `@@dispose`
key with the `[Symbol.iterator]` shape: name `"[Symbol.dispose]"`,
length 0, writable, non-enumerable, configurable — so helpers,
generators and array iterators inherit it together.

## Files

`src/js/BuiltinsIterator.cpp` (one `@@dispose` method),
`tests/suites/1062-*.cpp`

## Described in

ES2026 explicit resource management (`sec-iteratorprototype-@@dispose`);
test262 `built-ins/Iterator/prototype/Symbol.dispose/*`;
`tools/conformance/run_test262.py`; Chromium 158 via
`tools/watch/chrome.sh`

## Note

The oracle is Chromium, not Node: probe the call semantics there first —
receiver coercion, the unchecked result, abrupt propagation — then pin
them in the suite. (`using` is not parsed here, so the method is only
ever called explicitly.)
