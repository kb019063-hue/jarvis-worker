# Suite 906's window is taken on a swept heap

**Phase 1810.** `tests/suites/906-getcomputedstyle-with-many-container-rules.cpp`
times 32 `getComputedStyle` reads and allows `(100 + 50 × rules)` ms scaled by a
control. That window has been paying for the **collector** instead: since 30
December it has failed `Build & unit tests` on #1746 (five runs), #1778 (four),
the fleet's lot of eleven (two), #1638's reconciled run and `main` itself, always
at `2 rules`, always with the control under 10 ms — and it now reproduces in this
sandbox on `main` `01681e5`, whole process, suite 1,033 of 1,491: **221.058 ms of
200, control 2.0848 ms**.

Task: [container-rule timing exceeds its budget late in whole-unit
CI](../tasks/1638-container-rule-timing-exceeds-budget-late-in-unit-ci.md), which
#1638 recorded and left for measurement. What it left is now the sweep's own
price, in [task 1810](../tasks/1810-a-collection-costs-three-microseconds-a-cell.md).
Finding: [1810](../findings/1810-the-timed-window-pays-the-collector.md).

## What was wrong

Nothing in the engine, in the sense 906 means. `milliseconds(...)` starts its
clock after the page is loaded and stops it after one `eval`, and the assertion
is about how the window grows with the number of rules. But the heap is
process-wide (`Heap::default_heap()`, one per agent-0), and its automatic
collection runs at the interpreter's safe points (Phase 145) — so the window
measures *32 reads plus whatever sweep the threshold happened to call for*. After
250 ordinary pages that sweep is 240k cells, measured at 694-718 ms on this
machine. Which window crosses the threshold is a fact about the suites that ran
before, which is why the same tree can pass and fail, and why a change to
`README.md` moved the number by 0.022 ms.

## What changed

`timed_window(html, rules, nested)` wraps the existing `milliseconds(...)`. For
each of the eleven windows in the two loops:

1. `Heap::default_heap().collect_garbage()` runs **before** the window is built,
   outside the timed span, so the sweep that would have landed inside has already
   happened and every window starts from the same heap state;
2. the heap's own `auto_gc_collections()` counter is read before and after the
   span, and a window the collector ran inside is **taken again**, up to four
   times, with a line printed saying so;
3. the fourth such window is kept as it is and asserted as it is. A machine that
   genuinely cannot do the work inside the bound still fails, which is the whole
   point of the bound.

The bound, the scaling, the page, the reads, the answers checked inside the span
and the suite's order are unchanged — `git diff` on the file is the wrapper, four
call sites, and comments. `tests/suites/1810-…cpp` is added and holds the
diagnosis: that a window with a sweep inside it is at least four times the same
window on a swept heap; that a sweep costs a fixed price per cell (2.66 µs at
26,847 cells, 3.11 µs at 191,200 — a quadratic collector would fail here); and
that with the collector switched off the window is 4.74 / 7.13 / 12.42 ms at 2 /
8 / 32 rules, which is the linearity Phase 906 exists to keep.

## Measured

| check | result |
| :-- | :-- |
| the failure, reproduced | `./build/test_suite` on `main` `01681e5` + the claim: `221.058 ms` of `200`, control `2.0848 ms`, suite 1,033 of 1,491, exit 134 |
| the same run with the mend | **906 green at the same place**: `2 rules took 4.90228 ms of 200 allowed (scale 1, control 2.67115 ms)`, and all ten other windows clean too — 5.74 / 7.42 / 10.01 / 13.47 ms at 4 / 8 / 16 / 32 rules and 5.23 / 6.65 / 9.44 / 15.17 ms nested. **No window was retaken**: the sweep before each one kept every collection out of every span |
| before and after, one number | 221.058 ms -> **4.90228 ms** for the same window at the same point of the same process, on a tree that changes how the window is timed and nothing in the style path |
| suite 1810 | passes alone; prints the state, the counts and the per-cell price |
| the collector's price | 26,847 cells in 71.3834 ms; 47,800 in 126.041; 95,600 in 300.426; 191,200 in 595.124 (a draft swept 956,000 in 3,152.42) |
| the window, collector off | 4.74 ms at 2 rules, 7.13 at 8, 12.42 at 32 |
| ruled out by measurement | heap size (483k live cells: 4.7 ms), leaked documents (400 kept alive: 4.37 ms; live set returns to 956 after a sweep), a busy machine (empty sandbox; #1638's `make -j1` on two trees) |

## What is left

- **The sweep itself.** 2-3 µs per cell, and a page of five elements is ~1,000
  cells: `docs/tasks/1810-a-collection-costs-three-microseconds-a-cell.md` keeps
  that open, against ROADMAP row 5. Nothing in this phase touches `src/js/Heap.cpp`.
- **The run that proves it is the whole-process one.** `./build/test_suite` on this head reached 906 at suite 1,033 and read 4.9 ms; it then stopped at `web_browser_server_and_http11_gzip_chunked_cors_and_gui_e2e`, which is this sandbox's known 2-core flake on a live socket and not a file this phase touches. `819`'s module workers passed: an earlier draft of `1810` swept 956,000 cells four times and starved `819`'s five-second wait, so the suite was lightened to 25-200 pages (~1.1 s of sweeps in all) and the lesson is recorded in its own comment.
- **Other timed suites have the same exposure.** Any assertion of the form "this
  work takes less than N ms" in a process that has run a thousand pages can pay a
  sweep: 1776's CI timing suite and the sanitizer lane's `WPT_ASAN_FLOOR` runs are
  the two I would read first, and neither is changed here.
- **#1754 raises the same bound's constant** (`100.0 + 50.0 * rules` → `200.0 +`)
  in the same file. This phase does not need that change and does not refuse it;
  whichever of the two lands second merges `main`. Widening the bound hides the
  sweep without saying which window paid for it, which is why the printout above
  is in the file now.
