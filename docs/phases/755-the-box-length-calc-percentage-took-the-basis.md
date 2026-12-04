# Phase 755 — the box-length `calc()` percentage took the basis the standard gives it

Task: row 45 of the Open tasks table, "What the DOM corpus cannot ask" — the
`calc()` percentage paragraph of its file, which [finding 199](../findings/199-a-calc-percentage-was-a-share-of-the-viewport.md)
resolved for the two properties whose basis the cascade *has* and left open for
every box length. Finding 755; agent Sanderling.

## 1. What was left

Finding 199's `## Still open` named the gap and the fix in one sentence: a
`calc()` percentage in `width`, `height`, `min-/max-*`, `margin-*`,
`padding-*` and the insets "still resolves against the viewport", and fixing it
means "a `calc()` that keeps its percentage through to
`LayoutBox::resolve_percentages`, the way a bare percentage already does". The
task's file put the same gap in numbers: `calc(100% - 40px)` in a 600px block
**lays out 760 wide** — the 800px viewport less 40, where a browser and the
standard give the block less 40, **560**.

The cause was one line. `StyleResolver::apply_longhand` reduced every value
containing a `(` with `resolve_calc_functions(val, basis)`, and `basis` was the
viewport width for every property except the two Phase 195 had already moved.
`resolve_calc_functions` answers a `calc()` with a `px` number, so by the time
the property branch ran there was no percentage left and no way to know what it
had been a share of.

## 2. The change

Four files, and the shape is the one finding 199 predicted: the percentage
survives the cascade and is resolved where the containing block is named.

| file | |
| :--- | :--- |
| `include/litebird/css/StyleResolver.hpp` | `struct CalcParts` in `ComputedStyle`: the length part of a `calc()` that also carries a percentage, for the six dimensions, the four margins, the four paddings and the four insets. `used_insets()` adds the inset length parts, the one place an inset's two halves are ever combined. |
| `src/css/StyleResolver.cpp` | `defers_its_percentage(prop)` names the eighteen properties whose percentage is a share of the containing block; `split_calc_percentage()` divides a math function into the length part it already knows and the share it is waiting on; `apply_longhand` stores both halves instead of one answer. |
| `src/layout/LayoutBox.cpp` | `resolve_percentages`'s `apply` and `apply_edges` take the length part and add it to the share. |
| `include/litebird/css/Calc.hpp` | `CalcParser::factor` counts leading `+` and `-` in a loop instead of taking one stack frame per sign. |

- **The eighteen.** `width`, `height`, `min-width`, `max-width`, `min-height`,
  `max-height`, the four `margin-*`, the four `padding-*` and the four insets.
  These are exactly the properties CSS 2.1 §10.3.7 and following give a
  percentage a basis of the containing block, and exactly the ones the cascade
  is not told what that block is. `font-size` and `line-height` are **not**
  here: their basis is the font, which the cascade has, and Phase 195 already
  answers them.
- **The split.** `split_calc_percentage` parses with `calc_parse` and evaluates
  with `calc_eval` into the `CalcTriple` the typed evaluator already returns —
  `px` and `percent` — and answers `false` when there is nothing to split: no
  math function, no percentage in it, or a unit nothing here resolves (a
  viewport unit, a font metric). A calculation with **no percentage left in it
  is a length**, and a length is the cascade's to answer, so those still go
  through `resolve_calc_functions` as they always have, for every property and
  not only these.
- **Adding, not assigning.** `resolve_percentages` computes
  `basis * percent / 100 + calc_static` and *assigns* it, rather than adding
  the length part to whatever the field already held. Layout runs more than
  once over the same box — a relayout, a table pass, a style read that forces
  one — and the share is recomputed from the style every time, never from the
  last answer. The suite's last assertion is exactly that: read the box, read
  `getComputedStyle`, read it again, and the number is the same.
- **`ComputedStyle::operator==`.** A nested struct in `ComputedStyle` silently
  deletes the defaulted `operator==` that two call sites compare, so
  `CalcParts` declares its own `= default`. `hash()` folds the length parts in
  as well: not part of the proof, but two styles that differ only in them
  should not land in the same bucket.
- **The parser's stack.** Until now the cascade answered a box length's
  `calc()` with `resolve_calc_functions`, which has its own hand-rolled
  scanner and never reached `CalcParser`; this phase routes those values
  through `calc_parse`, and `factor` used to recurse once per sign character.
  So `calc(` followed by two hundred thousand `-` and a length became a stack
  overflow where it had been an answer. The signs are counted in a loop and
  one `negate` is applied at the end, which is the whole of what the recursion
  ever did. `css_values_survive_hostile_nesting` already asks for that value
  (`width: calc(` + 200 000 `-` + `7px)` is `7px`), which is why this is a
  bullet of the phase and not a bug report of its own: the suite was already
  standing where the new call path walks.

## 3. What is deliberately not changed

- **`min()`, `max()` and `clamp()` stay on the viewport.** They compare their
  operands, and comparing a percentage with a length needs the basis *before*
  the comparison can be made at all. The cascade has no basis for these
  properties, so the comparison is still made against the viewport. The suite
  pins that, for the same reason Phase 195's suite pinned the width gap: so
  the day it changes it is a change in a suite and not a mystery.
