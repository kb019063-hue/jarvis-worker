# Phase 851 — a malformed iterator in a transfer list is read as Node reads it

Task: "A malformed iterator in a transfer list is refused, where Node reads no
list" (its row is struck in this pull request). Found in Phase 822, which made
a MessagePort's and a Worker's transfer argument agree with Node v22.22.3 for
the argument itself and left the loop over its iterator alone. Finding 851;
agent Whimbrel.

## 1. What was wrong

Phase 822's measurement left six of its 94 answers differing from Node's, and
all six were one thing: an iterator that is malformed. The engine has one loop
over an iterator (`iterate_with` in `src/js/JsOps.cpp`), and it is the
standard's: ECMA-262 7.4.3 makes a step that is not an object a `TypeError`,
and so does a `Symbol.iterator` method that answers a non-object, and a `next`
that is not callable is a `TypeError` from the call. Node v22.22.3 does not
read a transfer list that way. It walks the iterator with a native loop of its
own, which *stops* where the standard's would throw.

The task's row said what Phase 822 had measured: "Node reads no list". That is
what Node does with the six arguments Phase 822 fed it, none of which carried
a `transfer` property. This phase measured the rule whole, and the row was
incomplete: after a malformed iterator Node treats the value as one that is not
iterable, and reads its `transfer`.

## 2. What Node v22.22.3 answers

Measured on a `MessagePort` with one script that runs in Node and in the engine
(`port1.postMessage({ x: 1, buf }, argument)`, 124 arguments, each in its own
process; each line is the outcome, whether the buffer inside the argument was
transferred, whether the message was delivered, whether each buffer a
`transfer` carried was transferred, and a log of every property read and every
call made):

| The argument's iterator | Node, as the list | Node, inside a `transfer` |
|---|---|---|
| the `Symbol.iterator` method answers something that is not an object (`5`, `undefined`, `null`, a string, `true`) | no list, and `transfer` is read next | `TypeError: Optional options.transfer argument must be an iterable` |
| the iterator has no `next`, or `next` is not callable (`5`, `null`, `undefined`, a string, an object, `true`) | no list, and `transfer` is read next | the same sentence |
| a step answers something that is not an object (`5`, `undefined`, `null`, a string, `true`, a symbol) | no list, and `transfer` is read next | the same sentence |
| the method, `next`, `done` or `value` throws | thrown, whatever it is — a `TypeError` too | thrown |
| a step is a function or an array | an object: its `undefined` value is an invalid entry | the same |

Four more things the measurement settled:

- **A malformed iterator makes the value one that is not iterable, and
  `transfer` is read.** `{ [Symbol.iterator]() { return 5; }, transfer: [ab] }`
  transfers `ab`; with `transfer: 5`, `null`, `{}`, an object with no iterator
  or a malformed iterator of its own, Node answers `Optional options.transfer
  argument must be an iterable`. That is every malformed shape: the method's
  result, a `next` that is not callable, a step that is not an object, and a
  step that is not an object after an entry. Inside a `transfer` there is no
  second fallback: the inner value's own `transfer` is not read.
- **What was read of a malformed iterator is dropped, and never validated.** An
  invalid entry or a duplicate before the malformed step is no
  `DataCloneError`; the message is posted, and no buffer is detached.
- **What is read, and how often.** `Symbol.iterator` once — the engine read it
  twice, in the guard of `message_port_transfer_list` and again in
  `js_iterable_to_vector`; `next` once, before the first step; `done` before
  `value`, and `value` not at all when `done` is truthy; `return` never, not
  even when the walk stops on a malformed step. `this` is the argument for the
  method and the iterator for `next`. `done` is read for its truth: `done: 1`
  ends the list and `done: 0` does not.
- **A `TypeError` is not a malformed iterator.** A method or getter that throws
  a `TypeError` throws it out of `postMessage`; Node does not fall back to
  `transfer` for it.

And two more, of the argument itself. An argument that is a well-formed
iterable *is* the list, and its `transfer` is never read. An argument that is
not iterable has `Symbol.iterator` read once, and then `transfer`, whose
getter runs before the iterator inside it is touched.

Before this phase 65 of the 124 lines differed from Node's — 60 in the
outcome, 40 of them where Node posts the message and 20 where it refuses
with the options sentence, and 5 in the log alone, the second read of
`Symbol.iterator`. After it none does.

## 3. What changed

- `src/js/JsOps.cpp`, `include/litebird/js/JsOps.hpp`:
  `js_transfer_list_of(iterable, method, out)`, Node's loop for a transfer
  list. `method` is what the caller read for `Symbol.iterator`, so it is read
  once. A method result that is not an object, a `next` that is not callable
  and a step that is not an object each return false with `out` untouched;
  what the method, `next`, `done` or `value` throws is thrown. An array or a
  string the realm still iterates itself is read directly, as
  `js_iterable_to_vector` does.
