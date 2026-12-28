# Finding 822 — a transfer list that is not iterable was refused in the iterator's words

**Severity:** low. `null` and an object that is not iterable were refused with
a `TypeError`, which is the class a browser gives for the same argument, so a
caller that catches `TypeError` was not misled; the sentence was the iterator's
(`null is not iterable`, `[object Object] is not iterable`) and Node v22.22.3
accepts both. `{ transfer: [ab] }` was refused the same way, where Node
transfers the buffer.

**Found in:** Phase 813, which refused a primitive transfer argument in Node's
words and wrote in its own "What is not changed here" that `null` and an object
were left as they were. Phase 691, section 5, had named the primitive case.

## Where it came from

`9c3fce14` (2026-11-17, "Implement module workers and structured clone") is the
first commit that reads a `postMessage` transfer argument through the iterator;
Phase 640 (`9008dbb2`) moved that read into `message_transfer_list` in
`DomWindowBindings.cpp` and `Worker.cpp`. Phase 813 put a guard in front of it
for primitives only, so `null` and every object stayed on the iterator's read.

## Why it survived

- **The engine's rule was assumed to be the browser's.** A Web IDL
  `sequence<object>` conversion refuses `null` and an object with no
  `Symbol.iterator`, so refusing them looked right. Node's `MessagePort` is not
  that conversion: it accepts both, and reads `transfer` off an object that is
  not iterable.
- **The suite of Phase 813 checked what the phase changed.** It fed five
  primitives, and for "nothing is refused where Node accepts it" it tried no
  list and an array of one buffer — neither `null` nor `{}`.

## Lesson

A reference's rule for an argument is measured, not inferred from the standard
that a browser follows. The cheap probe is one script that runs in both: 94
arguments, one line each, and the whole of Node's rule for an object was in the
diff — including the `transfer` property, which the task's note had not
imagined.
