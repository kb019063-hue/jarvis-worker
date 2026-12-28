# Phase 639: A same-agent array clone is a graph of own properties

Agent: Virel. PR #639. Base `81f024a87db676d6978d020a99cd115312667ed9`.
This closes the same-agent array follow-up recorded by Phase 635; the
neutral message-packet serializer is not changed.

## Independent contract

WHATWG HTML pinned at
[`30f7046075a1c19999caef3a52388f64d96acad7`](https://github.com/whatwg/html/blob/30f7046075a1c19999caef3a52388f64d96acad7/source):

- `StructuredSerializeInternal`'s Array exotic branch records the own
  `length` descriptor's value in `[[Length]]` and initializes `[[Properties]]`.
- Its deep ordinary/array branch snapshots `EnumerableOwnProperties(value,
  key)`. For each key, it checks `HasOwnProperty` before Get and recursive
  serialization. Earlier getters may delete or alter a later property;
  enumerability itself is not rechecked after this snapshot.
- `StructuredDeserialize` creates an array of `[[Length]]` with the target
  realm's Array prototype and uses CreateDataProperty for the properties.
  Missing places stay holes; property attributes are fresh ordinary data
  attributes; prototype setters have no say.

Node **v22.22.3** with `--expose-gc` independently reports **`ok 50`** on
the focused script. The preserved base reports **43 failures out of 50**.
The fixed plain engine and standalone unit suite report **50/50**.

## Defect and repair

The old array branch cloned each place in `array_elements`, preserving hole
bits only inside that backing storage, then returned. It did not preserve a
logical length beyond the deque or serialize map-only/named properties.
Thus accessors were not called, sparse values were lost, uncloneable named
values were accepted, and named cycles disappeared.

For example:

```js
var a = new Array(4);
a[1] = undefined; a[2] = 7; a.self = a;
var b = structuredClone(a);
console.log(b.length, Object.keys(b).join(','), b.self === b);
// Node/fixed: 4, "1,2,self", true. Base: 3, "1,2", false.
```

The real-array branch now:

1. Captures full logical length from dense storage and the internal length
   entry, before any getter, without allocating one value per logical hole.
2. Creates an empty array with that length and registers its identity in the
   clone memory before recursively visiting children.
3. Captures enumerable own string keys, sorting indices and then retaining
   named insertion order. Only actual symbols are excluded. A local array
   key snapshot avoids the shared enumeration filter's hiding of author
   names such as `__private__`, `%author` and `#/route`; that global filter
   is not changed.
4. Rechecks ownership, Gets the value and recursively clones it at each
   key's turn. It does not read a prototype after deletion, and does not add
   keys created by earlier getters.
5. Uses native CreateDataProperty on the clone. Accessors become data,
   integrity flags are not copied, and inherited setters/`__proto__` cannot
   intercept or mutate its prototype.

Arguments no longer enter this Array exotic branch: they retain the generic
host/exotic refusal, a DataCloneError. Array subclasses are copied to plain
arrays without consulting species or constructors. Other clone types,
ordinary-object property handling, transfer mechanics and the packet path
are not refactored.

## Focused suite

[`tests/suites/639-structured-clone-array-properties.cpp`](../../tests/suites/639-structured-clone-array-properties.cpp)
is one standalone suite, with 50 Node-checked cases covering:

- leading/middle/trailing/all holes versus own undefined; logical lengths
  through **2^32-1**, sparse data/accessors at **2^32-2**;
- indexed and named data/accessor descriptors, hidden properties, symbol keys
  and uncloneable enumerable values; author string names and index boundaries;
- numeric/named getter order, deletion and inherited fallback, captured
  enumerability, newly created keys, value replacement and source shrink;
- reset attributes, seal/freeze/preventExtensions, prototype/setter isolation,
  subclasses, species and Arguments discrimination;
- indexed/named cycles and aliases, GC during getters, reentrant clones,
  byte-view/buffer aliases without transfer and successful bare-buffer
  transfer aliases through named array edges;
- getter abrupt completions propagated unchanged, without running later
  getters or wrapping the exception as an ordinary clone rejection.

### Separate transfer discrepancy, not asserted as correct behavior

The initial transfer probe also included a typed view over a transferred
buffer. It matched Node but exposed an independent pre-existing error:
Litebird detaches transfers before serializing the graph, so the view is
already detached when its bytes/geometry are inspected. The same ordinary
object `{buffer, view}` fails on both saved base and fixed engine, without
any array involved. A serialization failure likewise leaves its listed
buffer detached where Node preserves it.

The final array regression tests successful bare-buffer aliases; it does
not change the expected answer of the transferred-view discrepancy to the
engine's failure. Both Node comparisons and exact reproductions are in the
[new transfer-order task](../tasks/639-structured-clone-transfer-detaches-before-serialization.md).
The transfer path remains unchanged. General clone types and realm behavior
outside this array allocation are not claimed fixed.

## Reproduction

Save a base binary before applying this change as `build/litebird-before-639`.

```sh
make -j2 build/litebird
python3 - <<'PY'
from pathlib import Path
s = Path('tests/suites/639-structured-clone-array-properties.cpp').read_text()
js = s.split('R"JS(', 1)[1].split(')JS"', 1)[0]
Path('build/639-probe.js').write_text('console.log(' + js.strip().rstrip(';') + ');\n')
PY
node --expose-gc build/639-probe.js
build/litebird-before-639 --run-js "$(cat build/639-probe.js)"
build/litebird --run-js "$(cat build/639-probe.js)"
make suite SUITE=tests/suites/639-structured-clone-array-properties.cpp
# Push before the prescribed canonical own-suite sanitizer run:
make -j2 asan-suite SUITE=tests/suites/639-structured-clone-array-properties.cpp
```

## Broader validation

- Final `make test`: **664/664 engine suites**, **114/114 cross-origin checks**;
  the focused standalone plain suite also passes alone.
- Paired default test262 at `2e58f87d8350ad51224617a041c6e041d52f8444`:
  **15,402/15,686 before and after**, **zero gained/lost statuses**,
  14 modules skipped. This ECMAScript corpus does not test the HTML
  structured-clone operation; it is a shared-engine regression guard, not
  evidence of this defect's coverage.
- HTML tree construction **1,973/1,973**; JavaScript **1,153/1,158**,
  everyday **90/90**; DOM **678/678**, everyday **68/68**. No crashes/timeouts.
- URL **1,188/1,188**; XML **1,718/1,718**, with 261 canonical forms.
- WPT **9,570/9,824**, zero unlisted failures.
- Corrected parse5 differential **6,000/6,000**; XML differential 4,000
  documents with **0 unexpected differences**, plus **3,000/3,000**
  round-trip trees.
- Render conformance including canvas **45,016/45,016** checks.
- Documentation/suite shape, number guard and whitespace checks pass.

- Canonical `make -j2 asan-suite SUITE=tests/suites/639-structured-clone-array-properties.cpp`
  passes the focused **50-check** suite alone. Engine flags are `-O1 -g`
  with ASan/UBSan; the prescribed suite translation unit uses `-O0 -g0`.
  Leak detection is disabled by repository convention.

- Isolated `make -j3 fuzz` passes: 400 parser mutations, 400 pipeline runs,
  1,927 XML documents plus 600 mutations, 2,400 media cases, 5,009 colour
  inputs, and Brotli 53 valid / 49 bomb-cap / six invalid / 2,000 mutations.
  Parser/pipeline/XML use the canonical sanitizer engine. No other test or
  build job ran beside fuzzing.

Full local `make asan`, `make asan-unit` and `make deep` are prohibited in
this sandbox; full sanitizer/deep CI remains required before landing.
Generated corpora, dependency installs, scripts, binaries, pinned source
excerpts and logs stay in ignored build paths. No shared suite counts,
metrics, floors or expected results are changed.
