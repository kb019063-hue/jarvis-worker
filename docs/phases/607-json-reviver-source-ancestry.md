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

Results are recorded below once complete. No expected answers, floors,
shared suite counts or metrics change. Full `make asan`/`make deep` runs
belong to CI, not this 4 GB sandbox, as AGENTS.md now explicitly requires.
