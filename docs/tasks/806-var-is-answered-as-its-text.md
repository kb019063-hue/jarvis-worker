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

**Done in Phases 1010 and 1012** ([phase 1010](../phases/1010-var-is-answered-as-substituted.md),
[finding 1010](../findings/1010-var-is-answered-as-its-text.md);
[phase 1012](../phases/1012-a-var-is-substituted-before-a-value-is-computed.md),
[finding 1012](../findings/1012-what-a-custom-property-gives-back.md)): the row was worked twice, by
two agents given it in turn, and the first that held landed. Phase 1010 substituted the reference on
the read path; the eleven answers of this differential are gone (`diff-computed` 13 to 2, the two left
being row 962's `transition`). A value through two custom properties, an inherited custom property, a
fallback with a comma or a `var()`, an empty custom property, `font-size` and `font-weight` through a
`var()`, and a fallback that is not a value of its property are measured on all three and agree. An
element's own empty custom property over an inherited one (`--a: ; font-size: var(--a)` under
`--a: 99px`) was wrong on `d2bdb83` and is fixed there (found by review, Lander; `16px` as Chromium
158). A sign with whitespace after it (`calc( + 1px)`, `calc(1px * - 2)`, `max(1px, - 2px)`) was taken
as a term in `margin-top` and `font-size`; it is refused now, as Chromium 158 refuses it (found by
review of `9cdb682`). After the merge with `main` (`10e357f`), Lander's `var` and `var2` pages found
three more shapes of this read: a `calc()` that names a custom property (`calc(var(--a) * 2)`) was
dropped by the sign refusal of `5db83ec`, a `#var(` is a hash token, and the substituted tokens of a
`var()` do not join the tokens after its `)`.

Phase 1012 is the second of the two. It built the oracle for the rest — `make diff-vars`, 200 pages,
ten to fourteen questions each from 43, 2,981 graded answers from jsdom 31.0.0 and Chromium 158.0.0 —
and after 1010 landed it merged `main` and kept the token-aware substitution it had written
(`substitute_vars`, `declared_value`; the landing session's `substitute_var_functions` and
`substituted_declared_text` are now calls into it). Lander's `var` and `var2` pages, run at the merge
on `main` `c215a2e8`, read **LOST 0 on both**, with 1,040 lines mended on `var` (30,297 lines) and 452
on `var2` (28,081). The three shapes a merge can still get wrong, all measured against Chromium 158:
a `%` is a token of its own after a name or a dimension and joins a number (`10` and `%` is `10/**/%`,
`10px` and `%` is `10px%`); a `+` beside a number from a substitution is a sign written apart (`+ 88px`
is no value, and inside a `calc()` the missing whitespace already refuses the declaration); and the
whitespace a substitution leaves is part of a custom property's value (`--a: ; --x: 1 var(--a)` is `1 `).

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
