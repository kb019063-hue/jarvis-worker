# Phase 1065 — a `transition` is a list of layers, and it reads back from them

Row 23 of `docs/tasks/962-a-transition-sets-four-longhands-not-five.md`.
Phase 970 gave a single layer the fifth longhand, `transition-behavior`, and
healed the answers that asked for it. What the row still named was the list
and the recomposition: a `transition` of more than one
`<single-transition>`, the five longhands each holding one comma slot per
layer, the shorthand read put together from those longhands rather than
answered from the text that was written, and the two longhands whose
computed text is not the text written — a time, an easing function.

The specified side was already most of the way there: `single_transition_parts`
read one layer, and `expand()` comma-joined the five lists per slot. What was
missing was everything a read asks afterwards. `getPropertyValue('transition')`
on a computed style echoed the declaration, so a shorthand written before its
longhands answered for the wrong layers, and a time kept the unit it was
written in.

## What changed

`src/js/DomStyleBindings.cpp`:

* `computed_transition()` — the shorthand's computed value, put together from
  the five computed longhands and nothing else. The layer count is
  `transition-property`'s; the other four lists are read cyclically against
  it (CSS Transitions 1 §2.4), which is what makes three properties with two
  durations come out `a 1s, b 2s, c 1s`. A layer leaves out `all`, the `0s`s,
  `ease` and `normal`, and a layer that says nothing else is the whole text
  `all`.
* `computed_css_time()` / `computed_time_list()` — a computed time is written
  in seconds whatever unit it was written in (`1500ms` is `1.5s`, `1.500s` is
  `1.5s`), and a `calc()` over times is the time it means (`calc(1s + 500ms)`
  is `1.5s`). The *specified* value keeps its unit, which is why this is not
  `normalize_css_time`.
* `computed_easing_function()` — `step-start` and `step-end` are the
  `steps()` they mean (`steps(1, start)`, `steps(1)`), the numbers of a
  `cubic-bezier()` read as numbers however they were spaced, and `linear()`
  gets a percentage input for a stop that has none.
* `normalize_ident_list` — a custom property's name keeps its case, in
  `transition-property` and in the shorthand; a property's does not.
  `steps(N, jump-end)` is written `steps(N)` (the same position under its
  other name), and every other position keeps the name it was written with.
* `transition-property: none, all` is not a value: `none` is a
  `<single-transition-property>` and not an entry of a list (CSS Transitions 1
  §2.1). Gated on the one list that takes `all` *and* not the one that takes
  strings, because `animation-name: none, spin` is a value (CSS Animations 1
  §3).
* An unresolved `var()` in `transition` is invalid at computed-value time: the
  five longhands are at their initial values (`all`, `0s`, `ease`, `0s`,
  `normal`) and the shorthand reads `all`, while the specified value is still
  the text written.

`src/css/StyleResolver.cpp` is unchanged: the computed side the layout reads
(`transition_property`, `transition_duration`, `transition_timing_function`,
`transition_delay`) already agreed with both references on every line of the
three pages.

## Verification

Three pages of my own, run three ways — Chromium 158 and jsdom 31.0.0, and
graded only on the answers the two agree on — 1,549 graded answer lines:

