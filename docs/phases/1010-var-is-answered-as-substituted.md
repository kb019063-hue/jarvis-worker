# Phase 1010: `var()` is answered as its value

`getComputedStyle` answered the text a page wrote for a `var()`: `margin-top: var(--x)`
read back `var(--x)`, and `margin-top: var(--nope, 3px)` read back the whole fallback
expression. CSS Variables 1 §3 says a `var()` is replaced during value computation, so
a computed value never contains one. Phase 806's computed-style differential measured
eleven of these answers (`docs/tasks/806-var-is-answered-as-its-text.md`).

## Origin

The substitution itself is old. `StyleResolver::resolve_var_functions` was written in
Phase 11 (`131fe94b`) for the layout engine, which reads custom properties and
substitutes them, so a box is drawn with the value a `var()` names.

The read path that `getComputedStyle` answers from never called it. The first
`getComputedStyle` that answered from the declarations is `980da4af` (13 November
2026), and its `computed_longhand` and `resolved` returned the declared text as
written. `git log -S` finds no `var()` substitution in `src/js/DomStyleBindings.cpp`
at that commit, and at `1ebde4d` the only substitution in that file is the one this
phase adds. The origin of the defect is therefore `980da4af`; Phase 806 is where it
was measured.

A second origin is in the same read path. `declared_in` skipped an empty entry
(`if (... entry && !entry->value.empty())`), so an element's own empty custom property
`--a: ;` was passed over for the inherited `--a`. That check is also `980da4af`
(`git log -S` finds the line there and nowhere earlier). Before this phase it did no
harm, because nothing read a custom property through a `var()`; the substitution this
phase adds made it visible: `font-size: var(--a)` took the parent's 99px where Chromium
158 gives 16px. It was found by review of `d2bdb83` (Lander), not by the lanes, which
had no own empty custom property under a parent that defines the name.

