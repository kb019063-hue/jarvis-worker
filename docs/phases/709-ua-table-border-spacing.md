# Phase 709 — the table UA rule supplies border spacing

Task row: The reference-engine diff found four layout defects.
Finding 709.

## 1. What was wrong

The layout UA rule made tables separate-border tables but omitted the HTML
rendering default `border-spacing: 2px`. A table with no author declaration
therefore placed its first cell at the table edge instead of inside the two
pixel outer gap. Once the default was applied, the reference also showed that
row and row-group boxes must cover the cell grid, not those outside gaps.

## 2. What changed

- `src/css/StyleResolver.cpp` now supplies `border-spacing: 2px` in the layout
  UA rule for tables. Author declarations still win; in particular,
  `table-cells` explicitly sets `border-spacing: 0` and remains unchanged.
- `src/layout/FloatTableLayout.cpp` positions row and row-group boxes at the
  inner grid origin and sizes them to the grid width minus its two outer
  horizontal gaps.
- `tests/reference/ledger.json` now records zero disagreements for
  `table-ua-spacing` (all 7 boxes). The focused regression in
  `tests/suites/709-table-ua-border-spacing.cpp` checks the table, row group,
  row, and cell geometry. Older geometry tests that require a gap-free grid
  now explicitly request `border-spacing: 0`.

## 3. How it is verified

- `make reference-diff`: 6/6 harness controls pass; `table-ua-spacing` and
  `table-cells` agree on all 7 boxes each. Across the corpus, 28 pages and 129
  boxes are measured, 24 pages agree, and 16 boxes still disagree on other
  pages.
- `make -j2 test`: all 730 engine suites and 114 cross-origin checks pass.
- `make render-conformance`: 73/75 pages match, with the other two recorded as
  `KNOWN`; the additional suite is 41/41 and canvas checks are 45016/45016.
- `make -j2 asan-suite SUITE=tests/suites/709-table-ua-border-spacing.cpp`:
  the focused sanitizer suite passes.
- `make -j2 conformance js-conformance dom-conformance url-conformance
  xml-conformance wpt`: tree construction 1973/1973, JavaScript 1153/1158,
  DOM 678/678, URL 1188/1188, XML 1718/1718, and WPT 9570/9824 with 0
  unlisted failures; the combined target passes its configured floors.
- `make diff-trees`: four 1500-page comparisons, 0 tree differences.
  `make diff-xml`: 3958/4000 documents agree with both XML references, 0
  differences, and 3000/3000 XML round trips agree.
- `make fuzz`: parser, pipeline, XML, media, color, and Brotli runs complete
  with 0 findings. `python3 tools/ci/check_suites.py` and
  `python3 tools/ci/check_docs.py --base origin/main` pass.

## 4. What is still open

This closes only defect 4 of the Phase 704 task. Defects 1–3 — flex sizing,
implicit grid rows, and spanning grid items — remain separate work and are not
changed here.
