# A `border-spacing` read back writes two components where the references write one

**Found in [Phase 840](../phases/840-a-zero-length-is-read-back-with-its-unit.md) while measuring
the zero-length row** (`docs/tasks/806-a-zero-length-is-read-back-0.md`), and left open because it
is a different cause: the read-back's shape, not the zero's unit.

`border-spacing: 5px` reads back `5px 5px` here; jsdom 31.0.0 and Chromium 158.0 both read `5px`.
`border-spacing: 0 0` reads `0 0` here and `0px` in both. `border-spacing: 0` reads `0` here and
`0px` in both — the same symptom as the zero-length row, but the engine writes its read-back as
two components (`resolved()` special-cases the property: "two lengths, also when one was written"),
so even a converted zero would read `0px 0px` where the references read `0px`. The references
agree with each other on every shape above — one written, one read back; two written
(`5px 3px`), two read back — and the engine doubles a single value.

**Still open:** the serialisation of what was written. One component in, one component out, and a
zero length in either component reads with its unit (`border-spacing: 0 0` reading `0px` in both
references is their answer, whatever the standard's own serialisation says — the two references
agreeing are this engine's oracle). The full measured table (values, negatives, bare numbers, what
each reference answers) is in the Phase 840 probes; the zero-length conversion the same
measurement set drove is Phase 840 itself.

## Files

`src/js/DomStyleBindings.cpp` (`resolved()`, the `border-spacing` branch), the property's
canonicalisation wherever a declaration is stored

## Described in

CSS Backgrounds 3 §2.6 (`border-spacing`), CSS Table 1 §15 (its computed value),
[Phase 840](../phases/840-a-zero-length-is-read-back-with-its-unit.md)

## Note

Do not fold this into a zero-length fix: the engine's `0 0` would become `0px 0px` and still
disagree. The component count is the cause.
