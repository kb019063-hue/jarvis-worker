# Finding 851 — a malformed iterator in a transfer list was refused where Node reads no list

**Severity:** low. An iterator that is malformed — the `Symbol.iterator` method
answers a non-object, `next` is not callable, or a step answers a non-object —
was refused with the engine's own `TypeError` (`Iterator result 5 is not an
object`, `Result of the Symbol.iterator method is not an object`, `5 is not a
function`). Node v22.22.3 stops its loop there, posts the message with no list,
and reads the value's `transfer` as it does for one that is not iterable; inside
a `transfer` it answers `Optional options.transfer argument must be an
iterable`. A caller that catches `TypeError` around `postMessage` is not
misled, but a script that hands `postMessage` an iterator of its own and
expects the buffer to go across is: the message is not sent at all.

**Found in:** Phase 822, whose measurement left six of 94 answers differing from
Node's and named them in its "What is not changed here" as this task.

## Where it came from

The transfer list has been read through the iterator since `9c3fce14`
(2026-11-17, "Implement module workers and structured clone"); Phase 640
(`9008dbb2`) moved that read into `message_transfer_list` in
`DomWindowBindings.cpp` and `Worker.cpp`, and Phase 822 (`a6fe73f1`) put
Node's rule for the argument in front of it. The loop behind it is the
engine's one loop over an iterator, `iterate_with` in `src/js/JsOps.cpp`, which
is ECMA-262 7.4.3's: every one of these shapes is a `TypeError` there, and for
`for…of`, spread and `Array.from` it still is.

## Why it survived

- **The standard's rule was taken for the reference's.** ECMA-262 7.4.3 makes a
  non-object iterator result a `TypeError`, and a Web IDL `sequence<object>`
  conversion is the same kind of read. Node's `MessagePort` does not use either:
  it walks the iterator itself and stops.
- **Phase 822's suite checked what the phase changed.** It held the argument to
  Node's rule and said in so many words that the loop was "not touched: that is
  the loop's rule (ECMA-262 7.4.3), not the argument's".
- **The task's own summary was incomplete.** "Node reads no list" is true of
  the six arguments Phase 822 fed it, none of which had a `transfer` property.
  Measured whole, a malformed iterator makes Node read `transfer` next, so
  `{ [Symbol.iterator]() { return 5; }, transfer: [ab] }` transfers `ab`.

## Lesson

When a reference is measured, measure what it does *after* the case that
differs, not only the case itself. The six differing answers were all "no
list"; the same six with a `transfer` property on the argument are a transfer,
and that is the part a caller is more likely to meet. And a loop that the
standard defines is not the loop every API uses — the transfer list has one of
its own, which is why this is a function beside `iterate_with` and not a change
to it.
