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

**Done in Phase 1010** ([phase](docs/phases/1010-var-is-answered-as-substituted.md),
[finding](docs/findings/1010-var-is-answered-as-its-text.md)): the `var()` is substituted on the read
path. The eleven answers of this differential are gone (`diff-computed` 13 to 2, the two left being
row 962's `transition`). A value through two custom properties, an inherited custom property, a
fallback with a comma or a `var()`, an empty custom property, `font-size` and `font-weight` through a
`var()`, and a fallback that is not a value of its property are measured on all three and agree.
An element's own empty custom property over an inherited one (`--a: ; font-size: var(--a)` under
`--a: 99px`) was wrong on `d2bdb83` and is fixed in this phase (found by review, Lander; `16px` as Chromium 158).
A sign with whitespace after it (`calc( + 1px)`, `calc(1px * - 2)`, `max(1px, - 2px)`) was taken as a
term in `margin-top` and `font-size`; it is refused now, as Chromium 158 refuses it (found by review of `9cdb682`).
After the merge with `main` (`10e357f`), Lander's `var` and `var2` pages found three more shapes of this read, all fixed in this phase: a `calc()` that names a custom property (`calc(var(--a) * 2)`) was dropped by the sign refusal of `5db83ec`, a `#var(` is a hash token, and the substituted tokens of a `var()` do not join the tokens after its `)`. Both pages read LOST 0 against `main` on this tree.

**Still open:** a `var()` in a shorthand is not decomposed after substitution. `border-radius: var(--v)`
with `--v: 5px` reads `5px` from `border-radius`, but `border-top-left-radius` reads empty where both
references read `5px`. `margin: var(--m)` with `--m: 1px 2px` reads `0px` for `margin-top`, where both
read `1px`: the cascade takes the shorthand apart first, so the longhand gets the one token `var(--m)`.
`font: var(--f)` with `--f: 12px Arial` reads empty for `font-size` and `font-family`, where both read
`12px` and `Arial`. Also open: a layout `min()` width with a sign that has whitespace after it (`width: min( + 1px, 5px)`),
which the layout's own calc evaluator still uses (1px where Chromium 158 answers the auto width).
Also open,
and not this row's to grade: the computed `transform` of `transform: scale(2)`, where Chromium 158
reads a matrix and jsdom 31 reads `scale(2)`, so the references disagree and no expectation exists.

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
