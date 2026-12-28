# A zero length is read back `0`, where both references read `0px`

**Done in [Phase 840](../phases/840-a-zero-length-is-read-back-with-its-unit.md), [finding 840](../findings/840-a-grammarless-length-was-echoed-as-written.md):** the
conversion lives in `normalize_length`, reached through `property_rules()`, and the properties
this row was about had no rule at all — so their declarations were echoed as written and a
written `0` is not `0px`. Each now carries the grammar the two references read (measured property
by property before it was written): `perspective` is `none | <length>` with no percentage and no
negative length, `column-width` is `auto | <length>`, `text-underline-offset` is
`auto | <length-percentage>`, `text-decoration-thickness` is
`auto | from-font | <length-percentage>`, and `stroke-width` is SVG geometry —
`<length-percentage> | <number>`. No branch names a property; the four logical longhands of the
original measurement read `0px` since Phases 809 and 818 gave them their grammars. The computed
style lane fell **83 → 80** disagreements (its three `perspective` lines) and is exact; the
style-API lane is untouched at 69; number-typed zeroes (`opacity`, `z-index`) still read `0`,
which is the control a blanket conversion would have broken;
`tests/suites/840-a-zero-length-is-read-back-0px.cpp` pins the row's list, the five grammars and
their refusals against values measured in jsdom 31.0.0 and Chromium 158.0. (The lane stood at 80
disagreements on the change alone — the three `perspective` lines gone — and at 71 once `main`'s
own landed family fixes, which had brought it to 74, were merged in.)

The row's original text: `perspective: 0` computed `0px` in jsdom 31 and Chromium 158 and `0`
here, and so did a logical property declared `0` (`margin-block-start`, `padding-inline-start`,
`padding-block-end`, `margin-inline-start`) — 17 answers of Phase 806's differential
([phase](../phases/806-a-computed-style-differential.md),
[finding](../findings/806-what-three-implementations-answer.md), cause 4). CSSOM §6.2 serialises
a computed length with its unit, and zero is a length like any other.

**Still open — beside this row, and now named as rows of their own or as nothing that can be
graded:** `border-spacing: 0` reads `0` where both references read `0px`, but its read-back writes
two components where the references write what was written (`border-spacing: 5px` → `5px 5px`
here and `5px` in both), so the zero waits for the serialisation —
[the row it became](840-a-border-spacing-read-back-writes-two-components.md). `stroke-dashoffset:
0`, `perspective-origin: 0` and `letter-spacing: 0` have no reference agreement at all (jsdom and
Chromium answer each differently), so no expectation exists for them. The zeroes of `orphans`,
`widows`, `zoom`, `scrollbar-width`, `aspect-ratio` and `caret-shape` are not lengths being
mis-serialised but values their grammars do not take being stored — the row
`814-a-value-the-grammar-does-not-take-is-stored.md`.

## Files

`src/js/DomStyleBindings.cpp` (`property_rules()`, `normalize_value()`'s length kinds,
`may_be_negative`, `initial_value()`), `tests/computed/ledger.txt`,
`tests/suites/840-a-zero-length-is-read-back-0px.cpp`

## Described in

CSSOM §6.2 (resolved values: a computed length carries its unit), CSS Values 3 §5.1 (a unitless
zero is a length), CSS Transforms 1 §9 (`perspective`), CSS Multi-column 1 §3 (`column-width`),
CSS Text Decoration 3 §2 (`text-underline-offset`, `text-decoration-thickness`), SVG 2 §11.13
(`stroke-width`), [Phase 840](../phases/840-a-zero-length-is-read-back-with-its-unit.md),
[finding 840](../findings/840-a-grammarless-length-was-echoed-as-written.md),
`docs/findings/806-what-three-implementations-answer.md` (cause 4)

## Note

Phase 790 fixed the same symptom for `column-rule-width` by giving the property a grammar; this
phase did the same for the five that were left, and the check the Note asked for — is `perspective`
in `property_rules()` at all — answered no before anything was assumed about the conversion.
