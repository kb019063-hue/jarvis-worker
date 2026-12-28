# Phase 932 — a `calc()` in a declaration is echoed in canonical form

Task: "A `calc()` in a declaration is echoed as written where the references write
its canonical form" (`docs/tasks/907-a-calc-in-a-declaration-is-echoed-as-written.md`,
row 35 of AGENTS.md). Finding 932; agent Tern.

## 1. What was wrong

A declaration's echo (`style.getPropertyValue`, `style.cssText`) of a `calc()` was
the text as written. jsdom 31.0.0 and Chromium 158.0 both write a canonical form:
like terms folded, a bare product folded, a subtraction written as a sum of
negatives, the terms sorted by unit, and absolute units written as px.

| written | both references read back | this engine read back (before) |
|---|---|---|
| `calc(10px + 2em)` | `calc(2em + 10px)` | `calc(10px + 2em)` |
| `calc(2em + 2em)` | `calc(4em)` | `calc(2em + 2em)` |
| `calc(10px * 2)` | `calc(20px)` | `calc(10px * 2)` |
| `calc(10px - 2em)` | `calc(-2em + 10px)` | `calc(10px - 2em)` |
| `calc(1in + 1em)` | `calc(1em + 96px)` | `calc(1in + 1em)` |
| `calc(1px + 1q)` | `calc(1.94488px)` | `calc(1px + 1q)` |
| `min(1px, 2px)` | `calc(1px)` | `min(1px, 2px)` |
| `calc(min(10px, 2em) + 1px)` | `calc(1px + min(10px, 2em))` | `calc(min(10px, 2em) + 1px)` |

Two defects sat under the echo, and the first one made the second visible:

- **The echo kept the text.** `normalize_length` (`src/js/DomStyleBindings.cpp`)
  sent every `calc()`, `min()`, `max()` and `clamp()` to the "keep as written" branch.
- **The absolute-unit factor for `q` was wrong.** `absolute_factor` in
  `include/litebird/css/Calc.hpp` divided by ten: `1q` was 0.377953px where the
  references give 0.944882px (96 / 25.4 / 4). This also changed the computed
  value of every `q` length, not only the echo.

