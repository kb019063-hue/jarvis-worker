# Phase 910 — a shorthand's read-back answers for its longhands

Task: "`transition`, `place-items` and `background` expand to nothing when they are
read back" (`docs/tasks/806-three-shorthands-expand-to-nothing.md`). Finding 910;
agent Tern.

## 1. What was wrong

A shorthand sets every longhand it covers, and `getComputedStyle` must answer for
each of them. Measured on `main` at `ca31675`, with the declarations in a `style`
attribute and, separately, in a stylesheet rule:

| declaration | longhand | here | the standard |
|---|---|---|---|
| `transition: opacity 1s` | `transition-property`, `-duration`, `-timing-function`, `-delay` | all `""` | `opacity`, `1s`, `ease`, `0s` |
| `place-items: center` | `align-items`, `justify-items` | both `""` | `center`, `center` |
| `place-items: center` | `style.length` | 1 | 2 |
| `background: #123456` | `background-repeat`, `background-image` | both `""` | `repeat`, `none` |

The 33 answers of Phase 806's differential behind these three were the same defect.

**Origin.** Two commits, both in `src/js/DomStyleBindings.cpp`.

- `980da4af` (13 November 2026, "getComputedStyle: a cascade with specificity…")
  wrote the read path's rule: a longhand that a stored shorthand covers, and that
  has no entry of its own, is *unknown*, and is answered `""`
  (`declared_in`, and the `covered_by` list). Its comment gives the reason: a
  shorthand the engine does not take apart says "something about its longhands that
  cannot be told", so an initial value would be wrong.
- `f5ed2391` (16 November 2026, Phase 37, "CSSOM el.style shorthands") gave the
  `style` object an expansion for `transition` and `background` (the inline shorthand
  table and `expand_inline_shorthand`). From then on those shorthands *could* be taken
  apart, and the read path did not use that expansion, so the rule stayed in force
  for them. `place-items` was in neither table.

So the rule was true when it was written and stopped being true when Phase 37 made
the engine able to expand these shorthands. The read path was not updated to match.

## 2. What changed

- **`declared_in`** (`src/js/DomStyleBindings.cpp`). A covering shorthand entry that
  the inline table can take apart answers for its longhand, through the new helper
  `expanded_longhand`. The expansion gives the longhands the shorthand leaves out
  their initial values, and a later longhand still wins because a longhand's own
  entry is found first. A `var()` cannot be taken apart and stays unknown, as before.
- **`place-items`** is in the inline table, with an expansion (one value sets both
  axes; two set block then inline; `first baseline`, `last baseline`, `safe X` and
  `unsafe X` are one value each) and a serialisation (one value when both agree). A
  keyword outside its list is rejected, as a browser rejects it.
- **The `background` colour.** The non-inline `set` no longer writes a longhand's
  colour into the `background` entry's text. The text is what the expansion reads,
  so the other longhands of a `background` that a later `background-color` follows
  are answered correctly (`url("x.png")`, `no-repeat` in the suite's `#r4`). Where
  the text's colour is overruled by a later `background-color`,
  `background_color_overrides` keeps the old answer for the `background` read, the
  colour alone (`#r5`).
- **Two assertions in `tests/test_suite.cpp`** (`computed_style_answers_for_every_property`)
  recorded `transition-duration` and `background-image` as `""` for `#b`, which is
  the defect. They now read `1s` and `url("x.png")`. Nothing else in that test changed.

## 3. Verification

- `make -j2 all`: exit 0.
- `make suite SUITE=a_shorthand_read_back_answers_for_its_longhands`: PASSED. The suite
  holds 24 table cases (the three shorthands inline and from a rule, the
  precedence cases in `#r4`, `#r5` and `#r6`) and the `style.length` of `place-items`.
  The expected values are the CSS values written in the file, not the engine's output.
- `make -j2 test`: all 871 engine suites pass, with this phase's suite among them.
- `make conformance`, `js-conformance`, `dom-conformance`, `url-conformance`,
  `xml-conformance`, `wpt`, `diff-trees`, `diff-xml`: exit 0. `diff-xml` needs
  `lxml`, which the sandbox's system Python refuses to install (PEP 668); it ran in
  a virtual environment in `/tmp` on `PATH`. `make fuzz` needs the sanitizer build
  and was not run here.
- `make -j2 asan-suite SUITE=tests/suites/910-a-shorthand-read-back-answers-for-its-longhands.cpp`,
  after the push: PASSED, with no sanitizer report.
- `make diff-computed`: exit 0. Its ledger went from 44 to 13 disagreements. The 31
  lines removed are answers that now agree with both references; none was added.
- `make diff-declarations`: exit 0. Its ledger went from 392 to 381 lines, the 11
  removed being answers that now agree. A first version of the `place-items` change
  had regressed `cssText` and `value` (`place-items: center` read back as two
  longhands and `getPropertyValue('place-items')` read `""`); `serialize_inline`
  now composes `place-items`, and the regressions are gone.
- `make diff-style-api`: exit 0, 25 disagreements, unchanged.
- `python3 tools/ci/check_docs.py --base origin/main` and `check_suites.py`: exit 0.

## 4. Not covered

- **`var()`** in any of the three shorthands still reads `""`. A `var()` cannot be
  taken apart until the value is substituted, which is row 35 (`var()` is answered
  as the text that was written).
- **The `background` read after a later `background-color`** shows the colour alone,
  where the shorthand's value also has its image and repeat. The old answer is kept
  unchanged, and the shorthand's full value is a new row (docs/tasks/910-…md).
- **`place-items` with `legacy`** is not accepted, so a declaration that uses it
  reads as not set. Before this phase it was stored as written. `legacy` is a
  `justify-items` keyword, and `place-items` with it is rare; this is recorded here so
  it is found if it is ever asked.
- Layout is not changed: the edits are in the DOM bindings' read path and the inline
  shorthand table. `make reference-diff` was not run for this phase.
