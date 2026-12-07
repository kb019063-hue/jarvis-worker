# Phase 840: a zero length is read back with its unit

**Task:** row 13 of the open-tasks table, `docs/tasks/806-a-zero-length-is-read-back-0.md`
— `perspective: 0` computed `0px` in jsdom 31.0.0 and Chromium 158.0 and `0`
here. The row named `perspective` and four logical longhands; by the time this
phase ran, the four logical longhands already read `0px` (Phases 809 and 818
gave them their grammars) and three `perspective` answers were all that
remained of the cause in `tests/computed/ledger.txt`.

**What was measured first.** Every length-valued property of
`known_properties()` was asked `: 0` — and a spread of its other values — of
Litebird, of jsdom 31.0.0's cssstyle and of Chromium 158.0, through a style
rule and a style attribute both. Where the two references agree they are the
oracle. Six properties read back `0` where both references read `0px`:
`perspective`, `column-width`, `text-underline-offset`,
`text-decoration-thickness`, `stroke-width` and `border-spacing`. Five of the
six are this phase; `border-spacing` is a different cause and is now a row of
its own (below).

**Where the conversion lives — the one place.** `normalize_length`
(`src/js/DomStyleBindings.cpp`) is where a bare `0` is written `0px`; a
declaration reaches it only through `property_rules()`, and the five
properties above had no rule at all, so their declarations were echoed as
written. The fix is the one Phase 790 made for `column-rule-width` and Phase
809 for the logical longhands: give each property its grammar. No branch
names a property, and the read-back path (`resolved()`) was not touched — its
`length_px` correctly refuses a unitless number for every property that is not
a length (`opacity: 0` reads `0`, `z-index: 0` reads `0`, and both still do).

The five grammars, each as the two references read it (every row of the table
below was measured before it was written):

| property | rule | what it refuses (and both references answer) |
| :--- | :--- | :--- |
| `perspective` | `none \| <length>`, no percentage | `50%`, `-5px`, `10` → the initial `none` |
| `column-width` | `auto \| <length>`, never negative | `-5px`, `10` → the initial `auto` |
| `text-underline-offset` | `auto \| <length-percentage>` | `10` → the initial `auto`; negatives and percentages are kept |
| `text-decoration-thickness` | `auto \| from-font \| <length-percentage>` | `10` → the initial `auto`; `From-Font` now reads `from-font` |
| `stroke-width` | `<length-percentage> \| <number>` (SVG 2 §11.13) | a bare nonzero number is a user-unit count and stays written (jsdom reads `10`, Chromium `10px`: the two disagree, so nothing is graded) |

Two smaller repairs rode with the grammars: the initial-value table had no
entry for `text-decoration-thickness` or `text-underline-offset`, so an
undeclared one read back the empty string where both references read `auto`
(and a refused declaration could not fall back to it); both now have their
initial value. `text-underline-position` had the same gap and the same
answer, and was given its entry in the same block.

**Verification.**

- `tests/computed/ledger.txt`: **83 → 80 disagreements** on this change alone — the three
  `perspective` lines deleted and nothing else moved. After the merge of `main` (whose own
  landed family fixes had already brought the ledger to 74) the lane stands at **71** and is
  exact (`make diff-computed`), its mutation control 173 perturbed / 171 moved /
  2 "a property it does not read", its self-test 11/11.
- `make diff-style-api` is untouched: 69 disagreements, ledger exact,
  mutation 200 / 160 / 40, self-test 5/5. The corpus of that lane asks none
  of the five properties.
- `tests/suites/840-a-zero-length-is-read-back-0px.cpp`: the row's list, the
  five grammars, the three doors (style rule, style attribute,
  `el.style.setProperty`), the refusals with their initial fallbacks, and the
  number-typed zeroes as a control — every expected value the two references
  agree on, measured before written.
- The battery: `make test` **829 suites**; DOM tree-construction
  **1,973/1,973**; js-conformance **90/90** everyday and **1,154/1,158** of
  the recorded corpus; dom-conformance **678/678**; url **1,188/1,188**; the
  XML suite **1,718/1,718**; `make wpt` **9,570/9,824** (254 listed, 0
  unlisted); `make diff-trees` **1,500/1,500**; `make diff-xml`
  **3,000/3,000**; `make fuzz` **0 findings** (controls 4/4) after
  `make asan-build`; `make -j2 asan-suite
  SUITE=tests/suites/840-a-zero-length-is-read-back-0px.cpp` clean;
  `check_suites.py` ok; `check_docs.py` 0 failures.

**What this phase did not do.**

- `border-spacing: 0` is the same symptom — both references read `0px` — but
  its read-back writes two components where the references write what was
  written (`border-spacing: 5px` reads `5px 5px` here and `5px` in both), so
  the zero cannot be graded to `0px` without the serialisation cause. It is
  now the row `docs/tasks/840-a-border-spacing-read-back-writes-two-components.md`.
- `stroke-dashoffset: 0` (jsdom `0`, Chromium `0px`) and `perspective-origin:
  0` (jsdom `0px 50%`, Chromium `0px 0px`) have no reference agreement, so no
  expectation exists for them; `letter-spacing: 0` (jsdom `0px`, Chromium
  `normal`) is the same and keeps its rule as it was.
- `orphans: 0` and `widows: 0` read `0` where both references read `2`,
  `zoom: 0` reads `0` where both read `1`, `scrollbar-width: 0` reads `0`
  where both read `auto`, `aspect-ratio: 0` reads `0` where both read
  `0 / 1`, and `caret-shape: 0` reads empty where both read `auto`: each is a
  value a grammar does not take, which is the row Fenralis holds
  (`docs/tasks/814-a-value-the-grammar-does-not-take-is-stored.md`), not a
  zero length.
- Landing this phase on the merged tree tripped a defect that has nothing to do
  with the zero length: a document whose computed style is read on thirty-five
  elements leaves a later `postMessage` transfer's ArrayBuffer whole (suite 851
  fails; the same repro fails on a clean `origin/main`). It is filed as its own
  row, `docs/tasks/840-a-transferred-arraybuffer-stays-whole-after-thirty-five-computed-reads.md`;
  this phase's suite keeps each of its two documents below the count.
