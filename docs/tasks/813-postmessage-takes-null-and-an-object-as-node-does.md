# `postMessage` takes `null` and an object as a transfer list, as Node does

**A `MessagePort`'s, a `Worker`'s and a worker's own `postMessage` take `null` and an object as their transfer
argument since Phase 822** ([phase](../phases/822-postmessage-takes-null-and-an-object-as-a-transfer-list.md),
[finding](../findings/822-a-transfer-list-that-is-not-iterable-was-refused.md)): `null` is no list; an object or
a function whose `Symbol.iterator` is not a function is no list either, unless it has a `transfer` property,
which is then the list and must be an object with a function there
(`TypeError: Optional options.transfer argument must be an iterable` otherwise). An `ArrayBuffer` is refused
that way, because `ArrayBuffer.prototype.transfer` is a function. `Symbol.iterator` is read first, and
`transfer` is not read when the object is iterable. Measured on Node v22.22.3 with 94 arguments: 51 answers
differed before, 6 after, and those six are the next paragraph.

**What is still open is not the argument.** A malformed iterator is refused where Node reads no list: `next()`
answering a value that is not an object, a `Symbol.iterator` answering one, and a `next` that is not a function
([task](822-a-malformed-iterator-in-a-transfer-list-is-refused-where-node-reads-no-list.md)). The window's own
`postMessage` shares only the plain sequence read and is unchanged: `null` and an object that is not iterable are
still refused there, and Node has no window to measure it against. `structuredClone(v, { transfer: 5 })` keeps
its own message.

## Files

`src/js/DomWindowBindings.cpp` (`message_port_transfer_list`; the window's `message_transfer_list` is unchanged),
`src/js/Worker.cpp` (`worker_transfer_list`),
`tests/suites/822-postmessage-takes-null-and-an-object-as-a-transfer-list.cpp`;
`src/js/JsOps.cpp` (`js_iterable_to_vector`, `js_iterator_method`, `iterate_with`) is where the list is read, and
is unchanged

## Described in

Node v22.22.3 (measured on 5 December 2026),
[`docs/phases/813-primitive-transfer-list-is-node-sentence.md`](../phases/813-primitive-transfer-list-is-node-sentence.md)
§4, and Phase 691, section 5

## Note

**The note was right that the rule had to be measured before the fix was written, and the measurement found more
than the task named.** `{ length: 1, 0: 1 }` is not refused because Node reads no index of an object; it reads
`Symbol.iterator`, and only when that is a function does it iterate. What the task did not imagine is the
`transfer` property: an object that is not iterable and has one is an options bag, which a `MessagePort` takes
and a browser's does not.
