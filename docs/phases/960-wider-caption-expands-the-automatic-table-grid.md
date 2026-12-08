# Phase 960 — a wider caption expands the automatic table grid

**Finding:** [Finding 960](../findings/960-the-automatic-table-grid-stayed-narrow-beside-its-caption.md)

**Task:** [An explicitly sized caption widens the table wrapper but not the grid](../tasks/929-an-explicit-caption-widens-the-table-wrapper-but-not-the-grid.md)

## 1. What was wrong

When an explicitly sized caption exceeded an automatic table's grid, the wrapper
width grew to the caption, but the grid kept its narrower columns. With a 200px
caption, two 50px cells and 2px border spacing, Chromium 158 measured a 200px
grid with 97px cells; Litebird kept a 106px grid with 50px cells. An unequal
20:60:60 grid likewise needed to preserve its proportions while it grew.

CSS 2.1 §17.4 treats captions as part of the table wrapper and permits them
above or below the grid. The automatic table-layout algorithm in §17.5.2.2 is
left to the user agent, so the requested behavior follows Chromium's measured
layout rather than claiming CSS 2.1 mandates a particular column distribution.

## 2. What changed

After the automatic algorithm has computed column widths, an explicitly sized
caption wider than the grid now expands the column widths proportionally to
their existing sizes. If all columns have zero width, the added extent is shared
evenly. The table's direction-aware placement and span calculations then place
the expanded grid as usual. The fixed-layout column algorithm is unchanged.

Placed cells fill the spans assigned by this newly expanded automatic grid
instead of being clamped back to their specified widths. The regression suite
covers LTR and RTL, captions above and below, a two-column span, unequal
columns, and a fixed-layout preservation control.

## 3. How it was verified

- `make -j2 suite SUITE=tests/suites/960-caption-widens-table-grid.cpp` and
  `make -j2 asan-suite
  SUITE=tests/suites/960-caption-widens-table-grid.cpp` → **1/1 suite passed**
  in each build, including the fixed-layout control.
- `make -j2 reference-diff` → **35/35 pages, 308/308 boxes agree** with
  Chromium 158.0.8127.0; **0 disagreements**. The differential case covers
  both directions, captions above/below, a spanning cell, and unequal columns.
  Its separate geometry assertions allow 0.02px for Chromium's subpixel
  rounding: the 20:60:60 columns measured 27.429/82.286/82.286px here and
  27.422/82.281/82.297px in Chromium.
- A fresh `tools/watch/try.sh` trial compared the branch against Chromium 158
  and `main` at `ed42a06`: `main` differed in **19/35** measured lines; this
  branch differs in **7**, mending **12** with **0 LOST**. Three unequal-RTL
  lines differ by at most 0.011px, within the 0.02px assertion tolerance. The
  two fixed-layout cell widths remain 50px here versus Chromium's 97px, as on
  `main`; the fixed control pins that behavior rather than extending the
  automatic-layout change. Two `auto-wide-table` cell widths remain 50px here
  versus Chromium's 147px: that table is explicitly 300px wide and its 200px
  caption does not widen its grid. This separate existing difference is also
  unchanged from `main`; neither case is a loss introduced by this task.
- `make -j2 all && make -j2 test` on the merge with current `main` → **915
  engine suites passed** and **114/114 cross-origin checks**. HTML
  tree-construction passed **1973/1973**; JavaScript **1154/1158** (0 crashes
  or timeouts); DOM **678/678**; URL **1188/1188**; XML **1718/1718**; and WPT
  **9570/9824**, with all **254** remaining failures listed and **0 unlisted**.
- `make diff-trees` → four runs of **1500/1500 trees** agreed with corrected
  parse5 output. `make diff-xml` → **3958/4000** documents agreed with both
  parsers, **0 Litebird differences** where the parsers agreed, and
  **3000/3000** XML round trips matched. The latest `make fuzz` run → **0
  findings** across the HTML, pipeline, XML, media/render, color, Brotli, and
  network fuzzers.
- `python3 tools/ci/check_suites.py` → **525 suite files pass** the shape
  check. `python3 tools/ci/check_docs.py --base origin/main`,
  `python3 tools/next_ids.py --self-test`, `python3 tools/ci/check_pr.py
  --self-test`, `make check-numbers`, `make metrics`, and `git diff --check`
  → **0 failures**.

## 4. Scope and remaining probe differences

The requested automatic-layout case is complete: a wider explicit caption
expands the grid proportionally, in both directions, without changing the
fixed-layout algorithm. The direct probe is not an all-pass claim: its remaining
fixed-layout and explicitly-wide-table differences above were already present
on `main` and are outside this task's scope. The unequal RTL measurements stay
within the regression's documented rounding tolerance.
