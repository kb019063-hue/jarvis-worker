# Rust Book chapter title respects flex item width

**Phase 1554, finding 1554.** The Rust Book's `h1.menu-title` was left-aligned inside a box only as wide as its text, although its flex container had assigned it the remaining space. The frozen H1 navigation gate already passed; this corrects a separate rendering defect.

## What was wrong

The title is `display:inline-block; flex:1; text-align:center`. An in-flow flex or grid item is blockified (CSS Display 3 §2.7); an ordinary inline-block's shrink-to-fit width does not apply to it where the container assigns the width. Step 1 of `LayoutBox::layout_inline_formatting_context` already respected that distinction, but step 3 reapplied shrink-to-fit after breaking lines. The flex algorithm's second layout could restore the outer box but step 4 still placed the text against the shrunk width. The grid and stretched flex-column paths could also restore the outer box after their children had already been aligned in the wrong width.

## What changed

`src/layout/LayoutBox.cpp` now applies the same flex/grid item guard after line breaking as it does before laying out children. It also respects `ignore_own_width` when a flex item's second layout is explicitly told to use the flex algorithm's final width. An ordinary inline-block and a column flex item not stretched still shrink to fit.

## Verification

```sh
make -j2 suite SUITE=tests/suites/1554-rust-book-flex-title.cpp
make -j2 build/litebird test
```

The focused suite failed on the baseline at the title's width and passes after the fix. The full build prints **1,341 engine suites passed** and **114 cross-origin checks, 0 failures**. The Chromium trial on the reduced page reports **24 lines, 12 mended, 0 LOST**. The frozen H1 driver passes on both baseline and fix: it still hits `i#` at `(735,342.5)` and reaches Installation. The before screenshots differ at 4,027 pixels, all in the header; nothing below y=60 changed. It checks flex growth, shrink, `flex-basis:auto` and `0`, declared width, row reversal, borders/padding, a stretched grid item and a stretched column item, ordinary inline-block and unstretched column controls. It asserts both the painted text fragment and public `getBoundingClientRect`/Range geometry. On the pinned Rust Book page at 800×600, Chromium 158 reports a 559.828px title at x=145.438, with text at x=246.781. Litebird before: width 357.129 and text x=145.422; after: width 559.844 and text x=246.781 (same 357.141px text width). The reduced 400px example gives a 200px title with text x=169.891 in both engines.

## Still open

The stray `target` glyph and other Rust Book visual differences are outside this correction. The frozen manifests, drivers, captures and evidence were not changed; the historical icon-only navigation fix and checkbox behavior remain separate.
