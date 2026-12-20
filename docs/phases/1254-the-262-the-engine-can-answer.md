# Phase 1254: The `$262` the engine can answer

The test262 runner's host object, [finding 1254](../findings/1254-the-detached-buffer-tests-were-counted-against-the-engine.md).

## What was wrong

test262 asks the **host** — not the language — for what a language cannot
describe about itself: the global object, a second realm, a detached buffer, a
collection. It asks through one global object, `$262`, and this runner provided
none of it, so every test that named it was counted against the engine for a
reason of the runner's. The runner's own docstring said so in one line
("`$262` (other realms, agents, detached buffers) is not provided, so tests
that need it fail") and nothing measured what that line cost.

It cost more than 485 tests: of the 498 in the suite that name `$262`, **two**
passed before this phase. The engine could answer nearly all of the rest. It
has had `ArrayBuffer.prototype.transfer` since Phase 157
([phase 157](../phases/157-arraybuffer-transfer-and-resize.md)), a `gc` on the
global since the shell was written, indirect `eval` for the global scope, and a
second realm for as long as a frame has had a `contentWindow` — which, measured
here, is a realm in the sense test262 means: `frame.contentWindow !== window`,
`frame.contentWindow.Array !== Array`, `frame.contentWindow.eval("1 + 1")` is
`2`, and an array made in the frame is not `instanceof` this realm's `Array`.

## What changed

- **`tools/conformance/run_test262.py`** — `HOST_HOOKS`, a `$262` with the five
  members the engine can answer honestly:

  | member | what it is | why it is honest |
  | :--- | :--- | :--- |
  | `global` | `globalThis` | the realm's global object |
  | `evalScript(source)` | `(0, eval)(source)` | indirect eval runs in the global scope and answers the completion value, which is the contract |
  | `detachArrayBuffer(buffer)` | `buffer.transfer()` | the standard's own way to detach, Phase 157; a non-buffer throws `TypeError`, a detached buffer throws too |
  | `gc()` | the shell's `gc` | a real collection, not a no-op |
  | `createRealm()` | a frame's `contentWindow` and its `eval` | a realm of its own, checked above |

  What is **not** given is what the engine has not, and each absence is named
  in the comment beside the object: `createRealm` needs a realm, `agent` needs
  `Atomics` and a second agent, `IsHTMLDDA` is host-defined, and there is no
  `SharedArrayBuffer` to refuse. A test that asks for one of those still fails
  and still names what it asked for.

- **The object goes to the tests that ask for it, and no others.** The first
  version of this change gave it to every test, which cost ~700 bytes of
  argument on each of 47,967 scripts, and `language/identifiers/
  start-unicode-10.0.0-escaped.js` — a passing test at the kernel's argument
  limit — became a `skip`: a test the lane no longer grades. `script()` now
  adds it when the test's own text names `$262`, or when an included harness
  file does (`detachArrayBuffer.js` and `atomicsHelper.js` do, on the test's
  behalf).

- **`tools/conformance/test_run_test262_reader.py`** — four cases: the five
  members are defined, `agent` and `IsHTMLDDA` are not, a test that asks is
  given it before its own text, a test that does not ask is not given it, and
  an included harness that asks is enough.

- **One new row** for what a second realm exposed on the first day
  (`docs/tasks/1254-a-cross-realm-constructor-is-not-the-regexp-of-this-realm.md`),
  and the two task files that said "this needs `$262`" now say what the tests
  answer instead.

## What it was measured with

The same binary throughout (`build/litebird`), a paired run of the runner
before and after the change, and a per-test diff of the two JSON files
(`--json`), so "gained" and "lost" are tests and not totals:

```
the 498 tests that name $262      2 pass -> 140 pass   +138, 0 lost
the default 21 directories       15,453 -> 15,484      +31,  0 lost
                                  of 15,686, fail 233 -> 202
built-ins language annexB        39,185 -> 39,463      +278, 0 lost
                                  of 47,967, fail 8,774 -> 8,496, skip 8 -> 8
built-ins/RegExp/escape          19 of 20 -> 20 of 20  (cross-realm.js was the one)
```

The 31 of the default lane are `built-ins/Symbol` 17, `built-ins/Function` 6,
`built-ins/Error` 4, `language/expressions` 3 and `built-ins/Object` 1 — every
one of them a test that asked the host for a realm or a buffer.

## What is still open

- **Of the 498, 347 still fail, and what they ask for is not the runner's to
  give**: `$262.agent` 82 (Atomics), a BigInt literal 45, `Proxy` 55 across two
  spellings, `Intl` 11, and 10 that now fail on the engine's own answer.
- **Two of those 10 are defects, and are written down**: the legacy `RegExp`
  getters accept a cross-realm constructor (6 tests, the new row) and
  `AggregateError` takes this realm's prototype for a cross-realm `newTarget`
  whose `prototype` is not an object (`built-ins/AggregateError/
  proto-from-ctor-realm.js`, row 40's file).
- **`docs/metrics.json` is 31 low for this lane**: its
  `test262_default_directories.now_pass` is 15,448, measured on 9 December with
  the runner before this change. The same tree read 15,453 with that runner and
  reads 15,484 with this one; it is one ledger line and a `make metrics`, not a
  number this phase should invent.
