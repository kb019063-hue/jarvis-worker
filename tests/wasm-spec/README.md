# The WebAssembly specification's own test scripts

`core.json.gz` is `test/core/*.wast` of `WebAssembly/spec` at tag
`wg-2.0.draft1` (87 scripts, without `simd/`), turned into JSON: 27,292
commands, each with the line of the script it came from. The licence is
`LICENSE` (Apache 2.0).

`tail-call.json.gz` is the tail-call proposal's own two scripts:
`test/core/return_call.wast` and `return_call_indirect.wast` of
`WebAssembly/tail-call` at commit `a6003d06ae` (29 December 2026), turned into
JSON the same way: 108 commands, with 11 tests of the text format left out
because no JavaScript interface reads them.

`multi-memory.json.gz` is `test/core/multi-memory/*.wast` of `WebAssembly/spec`
at commit `7296ef2a49` (21 December 2026, 41 scripts — the 37 of
`WebAssembly/multi-memory` plus `memory-multi.wast`, `memory_grow.wast`,
`memory_size_import.wast`, and `store2.wast`): 912 commands, keyed as
`multi-memory/<file>` so `multi-memory/memory_grow.wast` does not collide with
`core.json.gz`'s `memory_grow.wast`, with 43 tests of the text format left out.
It is assembled with `watr` (5.13.11) rather than `wabt` (1.0.39), because
`wabt`'s binary writer omits the explicit `memidx` after active data-segment
flag `2`.

All three suites are run by `make wasm-conformance`, and individually with
`python3 tools/conformance/run_wasm_spec.py --suite multi-memory.json.gz`.

    node tools/conformance/wasm_spec_convert.mjs node_modules/wabt test/core tests/wasm-spec/tail-call.json.gz tail_call
    node tools/conformance/wasm_spec_convert.mjs node_modules/watr spec/test/core/multi-memory tests/wasm-spec/multi-memory.json.gz multi_memory multi-memory/

The fourth argument is the proposal feature `wabt` must allow while it
assembles (the core suite passes none, and keeps `simd` off; `watr` supports
3.0 directly), and the optional fifth argument prefixes script keys in the
output archive.

```bash
make wasm-conformance                                        # all three suites and tests/wpt-wasm
python3 tools/conformance/run_wasm_spec.py --filter memory   # some of the scripts
python3 tools/conformance/run_wasm_spec.py --engine node     # the same text under Node
```

`tools/conformance/run_wasm_spec.py` gives each script to
`tools/conformance/wasm_spec_run.js`, which compiles, calls and catches through
`WebAssembly.Module` and `WebAssembly.Instance`, as a page does. JavaScript has
one NaN, and the scripts check which NaN comes out: a call with a float in it
goes through a small module, made on the spot, with integers on its outside.

**What it does not say.** 600 commands across the three archives are tests of
the *text* format, which no JavaScript interface reads; they were left out. A
trap is checked by the class of its error, not by its message. `simd/` is left
out because the engine has no SIMD.

**How the harness was checked.** Across all 130 scripts (28,312 commands), Node
v22.22.3 passes 28,295 (all but 17 in `core.json.gz`: five 2.0 `assert_invalid`
modules with two memories, four with an offset longer than 32 bits needs, and
eight with a memory index written as an overlong zero). Litebird passes 28,299
of 28,312: all 108 in `tail-call.json.gz`, all 912 in `multi-memory.json.gz`,
and all in `core.json.gz` except the eight overlong-zero memory indices and the
five 2.0 two-memory `assert_invalid` checks that multi-memory supersedes; those
13 are listed in `expected-failures.txt`.

**To renew it**, with an unpacked `wabt` npm package (1.0.39 was used for
`core.json.gz` and `tail-call.json.gz`) or `watr` (5.13.11 for
`multi-memory.json.gz`) and the specification's sources:

```bash
node tools/conformance/wasm_spec_convert.mjs node_modules/wabt spec/test/core tests/wasm-spec/core.json.gz
```

web-platform-tests has converted copies of these scripts too (`wasm/core/`).
They could not be used: since its harness moved to version 3 it wraps every
check, even one of `f32.add`, in a module that uses the garbage collection
types, and its imports are a `Proxy`.
