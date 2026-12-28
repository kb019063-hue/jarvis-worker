# Phase 1346: `Selection.modify` uses each fragment's font width

Task record: [`Selection.modify` line-movement caret columns](../tasks/1325-a-range-rect-is-measured-at-the-normal-width.md). Finding: [1346](../findings/1346-selection-modify-used-normal-width-for-caret-columns.md).

## What was wrong

Phase 1325 made CSS `font-stretch` participate in face selection, layout and paint, but it left six independent `FontRenderer::measure_text` calls in `sel_modify::Ctx::caret_x` and `line_points` in `src/js/DomTraversalBindings.cpp`. Their default width argument is class 5, so line movement could compute a source caret x or target boundary from normal-width advances even when an inline fragment's computed style selected a condensed or expanded face.

`caret_x` measures a caret inside a visual fragment, and has a fallback path that sums the current and preceding logical pieces. `line_points` measures each target fragment, its bounds, and the prefix or RTL tail at each candidate caret boundary. Each measurement now receives the width class from that fragment's style, using class 5 only when there is no style.

These calls are for `Selection.modify` line movement, not Range rectangles. In this tree `Range.getClientRects()` returns `[]`, and `Range.getBoundingClientRect()` constructs an empty `DOMRect`; neither getter measures text. Range rectangle implementation remains separate and open.

## What changed

- All six caret/line measurements pass `style->font_width_class()` (or the normal-class fallback when style is absent): three in `caret_x` and three in `line_points`.
- Added `tests/suites/1346-selection-modify-measures-the-fragment-width.cpp`. It patches the Phase 1325 `661-first.ttf` fixture into width classes 3, 5 and 7, registers them as condensed, normal and expanded faces, and confirms the `XX` advances are 52, 60 and 68 px at 20 px.
- The regression exercises line movement from expanded-to-condensed source fragments onto a normal target, from a normal source onto two condensed target fragments, and from a smaller normal source onto condensed target fragments. It checks that the destination node and offset use the mixed fragment widths.

## What it was measured with

- `tools/watch/try.sh build/selection-width-1346/page` against Chromium 158.0.0: the browser answered `true:5`, `true:4`, `true:1`; the Phase 1346 build answered the same. The pre-fix `main` answered `true:6`, `true:3`, `false:2`: **3 lines differed, 3 mended, LOST 0**.
- `make -j1 suite SUITE=tests/suites/1346-selection-modify-measures-the-fragment-width.cpp`: **1 suite passed, 33 checks passed**.
- `python3 tools/ci/check_suites.py`: **794 standalone suite files recognized**, no failures.
- `python3 tools/ci/check_docs.py --base origin/main`: **0 failures**.

## What is still open

Range rectangles are not implemented: `Range.getClientRects()` is a stub returning an empty list and `getBoundingClientRect()` returns an empty rectangle. See [the separate Range task](../tasks/1346-range-rectangles-return-empty-geometry.md). This phase does not claim or implement Range geometry.
