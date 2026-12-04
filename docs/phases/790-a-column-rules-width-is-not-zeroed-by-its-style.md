# Phase 790 — a column rule's width is not zeroed by a style nobody draws

[Phase 781](781-three-computed-values-the-differential-can-ask.md) fixed three
computed values the selector differential had to drop, and measured two more of
the same kind that it left alone, each as a row of its own. One was the logical
insets. This is the other: `column-rule-width` was zeroed whenever
`column-rule-style` was `none`, `hidden` or undeclared. That is CSS
Multi-column 1 §4's computed-value line, it is the same shape as
`outline-width`, where Phase 781 took the references' answer, and neither
reference does it. [Finding 790](../findings/790-the-zero-was-hiding-a-property-with-no-grammar.md)
records the measurement, and what the zero was hiding.

## What both references answer

One page per group of declarations, one `div` each, `getComputedStyle` on every
one, in **jsdom 31.0.0** (`build/jsdom`, the install `make dom-conformance` and
`make diff-selectors` use) and in **Chromium 158.0.0** (`build/reference`, the
install `make reference-diff` and `make diff-selectors` use, driven by
`puppeteer-core` 26.0.0). The engine's two columns are `build/litebird
--run-script` on the same pages, before and after this phase. The two references
agreed on every row; 116 elements were asked over four pages, and 25 values
through `el.style`.

| declaration | jsdom 31 | Chromium 158 | engine, before | engine, after |
| :--- | :--- | :--- | :--- | :--- |
| `column-rule-width: 7px` (no style) | `7px` | `7px` | `0px` | `7px` |
| `column-rule-width: 7px; column-rule-style: none` | `7px` | `7px` | `0px` | `7px` |
| `column-rule-width: 7px; column-rule-style: hidden` | `7px` | `7px` | `0px` | `7px` |
| `column-rule-style: none !important; column-rule-width: 7px !important` | `7px` | `7px` | `0px` | `7px` |
| `column-rule-width: 7.4px` (no style) | `7px` | `7px` | `0px` | `7px` |
| `column-rule-width: 0.4px` (no style) | `1px` | `1px` | `0px` | `1px` |
| `column-rule-width: thin` / `medium` / `thick` (no style) | `1px` / `3px` / `5px` | `1px` / `3px` / `5px` | `0px` | `1px` / `3px` / `5px` |
| `column-rule-width: 0` (no style) | `0px` | `0px` | `0px` | `0px` |
| `column-rule-width: -1px` | `3px` | `3px` | `0px` | `3px` |
| `column-rule-width: 50%` | `3px` | `3px` | `0px` | `3px` |
| `column-rule-style: solid; column-rule-width: 7px` | `7px` | `7px` | `7px` | `7px` |
| `column-rule-style: solid; column-rule-width: 7.4px` | `7px` | `7px` | `7px` | `7px` |
| `column-rule-style: double; column-rule-width: 7px` | `7px` | `7px` | `7px` | `7px` |
| `column-rule-style: solid; column-rule-width: 0` | `0px` | `0px` | `0` | `0px` |
| `column-rule-style: solid; column-rule-width: -1px` | `3px` | `3px` | `-1px` | `3px` |
| `border-top-width: 7px` (no style) | `0px` | `0px` | `0px` | `0px` |
| `border-top-style: hidden; border-top-width: 7px` | `0px` | `0px` | `0px` | `0px` |
| `border-top-style: solid; border-top-width: 7.4px` | `7px` | `7px` | `7px` | `7px` |
| `border-top-style: solid; border-top-width: -1px` | `3px` | `3px` | `3px` | `3px` |
| `outline-width: 7px` (no style) | `7px` | `7px` | `7px` | `7px` |
| `outline-width: 7.4px` (no style) | `7px` | `7px` | `7px` | `7px` |

The first row is the task's own table. The last five are the controls, and they
did not move: a border's width is still decided by its style, an outline's still
is not. What both references answer for the three widths is one rule with one
exception — **a border is the only width the drawn style decides.**

## What changed

Two places in `src/js/DomStyleBindings.cpp`, and nothing else in the engine.

1. **`resolved()`'s `-width` branch.** `drawn_decides` was true for every
   property but `outline-width`; it is now true for the four `border-*-width`
   alone (`name != "outline-width" && name != "column-rule-width"`). That is the
   one condition the task named.

2. **`property_rules()`.** `column-rule-width` joins the five widths that take
   `ValueKind::BorderWidth`, so a declared value is checked when it is stored —
   in a stylesheet, in a `style` attribute and through `el.style` — as an
   outline's width is. The first change alone does not leave the column rule
   where the references are: a value they refuse would then be answered as it
   was written (`-1px` stays `-1px`, `50%` stays `50%`, `bogus` stays `bogus`),
   and a unitless `0` reads `0` where it read `0px` before, because the zeroing
   happened to give the right answer. With the rule, what `el.style` does with
   the column rule's width is what it does with an outline's:

| `el.style.columnRuleWidth =` | jsdom 31 | Chromium 158 | engine, before | engine, after |
| :--- | :--- | :--- | :--- | :--- |
| `'7px'` | `7px` | `7px` | `7px` | `7px` |
| `'0'` | `0px` | `0px` | `0` | `0px` |
| `'-1px'` | `""` | `""` | `-1px` | `""` |
| `'50%'` | `""` | `""` | `50%` | `""` |
| `'bogus'` | `""` | `""` | `bogus` | `""` |
| `'7px 9px'` | `""` | `""` | `7px 9px` | `""` |
| `'1e2px'` | `100px` | `100px` | `1e2px` | `100px` |
| `'+7px'` | `7px` | `7px` | `+7px` | `7px` |
| `'thin'`, `'7.4px'`, `'2em'`, `'7PX'`, `'var(--x)'`, `'inherit'` | kept | kept | kept | kept |

`column-rule-width` was already in `may_be_negative()`'s list of lengths that
may not be negative; nothing read that list for it, because nothing had a rule
for it.

## How it was checked

- **A suite of its own**,
  `tests/suites/790-a-column-rules-width-is-not-zeroed-by-its-style.cpp`: 30
  computed values (ten rules nobody draws, five drawn, six the grammar refuses
  or leaves at the initial `medium`, five borders and four outlines), the three
  styles that make the page the one that was measured, and the `el.style` string
  above. Every expected value is the two references' own answer.
  `make suite SUITE=tests/suites/790-a-column-rules-width-is-not-zeroed-by-its-style.cpp`
  passes, and it was made to fail first: with the two changes taken out and the
  engine rebuilt, it stops on its first assertion, `u7` reading `0px`.
- **`tests/test_suite.cpp`'s `computed_style_answers_for_every_property`** gained
  the column rule beside the border and the outline it already held: `7px` with
  no style, `7.4px` beside a style of `solid`, `0.4px` beside a style of `none`.
- **The probe pages.** After the fix the engine answers as both references for
  every `column-rule-width` value the four pages asked, but the ones under
  "What is still open" below.
- **The gates**, on the merge with `main` (`999cdde9`, the tree this pull
  request lands as): `make test` — all 798 engine test suites, and the
  cross-origin suite's 114 checks with 0 failures;
  `make conformance` — DOM tree construction 1973/1973; `make js-conformance`
  — 1154/1158, everyday 90/90, 0 crashes and 0 timeouts; `make dom-conformance`
  — 678/678, everyday 68/68; `make url-conformance` — 1188/1188; `make wpt` —
  9570/9824 subtests in 190 files, 254 failing as listed; `make diff-trees` —
  1500/1500, 0 differ; `make reftests` — 502 pairs from 808 pages, 329 agree,
  173 disagree, 0 ungraded; `make security-websocket` — 66 checks, 0 failures.
  Every one of them exits 0. They were run first on the branch's own tree
  (`f2a4934b`, the engine and the tests of this pull request), with the same
  numbers and 796 suites.
- **`make diff-selectors`**, which asks about no column rule and must not
  have moved, is the run Phase 781 recorded: 18/18 controls pass; 400 cases,
  3160 selectors and 794 pairs asked; 5542 questions, 5542 agree, 0 disagree;
  0 cases refused; 0 cascade drift.
- **Sanitizers.** `make -j2 asan-suite SUITE=tests/suites/790-a-column-rules-width-is-not-zeroed-by-its-style.cpp`
  — the sanitizer build of the engine, this suite alone — passes.

## What is still open

Nothing of the zeroing. What is left is what the computed-style code does not
resolve for **any** width, which the column rule now shares with the outline and
with a drawn border instead of answering `0px` for all of it:

- `var()`, `env()`, `min()`, `clamp()`, viewport units and a negative `calc()`
  are answered as the text that was written. `column-rule-width: var(--x)`
  reads `var(--x)` where both references read `3px` (or the substituted value
  when `--x` is defined), `min(7px, 3px)` reads `min(7px, 3px)` where both read
  `3px`, `7vw` reads `7vw` (Chromium `56px` at 800 wide, jsdom `71px` at 1024),
  and `calc(-1px)` reads `-1px` where both read `0px`. `outline-width` and a
  drawn `border-top-width` answer the same here. Phase 27's write-up already
  lists "`var()` is not substituted" among the computed style's limits.
- The `column-rule` shorthand is not taken apart: after `column-rule: 7px
  solid`, in a stylesheet or through `el.style.columnRule`, the longhands read
  `""` here and `7px` / `solid` in both references. `column-rule-style: bogus`
  reads `bogus` where both read `none`. Neither decides the width any more.
- `el.style.columnRuleWidth = '-0px'` reads back `-0px` and
  `'calc(1px + 1px)'` as it was written, where both references read `0px` and
  `calc(2px)`. `el.style.outlineWidth` and `el.style.borderTopWidth` read back
  the same here, and both references answer the same for all three.

`column-rule` is named in `src/js/DomStyleBindings.cpp` and in no other file
of `src/` or `include/`: the engine reads the width for script, and nothing
else in the engine does anything with it.
