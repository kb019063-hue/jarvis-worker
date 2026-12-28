# A malformed iterator in a transfer list is refused, where Node reads no list

**A malformed iterator in a transfer list is refused, where Node reads no
list** — done in Phase 851 ([phase](../phases/851-a-malformed-iterator-in-a-transfer-list-is-refused.md),
[finding](../findings/851-a-malformed-iterator-in-a-transfer-list-is-refused.md)).
Node v22.22.3 walks a transfer list's iterator with a native loop that stops
where ECMA-262 7.4.3 would throw a `TypeError` — the `Symbol.iterator` method
answers a non-object, `next` is not callable, or a step answers a non-object —
and then reads the value's `transfer`, as it does for a value that is not
iterable; inside a `transfer` it answers `Optional options.transfer argument
must be an iterable`. The engine's one loop over an iterator threw its own
`TypeError` in each of those. `js_transfer_list_of` in `src/js/JsOps.cpp` is
Node's loop for the two transfer-list readers, `message_port_transfer_list`
(`src/js/DomWindowBindings.cpp`) and `worker_transfer_list`
(`src/js/Worker.cpp`), which now read `Symbol.iterator` once and hand it on;
what the method, `next`, `done` or `value` throws is still thrown, what was
read of a malformed iterator is dropped without being validated, and
`return` is never asked for.

**Still open:** nothing in this task. The window's own `postMessage` shares
the plain sequence read and was left as Phase 822 left it, and
`structuredClone(v, { transfer })` reads its list in `reserve_transfer_buffers`
(`src/js/BuiltinsObject.cpp`), where a step that is not an object is still the
language's `TypeError`; the language's loops keep 7.4.3's `TypeError`, which is
the standard's answer and Node's.

## Files

`src/js/JsOps.cpp` (`js_transfer_list_of`, beside `iterate_with` and
`js_iterable_to_vector`), `include/litebird/js/JsOps.hpp`,
`src/js/DomWindowBindings.cpp` (`message_port_transfer_list`),
`src/js/Worker.cpp` (`worker_transfer_list`),
`tests/suites/851-a-malformed-iterator-in-a-transfer-list-is-refused.cpp`

## Described in

Node v22.22.3 (measured on 5 and 6 December 2026),
[`docs/phases/822-postmessage-takes-null-and-an-object-as-a-transfer-list.md`](../phases/822-postmessage-takes-null-and-an-object-as-a-transfer-list.md)
§4, [`docs/phases/851-a-malformed-iterator-in-a-transfer-list-is-refused.md`](../phases/851-a-malformed-iterator-in-a-transfer-list-is-refused.md)
§2; ECMA-262 7.4.3

## Note

ECMA-262 7.4.3 makes a non-object iterator result a `TypeError`, so this was a
place where Node is lenient and the engine strict. The same loop reads
`for…of`, spread and `Array.from`, and they keep the standard's answer: the
change is a function beside `iterate_with`, which only the transfer-list
readers call.
