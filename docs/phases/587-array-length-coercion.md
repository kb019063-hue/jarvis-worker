# Phase 587: ArraySetLength converts the original value twice

## Defect and scope

The descriptor and assignment paths checked one `ToNumber` result for a
nonnegative integral uint32 length. ECMA-262 instead requires
`ToUint32(value)`, then a separate `ToNumber(value)`, then SameValueZero of
those results. An object can therefore be observed twice, throw on either
conversion, or return two different numbers. The first result is converted
modulo 2^32 before comparison: `3.9` followed by `3` is valid, for example.

Both paths now perform those operations in order. Assignment retains its
initial OrdinarySet readonly guard, but also rereads length writability
*after* conversion. A hook may have changed it. A same-value definition
must succeed without erasing a readonly property-map entry, while a changed
value must fail. The descriptor path already reads current length and
writability after conversion.

No change to array constructors, ordinary objects' `length` properties,
Object.defineProperties' descriptor collection, Symbol wrapper conversion,
index storage, shrink/deletion ordering or arbitrary descriptor attributes.
The changes in the shared Object file stay in its ArraySetLength block.

## References

- ECMA-262 [`7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1`](https://github.com/tc39/ecma262/blob/7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1/spec.html), `sec-arraysetlength`: two conversions precede reading `oldLengthDesc`. Its note explicitly says object `valueOf` is called twice, legacy behaviour since the second edition.
- test262 pinned at `2e58f87d8350ad51224617a041c6e041d52f8444`, especially `built-ins/Array/length/define-own-prop-length-coercion-order.js` and `define-own-prop-length-coercion-order-set.js`.
- [Finding 587](../findings/587-array-length-was-converted-once.md).

## Focused verification

`tests/suites/587-array-length-coercion.cpp` collects errors and asserts the
final result, so an unexpected script exception cannot silently pass.
It has **199 checks** across Object.defineProperty, Object.defineProperties,
Reflect.defineProperty, sloppy/strict assignment and Reflect.set. Coverage
includes both numeric hints, modulo/fractional/NaN/infinite first results,
SameValueZero, mismatch RangeErrors, exceptions and Symbols on either call,
fresh method lookup and receivers, ordinary fallback, reentrant length
changes, readonly/frozen transitions and preservation, preexisting readonly
assignment rejection, ordinary-object/constructor noncoercion and collection.

Node **v22.22.3 --expose-gc** passes **199/199**. The saved base engine at
`148d320378afcefd1dabbed71454d009a20cde53` fails **141/199**; the fixed plain
engine passes **199/199**.

Paired test262 on the same pinned tree and binaries:

| Selection | Before | After |
| --- | ---: | ---: |
| Array/length | 26/30 | 28/30 |
| Object/defineProperty | 1,127/1,131 | 1,127/1,131 |
| Object/defineProperties | 629/632 | 629/632 |
| Reflect/defineProperty | 11/12 | 11/12 |
| Reflect/set | 18/18 | 18/18 |
| **Total** | **1,811/1,823** | **1,813/1,823** |

**Two gains, zero losses**, exactly the two coercion-order tests above.
The ten remaining failures are unchanged: large sparse index truncation,
the missing `$262` realm harness, and unsupported BigInt, Proxy or resizable
buffer cases. No floors, expected answers or shared metrics are changed.

### Reproduce

Save a base binary as `build/litebird-before-587` before applying the patch.
Then:

```sh
make -j2 build/litebird
python3 - <<'PY'
from pathlib import Path
s = Path('tests/suites/587-array-length-coercion.cpp').read_text()
js = s.split('R"JS(', 1)[1].split(')JS"', 1)[0]
Path('build/587-probe.js').write_text('console.log(' + js.strip().rstrip(';') + ');\n')
PY
node --expose-gc build/587-probe.js
build/litebird --run-js "$(cat build/587-probe.js)"
python3 tools/conformance/run_test262.py \
  built-ins/Array/length built-ins/Object/defineProperty \
  built-ins/Object/defineProperties built-ins/Reflect/defineProperty \
  built-ins/Reflect/set --binary before=build/litebird-before-587 \
  --binary now=build/litebird --json build/587-test262-comparison.json
```

## Broader checks

- `make test`: **620/620 engine suites**, **114/114 cross-origin checks**.
- HTML tree construction: **1,973/1,973**; DOM **678/678**, everyday **68/68**.
- URL **1,188/1,188**; XML **1,718/1,718** (261 canonical forms).
- WPT **9,570/9,824**, zero unlisted failures.
- Tree differential: **4,500/4,500** corrected parse5 comparisons agree.
- XML differential: 4,000 documents, **zero unexpected differences**;
  round trip **3,000/3,000** trees.
- Render conformance including canvas **45,016/45,016** checks.

- Plain JS corpus: **1,153/1,158**, everyday **90/90**, matching the saved
  base exactly, with zero crashes/timeouts. The first run during concurrent
  cold compilation had one timeout (1,152/1,158); the rerun is clean.
- Canonical `make asan-build` (`-O1 -g`, ASan/UBSan): focused probe
  **199/199**; the same selected test262 **1,813/1,823**, every status
  identical to the fixed plain binary, with no sanitizer diagnostics.
- `make asan-js asan-dom`: JS **1,153/1,158**, everyday **90/90**;
  DOM **678/678**, everyday **68/68**; URL **1,188/1,188**. All have zero
  crashes/timeouts on the rerun. The initial concurrent sanitizer corpus
  run reported one crash and one timeout (1,151/1,158) without identifying
  the cases in quiet output; it is not counted as a clean run.
- `make fuzz`: 400 parser mutations, 400 pipeline runs, 600 XML mutations
  over 1,927 originals, 2,400 media cases, 5,009 colour inputs; Brotli
  53 valid, 49 bomb-cap, six invalid and 2,000 mutations; zero findings.
- Documentation/suite shape, `make check-numbers` and `git diff --check`
  pass. The existing array-length task row is updated by a one-row patch;
  no new row for this completed subcase and no shared suite-count edits.

This sandbox has 4 GB RAM. Concurrent sanitizer compiles were paused when
the existing plain deep unit suite grew to about 2.5 GB, and resumed with
one compiler after the full plain unit suite passed. The full local
`make asan` / `make deep` aggregates were **not** run: earlier sessions
exhausted this sandbox on the sanitizer deep unit suite. The focused
canonical sanitizer checks above are not a claim of those aggregate
passes. Full sanitizer/deep CI must be green before landing.

Reproduce sanitizer checks with `make -j1 asan-build`, then
`ASAN_OPTIONS=detect_leaks=0 build-asan/litebird --run-js "$(cat build/587-probe.js)"`,
the paired test262 command with `--binary asan=build-asan/litebird`, and
`make asan-js asan-dom`. Logs and generated suites remain under ignored
build directories.
