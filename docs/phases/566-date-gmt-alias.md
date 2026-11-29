# Phase 566: Date's GMT name denotes the UTC function

## What was wrong

`Date.prototype.toGMTString` and `toUTCString` were installed with the same
C++ callback but two separate JavaScript function objects. Equal output
is not enough: the legacy GMT property must initially hold the actual UTC
function. Identity comparisons, the function's name and mutations of its
own properties made the difference observable.

The standard at
[`7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1`, Date.prototype.toGMTString](https://github.com/tc39/ecma262/blob/7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1/spec.html)
states that the initial GMT property value is `%Date.prototype.toUTCString%`.
This is an initial-value alias, not a forwarding method and not two linked
prototype properties.

## What changed

Install the GMT property with the already-created UTC function value,
using the existing hidden-property helper for the same writable,
non-enumerable and configurable data-property attributes. The UTC callback
and its formatter are unchanged. This addresses the alias-identity gap
explicitly left by Phase 561, not general Date metadata or realms.

## Verification

The standalone suite `tests/suites/566-date-gmt-alias.cpp` contains **59
checks** covering initial/inherited identity, prototype descriptors,
function metadata and descriptors, lack of construction, receiver branding,
invalid dates, ignored arguments, exact UTC output across signed and large
years and TimeClip endpoints, shared function mutations, independent slot
replacement/deletion, poisoned own getters and collection.

The exact extracted JavaScript prints **`ok 59`** in Node v22.22.3 with
`--expose-gc`, in UTC, America/New_York and Asia/Kolkata. The seven exact
output strings are fixed oracle expectations rather than output copied
from Litebird. The fixed plain engine also prints **`ok 59`** in all three
zones; the exact same probe fails **seven checks in every zone** on the
saved base engine (`b1076fdecbe452cd41fb397221193259ba5ade25`). These are
identity (direct, descriptor and inherited), GMT's original function name,
shared expando and name mutations, and identity across collection.

### Reproduce the focused comparison

Build the base engine before applying the patch and save it as
`build/litebird-before-566`. After applying the patch:

```sh
make -j2 build/litebird
python3 - <<'PY'
from pathlib import Path
s = Path('tests/suites/566-date-gmt-alias.cpp').read_text()
js = s.split('R"JS(', 1)[1].split(')JS"', 1)[0]
Path('build/566-probe.js').write_text('console.log(' + js.strip().rstrip(';') + ');\n')
PY
for zone in UTC America/New_York Asia/Kolkata; do
  TZ="$zone" build/litebird --run-js "$(cat build/566-probe.js)"
  TZ="$zone" node --expose-gc build/566-probe.js
done
python3 tools/conformance/run_test262.py built-ins/Date annexB/built-ins/Date \
  --binary before=build/litebird-before-566 --binary now=build/litebird \
  --json build/566-date-comparison.json
```

Combined ordinary and Annex B Date test262 improves **607 → 608 / 634**,
**one gained and zero lost**. The gain is
`annexB/built-ins/Date/prototype/toGMTString/value.js`. The GMT directory
improves **2 → 3 / 3**; the ordinary Date directory stays **598/610** and
Annex B Date improves **9 → 10 / 24**. These are focused Date measurements,
not a new overall engine score.

Pinned test262 is `2e58f87d8350ad51224617a041c6e041d52f8444`. Its Annex B
`Date/prototype/toGMTString/value.js` directly requires the two function
objects to be the same; the sibling cases check the property descriptor
and absence of `[[Construct]]`.

## What is still open

Date parsing and other ISO validation, timezone algorithms, locale support,
realms and unrelated Date method metadata remain separate. This change
does not add alias behavior to other built-ins or change formatting.
