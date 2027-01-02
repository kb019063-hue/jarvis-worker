# The timed window pays the collector, not the resolver

**Finding 1810.** Suite 906 times 32 `getComputedStyle` reads on a page with
`rules` container rules and allows `(100 + 50 × rules)` ms, scaled by a control —
the same 32 reads on a page with none — so that a slow machine widens its own
budget. Since 30 December that window has been read at 201-251 ms on branches
that change nothing in the style path: five runs of #1746 (`201.936`, `207.965`,
`207.661`, `204.743`, `204.721`), four of #1778 (`227.5`, `215.8`, `211.7`,
`201.0`), twice in the fleet's lot of eleven (`211.681`, `201.01`), #1638's
reconciled run (`251.169`), and `main`'s own (`210.392` on `4383fab`). The same
suite alone reads 4 ms. #1638 recorded the shape and stopped there, as its task
file says, because the cause had not been measured.

## The control runs before the cost, which is why it cannot see it

Reproduced on `main` `01681e5` in this sandbox, whole process, suite 1,033 of
1,491:

```
container rules: 32 calls with 2 rules took 221.058 ms of 200 allowed (scale 1, control 2.0848 ms)
```

The control read 2.08 ms and the window 221.06 ms — a factor of 106, in the same
process, a moment apart, on pages that differ by two `@container` rules. Two
pages that cost 4 ms and 4.5 ms in a fresh process cannot be 2 ms and 221 ms in
an older one unless something other than the page is being measured.

That something is the collector. `tests/suites/1810-…cpp` builds the state the
suites before 906 build — pages made and dropped — and times 906's own window
after each step, with the heap's own count of what ran inside the span:

| state of the process | the window | collector inside it |
| :-- | :-- | :-- |
| nothing run yet | 5.34 ms, 5.20 ms | none |
| 150 pages built and dropped | 4.76 ms | none — the sweep fell inside the churn |
| the same draft at 250 pages | **894.43 ms** | **1 collection** |
| the same window again | 4.30 ms | none |
| 500 more pages, each with a read | 4.51 ms | none |
| 60 documents kept alive | 4.39 ms | none |
| immediately after a forced collection | 4.59 ms | none |

One sweep of what an ageing process has left unswept is the whole of the excess,
and the next window is cheap because the sweep has just happened. The control is
cheap for the same reason it is uninformative: it runs first, before the
allocation threshold is crossed, and the widening it produces (`scale 1`) is
therefore a measure of the *control's* luck, not of the machine's speed.

The table is one run. Run the same suite again and the sweep can fall a
thousand allocations earlier, during the page churn, so that the window beside it
reads 4.76 ms with nothing collected inside and the suite passes. That is the
whole of why this line has been read at 201 ms, at 251 ms, and not at all, on
trees that do not differ: **where the threshold happens to fall decides whether a
given branch's CI is green**, and nothing about the branch is in the answer.

The fleet saw exactly that on the night this was measured. #1746 failed the line
five times (`201.936` to `207.965 ms`) and #1778 four (`201.0` to `227.5`); the
lot of fourteen that Junco ran at 03:57 (run 53085278408) **passed `Build & unit
tests`, suite 906 included**, on those same heads — fourteen extra pull requests
mean a few hundred extra suites before 906, which means the threshold falls
somewhere else, which means the window is cheap. An hour earlier the same lot of
eleven had failed it twice.

## What the sweep costs, and why that is the number to read

| cells swept | time | price per cell |
| ---: | ---: | ---: |
| 26,847 | 71.3834 ms | 2.66 µs |
| 47,800 | 126.041 ms | 2.64 µs |
| 95,600 | 300.426 ms | 3.14 µs |
| 191,200 | 595.124 ms | 3.11 µs |

A draft of the same suite swept bigger on purpose and read 99,515 cells in
355.162 ms and 956,000 in 3,152.42 ms — the same line, four times further along
it, and the run that starved suite 819's five-second worker wait, which is why
the committed one stays under 1.1 s of sweeps.

Linear in the cells, at two to three microseconds each — which is what makes the
excess a fixed, large number rather than a growing one, and why taking the window
on a swept heap is enough rather than the window needing a budget of its own. The
price itself is a separate thing from the measurement, and [task
1810](../tasks/1810-a-collection-costs-three-microseconds-a-cell.md) keeps it open:
a page of five elements is ~1,000 cells, and 3 µs a cell is not what a mark-sweep
over a linked cell chain has to cost.

## What was not the cause

Measured and dropped, each in the same process as the window:

- **the heap's size** — 483k cells retained and live: the window stays at 4.7 ms
  and no collection runs inside it;
- **a leak of documents** — 400 documents kept alive by C++ owners: 4.37 ms; and
  after a real collection the live set is 956 cells, so the earlier suites do not
  leak;
- **the resolver, container queries and the style cache** — with the automatic
  collector switched off, the window reads 4.74 ms at 2 rules, 7.13 ms at 8 and
  12.42 ms at 32: linear, exactly as Phase 906 asserts, in a process that had run
  650 pages and swept 191k cells;
- **a busy machine** — this is a sandbox with nothing else in it, and #1638 read
  the same shape on two trees with `make -j1`.