**Origin.**
- The keep-as-written branch: `5b2657c5` (13 November 2026, "DOM bindings:
  CSSStyleDeclaration…"). `git log -S'is_function_value(lower, "calc") ||
  is_function_value(lower, "var")' -- src/js/DomStyleBindings.cpp` returns it alone.
  That commit wrote the `calc()` text back unchanged, and nothing later changed it.
- The `q` factor: `e3d1c737` (17 November 2026, "css: typed calc() across values,
  serialize, and query containers"). `git log -S'96.0 / 25.4 / 10.0' --
  include/litebird/css/Calc.hpp` returns it alone. That commit has no phase number,
  so the origin phase is not recorded; this phase does not attribute it to one.

The shared `canonicalize_calc` (used by `GridGrammar.hpp` and by
`DomStyleBindings.cpp`'s other paths) does not fold like terms or convert
absolute units, and it is not changed here. Its callers are unchanged.

## 2. What changed

- **`canonicalize_calc_folded`** (`include/litebird/css/Calc.hpp`, a new function,
  with the helpers in `calc_detail`). It parses the value, linearises it (a map from
  unit to coefficient), and writes the result. Like terms fold; absolute units are
  px; a product with a number distributes; a subtraction is a sum of negatives; the
  terms sort by unit name, with the plain number first and `%` before the letters;
  a number is written to six significant digits. A `min()`, `max()` or `clamp()` whose
  arguments are all px is that length; any other one keeps its name with its
  arguments folded, and beside units it sorts last. On its own it is written without
  a `calc()` wrapper (`calc(min(10px, 2em))` is `min(10px, 2em)`). Anything the
  folded form does not cover returns false, and the caller keeps the text as written.
- **The `q` factor** in `absolute_factor` is now 96 / 25.4 / 4. Its computed value
  changes with it: `1q` was 0.377953px under the old factor and is 0.944882px now.
- **`normalize_length`** (`src/js/DomStyleBindings.cpp`). The `calc`, `min`, `max`
  and `clamp` branch calls `canonicalize_calc_folded`, and falls back to the written
  text. `var()` and `env()` stay as written.
- **`tests/test_suite.cpp`** (`computed_style_answers_for_every_property`). The `top`
  assertion for `calc(100vh - 1px)` read `calc(100vh - 1px)`. It now reads
  `calc(-1px + 100vh)`, the declared form both references write (checked with a
  probe: both give `calc(-1px + 100vh)` for the declared `top`, and so does `position:
  absolute; top: calc(100vh - 1px)`). The assertion reads the computed value, and for a
  viewport calc the engine's computed value is the declared echo. The references
  compute the length from their own viewport (767px and 599px in the probe), which the
  engine does not model; that gap was there before this phase.
- **`tests/computed/declaration-ledger.txt`**. Eighteen lines were answers that now
  agree with both references (cases 0045, 0052, 0073, 0076, 0095, 0104, 0159, 0160,
  0166). `make diff-declarations-write` removed exactly those eighteen, and the
  header count went from 381 to 363 disagreements.
- **`tests/suites/932-a-calc-in-a-declaration-is-echoed-in-canonical-form.cpp`**. One
  `TEST`. It pins the table, the sort, the absolute units, the products and nested
  `calc()`, `margin-left`, and the `min()`, `max()`, `clamp()` forms above.
- **`docs/tasks/907-a-calc-in-a-declaration-is-echoed-as-written.md`**. Its "What is
  left" section now lists only the open items (section 4 below). The table and the
  "Described in" section are unchanged. The row in AGENTS.md is not struck.

## 3. Verification

Every command below was run in this tree after the last edit. The counts are the
ones they printed.

- `g++ -std=c++20 -O1 -Wall -Wextra` on `include/litebird/css/Calc.hpp`: exit 0.
- `make -j2 all`: exit 0 (`/tmp/calc932/build3.log`). The warnings are in
  `src/css/StyleResolver.cpp`, which this phase does not touch.
- The folding function against the width lane, with the two references
  (`/tmp/calc932/cf` and `/tmp/calc932/compare.py`, over 145 forms in
  `/tmp/calc932/width-all.txt`): 126 match both references, 0 mismatch, 9 where the
  two references disagree (not graded), 9 empty in both, and 1 kept as written
  (`calc(10px / 0)`, left alone by the rules).
- The built engine, over the same 145 forms (`/tmp/calc932/engine.py`): 126 of
  the 126 graded forms agree with the references. The one other difference is
  `calc(10px / 0)`: the engine writes it as written, which the task says to leave.
- A probe of 19 further forms (`/tmp/calc932/extra-minmax.txt`,
  `/tmp/calc932/out-extra-minmax.json`): the forms the references agree on are
  written as they write them, except `calc(min(10px, 2em) * 2)`, which is section 4.
- Computed widths for nine forms against both references
  (`/tmp/calc932/computed-check.py`): all agree, except `calc(1q + 1em)`, where
  Chromium gives 16.9375px and jsdom and the engine give 16.9449px. The gap is
  Chromium's layout-unit rounding; this phase does not change it.
- `make -j2 test`: exit 0, every suite passes (890 `PASSED` lines, including
  `a_calc_in_a_declaration_is_echoed_in_canonical_form`).
- `make suite SUITE=tests/suites/932-a-calc-in-a-declaration-is-echoed-in-canonical-form.cpp`:
  PASSED.
- `make conformance`, `js-conformance`, `dom-conformance`, `url-conformance`, `wpt`,
  `diff-trees`: exit 0. HTML tree construction 1973/1973; JS 1154/1158 (the same
  count as Phase 910's run); DOM 678/678; URL 1188/1188; WPT 9570/9824 subtests;
  diff-trees 0 differ.
- `make diff-computed`: exit 0. The ledger stays at 13 disagreements.
- `make diff-declarations`: exit 0, after the ledger update (363 lines, exact).
- `make diff-style-api`: exit 0. 25 disagreements, exact ledger.
- `python3 tools/ci/check_suites.py`: exit 0. `python3 tools/ci/check_docs.py
  --base origin/main`: exit 0.
- `make xml-conformance` (W3C suite): 1718/1718. `make diff-xml` (in a virtual environment
  with `lxml`, as Phase 910 did): 4000 documents, 0 DIFFER; the XML round trip 3000 of
  3000 come back the same. `make fuzz`: 0 crashes; the XML fuzzer reports 0 findings.
- `make -j2 asan-suite SUITE=tests/suites/932-a-calc-in-a-declaration-is-echoed-in-canonical-form.cpp`,
  after the push: PASSED, with no sanitizer report (`/tmp/calc932/asan932.log`, exit 0).

## 4. What is still open

Each item is measured against both references, and is recorded in
`docs/tasks/907-a-calc-in-a-declaration-is-echoed-as-written.md`.

- **Exponent forms**: `calc(1234567px)`, `calc(1e6px + 1em)`, `calc(1e15px)`,
  `calc(1px * 0.00001)` and `calc(1px * 0.0000001)`. The two references write
  different exponent forms, so the echo keeps the text as written.
- **`min(1px, 2em, 3px)`**: jsdom writes `min(1px, 2em)` and Chromium writes
  `min(1px, 2em, 3px)`. Left as written.
- **`calc(min(10px, 2em) * 2)`**: both references write `calc(2 * min(10px, 2em))`.
  The engine writes the text as written. A product with a `min()` is not folded.
- **Two `min()` terms in one sum, or a `min()` subtracted or negated**: the
  references write them as written (`calc(min(10px, 2em) + min(1px, 2em))`,
  `calc(1px - min(10px, 2em))`), and the engine does too. Their order is not measured.
- **The full unit order**. The engine sorts by unit name. Every measured pair agrees
  with that. `rem` against `px` and `dvh` against `vmin` are not measured.
- **`calc(10px / 0)`** (the references write `calc(infinity * 1px)`) and the forms
  both references refuse (`calc(10px+2em)`, `calc(1px + )`): left as written.
- **`calc(1q + 1em)` computed value**: Chromium's layout-unit rounding (section 3).