A third defect came with the calc review of `9cdb682` (Lander): a sign with whitespace after
it was taken as a term. `calc( + 1px)` read `1px` where Chromium 158 refuses it, and so did
`calc(1px * - 2)`, `calc(1px + + 1px)`, and `min( + 1px, 5px)` in a margin. Two places
accepted it: `factor()` in `include/litebird/css/Calc.hpp` skipped whitespace after a sign,
and `normalize_length` kept any math text the folded form did not cover, without asking the
parser. Both are in `1ebde4d` (the squash of PR #988, 9 December 2026), the base of this
branch; `git log -S` finds the sign loop and the fallback there and nowhere earlier.

A fourth defect came from the merge with `main` (`10e357f`), and it is this branch's own: the
refusal of the third defect (`normalize_length` returns false when `operator_spacing_ok` fails)
took `calc(var(--a) * 2)` for a sign with no number after it. The `-` of the custom property's
name `--a` follows `(`, so it reads as a unary sign with a `-` after it, not a digit. The
declared `width` was then dropped (`style.width` read empty, `getComputedStyle` read `400px`
where Chromium 158 reads `20px` with `--a: 10px`). Lander's `var` page measured 708 of these
lines lost against `main`. The check is `5db83ec`, and `git log -S` finds `operator_spacing_ok(lower)`
there and in no commit before it, and it was never on `main`.

Two more shapes of the `var()` read, found by the same two pages after that fix (1,104 lines
lost on `var2` before them, 26 after the `normalize_length` fix). `#var(--a)` is a hash token,
not a `var()`: nothing is substituted, and a custom property `--x: #var(--a)` reads its text.
And a substituted value is a token list of its own: `calc(1px + var(--a)px)` with `--a: 1` reads
`16px` in Chromium 158, which takes the invalid `font-size` (the `1` and the `px` are two
tokens), where this engine joined them into `1px`.

## What changed

All of it is in `src/js/DomStyleBindings.cpp`, on the read path:

- **`substitute_var_functions`** replaces every `var()` in a declared value with the
  computed value of the custom property it names, computed on the element that
  declared the value, and with its fallback when that property is not set. A fallback
  may itself hold a `var()` and may hold commas. A reference that is not set and has
  no fallback makes the value invalid at computed-value time.
- **`custom_property_is_set`** distinguishes a custom property that is set to the empty
  value from one that is not set. An empty custom property is set, so its fallback is
  not used.
- **`computed_longhand`** calls the substitution where the cascade has chosen the
  declaring element. A substituted value is checked by the grammar a script's write is
  checked by (`normalize_value`): `margin-top: var(--nope, 1px 2px)` is not a margin,
  and it takes the initial value. An invalid value takes the parent's computed value
  for an inherited property and the initial value for any other.
- **`substituted_declared_text`** does the same for the two walks that read raw
  declarations rather than the computed path, `font_size_px` and `font_weight_of`.
  Their empty answer is the parent's, so an invalid `var()` inherits there too.
- **`normalize_length`** does not refuse a calc() while a `var()` or `env()` is unresolved.
  The sign check of the third defect waits for the substituted text, which the computed value
  is checked by (`calc(var(--a) * 2)` keeps its text, and reads `20px` as computed).
- **`substitute_var_functions`** does not replace a `var(` that follows a `#` (a hash token),
  and, for a property that is not custom, it refuses a substitution whose following source
  character is a word, number, `%`, `#` or `.`: the substituted tokens do not join the tokens
  after the `)`, so `font-size: calc(1px + var(--a)px)` is invalid. A custom property keeps the
  token list as it is, since any token list is a valid custom property value.

Custom properties are read as before: `getPropertyValue('--x')` answers the text, with a
`var()` inside it substituted.

- **`declared_in`** counts an element's own empty custom property as a declaration. An
  empty custom property is a value (CSS Variables 1 §2), so the element's `--a: ;` is what
  `var(--a)` finds, the `font-size` that uses it is invalid at computed-value time, and it
  inherits the parent's 16px. Chromium 158 answers `16px` for `--a: ; font-size: var(--a)`
  under a parent with `--a: 99px; font-size: 16px`, and `getPropertyValue('--a')` on the
  element answers `""`. Without an own `--a`, `var(--a)` still takes the parent's 99px.
- **`factor()`** (`include/litebird/css/Calc.hpp`) refuses a sign that is followed by
  whitespace: the sign is part of the number after it (CSS Values 4 §10.1), so `+1px` is a
  number, and `+ 1px` or `- 2` is no term. A `calc()` the folded form does not cover is still
  kept as written, but **`normalize_length`** now refuses one the parser refuses outright, so a
  `margin-top` or a `font-size` written with such a sign is invalid, and it takes the initial
  value (or the parent's, for `font-size`). Chromium 158 gives the same for `margin-top:
  calc( + 1px)` (0px), `calc(1px * - 2)` (0px), `calc(1px + + 1px)` (0px), `max(1px, - 2px)`
  (0px), and `calc(+1px)` (1px); `calc(1px + -1px)` is 0px in both.

## The measurement

`make diff-computed`, the 200-case corpus (`tests/computed/ledger.txt`):

```
before   200 cases, 2646 graded answers, 36 excluded, 13 disagreements
after    200 cases, 2646 graded answers, 36 excluded, 2 disagreements
```

The 11 that go are the `margin-top` `var()` answers of Phase 806: `case-0019`,
`case-0021`, `case-0076`, `case-0091`, `case-0115`, `case-0124`, `case-0127`,
`case-0151`, `case-0158`, `case-0165` and `case-0168`. The ledger was rewritten by
`make diff-computed-write`; the diff only deletes lines, and the header count moved from
13 to 2. The two that stay, `case-0046` and `case-0133`, are `transition: all 0.5s
ease-in`, which is row 962 (PR #1003) and is not this phase's.

The other differentials were run and are exact against their ledgers: `diff-declarations`
(7), `diff-style-api` (7), `diff-rules` (0) and `diff-values` (200, the unclosed `calc(`
row, not touched here).

Beyond the corpus, a probe ran twelve shapes on Chromium 158, jsdom 31 and the engine,
and all three agree on every one of them: a nested reference, a fallback that is a
`var()`, a fallback with a comma, an inherited custom property, an unset reference with
no fallback, a colour from a custom property, an inherited colour from a `var()`, an
unset colour that inherits, an empty custom property, a `var()` in a shorthand's
longhand, a `var()` in `width`, and a `calc()` in a custom property. A second probe
checked `font-size`, `font-weight` and `font-family` through a `var()`, and
`background-color` and `margin-top` with a two-value fallback; all agree. A third probe
read seventeen properties through a `var()`. Fifteen agree on all three; the other two
are recorded below, not fixed here.

## What it does not do

- **A `var()` in a shorthand is not decomposed after substitution.** `border-radius:
  var(--v)` with `--v: 5px` reads `5px` from `border-radius`, but `border-top-left-radius`
  reads empty here, where both references read `5px`. `margin: var(--m)` with `--m: 1px 2px`
  reads `0px` for `margin-top` where both references read `1px`: the cascade takes the
  shorthand apart before the substitution, so the longhand gets the one token `var(--m)`
  (CSS Variables 1 §3 orders it the other way). `font: var(--f)` with `--f: 12px Arial`
  reads empty for `font-size` and `font-family`, where both read `12px` and `Arial`. These
  are row 806's open items, and this phase does not close them.
- **`transform`** reads `scale(2)` for `transform: scale(2)`, whether written directly or
  through a `var()`. Chromium 158 reads `matrix(2, 0, 0, 2, 0, 0)` and jsdom 31 reads
  `scale(2)`. The two references disagree, so the lane grades it as no expectation and
  it is not a row of this phase.
- The custom-property read of an empty value differs in jsdom 31 by a space (`[ ]`, where
  the engine and Chromium read `[]`). That is jsdom's, and the suite does not pin it.

- **A `min()` width with a sign that has whitespace after it** (`width: min( + 1px, 5px)`) is
  not refused by the layout. The DOM write check refuses it, but the used width is still the
  layout's (`StyleResolver::evaluate_calc_expression`), which answers `1px` where Chromium 158
  answers the auto width (800px in the probe). This is in the layout's own calc evaluator, not
  on this read path, and it is recorded here as open.

## Where it runs

`make diff-computed`, `make diff-declarations`, `make diff-style-api`, `make diff-rules`,
`make diff-values`, `make test` (the suite `tests/suites/1010-var-is-answered-as-substituted.cpp`,
which pins every answer above).

## Verification

On the tree of this phase, after the merge with `main` (`10e357f`, the merge commit
recorded on the branch) and the three fixes above:

- `make all`, and `make test`: 973 engine suites passed, including `var_is_answered_as_substituted`
  with the rows for the element's own empty custom property, the calc signs, `#var(`, `calc(var(--a) * 2)`
  and the two token joins.
- Lander's `var` and `var2` pages (`/tmp/aea/lander2`, generated by his `gen_var.py` and `gen_var2.py`,
  2,306 and 2,340 declarations), measured by `tools/watch/try.sh` against `main` (`10e357f`) and
  against this tree, with Chromium 158 as the browser:
  - `var`: 30,297 lines; differ from the browser: `main` 7,150, this tree 3,628; mended 3,522,
    **LOST 0**.
  - `var2`: 28,081 lines; differ from the browser: `main` 8,653, this tree 6,609; mended 2,044,
    **LOST 0**.
- `build/litebird --run-script` and `tools/watch/chrome.sh` on the five rows of Lander's table
  (`/tmp/aea/lander`): byte-identical answers, Chromium 158 and this engine (earlier tree).
- The calc probe of the third defect (`min( + 1px, 5px)`, `max(1px, - 2px)`, `clamp(1px, + 2px, 5px)`,
  `calc(+1px)`, `min(1px, 5px)`, `calc(10px * 2)`): Chromium 158 reads `800px` (auto) for the three
  invalid `min()`/`max()`/`clamp()` widths, `1px` for `calc(+1px)` and `min(1px, 5px)`, and `20px`
  for `calc(10px * 2)`. This engine reads `1px`, `1px`, `2px` for the three invalid widths. That is
  the open row below.
- `make diff-computed`: 200 cases, 2,646 graded answers, 2 disagreements, the ledger exact (2 lines,
  `transition`, row 962). `diff-declarations` 0, `diff-style-api` 0, `diff-rules` 0, `diff-values`
  exit 0 with its ledger exact (200 lines, the unclosed `calc(` row, not this phase's).
- `make conformance` 1973/1973, `js-conformance` 1154/1158 (the four are the ledger's),
  `dom-conformance` 678/678, `url-conformance` 1188/1188, `xml-conformance` 1718/1718.
- `make wpt`: 9570/9824 subtests, the 254 failing ones as listed. `make diff-trees`: 0 differ.
  `make diff-xml` (with `lxml` in a venv first on `PATH`): 4000 documents, 0 DIFFER.
- `check_suites.py`: 0. `check_docs.py --base origin/main`: 0 (the clone is complete now, so
  `origin/main` shares the branch's base). `make check-numbers`: 0 (the README's computed-style row
  says 2 disagree, the ledger's count, and the merge kept `main`'s other rows).
- `make -j2 asan-suite SUITE=tests/suites/1010-var-is-answered-as-substituted.cpp`: PASSED, no
  sanitizer report. `make asan-fuzz` (the fuzz parts with the sanitizer build, run alone): exit 0,
  0 findings in the parser (400 mutations), the pipeline (400 runs), the XML fuzz (600 mutations of
  3,074 documents) and the network fuzz (57 curated, 150 mutations).
- The same own-empty-custom-property shadowing checked on `font-weight`, `line-height` and `color`
  (an own `--a: ;` under a parent's value, with and without a fallback, and with no own value):
  Chromium 158 and this engine agree on all seven, so no row is added for them. `font-weight` reads
  `700` where the own value is empty, the parent's declared weight, and `900` with no own value.
- CI on `62376595` (the code of this phase, before this record): every job that ran passed; the
  sanitizer jobs are CI's own and were skipped in that run.

## Status of the row

Row 806 stays open. This phase closes the computed longhands and the font walks; the
shorthand and `font` causes above are its open part. #1012 (Eider) names the same row
from a later claim, with its own corpus; under the claim rule it gives way to this
pull request and is not taken into it here. Which tree the row keeps is for the
user and the landing session to decide (`gh pr view 1010 --comments`).
