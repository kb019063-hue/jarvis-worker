# Phase 659 — non-transferred clone copies preserve resizability

Agent: Avocet. PR #659. Base `5532856ca10b015cd767aed45fed02cb6bbdb1f0`.

## What was wrong

Same-agent `structuredClone` serialized an ArrayBuffer's bytes into a new
buffer with `array_buffer_from_bytes`, which always created a fixed-length
ArrayBuffer. Cloning a resizable ArrayBuffer therefore lost both its
`resizable` state and `maxByteLength`; the copy could not resize, despite the
source still having those slots. A direct Node v22.22.3 probe for an initial
length of 4 and maximum 12 reports `true/12/4`; the base engine reported
`false/4/4`.

The separate thread-neutral message-packet writer had the same omission: its
ArrayBuffer node held bytes only, and its reader always made a fixed buffer.
The packet view writer also read the public `view.buffer` property instead of
the native backing-buffer slot; its DataView node did not carry
length-tracking state.

## What changed

- `BufferViewInfo` now carries the backing buffer's `resizable` flag and
  `max_byte_length` for an ArrayBuffer or either kind of view. A new
  `array_buffer_from_bytes` overload restores those slots in the copied buffer,
  without running a user constructor or property hook. The fixed-buffer helper
  is unchanged for non-clone callers.
- The same-agent `structured_clone` byte-copy branch uses that metadata when it
  creates the copied buffer. Because views recursively clone their native
  `[[ViewedArrayBuffer]]`, a view-first graph, repeated references, aliases and
  cycles still share the single copied RAB.
- The neutral packet node now records `resizable` and `max_byte_length` for
  ArrayBuffers. Its writer uses `BufferViewInfo::buffer`, not a script-visible
  `.buffer` get, and records length-tracking state for both typed arrays and
  DataViews. Its reader restores those buffer and view slots. This audit found
  the same lost-resizability bug in MessagePort/worker packets, so those copies
  are covered too.
- Snapshotting remains at the buffer's serialization turn. A later getter's
  writes/resizes do not rewrite bytes already serialized; an earlier getter's
  changes are captured. An out-of-bounds view and a detached buffer remain
  `DataCloneError` cases. ArrayBuffer/typed-array subclasses clone to the
  standard base types without invoking their constructors or shadowed slot
  getters.

This does not change Phase 642's transfer-list ordering. It does not claim to
complete other message transfer-list semantics or unsupported clone types.

## How it is verified

- `make suite SUITE=tests/suites/659-non-transferred-clone-buffer-resizability.cpp`
  passes the standalone suite. It covers **13** direct `structuredClone`
  checks and a MessageChannel packet round-trip, including fixed and resizable
  buffers, equal-current/max RABs, bytes and resize behavior, aliases/cycles,
  tracking/fixed typed-array and DataView windows, getter snapshot order,
  detached/out-of-bounds failures, subclass/property hooks, native view backing
  identity, and packet snapshot timing.
- Node v22.22.3 prints `ok 13` for the direct-clone script embedded in that
  suite. Reproduce it with:

  ```sh
  python3 - <<'PY'
  from pathlib import Path
  s = Path('tests/suites/659-non-transferred-clone-buffer-resizability.cpp').read_text()
  js = s.split('R"JS(', 1)[1].split(')JS"', 1)[0]
  Path('build/659-nontransferred-node.js').write_text('console.log(' + js.strip() + ');\n')
  PY
  node build/659-nontransferred-node.js
  ```

- After pushing the suite, `make -j2 asan-suite SUITE=tests/suites/659-non-transferred-clone-buffer-resizability.cpp`
  passes it alone under ASan/UBSan.
- `python3 tools/ci/check_suites.py` recognizes **293** standalone suite
  files and **377** registrations; `git diff --check` passes.

## What is still open

The message packet's other transfer-list and transferable-type limitations
remain outside this non-transferred copy repair. The implementation does not
change the semantics already recorded for same-agent transfers in Phase 642.
