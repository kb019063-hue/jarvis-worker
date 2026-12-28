# An inline-block flex item shrank again after breaking lines

**Finding 1554.** On the pinned Rust Book `ch01-00-getting-started.html`, Litebird gave `.menu-title` a 357.129px box and placed its text at x=145.422. Chromium 158 gives the title 559.828px at x=145.438 and puts the text at x=246.781. The frozen H1 Next chapter navigation already passed; this was a rendering defect independent of it.

## Cause and change

`LayoutBox::layout_inline_formatting_context` determines at step 1 whether a flex/grid item is blockified and already has a width. After line breaking, step 3 nevertheless ran the ordinary `inline-block` shrink-to-fit formula for a raw `display:inline-block` with `width:auto`. That shrank the box and caused step 4 to compute `text-align:center` against the text width instead of the assigned flex width. The parent could subsequently restore the outer box width, without moving the already placed text (also observable for a stretched grid or column item).

The post-line-break formula now checks the same item guard as step 1 and also `ignore_own_width`, which protects a flex item's explicitly settled second layout. An ordinary inline-block and an unstretched flex-column item still shrink as Chromium does.

## Verification

`make -j2 suite SUITE=tests/suites/1554-rust-book-flex-title.cpp` prints **1 suite(s) passed**; `make -j2 test` prints **1,341 engine suites passed** and **114 cross-origin checks, 0 failures**. The Chromium trial reports **24 lines, 12 mended, 0 LOST**. The frozen H1 driver still reaches Installation on both baseline and fix. The baseline failed the title width assertion. The suite checks real DOM rectangles, Range rectangles and line fragments, including a Rust-like title with two 100px controls in a 400px bar: both Chromium 158 and Litebird place the title at x=100, width 200, and its text at x=169.891. The real page after the fix has title width 559.844 and text x=246.781 in Litebird, with 357.141px text in both engines.

## Still open

The stray `target` glyph and unrelated Rust Book rendering differences remain separate. The frozen holdout manifests, drivers, captures and evidence were not changed.
