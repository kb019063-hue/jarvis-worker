# Finding 1442: `Intl.Segmenter` was absent, and the caret walk it reuses had three gaps

**Date:** 2026-12-03
**Phase:** [`1442`](../phases/1442-intl-segmenter.md)

`Intl.Segmenter` was listed open in
[`docs/tasks/1311-the-rest-of-intl.md`](../tasks/1311-the-rest-of-intl.md) and
undefined on `globalThis.Intl`. A page calling `new Intl.Segmenter()` failed
with `TypeError`.

## What was measured against Node v22.22.3

The first build was checked by a probe of 449 strings, comparing the clusters
and each `containing(k)` offset with Node's segmenter. It found three
differences:

1. **L × LV** (`"\u1100\uAC00"`): Node joins them (GB6), the engine broke between
   them. The jamo table covers only the L, V and T jamo, and LV and LVT syllables
   are algorithmic, so they were never classed.
2. **T × V** (`"\u11A8\u1161"`): the GB7 test read `(V or T) × (V or T)`, which
   joined a trailing consonant to a following vowel. UAX #29 breaks there (GB8
   allows only T × T for a trailing T). Node breaks it.
3. **Devanagari conjuncts** (`"\u0915\u094D\u0937"`, क्ष): Node joins them under
   GB9c, the Unicode 15.1 Indic conjunct rule. The engine had no InCB data.

All three are fixed in the shared walk (`src/render/GraphemeBounds.cpp`), so the
caret and `Intl.Segmenter` agree. After the fix all 449 strings are identical.
The caret's own suites pass unchanged, because the caret walk already read
the same function.

A second finding came from running the probe long enough to trigger the
collector: `Intl.Segmenter` then failed with `undefined is not a function`. Its
Segments prototype was reachable only through a raw pointer captured by a
native closure, so the collector freed it. The three Segmenter prototypes are
now traced from the realm (`JsIntrinsics::intl_roots`).

## Still open

`word` and `sentence` granularities. Node's segmenter supports them, and the
engine rejects them with a RangeError rather than giving wrong segments.
