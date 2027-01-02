# A collection costs three microseconds a cell

**Still open:** make the sweep cheaper, or make the process leave less for it.
Phase 1810 measured the collector, on this machine, sweeping what a process of
ordinary suites leaves unswept:

| cells swept | time | price per cell |
| ---: | ---: | ---: |
| 26,847 | 71.3834 ms | 2.66 µs |
| 47,800 | 126.041 ms | 2.64 µs |
| 95,600 | 300.426 ms | 3.14 µs |
| 191,200 | 595.124 ms | 3.11 µs |
| 956,000 | 3,152.42 ms | 3.30 µs | *(a draft of the suite, before it was lightened to keep 819's five-second worker wait clear)*

Linear, at two to three microseconds per cell. A page of five elements and one
script costs about 1,043 cells, so 250 pages — which is a handful of the engine's
own suites — make the next collection cost two-thirds of a second, and the 191,200
cells of 200 of them cost 595 ms. That is not a
mark-sweep over a singly linked cell chain (`obj->next_cell = m_head` in
`Heap::allocate_object`) doing something unreasonable; it is the price of walking
property maps, string buffers and the environment scopes at
`g_environment_tracer.snapshot` (the branch in `Heap.cpp:734` that is taken only
for the default heap) cell by cell.

## What Phase 1810 did instead

It took the sweep *out of the measurement* rather than out of the engine:
`tests/suites/906-…cpp` now sweeps the heap before each timed window and retakes a
window the collector ran inside, up to four times, with the bound, the scaling and
the suite's order unchanged. See [phase 1810](../phases/1810-suite-906s-window-is-taken-on-a-swept-heap.md)
and [finding 1810](../findings/1810-the-timed-window-pays-the-collector.md). That
fixes the false failure; it does not make the sweep cheaper, and a suite that
times anything in a long process still has to know to sweep first.

## Files

`src/js/Heap.cpp`, `include/litebird/js/Heap.hpp`, and the counter to read:
`Heap::auto_gc_collections()` beside `stats().alive_cells`. `tools/ci/check_suites.py`
and `make -j2 asan-suite SUITE=tests/suites/1810-…cpp` for the proof, since the
sanitizer lane is where a sweep is dearest.

## What would close it

A number, first: cells swept per millisecond for a page-heavy process before and
after whatever changed, on the same machine — the shape above is four points on a
line, and the line's *height* is the thing to move. Then either a cheaper trace of
a cell's own storage, or a smaller set of roots to walk, or collecting more often
while the live set is small (the per-agent threshold is
`max(8192, surviving_agent_cells)`, doubling geometrically, which is what lets
unswept cells reach six figures in the first place).
