# Finding 566: Date's GMT alias was a separate function object

## What was wrong

`Date.prototype.toGMTString` was created by a second `js_define_method`
call using the same callback as `toUTCString`. It formatted the same date,
but was not the same JavaScript function and had the wrong original name.
The Annex B Date.prototype.toGMTString clause requires its initial value
to be `%Date.prototype.toUTCString%`, not a separate function with equal
behavior.

## What changed

Create the UTC method once, then install that value under both names with
the existing hidden-property helper. Both prototype properties retain
writable, non-enumerable, configurable data descriptors. Mutating the
function is shared; replacing or deleting either prototype property is
not. Neither the UTC callback nor any formatter changes.

## Verification

[Phase 566](../phases/566-date-gmt-alias.md) contains commands and pinned
standard/test262 references. The standalone suite has **59 checks**, all
passing in Node v22.22.3, the fixed plain engine and the canonical
ASan/UBSan engine in UTC, New York and Kolkata. The saved base engine fails **seven** in each zone. Combined Date
and Annex B Date test262 improves **607 → 608 / 634**, one gained and zero
lost; the three GMT cases now all pass. Ordinary Date remains **598/610**.
Sanitizer and broader-gate evidence is recorded in the phase write-up.

## What is still open

Closed for GMT/UTC initial function alias identity only. Unrelated Date
method metadata, parsing and ISO validation, timezone algorithms, locale
support and realms remain separate. This is not general ECMAScript alias
or Date conformance.
