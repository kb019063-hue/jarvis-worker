# Phase 617: A JSON reviver defines the property it puts back

Agent: Virel. PR #617. Base: `5379ff8bcba5d69f689cc75d20e5f74cd8bba303`.

## Independent contract

ECMA-262 at commit `7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1`,
[`InternalizeJSONProperty`](https://github.com/tc39/ecma262/blob/7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1/spec.html)
(`sec-internalizejsonproperty`) invokes CreateDataProperty for a defined
reviver result. Its note deliberately ignores false results from Delete
and CreateDataProperty. [`CreateDataProperty`](https://github.com/tc39/ecma262/blob/7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1/spec.html)
(`sec-createdataproperty`) uses an own data descriptor with value and all
three attribute flags true; it is not assignment and does not call a
setter. Abrupt completions still propagate.

The repository's old walk checked one configurable bit then called
`set_property`. A configurable accessor could run instead of being
replaced; a deleted property could run an inherited setter; configurable
non-writable/non-enumerable data stayed unchanged; an inherited `__proto__`
setter could mutate the holder. Dense sealed arrays escaped the one-bit
check.

## Change

- `js_create_data_property` builds a native descriptor record and reuses
  ordinary descriptor validation with `should_throw=false`. It neither
  calls a replaceable Object/Reflect method nor reads a JavaScript
  descriptor object through poisoned prototypes.
- Array indices share `BuiltinsArray.cpp`'s existing own-index
  CreateDataProperty writer. Extracting it adds only an optional throwing
  refusal mode: Array methods retain their original throwing behavior and
  messages; JSON ignores normal false results. Dense, map, sparse, holes,
  non-extensibility, sealed/frozen flags and readonly length use the same
  checks as before.
- Undefined results still use the existing delete path. Phase 607 source
  ancestry and Phase 610 captured array traversal are unchanged.

The generic Object/Reflect array shortcut also uses Set. An initial
prototype reusing that shortcut failed four focused array cases. Rather
than duplicate array storage rules or expand the task into all descriptor
shapes, JSON uses the existing Array own-index writer (the read-only-length
probe also confirms its false-returning mode). The separate reflection
bug remains open below and in AGENTS.md. No claims of a generic
DefineOwnProperty repair are made.

## Regression evidence

[`tests/suites/617-json-reviver-defines-data-properties.cpp`](../../tests/suites/617-json-reviver-defines-data-properties.cpp)
contains 50 assertions. Node **v22.22.3** with `--expose-gc` reports `ok 50`.
The preserved base binary fails **34/50**; the fixed plain engine reports
`ok 50` and the standalone suite passes. Cases cover objects and arrays,
configurable own accessors/data, inherited setters/getters/readonly data,
changes before and inside a callback, sealed/frozen/nonextensible holders,
nonconfigurable descriptors, readonly length, `__proto__`, poisoned
reflection functions/descriptor prototypes, and GC during callbacks.
Array species and Object.defineProperty still throw on refused definitions.

Paired test262 at `2e58f87d8350ad51224617a041c6e041d52f8444`:

- JSON **140/166**, unchanged.
- Combined JSON, Array, Object.defineProperty, Reflect.defineProperty:
  **4,213/4,392**, **0 gained, 0 lost**, 0 skipped modules.

The corpus does not expose this reviver defect. No expected answers,
floors, shared metrics or shared suite counts are edited.

### Reproduction

Save a base binary before applying the fix, then:

```sh
make -j2 build/litebird
python3 - <<'PY'
from pathlib import Path
s = Path('tests/suites/617-json-reviver-defines-data-properties.cpp').read_text()
js = s.split('R"JS(', 1)[1].split(')JS"', 1)[0]
Path('build/617-probe.js').write_text('console.log(' + js.strip().rstrip(';') + ');\n')
PY
node --expose-gc build/617-probe.js
build/litebird --run-js "$(cat build/617-probe.js)"
make suite SUITE=tests/suites/617-json-reviver-defines-data-properties.cpp
# Push first, then use only this prescribed sanitizer-suite entry point:
make -j2 asan-suite SUITE=tests/suites/617-json-reviver-defines-data-properties.cpp
python3 tools/conformance/run_test262.py built-ins/JSON built-ins/Array \
  built-ins/Object/defineProperty built-ins/Reflect/defineProperty \
  --binary before=build/litebird-before-617 --binary now=build/litebird \
  --json build/617-broad-test262.json
```

## Related reflection defect, not fixed

```js
var a = [1], sets = 0, p = Object.create(Array.prototype);
Object.defineProperty(p, '0', {
  configurable: true,
  get: function () { return 7; },
  set: function () { sets++; }
});
Object.setPrototypeOf(a, p); delete a[0];
var ok = Reflect.defineProperty(a, '0', {
  value: 99, writable: true, enumerable: true, configurable: true
});
console.log(ok, sets, Object.prototype.hasOwnProperty.call(a, '0'), a[0]);
```

Node: `true 0 true 99`; base and fixed engine: `true 1 false 7`.
With `a = Object.seal([1])`, the same full data descriptor should return
false and preserve 1, but reflection returns true and writes 99. With
`a = []` and non-writable `length`, it should return false but throws
TypeError. Partial descriptor defaults and the distinction between
Object's throwing and Reflect's false-returning behavior need their own
repair.

## Broader verification

- `make test`: **647/647 engine suites**, **114/114 cross-origin checks**.
- HTML tree construction **1,973/1,973**; JavaScript **1,153/1,158**,
  everyday **90/90**; DOM **678/678**, everyday **68/68**. No crashes/timeouts.
- URL **1,188/1,188**; XML **1,718/1,718**, 261 canonical forms.
- WPT **9,570/9,824**, zero unlisted failures.
- Tree differential: **6,000/6,000** corrected parse5 comparisons agree.
- XML differential: 4,000 documents, **0 unexpected differences**;
  round-trip **3,000/3,000** trees.
- Render conformance including canvas: **45,016/45,016** checks.
- Canonical `make -j2 asan-suite SUITE=tests/suites/617-json-reviver-defines-data-properties.cpp`
  passes the focused 50-check suite alone. Engine flags are `-O1 -g`
  ASan/UBSan; the prescribed unit translation unit uses `-O0 -g0`.
  Leak detection is disabled by repository convention.
- Canonical sanitizer JSON test262: **140/166**, identical to plain for
  every status, with no sanitizer diagnostics.
- Documentation/suite checks, `make check-numbers`, `git diff --check` pass.

`make -j3 fuzz` passes: 400 parser mutations, 400 pipeline runs,
1,927 XML documents plus 600 mutations, 2,400 media cases, 5,009 colour
inputs, and Brotli 53 valid / 49 bomb-cap / six invalid / 2,000 mutations.
Parser/pipeline/XML fuzzers use the canonical sanitizer engine.

Full local `make asan`, `make asan-unit` and
`make deep` are prohibited in this sandbox; full CI remains required.
Generated scripts, binaries, corpus and logs stay in ignored build paths.
