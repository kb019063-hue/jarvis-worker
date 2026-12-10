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

**Done in Phase 1012** ([phase](docs/phases/1012-a-var-is-substituted-before-a-value-is-computed.md),
[finding](docs/findings/1012-what-a-custom-property-gives-back.md)): the oracle for the rest is
`make diff-vars` — 200 pages, 23 questions, 2,981 graded answers from jsdom 31.0.0 and Chromium
158.0.0 — and it measured 2,068 disagreements on the build before it. Substitution now happens
where `var()` reaches the read path (`substitute_vars`, `declared_value`), **before a shorthand is
taken apart**, inside a custom property's own computed value, and inside the `font-size` chain;
a substitution that cannot be made is unset, per §3.1. The ledger is empty.

**Still open:** nothing from this row.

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
