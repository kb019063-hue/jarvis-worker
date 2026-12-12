# Finding 1010 — `var()` is answered as its text

Status: **closed for the computed longhands**. Phase 1010
(`docs/phases/1010-var-is-answered-as-substituted.md`) closed the eleven answers of cause 6
of Phase 806's differential. Row 806 stays open for the shorthand case below.

## What it was

`getComputedStyle` returned the declared text of a longhand. `margin-top: var(--x)`
with `--x: 7px` read `var(--x)`, and `margin-top: var(--nope, 3px)` read the whole
fallback expression, where Chromium 158 and jsdom 31 read `7px` and `3px`. A `var()`
never survives into a computed value (CSS Variables 1 §3).

Phase 806 measured eleven of these answers. The same read path also gave the wrong font
size and font weight through a `var()`, and gave an inherited property its initial value
where the references give the parent's.

## The origin

`getComputedStyle` first answered from the declarations in `980da4af` (13 November 2026),
and the read path it wrote had no `var()` substitution. The substitution is in the
layout engine from Phase 11 (`131fe94b`, `StyleResolver::resolve_var_functions`), so the
layout was right and the read-back was not. `git log -S` on `src/js/DomStyleBindings.cpp`
finds no substitution there before this phase.

A second defect in the same read path, found by review of `d2bdb83` and not by the
lanes: `declared_in` passed over an element's own empty custom property, so
`<div style="--a: 99px; font-size: 16px"><div style="--a: ; font-size: var(--a)">`
read `99px` where Chromium 158 reads `16px` (36 lines of a page of 30,297 that Lander
measured). The check dates from `980da4af`, as the phase's origin section records. Fixed
in Phase 1010 with suite rows for the own empty value, with and without a fallback, and
for the read of `--a` itself.

A third defect, also from review (Lander, on `9cdb682`): `calc( + 1px)` read `1px` where
Chromium 158 refuses it, and a `margin-top` or a `font-size` written with a sign that has a
space after it was taken as a value. The sign loop in `factor()` (`include/litebird/css/Calc.hpp`)
skipped the whitespace after the sign, and `normalize_length` kept any math text the folded form
did not cover. Both are in `1ebde4d` (PR #988's squash). Fixed in Phase 1010: the sign must be
followed by its number, and a `calc()` the parser refuses is no length. Not fixed: a layout
`min()` width with such a sign, which the layout still uses (recorded in the phase).

A fourth defect, made by this branch and found by Lander's `var` and `var2` pages after the
merge with `main` (`10e357f`): the refusal of the third defect, in `5db83ec`, took
`calc(var(--a) * 2)` for a sign with no number after it, because the `-` of the custom property
name `--a` reads as a unary sign. The declared `width` was then dropped (`var` lost 708 lines
against `main`). `git log -S "operator_spacing_ok(lower)"` finds it in `5db83ec` and in no
commit before it; it never reached `main`. Fixed in Phase 1010: the refusal waits for the
substituted text while a `var()` or `env()` is unresolved. Two more shapes were found by the
same pages: `#var(--a)` is a hash token, not a `var()` (`var2` lost 22 lines of `--x`), and the
substituted tokens of a `var()` do not join the tokens written after its `)` (`calc(1px +
var(--a)px)` with `--a: 1` is invalid, `var2` lost 4). Both `var` and `var2` read LOST 0 after
these fixes (the phase has the numbers).

## The number

```
before   200 cases, 2646 graded answers, 36 excluded, 13 disagreements
after    200 cases, 2646 graded answers, 36 excluded, 2 disagreements
```

The 11 are the `margin-top` answers `case-0019`, `case-0021`, `case-0076`, `case-0091`,
`case-0115`, `case-0124`, `case-0127`, `case-0151`, `case-0158`, `case-0165` and
`case-0168`. The two that stay are `transition` answers of row 962, not of this finding.

## What it leaves

- A `var()` inside a **shorthand** is not decomposed after substitution. `border-top-left-radius`
  reads empty for `border-radius: var(--v)`; `margin-top` reads `0px` for `margin: var(--m)` with
  `--m: 1px 2px`, where both references read `1px`; `font-size` and `font-family` read empty for
  `font: var(--f)`, where both read `12px` and `Arial`. This is the open part of row 806.
- The computed `transform` of `transform: scale(2)` is written as declared by the engine
  and by jsdom, and as a matrix by Chromium. The references disagree, so this is not a
  disagreement the lanes grade, and it is not closed here.
