# A zero length is read back `0`, where both references read `0px`

**A zero length is read back `0`, where both references read `0px`** since Phase 806 ([phase](docs/phases/806-a-computed-style-differential.md),
[finding](docs/findings/806-what-three-implementations-answer.md)): Phase 806 built a
computed-style differential — one page of declarations read back by this engine, by jsdom 31.0.0's
cssstyle and by Chromium 158.0.0, graded only where the two references agree — and this is one of the
eight causes behind the 193 answers both references refuse. Nothing is fixed yet.

`perspective: 0` computes `0px` in jsdom 31 and Chromium 158 and `0` here, and so does a
logical property declared `0` (`margin-block-start`, `padding-inline-start`, `padding-block-end`,
`margin-inline-start`). CSSOM §6.2 serialises a computed length with its unit, and zero is a length
like any other. This is Phase 790's finding in another room: there the engine's `0` and the
references' `0px` were the visible half of a value that had never been checked against a grammar, and
here it is the visible half of a value that was never converted to a computed length. 17 answers of
Phase 806's differential.

**Still open:** Where the conversion happens for the properties that have it, and why these do not: a
property with a `Length` rule keeps the number when it is zero, and the ones that agree
(`margin-top: 0` reads `0px`) go through a path the others do not. One place, rather than a special
case for `perspective`.

## Files

`src/js/DomStyleBindings.cpp` (`resolved()`, `normalize_value()`),
`src/css/StyleResolver.cpp`

## Described in

CSSOM §6.2, `docs/findings/790-the-zero-was-hiding-a-property-with-no-grammar.md`,
`docs/findings/806-what-three-implementations-answer.md` (cause 4)

## Note

Phase 790 fixed the same symptom for `column-rule-width` by giving the property a
grammar; check whether `perspective` is in `property_rules()` at all before assuming the conversion
is the bug.
