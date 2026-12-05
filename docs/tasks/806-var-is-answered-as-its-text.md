# `var()` is answered as the text that was written

**`var()` is answered as the text that was written** since Phase 806 ([phase](docs/phases/806-a-computed-style-differential.md),
[finding](docs/findings/806-what-three-implementations-answer.md)): Phase 806 built a
computed-style differential — one page of declarations read back by this engine, by jsdom 31.0.0's
cssstyle and by Chromium 158.0.0, graded only where the two references agree — and this is one of the
eight causes behind the 193 answers both references refuse. Nothing is fixed yet.

CSS Variables 1 §3: a `var()` reference is substituted during value computation, so no
computed value ever contains one. This engine's `getComputedStyle` answers `var(--x)` for
`margin-top: var(--x)` with `--x: 7px` (both references read `7px`), the whole fallback expression
for `var(--nope, 3px)` (both read `3px`), and `var(--x)` for a custom property holding a `calc()`
(both read `21px` at a 10px font). Eleven answers of Phase 806's differential.

**Still open:** Substitution itself, and the questions it drags in: a value that resolves through two
custom properties, a custom property that is inherited, a `var()` whose fallback contains a comma,
and a `var()` in a shorthand (where substitution happens before the shorthand is decomposed). The
differential asks the first two only by accident — its `--x` is declared on the same element — so
this row's first measurement should be a probe of the rest.

## Files

`src/css/StyleResolver.cpp` (custom properties), `src/js/DomStyleBindings.cpp`
(`resolved()`)

## Described in

CSS Variables 1 §3,
`docs/findings/806-what-three-implementations-answer.md` (cause 6)

## Note

Phase 790 recorded the same symptom for widths (`var()` answered as text for any
`-width` property), so the inventory of where a `var()` can survive is wider than the eleven answers
here.
