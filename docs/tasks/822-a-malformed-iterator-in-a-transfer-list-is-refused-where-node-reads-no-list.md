# A malformed iterator in a transfer list is refused, where Node reads no list

**Still open.** Node v22.22.3 reads a transfer list with a native loop that
stops, and takes no list, where this engine's one loop over an iterator throws
a `TypeError`:

- `next()` answering a value that is not an object — Node: no list; engine:
  `Iterator result 5 is not an object`.
- a `Symbol.iterator` answering a value that is not an object — Node: no list;
  engine: `Result of the Symbol.iterator method is not an object`.
- a `next` that is not a function — Node: no list; engine: `5 is not a
  function`.

Inside a `transfer` property Node refuses with `Optional options.transfer
argument must be an iterable` and the engine with its own sentence. Six of the
94 answers of Phase 822's measurement differ for this reason, three in a list
and three in a `transfer`.

Measured in Phase 822, which fixed the argument itself and left the loop alone.

## Files

`src/js/JsOps.cpp` (`iterate_with`, `js_iterable_to_vector`,
`js_iterator_method`)

## Described in

Node v22.22.3 (measured on 5 December 2026),
[`docs/phases/822-postmessage-takes-null-and-an-object-as-a-transfer-list.md`](../phases/822-postmessage-takes-null-and-an-object-as-a-transfer-list.md)
§4

## Note

ECMA-262 7.4.3 makes a non-object iterator result a `TypeError`, so this is a
place where Node is lenient and the engine is strict. The same loop reads
`for…of`, spread and `Array.from`: a change here is the whole language's, not
the transfer list's, and it wants the standard's answer and Node's measured
side by side.