- `src/js/DomWindowBindings.cpp` (`message_port_transfer_list`) and
  `src/js/Worker.cpp` (`worker_transfer_list`): `Symbol.iterator` is read once
  and handed to the loop with the value it came from. A false answer falls
  through to the read of `transfer`, which is what Node does with a value that
  is not iterable; inside a `transfer` it is the other sentence.
- `tests/suites/851-a-malformed-iterator-in-a-transfer-list-is-refused.cpp`:
  101 checks, each against Node's own answer — the three malformed shapes in
  both forms, what is dropped and what is still validated, the fallback to
  `transfer`, what still throws, what is read and how often, a `Worker`, and a
  worker's own `postMessage` — and four assertions on what the peer receives.

## 4. What is not changed here

- **The language's own loops.** `for…of`, spread and `Array.from` keep 7.4.3's
  `TypeError`, which is the standard's answer, and Node v22.22.3's: measured
  there, all three malformed shapes throw `TypeError` in all three. The
  sentence for a `next` that is not callable is the engine's (`5 is not a
  function`, `[object Object] is not a function`) where V8's names the type
  (`number 5 is not a function`, `object is not a function`) and its spread
  names the binding instead (`o is not iterable`; with another binding,
  `it is not a function or its return value is not iterable`). The standard
  says nothing of the words, and V8's own words change with the call site,
  so that is left as it is and is no task.
- **The window's own `postMessage`.** It shares the plain sequence read
  (`message_transfer_list`) and is left as Phase 822 left it: a malformed
  iterator there is still the language's `TypeError`. Node has no window to
  measure it against.
- **`structuredClone(v, { transfer })`.** Its list is read by
  `reserve_transfer_buffers` (`src/js/BuiltinsObject.cpp`), which Phase 828
  gave Node's sentence for a `transfer` that is not iterable; a step that is
  not an object is still the language's `TypeError` there. It is not measured
  in this phase, and is left as it is.
- **The other readers of `js_iterable_to_vector`** — `AggregateError`,
  `AbortSignal.any`, `File`, `URLSearchParams`, `MutationObserver` — are
  untouched.

## 5. Verification

- `make -j2 all`: exit 0.
- `make -j2 suite SUITE=tests/suites/851-a-malformed-iterator-in-a-transfer-list-is-refused.cpp`:
  PASSED. It was made to fail first: with `include/litebird/js/JsOps.hpp`,
  `src/js/JsOps.cpp`, `src/js/DomWindowBindings.cpp` and `src/js/Worker.cpp`
  taken back to `main` and the engine rebuilt, 70 of its 101 checks are wrong
  and it stops at the `assert(failures.empty())` of line 436.
- The probe of §2, the same script in Node v22.22.3 and in the engine:
  65 of its 124 lines differ before the change and none after — outcome,
  buffers detached, message delivered and the log of reads and calls
  alike.
  The probe and the two runs on `main`'s files were made on `9bddc9d`,
  which differs from `3e74c0e` in two comments only.
- The gates, on `3e74c0e` (this pull request's head: its engine, suite and
  documents): `make test` — all 834 engine test suites, and the cross-origin
  suite's 114 checks with 0 failures; `make conformance` — DOM tree
  construction 1973/1973; `make js-conformance` — 1154/1158, everyday 90/90, 0
  crashes and 0 timeouts; `make dom-conformance` — 678/678, everyday 68/68;
  `make url-conformance` — 1188/1188; `make wpt` — 9570/9824 subtests in 190
  files, 254 failing as listed; `make diff-trees` — 1500/1500, 0 differ; `make
  reftests` — 502 pairs from 808 pages, 333 agree, 169 disagree, 0 ungraded;
  `make security-websocket` — 66 checks, 0 failures. Every one of them exits
  0. They were run again on this pull request's two merges with `main`
  (`41c47d1`, the watch's own tooling and documents, and `6378e6a`, a finding
  and a probe under `tools/real_pages/`; no engine code in either), with the
  same numbers.
- `make diff-selectors`, which must not have moved: 18/18 controls pass; 400
  cases, 3160 selectors and 794 pairs asked; 5542 questions, 5542 agree, 0
  disagree; 0 cases refused; 0 cascade drift. It exits 0.
- The sanitizer build's own suite (`make -j2 asan-suite SUITE=…`), on
  `931b2ea`: exit 0, the suite passes in the AddressSanitizer and
  UndefinedBehaviorSanitizer build with no report from either.
