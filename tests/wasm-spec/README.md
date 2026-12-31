# The WebAssembly specification's own test scripts

`core.json.gz` is `test/core/*.wast` of `WebAssembly/spec` at tag
`wg-2.0.draft1` (87 scripts, without `simd/`), turned into JSON: 27,292
commands, each with the line of the script it came from. The licence is
`LICENSE` (Apache 2.0).

`tail-call.json.gz` is the tail-call proposal's own two scripts:
`test/core/return_call.wast` and `return_call_indirect.wast` of
`WebAssembly/tail-call` at commit `a6003d06ae` (29 December 2026), turned into
JSON the same way: 108 commands, with 11 tests of the text format left out
because no JavaScript interface reads them. Both suites are run by
`make wasm-conformance`, and by hand with
`python3 tools/conformance/run_wasm_spec.py --suites tail-call.json.gz`.

    node tools/conformance/wasm_spec_convert.mjs node_modules/wabt test/core tests/wasm-spec/tail-call.json.gz tail_call

The last argument is the proposal feature wabt must allow while it assembles
(the core suite passes none, and keeps `simd` off).

```bash
make wasm-conformance                                        # this and tests/wpt-wasm
python3 tools/conformance/run_wasm_spec.py --filter memory   # some of the scripts
python3 tools/conformance/run_wasm_spec.py --engine node     # the same text under Node
```

`tools/conformance/run_wasm_spec.py` gives each script to
`tools/conformance/wasm_spec_run.js`, which compiles, calls and catches through
`WebAssembly.Module` and `WebAssembly.Instance`, as a page does. JavaScript has
one NaN, and the scripts check which NaN comes out: a call with a float in it
goes through a small module, made on the spot, with integers on its outside.

**What it does not say.** 546 commands are tests of the *text* format, which
no JavaScript interface reads; they were left out. A trap is checked by the
class of its error, not by its message. `simd/` is left out because the engine
has no SIMD.

**How the harness was checked.** Node v22.22.3 runs the same text and passes
all but 17: five modules with two memories, four with an offset longer than 32
bits needs, and eight with a memory index that is a longer way to write 0. 2.0
forbids them; later versions of the standard, which Node has, allow them. The eight Litebird does not pass are among those 17 and
are in `expected-failures.txt`.

**To renew it**, with an unpacked `wabt` npm package (1.0.39 was used) and the
specification's sources:

```bash
node tools/conformance/wasm_spec_convert.mjs node_modules/wabt spec/test/core tests/wasm-spec/core.json.gz
```

web-platform-tests has converted copies of these scripts too (`wasm/core/`).
They could not be used: since its harness moved to version 3 it wraps every
check, even one of `f32.add`, in a module that uses the garbage collection
types, and its imports are a `Proxy`.
