# Phase 1113 — a table box's `height` is a minimum over its rows, and an empty table keeps it

Task: "A table box's `height` is not laid out" (`docs/tasks/990-a-table-box-takes-no-height.md`; its row is rewritten in this pull request).
Finding 1113; agent Avocet.

## 1. What was wrong

`LayoutBox::layout_table` in `src/layout/FloatTableLayout.cpp` had two
branches, and each dropped the specified `height` in a different way.

A table with no rows (an empty table, or one whose only children are
`caption`s) returned early, after setting the content height to the height of
its captions alone:

    dimensions.content.height = cap_h;
    return;

so an empty `display: table` with `height: 10px` measured `0px`.

A table with a grid set its content height to the specified `height` exactly
when there was one, and to the grid's own height otherwise:

    if (s.height >= 0.0f) {
        content_height = (s.box_sizing == BoxSizing::BorderBox)
                             ? std::max(0.0f, s.height - v_pb)
                             : s.height;
    } else {
        content_height = y_cursor;
    }

CSS 2.1 §17.5.3 makes the specified height a floor: the table's height is the
greater of it and the minimum height its rows need. The engine instead
compressed the rows region, so a one-line table with `height: 10px` was 10px
high where Chromium gives 20px, and a `height: 0` table lost its rows.

The measurements below, taken on 11 December 2026, are `getBoundingClientRect()` on a page of 300px-wide
blocks with `body { margin: 0; font: 16px/20px monospace }` and
`table { border-spacing: 0 }`, against Chromium 158.0.8127.0:

| table | Chromium | before | after |
| :--- | :--- | :--- | :--- |
| empty, `height: 10px` | `300px × 10px` | `300px × 0px` | `300px × 10px` |
| empty, `width: 40px; height: 12px` | `40px × 12px` | `40px × 0px` | `40px × 12px` |
| one row of `x`, `height: 10px` | `9.64px × 20px` | `9.63px × 10px` | `9.63px × 20px` |
| two rows, `height: 10px` | `9.64px × 40px` | `9.63px × 10px` | `9.63px × 40px` |
| one row, no `height` (control) | `9.64px × 20px` | `9.63px × 20px` | `9.63px × 20px` |
| empty, `height: 10px; box-sizing: border-box; padding: 4px` | `300px × 10px` | `300px × 10px` | `300px × 10px` |

The last row is the control for the border-box half: the padding was already
subtracted from the specified height, and the empty-grid branch kept that
value only because the captions were empty.

## 2. What changed

Two edits in `layout_table`, both in
`src/layout/FloatTableLayout.cpp`; nothing else in the tree is touched.

- **The empty-grid branch** now computes the same explicit height the other
  branch does — `s.height`, or `s.height - v_pb` for `border-box` — and keeps
  the greater of it and the captions' height:

      float explicit_height = 0.0f;
      if (s.height >= 0.0f) {
          explicit_height = (s.box_sizing == BoxSizing::BorderBox)
                                ? std::max(0.0f, s.height - v_pb)
                                : s.height;
      }
      dimensions.content.height = std::max(cap_h, explicit_height);
      return;

- **The height section** starts from the rows region the grid already
  measured (`y_cursor`) and raises it to the specified height rather than
  replacing it:

      float content_height = y_cursor;
      if (s.height >= 0.0f) {
          const float explicit_height = (s.box_sizing == BoxSizing::BorderBox)
                                             ? std::max(0.0f, s.height - v_pb)
                                             : s.height;
          content_height = std::max(content_height, explicit_height);
      }
      dimensions.content.height = content_height + caption_bottom;

`y_cursor` is the bottom of the last row plus the spacing after it, so with
`border-spacing: 0` it is exactly the rows region; the captions are still
added on top by `caption_bottom` (CSS 2.1 §17.4.1). A `height: 0` table now
measures its rows, which is the floor reading of §17.5.3.

## 3. How it was verified

    make -j2 suite SUITE=tests/suites/1113-table-box-height.cpp

prints `PASSED` for `a_table_boxs_height_is_a_minimum_over_its_rows`. The
suite asserts the six rows of the table above, including the width of
`width: 40px` and the border-box padding case, with a 0.01px tolerance.

The same suite on `main`'s `FloatTableLayout.cpp` fails at its first
assertion: `table empty table with height: 10px: got 0px, want 10px` (status
1). So it guards the behaviour rather than the mechanism.

One thing the suite had to settle first: `TestPage`'s constructor loads an
empty page, and `load_page` appends the `<html>` element its parser builds
without replacing the one already there. A suite that called `page.load` on
the default page therefore laid out a document whose `documentElement` was
the empty page's `<html>`, and the parsed content was never in the layout
tree — every measurement was `0px`, whatever the table code did. The suite
builds its document with `TestPage::Built` (an empty document, no page yet)
and then loads the page into it, so the parsed `<html>` is the document's
own. That is a property of the test harness, not of the table code: a real
navigation installs a fresh document before it parses.

The same suite passes in the sanitizer build: `make -j2 asan-suite
SUITE=tests/suites/1113-table-box-height.cpp` builds the engine of `build-asan`
with `-fsanitize=address,undefined`, compiles the suite with `-O0 -g0` and
prints `PASSED` for it.

## 4. What is still open

Nothing in this row: the specified height is a floor in both branches, the
border-box padding is still subtracted before the floor is applied, and the
caption-only table keeps its captions' height.

Two neighbouring facts are recorded, not fixed here. A table's default
`border-spacing` of 2px adds 4px to both axes in this engine, so a table with
no `border-spacing: 0` measures 4px taller than Chromium's same table; that is
CSS 2.1 §17.5.2 and is what the suite's page turns off to keep the numbers
about the rows region. And a generated `::before` with `display: table` goes
through the same `layout_table`, so the fix covers it; the row's note that
`getComputedStyle(el, "::before")` answers `table`, `0px`, `10px` in both is
unchanged by this work.
