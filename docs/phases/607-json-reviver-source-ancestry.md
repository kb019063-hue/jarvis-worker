# Phase 607: JSON reviver sources follow the parse occurrence

## What was wrong

After Phase 600, source matching correctly uses SameValue at each property,
but the `(holder identity, key)` source table alone is insufficient. A
reviver may move an already-parsed object into another location. Its
properties still have the same holder identities and primitive values,
yet their old parse records do not belong to this new occurrence.

Parsing `{"from":{"leaf":1.00},"to":{}}` with a callback that sets
`this.to = value` when visiting `from` must expose `source:"1.00"` on the
first visit to `leaf` and no source on its second visit through `to`.
The base supplied source on both visits. Wrapping the moved object in new
containers did not help: independent descendant lookups recovered records
from arbitrarily deep inside the invalidated subtree.

## What changed

`internalize` now receives a source-eligibility boolean. The synthetic root
starts eligible. A property can consult the table only if its ancestry is
eligible; recursion passes eligibility only when the current property
matched its own record. An ineligible branch cannot re-enable source access
just because a descendant object was parsed elsewhere. Siblings and nested
JSON.parse calls retain their own independent eligibility.

The SameValue check from Phase 600 stays in place. Parsing, source-table
storage, traversal/key order, callback arguments, property write-back,
deletion, error behavior and collection are otherwise unchanged. This is
not an attempt to replace the source table with a parse-record tree.

See [finding 607](../findings/607-json-reviver-sources-followed-moved-objects.md).

## Standard and independent oracle

ECMA-262 at [`7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1`](https://github.com/tc39/ecma262/blob/7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1/spec.html),
`sec-internalizejsonproperty`, uses the child `[[Elements]]`/`[[Entries]]`
records only when the current value is SameValue to its parse record. The
else branch replaces both lists with empty lists, so descendants receive
empty records recursively. Node **v22.22.3 --expose-gc** independently
passes all **42 checks** in the focused probe.

## Focused checks

`tests/suites/607-json-reviver-source-ancestry.cpp` collects failures and
asserts the final result, so unexpected script exceptions cannot silently
pass the C++ suite. Its 36 matrix cases combine object/array outer holders,
direct moves or two kinds of fresh wrappers, and six payload shapes:
objects, arrays, deeply nested arrays and mixed structures with exponent,
negative-zero, escaped-string, null, boolean and overflowing-number text.
They check original sources, complete source absence on the moved subtree,
fresh contexts/prototypes, object identity and collection during callbacks.
Six additional cases cover an earlier moved occurrence followed by the
original location, restoration of the original ancestor, fresh replacement,
an unaffected sibling, nested JSON.parse and thrown-exception identity.

The saved base `400447dea26caa8f549eefd5facf2bc1d9ebe91e` fails **40/42**
checks. The fixed plain engine passes **42/42**.

Paired test262 at `2e58f87d8350ad51224617a041c6e041d52f8444`, all
`built-ins/JSON`: **140/166 before and after, zero gains/losses**. The pinned
suite has no moved-container source-ancestry case; its remaining failures
require unsupported Proxy (19), BigInt literals (six) or realm harness (one).

### Reproduce

Save a base binary as `build/litebird-before-607` before applying the fix.

```sh
make -j2 build/litebird
python3 - <<'PY'
from pathlib import Path
s = Path('tests/suites/607-json-reviver-source-ancestry.cpp').read_text()
js = s.split('R"JS(', 1)[1].split(')JS"', 1)[0]
Path('build/607-probe.js').write_text('console.log(' + js.strip().rstrip(';') + ');\n')
PY
node --expose-gc build/607-probe.js
build/litebird --run-js "$(cat build/607-probe.js)"
python3 tools/conformance/run_test262.py built-ins/JSON \
  --binary before=build/litebird-before-607 --binary now=build/litebird \
  --json build/607-test262-comparison.json
```

## Broader verification

- `make test`: **634/634 engine suites**, **114/114 cross-origin checks**
  after merging main through Phase 602 (`841c6782`). The earlier base run
  passed 633 suites. The final suite requests one collection per matrix
  case rather than repeatedly collecting during each subtree callback;
  both an isolated C++ run and the integrated full run pass.
- HTML tree construction **1,973/1,973**; JavaScript **1,153/1,158**, everyday
  **90/90**, zero crashes/timeouts; DOM **678/678**, everyday **68/68**.
- URL **1,188/1,188**; XML **1,718/1,718**, including 261 canonical forms.
- WPT **9,570/9,824**, zero unlisted failures.
- Tree differential **4,500/4,500** corrected parse5 comparisons agree;
  XML differential 4,000 documents, zero unexpected differences, plus
  round-trip **3,000/3,000** trees.
- Render conformance including canvas **45,016/45,016** checks.
- Documentation/suite shape, `make check-numbers` and `git diff --check` pass.

No expected answers, floors, shared suite counts or metrics change. Full
`make asan`/`make deep` runs belong to CI, not this 4 GB sandbox, as AGENTS.md
now explicitly requires. Sanitizer compilation was paused during the full
plain unit build/run, then resumed. After merging Phase 602, the engine and
sanitizer builds were refreshed and the integrated full unit/browser gates
above were repeated successfully.

- Canonical `make asan-build` (`-O1 -g`, ASan/UBSan): the exact focused
  script passes **42/42** alone. JSON test262 is **140/166**, with every
  status identical to the fixed plain engine and no sanitizer diagnostics.
  Leak detection is disabled by repository convention.
- `make -j3 fuzz`: **400** parser mutations, **400** pipeline runs,
  **1,927** original XML documents plus **600** mutations, **2,400** media
  cases, **5,009** colour inputs, and Brotli **53 valid / 49 bomb-cap /
  six invalid / 2,000 mutations**, all clean. The parser, pipeline and XML
  scripts use their default canonical sanitizer binary.

Reproduce the focused sanitizer check with `make -j1 asan-build`, then
`ASAN_OPTIONS=detect_leaks=0 build-asan/litebird --run-js "$(cat build/607-probe.js)"`.
Run the JSON test262 command with `--binary asan=build-asan/litebird` under
the same environment. The original base binary and generated logs/inputs
remain under ignored build directories. Full sanitizer/deep CI must pass
before landing.