- **A viewport unit is the viewport's by definition.** `calc(10vw + 2px)` is a
  length the cascade knows, and the suite asserts it against
  `window.innerWidth / 10 + 2` rather than against a number, because the point
  is that this one *is* the viewport's share.
- **`getComputedStyle` still reports the `calc()` as text** for `width` and
  `height`. `DomStyleBindings`'s `computed_value` leaves a value that is still
  a `calc()` after the cascade as text, and that is unchanged here: the box is
  right now, and the reporting is a separate question (Phase 188 made the two
  used values, and a `calc()` was left out of it on purpose).
- **`src/layout/FloatTableLayout.cpp` is not in this change.** Its own
  percentage-column pass (CSS 2.1 §17.5.2) reads `width_percent` and computes
  the share itself, so a table *cell* declared `width: calc(50% + 10px)` takes
  the share and not the 10px in that one pass. It is named below rather than
  fixed here: it is a second basis (the table's own width, not the cell's
  containing block) and it wants its own measurement.

## 4. How it was verified

- **`tests/suites/755-calc-percentage-basis.cpp`**, one suite, every case
  measured against a block of a width the case names, so the number it expects
  is arithmetic a reader can do: `calc(50% + 2px)` is **302** in a 600px block
  and `calc(100% - 40px)` is **560**; `calc(25%)` is the same **150** the bare
  percentage has always given; `calc(50% - 50px)` is **250**, a negative length
  part subtracted and not clamped; `min-width` and `max-width` take the same
  basis and clamp as before (**400** and **290**). A percentage `height`
  against a block that states one is **110**, and against one that does not it
  is `auto` exactly as a bare percentage is — a `calc()` is indefinite as a
  whole when its percentage is (CSS 2.1 §10.5), and the length part does not
  rescue it. The edges: `margin-left: calc(10% + 5px)` shifts the box **65**
  (a margin percentage is of the block's *width*, §10.3.1 is explicit that it
  is not of the height), `padding-top: calc(10% + 2px)` is **62**, and an
  absolutely positioned `top: calc(10% + 4px)` is **24** against a 200px block,
  with `calc(-10% + 4px)` at **-16** — the signed component kept as it always
  was. Then the two that stay: `calc(100px + 2px)` is **102** with no
  containing block anywhere in it, and `max(50%, 100px)` is still half the
  viewport.
- **`tests/test_suite.cpp`'s `a_calc_percentage_is_of_the_declaration_not_the_viewport`**
  carried the assertion that pinned the old behaviour — `calc(100% - 40px)` in
  a 600px block answering `viewport - 40`, and `-1` when it answered the block
  instead, "so that the day it changed it would be a change here and not a
  mystery". That day is here: it now expects **560**, guarded by
  `viewport !== 600` so the two bases cannot coincide and pass by accident.
- **The mutation control.** With the `StyleResolver` half of the change
  reverted and nothing else touched, the new suite fails at its first
  assertion (`302` comes back as the viewport's share), which is the proof
  that the suite is testing the change and not the tree.
- **`make -j2 test`: all 780 engine test suites pass** (779 on `main` and this
  one; the count is the landing session's to publish), and the cross-origin
  suite's 114 checks pass with 0 failures. `main` has moved under this branch
  three times — most recently by four commits for Phase 767, and before that by
  61, five of them new phases in the same three source files — and every merge
  was clean and the suites passed on it each time.
- **`make diff-selectors`: 3160 selectors asked against jsdom 31.0.0 (nwsapi)
  and Blink — 3160 selectors, 12640 answers graded: 3160 agree, 0 disagree**,
  0 cases refused and 0 left ungraded because the references differ among
  themselves. Its 14 controls pass first and gate the grading. The column that
  matters here is the cascade's — this engine's two selector matchers, on one
  page — and it reports **0** differences: a change to what the cascade stores
  must not move an answer a selector reaches, and the differential is what
  says it did not.
- **The four local gates** — `check_docs.py`, `check_rows.py`,
  `check_numbers.py`, `check_suites.py` — all 0 failures, and
  `check_pr.py claim 755`.
- **This suite alone in the sanitizer build** — `make -j2 asan-suite
  SUITE=tests/suites/755-calc-percentage-basis.cpp` passes, on the merged tree
  as well as before the merge. It is the one part of the sanitizer build an
  agent runs; `make asan` and `make asan-unit` are CI's, because a sandbox has
  not the memory for them.

## 5. What is still open

- **The comparisons.** `min()`, `max()` and `clamp()` over a percentage and a
  length in a box length still take the viewport, because the basis has to be
  known before the operands can be compared and the cascade does not have it.
  Fixing it means resolving the comparison in layout, where the block is
  named, which is a change to what `resolve_calc_functions` answers rather
  than to what it is given.
- **A table cell's own percentage pass.** `FloatTableLayout` computes a
  percentage cell width against the table's width and reads `width_percent`
  directly, so the length part of a `calc()` there is dropped. Named in §3.
- **`getComputedStyle` reporting.** `width` and `height` still answer the
  `calc()` as text where a browser answers the used value. The box behind it
  is right now, so this is the last of the two resolvers disagreeing rather
  than the first.
- **A `calc()` nested past the resolver's depth limit** still keeps its text,
  and the box behind it is the previous declaration's. That was open before
  this phase and is unchanged by it.
