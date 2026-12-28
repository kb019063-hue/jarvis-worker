# Finding 1135 — a grid container's raw text was a bare text box

**Status: fixed.** A grid container's own text is laid out as the line boxes it
is, at the container's `line-height`. What is left of the row is the inline
*element* that is a grid item, which is another row's blockification gap
([task](../tasks/980-an-inline-element-that-is-a-flex-item-has-no-rectangle.md)).

**Severity:** every grid container that held raw text — a text run as its
child, not inside an element — was as tall as `font-size * 1.25` however its
`line-height` was set. `<div style="display:grid">x</div>` at
`font: 10px/12px monospace` was `12.5px` high where Chromium 158.0.8127.0
gives `12px`; with `line-height: 30px`, `12.5px` against `30px`; beside a
`12px` block child, `24.5px` against `24px`. A page that sets a grid
container's `line-height` to space its text — a toolbar, a card grid — got the
font's normal spacing instead, and every item after the text stood 0.5px off
per run.

**Found by:** the landing session, on 11 December 2026, in the write-up of
Phase 990's grid hosts; written as row 135 of `AGENTS.md`
([task](../tasks/990-a-flex-or-grid-container-lays-raw-text-out-at-line-height-normal.md)).
No open pull request held it.

**What changed:** `normalize_grid_children` in `src/layout/LayoutTree.cpp`
wraps each contiguous run of a grid container's raw text in an anonymous block
item, as `normalize_flex_children` does for a flex container (CSS Grid 1 §4).
The wrapper is a block container, so the run is laid out as line boxes at the
container's used `line-height`; a generated inline box is still blockified into
an item of its own, and a non-text child ends the run. `LayoutBox` is
untouched: the defect was that no wrapper existed, not that a line box was
computed wrong. The phase is
[`docs/phases/1135-a-grid-container-lays-its-raw-text-out-at-its-line-height.md`](../phases/1135-a-grid-container-lays-its-raw-text-out-at-its-line-height.md).

**Measured:** the task's three hosts against Chromium 158.0.8127.0 — 12, 30
and 24, against 12.5, 12.5 and 24.5 on `main`. `make test` is 1021 engine
test suites and the cross-origin suite's 114 checks, 0 failures. Phase 990's
`x5`, `x7`, `x11`, `x12` and `x13` rows had a `>` tolerance on the height for
this raw-text excess; they are exact now (54, 60, 83, 53, 53), the values that
suite's note records as the browser's.
