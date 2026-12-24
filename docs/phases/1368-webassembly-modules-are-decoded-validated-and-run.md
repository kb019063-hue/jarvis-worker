# Phase 1368: WebAssembly modules are decoded, validated and run

[Finding 1368](../findings/1368-a-page-that-asked-for-webassembly-got-a-referenceerror.md).
What is left is [its task](../tasks/1368-webassembly-runs-since-phase-1368.md).

## What was wrong

`WebAssembly` did not exist: a page that named it got a ReferenceError.
`ROADMAP.md` had it under "Deliberate non-goals", with the rule that a non-goal
which becomes a goal gets its own rows in `AGENTS.md`. The person asked for the
engine's missing pieces to be filled in, and this is the first of them.

## What changed

WebAssembly 2.0 without SIMD, with 3.0's extended constant expressions. A module
that uses anything else is a `CompileError`, never something half done.

- **`src/wasm/WasmModule.cpp`** reads the bytes once: it decodes, validates as the
  specification's appendix does, and writes an internal code of fixed-size
  instructions, in which every branch knows its target and how many operands it
  drops. The counts in a module are checked against the bytes that are left, so a
  short file cannot ask for a large allocation. The limits are the ones browsers
  agreed on.
- **`src/wasm/WasmInstance.cpp`** runs it. A value is one 64-bit cell. Calls inside
  WebAssembly do not use the native stack: too deep is a `RangeError`, as a
  script's own recursion is, and the instance can be called again. A
  memory is at most 1 GiB; `memory.grow` past that answers -1.
- **`src/js/BuiltinsWebAssembly.cpp`** is the JavaScript interface: `Module`,
  `Instance`, `Memory`, `Table`, `Global`, the three errors, `validate`,
  `compile`, `instantiate`, and `compileStreaming` and `instantiateStreaming`,
  in pages and in workers.
- **A `Memory`'s `buffer` is the memory**, not a copy: an `ArrayBuffer` over
  bytes it does not own, detached by a `grow`, and refused as a transfer
  (`src/js/TypedArray.cpp`). A view keeps the memory alive.
- **References and the collector.** A table or a global that holds a script value
  holds it for the collector too, and a cycle through an import is collected. What
  only the interpreter's stack holds is kept until the outermost call returns. That
  list belongs to the agent and not to the thread, because a generator runs on a
  thread of its own: the first form kept it for each thread, and a generator
  resumed by an import could free what its caller was about to return. That was
  found by reading, before any test ran into it, and the suite holds it now.
- **`new Response(bytes)`** made a string of a typed array (`"0,97,115,..."`); it
  now reads its body as `fetch` and `Request` do (`src/net/Fetch.cpp`). A `.wasm`
  file has the type `application/wasm` (`src/net/ResourceLoader.cpp`): the streaming
  functions refuse any other.

## How it was verified

```text
$ make wasm-conformance
WebAssembly specification: 27284/27292 commands pass in 87 scripts; 0 fail and are not listed
Web Platform Tests: 1206/1236 subtests pass in 46 files; 30 fail as listed, 0 fail and are not listed
```

- **The specification's own scripts** (`tests/wasm-spec`), every module, call and
  expected error of `test/core` at `wg-2.0.draft1`, without `simd/` and without 546
  tests of the text format. Node v22.22.3 runs the same text, which is how the
  harness was checked. The 8 left are a rule of 2.0 that the current specification
  has dropped; Node does not pass them either.
- **web-platform-tests** (`tests/wpt-wasm`), `wasm/jsapi` and `wasm/webapi` without
  the proposals. All 33 failures are listed with a reason; none is an instruction
  that answers wrong.
- **Damaged modules against Node**: 24,000 modules made from the specification's by
  one to three random edits, `validate` asked of both. None was accepted here and
  refused by Node; 9 were accepted by Node alone. Of those only the last
  8,000's 2 were looked at: value types newer than 2.0. (Measured once, by a
  script that is not in the tree.)
- **`tests/suites/1368-webassembly-runs-in-a-page.cpp`**: errors across the border,
  recursion in and out, the collector, a worker, a page that goes while a module
  compiles, every prefix of a module and six changes to each of its bytes.
- **Address and undefined-behaviour sanitizers** over the seven source files this phase
  adds or changes, linked with the ordinary objects of the rest: both corpora and the suite,
  no report. 32,000 more damaged modules, no report, with four of the seven (`WasmModule`,
  `WasmInstance`, `BuiltinsWebAssembly`, `TypedArray`). The container-overflow check was
  off, because it gives false reports in such a mixed build. `make asan-suite` did not
  finish: the sandbox did not have the memory with two jobs, and with one it stayed on
  `DomHtmlBindings.cpp` for more than ten minutes. So the whole engine has not been run
  under the sanitizers with this change, nor has `make fuzz`; a pull request's own CI run
  skips those jobs, and the lot it lands in runs them.
- **test262**, `built-ins language annexB`, against `main`'s binary at `2fcd5e95f`:
  40,870 of 47,967 before and after; no test is lost and none gained.

## How fast

Two small programs, start-up not counted, three runs of each, the middle one, in
milliseconds (2 shared cores, 23 December 2026):

| | here | Node v22.22.3 | here, the same in JavaScript |
| :--- | ---: | ---: | ---: |
| `fib(32)`, 7 million calls | 80 | 17 | 1,824 |
| a loop of 100 million turns with a load, a multiply, an xor and a store | 828 | 191 | about 81,000 (2,433 for 3 million) |

So four to five times slower than a compiler of machine code on these two, and
about 20 and 100 times faster than this engine runs a script. Two programs are not
a benchmark; Node's times moved by a factor of two and three between runs.

## What is still open

[The task](../tasks/1368-webassembly-runs-since-phase-1368.md): SIMD, threads, the
proposals of 3.0, resizable memories, a `Response` whose body is read once,
compiling while loading, a JIT.

Before `Proxy` (Phase 1323) was on `main` the web-platform-tests were 1095 of 1128:
three listed subtests wanted one, and one of them was a file that then ran whole.

A loop that never ends hangs the page, as `for (;;) {}` in a script does.

Three other missing pieces got a task and a row, and no code:
[accessibility](../tasks/1368-the-accessibility-tree-does-not-exist.md),
[a renderer sandbox](../tasks/1368-a-page-is-parsed-and-run-with-the-users-own-rights.md)
and [IndexedDB](../tasks/1368-indexeddb-does-not-exist.md).
