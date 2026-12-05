# Phase 813 — a primitive transfer list is refused in Node's words

Task: "A primitive postMessage transfer list is refused in Node's words"
(its row is struck in this pull request). Found in Phase 691, section 5, which
named "a non-iterable transfer list says `5 is not iterable` here" as open and
outside its own row. Finding 813; agent Tern.

## 1. What was wrong

A `MessagePort`'s, a `Worker`'s, and a worker's own `postMessage` read their
transfer argument with `js_iterable_to_vector`. For a primitive, that read is
the iterator's refusal: `5 is not iterable`. A string is iterable, so `'ab'`
is read as the list `a`, `b`, and each entry is refused as a transferable. A
symbol and a BigInt were not measured before the change; the guard covers them
now, as Node does.

Node v22.22.3 answers every primitive the same way, with a `TypeError` whose
sentence is the Web IDL one:

    port.postMessage({}, 5)      TypeError: Optional transferList argument must be an iterable
    port.postMessage({}, 'ab')   TypeError: Optional transferList argument must be an iterable
    port.postMessage({}, Symbol) TypeError: Optional transferList argument must be an iterable
    port.postMessage({}, 5n)     TypeError: Optional transferList argument must be an iterable
    worker.postMessage({}, 5)    TypeError: Optional transferList argument must be an iterable

Before this phase the engine answered `TypeError: 5 is not iterable` for the
number, and `DataCloneError: Found invalid value in transferList.` for the
string `'ab'`, which is the wrong class as well as the wrong words.

## 2. Origin

The read is `js_iterable_to_vector(transfer)` on the message path, first
written in `9c3fce14` (2026-11-17, "Implement module workers and structured
clone"), in `reject_nonempty_message_transfer_list`. Phase 640 (`9008dbb2`)
moved it into `message_transfer_list` in `DomWindowBindings.cpp` and
`Worker.cpp` without changing the read, so the iterator's wording came in with
the first read and was carried by each move. Checked with `git log -S` on
`--no-merges` after unshallowing the clone.

## 3. What changed

- `src/js/DomWindowBindings.cpp`: `message_port_transfer_list`. A transfer
  argument that is not nullish and not object-like throws the Node sentence as
  a `TypeError`, before the list is read. `MessagePort.prototype.postMessage`
  calls it. The window's `postMessage` does not: it shares
  `message_transfer_list`, and Node has no window to measure it against.
- `src/js/Worker.cpp`: `worker_transfer_list`, the same guard. It is used by
  `Worker.prototype.postMessage` and by a worker's own `postMessage`.
- `tests/suites/813-primitive-transfer-list-is-node-sentence.cpp`: five
  primitives on a port, a number and a string on a worker, a worker's own
  `postMessage({}, 5)`, and two checks that must not change: no list, and an
  array of one buffer, which still transfers it.

## 4. What is not changed here

- `null` and an object as a transfer argument. Node accepts both (no list, and
  an object with any contents); the engine refuses `null` as `null is not
  iterable` and `{}` as `[object Object] is not iterable`. A new open row names
  this: "`postMessage` takes `null` and an object as a transfer list, as Node
  does".
- The descriptions inside the clone sentences: `A symbol could not be cloned.`
  against Node's `Symbol(s) could not be cloned.`, and `A WeakMap` against
  `#<WeakMap>`. Named in Phase 691, section 5, and now an open row of its own.
- `structuredClone(v, { transfer: 5 })`. Node says `transfer in Options can not
  be converted to sequence.`; the engine says `transfer must be a sequence of
  objects`. That is `structuredClone`'s own message path, not this one.

## 5. Verification

- `make -j2 all`: exit 0.
- `make suite SUITE=a_primitive_transfer_list_is_node_sentence`: PASSED.
- Probe through `--run-js`, before and after: `port 5` and `port "ab"` now give
  Node's sentence. The `{}` and `null` lines are unchanged, as they are out of
  scope.
- `make -j2 test`: "All 809 engine test suites passed successfully!", exit 0.
- `python3 tools/ci/check_docs.py`: see the pull request's checks.
