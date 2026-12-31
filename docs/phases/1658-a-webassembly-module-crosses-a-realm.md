# Phase 1658: A WebAssembly module crosses a realm

## What was wrong

`structuredClone(new WebAssembly.Module(bytes))` answered

```
DataCloneError: A host or exotic object could not be cloned.
```

and `frame.contentWindow.postMessage(module, '*')` answered the same thing in
the packet writer's own words. The JavaScript API marks the interface
`[Serializable]` (js-api §5.1), so a module is one of the things the structured
clone algorithm carries; Node v22.22.3 and Chromium 158 both do. A page that
compiles its module once and hands it to a worker — which is the ordinary way
to share compiled code — had to send the bytes and let the worker recompile.

Two clone paths exist in this engine and both refused it:

- `structuredClone` (and the in-memory clone `postMessage` would use) is the
  walk in `BuiltinsObject.cpp`;
- `postMessage`, `MessageChannel` and `IndexedDB` serialize to a
  `JsStructuredClone` packet written and read in `JsOps.cpp`.

## What changed

- `include/litebird/js/JsBuiltins.hpp`: `js_wasm_module_of` (the compiled
  module behind a Module object, or null) and `js_wasm_module_object` (a
  Module in the current realm over a given module), beside the existing
  `js_wasm_module_clone`.
- `src/js/BuiltinsWebAssembly.cpp`: those two helpers over the
  `ModuleObject` exotic that already held `std::shared_ptr<const wasm::Module>`.
- `src/js/BuiltinsObject.cpp`: the clone walk answers a Module before the
  host-object refusal, registering it in `seen` so a graph that names one
  module twice still names one.
- `include/litebird/js/JsOps.hpp` and `src/js/JsOps.cpp`: a
  `Kind::WasmModule` node whose `ref` indexes a new `modules` table on the
  packet, written from the shared module and read into the receiving realm's
  own object. The packet table is cleared with the rest of the packet.

The code is shared and not copied: the clone is a second script object over
the same `wasm::Module`. Nothing re-reads the bytes, `WebAssembly.Module`
`.exports`/`.imports` answer the same lists, and a module posted to a worker
runs there without a second compile.

## Verified

`tests/suites/1658-a-webassembly-module-can-be-cloned.cpp`, on the page's own
module `(func (export "foo") (result i32) i32.const 42)`:

- `structuredClone(m)` is a module, is not `m`, answers
  `[object WebAssembly.Module]`, and `new WebAssembly.Instance(clone).exports.foo()`
  is 42;
- `Module.exports`/`Module.imports` of the clone equal the original's;
- `structuredClone([m, m])` gives one object twice, and a cycle that holds a
  module stays a cycle with the module usable;
- `structuredClone(m, {transfer: [m]})` is a `DataCloneError`
  (`Found invalid value in transferList.`), and `Instance` and `Memory` are
  still refused;
- in a new agent, a module is cloned, posted to a `Worker`, and the worker
  answers `true 42` — its own realm's `instanceof`, and the function running
  there.

By hand, with `--run-script`, a same-origin `srcdoc` frame also answered
`true 42` after `frame.contentWindow.postMessage(m, '*')`. A `srcdoc` frame's
document does not load under `TestPage::load`, so the suite pins the crossing
through the worker instead, and this is the one part of the phase that a suite
does not hold.

## What the local suite run could not say

`make test` — the whole aggregate — does not pass in this sandbox at the base
commit either: run once it stopped at
`test_iframe_browsing_context_hierarchy_and_navigation` (`depth_seen == 16`),
and run again at a WebSocket test, on a tree with this phase's changes stashed.
The two runs failed at different suites, so the aggregate depends on things
this machine does not give it. The phase's suite and the suites it touches were
run alone; the aggregate's verdict is CI's, and this is said here rather than
reported as a pass.

## Not in this phase

- **`Memory`, `Table` and `Global`.** They stay refused. Serializing a memory
  means deciding what happens to storage two realms would share, which is the
  threads row, not this one.
- **Compiling while it loads, and the shared-memory row.** Untouched.
- **`IndexedDB` storage of a module.** The packet now has a module node, so
  the write path would accept one where a database stores it; nothing was
  measured about reading one back from disk, and a module is not a value a
  database should keep. Left as it is rather than claimed.
