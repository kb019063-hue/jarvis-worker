# Phase 822 — `postMessage` takes `null` and an object as a transfer list, as Node does

Task: "`postMessage` takes `null` and an object as a transfer list, as Node does"
(its row is struck in this pull request). Found in Phase 813, which refused a
primitive transfer argument in Node's words and left `null` and an object as
they were. Finding 822; agent Whimbrel.

## 1. What was wrong

`null` and every object that is not iterable were refused by the iterator's own
read, in the words of the value: `null is not iterable`, `[object Object] is
not iterable`. Node v22.22.3 accepts both. The task's note asked for Node's rule
for an object before the fix was written, because `{ length: 1, 0: 1 }` is not
refused for its entry.

## 2. What Node v22.22.3 answers

Measured on a `MessagePort` with one script that runs in Node and in the engine
(`port1.postMessage({ x: 1 }, argument)`, 94 arguments; each line is the outcome,
whether the buffer inside the argument was transferred, and what was read):

| The argument | Node v22.22.3 |
|---|---|
| absent, `undefined`, `null` | no list |
| a primitive: number, boolean, string, symbol, BigInt | `TypeError: Optional transferList argument must be an iterable` (Phase 813) |
| an object or a function whose `Symbol.iterator` is a function | that iterator is the list |
| an object or a function whose `Symbol.iterator` is not a function | its `transfer` is read: `undefined` is no list; an object with a function there is the list; anything else is `TypeError: Optional options.transfer argument must be an iterable` |
| an `ArrayBuffer` | that second sentence, because `ArrayBuffer.prototype.transfer` is a function |

Three more things the measurement settled:

- **What is read, and in which order.** `Symbol.iterator` is read first; a
  getter runs, and what it throws is thrown. `transfer` is not read when the
  object is iterable, so an array or a `Set` that carries a `transfer` property
  is still its own list.
- **`{ transfer: [ab] }` is not the only form.** `{ transfer: new Set([ab]) }`
  transfers too, and `{ transfer: null }`, `{ transfer: 5 }`, `{ transfer: {} }`
  and `{ transfer: 'ab' }` are refused with the second sentence — a string is
  not a list there, although it is iterable.
- **A `Worker` answers as a port does**, and so does a worker's own
  `postMessage`.

Before this phase 51 of the 94 answers differed from Node's. After it 6 do, and
all six are a malformed iterator (§4).

## 3. What changed

- `src/js/DomWindowBindings.cpp`: `message_port_transfer_list` reads the
  argument as §2 says. The guard of Phase 813 is the table's primitive row.
- `src/js/Worker.cpp`: `worker_transfer_list`, the same read, for
  `Worker.prototype.postMessage` and a worker's own `postMessage`.
- `tests/suites/822-postmessage-takes-null-and-an-object-as-a-transfer-list.cpp`:
  the six arguments the task names, what was already right, the `transfer`
  property in its measured forms, the order of the two reads, a `Worker`, and a
  worker's own `postMessage` — 30 checks, each against Node's own answer, and
  five more on what a worker replies.

## 4. What is not changed here

- **The window's own `postMessage`.** It shares the plain sequence read
  (`message_transfer_list`) and is left as it was: `null` and an object that is
  not iterable are still refused there. Node has no window to measure it
  against, and Phase 813 left it out for the same reason.
- **A malformed iterator.** Where Node reads no list, the engine's one loop
  over an iterator refuses: `next()` answering `5` (`Iterator result 5 is not an
  object`), a `Symbol.iterator` answering `5` (`Result of the Symbol.iterator
  method is not an object`), and a `next` that is not a function. Inside a
  `transfer`, Node answers its second sentence and the engine its own. Not
  touched: that is the loop's rule (ECMA-262 7.4.3), not the argument's.
  [Task 822](../tasks/822-a-malformed-iterator-in-a-transfer-list-is-refused-where-node-reads-no-list.md).
- **`structuredClone(v, { transfer: 5 })`** (Phase 813's open item): its own
  message path.

## 5. Verification

- `make -j2 all`: exit 0.
- `make -j2 suite SUITE=tests/suites/822-postmessage-takes-null-and-an-object-as-a-transfer-list.cpp`:
  PASSED. It was made to fail first: with `src/js/DomWindowBindings.cpp` and
  `src/js/Worker.cpp` taken back to `03bee939` and the engine rebuilt, it reports
  twenty of its checks as wrong and stops at the `assert(failures.empty())` of
  line 163.
- The probe of §2, the same script in Node v22.22.3 and in the engine: 51 of its
  94 lines differ before the change and 6 after; the six are §4's malformed
  iterators.
- The gates, on `5f255e51c` (this pull request's engine and suite): `make test` —
  all 820 engine test suites, and the cross-origin suite's 114 checks with 0
  failures; `make conformance` — DOM tree construction 1973/1973; `make
  js-conformance` — 1154/1158, everyday 90/90, 0 crashes and 0 timeouts; `make
  dom-conformance` — 678/678, everyday 68/68; `make url-conformance` — 1188/1188;
  `make wpt` — 9570/9824 subtests in 190 files, 254 failing as listed; `make
  diff-trees` — 1500/1500, 0 differ; `make reftests` — 502 pairs from 808 pages,
  329 agree, 173 disagree, 0 ungraded; `make security-websocket` — 66 checks, 0
  failures. Every one of them exits 0.
- `make diff-selectors`, which must not have moved: 18/18 controls pass; 400
  cases, 3160 selectors and 794 pairs asked; 5542 questions, 5542 agree, 0
  disagree; 0 cases refused; 0 cascade drift. It exits 0.
- The sanitizer build's own suite (`make -j2 asan-suite SUITE=…`) was not run in
  the sandbox: CI runs the sanitizer build on the head commit.
