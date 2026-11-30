# Phase 600: JSON reviver source matching uses SameValue

## What was wrong and what changed

InternalizeJSONProperty may expose the original primitive source only if
SameValue of the parsed value and the current property value is true.
The engine used strict equality instead, so replacing `-0` with `+0` or
vice versa during an earlier callback incorrectly retained `context.source`.
This includes negative underflow (`-1e-9999`), not just literal `-0`.

Use the existing `js_same_value` helper in the source-map lookup. It
compares zero sign bits and keeps all existing primitive/object matching
behavior. This is not a change to global strict equality, JSON numeric
parsing, duplicate-key storage, the source-map representation, reviver
traversal, or property creation/deletion.

[Finding 600](../findings/600-json-reviver-source-used-strict-equality.md)
records the defect and its minimal example.

## References and oracle

- ECMA-262 at [`7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1`](https://github.com/tc39/ecma262/blob/7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1/spec.html), `sec-internalizejsonproperty`: `If parseRecord is a JSON Parse Record and SameValue(parseRecord.[[Value]], value) is true` precedes creating `source`.
- test262 pinned to `2e58f87d8350ad51224617a041c6e041d52f8444`.
- Node **v26.13.1 --expose-gc** passes the entire **62-check** probe. The
  executable was obtained from npm's `node-linux-x64@26.13.1` package under
  the ignored build directory; it is not a project dependency.
- Node **v22.22.3 --expose-gc** fails four object-property cases: replacing
  negative zero with positive zero retains the old source. Its equivalent
  array cases, reverse-sign direction and the other cases agree with the
  standard. Expectations follow the explicit standard, independently
  confirmed by Node v26.13.1, rather than copying the older Node quirk.

## Focused verification

`tests/suites/600-json-reviver-same-value.cpp` has **62 checks**. It collects
failures and asserts the final result so an uncaught script exception cannot
turn into a false pass. The same 26 replacements run through object and
array holders: opposite/equal signed zeros, decimal/exponent spellings,
positive/negative underflow, infinities, equal/changed numbers and strings,
booleans, null, NaN, undefined and a Number wrapper. Additional checks cover
unmodified root zeros, a getter, restoration before visitation, duplicate-key
final spelling and a changed duplicate value. Context prototypes, own source
presence/absence and attributes are checked; collection is requested during
callbacks where supported.

The saved base binary from `141cf0fcb9a3f46d5c4e5dd79aff8b86862a9b6f`
fails **18/62** checks. The fix passes **62/62**. The intervening merge of
main brings Phase 590's Window changes, with no JSON-source matching change.

All JSON test262 cases: **140/166 before and after, zero gains/losses**.
The pinned tests cover source access but have no signed-zero forward mutation
case. The 26 remaining failures require absent Proxy/BigInt or realm support;
this task neither changes them nor lowers expectations.

### Reproduce

Save the base binary as `build/litebird-before-600` before applying the fix.

```sh
make -j2 build/litebird
python3 - <<'PY'
from pathlib import Path
s = Path('tests/suites/600-json-reviver-same-value.cpp').read_text()
js = s.split('R"JS(', 1)[1].split(')JS"', 1)[0]
Path('build/600-probe.js').write_text('console.log(' + js.strip().rstrip(';') + ');\n')
PY
build/litebird --run-js "$(cat build/600-probe.js)"
# With the optional npm Node executable extracted under build/600-node:
build/600-node/package/bin/node --expose-gc build/600-probe.js
python3 tools/conformance/run_test262.py built-ins/JSON \
  --binary before=build/litebird-before-600 --binary now=build/litebird \
  --json build/600-test262-comparison.json
```

## Broader verification and scope

Results are recorded here once complete. Source-map allocation costs and
unrelated reviver traversal/property descriptor limitations remain outside
this one-comparison change. No floors, expected answers, shared suite counts
or metrics are edited.