| page | graded | wrong | regressions | mended |
| --- | --- | --- | --- | --- |
| `tr` (layers, recomposition, timing functions) | 785 | 0 | 0 | 12 |
| `t2` (the grammar's edges, the longhand doors) | 398 | 0 | 0 | 19 |
| `t3` (refusals, `var()`, `calc()`, case) | 366 | 0 | 0 | 32 |

`tools/watch/try.sh` against main's binary: 12 differing lines down to 0 on
`tr`, 52 to 33 on `t2`, 34 to 2 on `t3`; **LOST 0** on all three.

* `make suite SUITE=a_transition_shorthand_is_a_list_of_layers`: one suite
  passes. On `main`'s engine it fails at its second assertion.
* `make -j2 all && make test`: 973 engine suites, 114 cross-origin checks,
  0 failures.
* `make diff-style-api`: 200 cases, 4,340 graded, **0 disagreements**.
* `make diff-declarations`: 200 cases, 5,937 graded, **0 disagreements**.
* `make diff-values`: 200 cases, 4,626 graded, **200 ledger rows, exact** —
  the debt did not move.
* `make diff-computed`: 200 cases, 2,646 graded, **0 disagreements**, and the
  lane's ledger is now **empty**. Two rows were this row's own debt —
  `case-0046 :: q0-e:transition` and `case-0133 :: q3-e:transition` — and both
  answers agree now; on `main` as this landed (96dec67) the eleven
  `q:margin-top` rows above them had already been healed, and the two lines
  left in the file were these. A ledger line that starts agreeing fails the
  run until it is deleted, and a ledger may only fall.
* The four lanes' `--mutation` controls: every perturbed answer reported and
  nothing else.

## Still open

Where the two references disagree nothing is claimed, and three of those
places are visible on the pages: `transition: none, width 1s` and
`transition: none, none` are refused by Chromium 158 and taken by jsdom
31.0.0; `linear(0, 1)` computes to `linear(0 0%, 1 100%)` in Chromium and
stays `linear(0, 1)` in jsdom; and the order of the longhands a `!important`
shorthand unfolds into in `cssText` differs between them. The page-shorthand
path (`StyleResolver`'s `expand_shorthand` for `transition`) still reads only
one layer into its four fields; nothing in the three pages reached it, because
the computed answers come from `DomStyleBindings`, but it is the same row's
work and is left named here rather than claimed.

## The `var()` the Lander's page found

A `transition` whose declaration holds a `var()` is one the grammar cannot
look through, so the block keeps it whole under the shorthand's own name and
no longhand is beside it. On `main` that made the *computed shorthand* right
for the wrong reason — it echoed the declaration's text — while all five
computed longhands answered `""`. Reading the shorthand back from the
longhands, as this row does, then answered `all` where Chromium 158 answers
`color 3s`. Two lines of the Lander's `tr` page, and both of them
`transition: var(--t)`.

The mend is the standard's: a declaration substitutes its `var()`s first
(CSS Variables 1 §3), and what comes out is a `transition` like any other,
taken apart into its layers. A `var()` that resolves to nothing still leaves
the declaration invalid at computed-value time, so `transition: var(--t)`
stays `all` with five initial-valued longhands — which is what both references
answer, and what the suite already asserted.

**This mend is `main`'s now, and this branch's own version of it is gone.**
I first wrote it here, as `transition_from_var` in `DomStyleBindings.cpp`,
substituting with `substitute_var_functions` and splitting with
`single_transition_parts`. #1012 (Eider) landed on `main` while this was in
the air and did the same work one layer lower: `declared_in` became
`declared_value(realm, element, block, name, depth, value)`, which substitutes
before a value is computed for *every* property. The Lander's note 7663455275
said to try whether my block could simply go. It can: with the block and its
helper removed, every measurement on this page is unchanged — `trans` 6,913
lines with 0 differing, `tr` 800/12 mended, `t2` 19, `t3` 23, the Lander's
first `tr` 88 — and a page of the `var()` cases (`--v: color 3s; transition:
var(--v)`, `--d: 4s; transition: width var(--d)`, two layers, and an
unresolved `--nope`) reads 0 differing from Chromium 158 with 0 mended,
because `main` already answers all four. So the block went.

On the Lander's `tr`: 560 lines, `main` 149 differing, with this change 62,
85 mended then 87, **LOST 0**. The six lines between 85 and 87 are the same
two declarations' longhands, which now answer `color`/`3s`/`ease`/`0s`/`normal`
and `width`/`4s` where `main` answered five empty strings. The 62 that remain
are all in the Lander's own "still wrong, on `main` too, none of it a loss"
list: the `linear()` easings and a `cubic-bezier()` with odd spacing, the
refused `none, all` and `width, none`, a negative duration, the `animation`
shorthand, and the specified-value faults of `cssText`.

## A zero duration that a delay needs

The Lander's `trans` neighbour (6,913 answers over six properties, four
durations, four easings, three delays and four declaration/`var()` doors)
found 40 lost answers of one family: `transition: opacity 0s linear 2s`
computed to `opacity linear 2s` here where both references answer
`opacity 0s linear 2s`.

The elision rule was written for the common layer, where a `0s` duration, an
`ease` and a `0s` delay can all go. But a layer's two times are written in
order and the first is the duration: with the delay written and the duration
gone, `opacity linear 2s` is a transition of two seconds with no delay — a
different transition, not a shorter way of writing the same one. So the
duration is written whenever the delay is: the rule is `dur != "0s" ||
del != "0s"`, not `dur != "0s"`.

What it costs to be wrong here is not cosmetic, which is why the note is this
long: the answer is read back by a parser, and the parse changes meaning.

`trans` now reads 6,913 lines with **0 differing from Chromium 158 at all** —
`main` differs on 2,032, all of them mended — and 0 of the 40 lost. A page of
91 neighbouring cases (`0s` alone, `0s` with `0s`, `0s` with a negative delay,
`all`/`none`/`--tone`, several layers, a longhand afterwards, `allow-discrete`)
is 0 differing and 24 mended. My earlier three pages and the Lander's first
`tr` are all still LOST 0, and `t3` improved from 34 differing to 1.
