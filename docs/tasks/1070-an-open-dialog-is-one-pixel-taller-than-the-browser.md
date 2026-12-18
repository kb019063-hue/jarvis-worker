# An open `dialog` is one pixel taller than the browser

~~**What is left is the line box**: the engine's `normal` line box is `1.25em`
flat, so a 16px line is 20 where Chromium draws 19, and the dialog that is
exactly the height of its lines is one taller for it~~ **Done in Phase 1198**
([phase](../phases/1198-line-box-normal-is-the-faces-own-metrics.md),
[finding](../findings/1198-each-part-of-the-metrics-is-rounded-before-they-are-added.md)):
`normal` now takes the face's ascent, descent and line gap, each rounded to
a whole pixel as Chromium rounds them (16px DejaVu 19, 100px 117, where the
flat multiple said 20 and 125); the open dialog of one normal 16px line is
the browser's 25, not 26, and `tests/suites/1198-line-height-normal-is-the-
fonts-own-metrics.cpp` holds both. Nothing of this row is left.

**Both faults the landing session counted against #1070 are mended**; what was
left is not a margin at all. `pm`, 315 cases of a paragraph in four documents,
8,832 lines, `tools/watch/try.sh --files`, at head `9504769`: **mended 2,093,
LOST 4**. At the next head, `0f8b1108`, it is **mended 2,217, LOST 2**, and the
landing session's independent `edge` page went from **23 LOST to 0** (722
readings, 161 mended).

The multi-column fault and the `dialog` fault were both margin faults and both
are fixed in Phase 1070: a multi-column container is its own formatting context
and, at two columns or more, breaks the end of the last column so the last
child's bottom margin is truncated; the quirks-mode rule ignores a leading
paragraph's top margin only when it is the user-agent sheet's own and only when
it collapses all the way to the body's top.

What is left is the **line box**. Of the two lines the page still counts, both
are the same one thing twice:

```text
   LOST quirks       | pm the only child of an open dialog, after a div | the block after => 8,64
   LOST html4-quirks | pm the only child of an open dialog, after a div | the block after => 8,64
        the browser                                                       => 8,80
        main                                                              => 8,64
```

The engine's `normal` line box is `1.25em` flat (`src/layout/LayoutBox.cpp`,
`float line_h = s.font_size * 1.25f;`), so a 16px line is **20** where Chromium
draws **19** — and at 100px it is **125** where the browser's is **117**,
because the browser takes the font's own ascent and descent instead of a
multiple. A dialog body is exactly the height of the lines in it, so the dialog
is one taller and the block after it sits one lower; `main` has the identical
1px, which is why this is a row of its own and not a regression #1070
introduced.

It wants the font metrics, one row of its own: measure `normal` from the face
(ascent + descent + line gap) rather than a constant, which changes every page
that draws text and is not a margin.

## How it was found, and what the two rounds were

Counted by the landing session on 12 December 2026 on the page it wrote for
#1070 (a paragraph's user-agent margin is `1em` where it was `8px`), and again
on 14 December 2026 on a fresh build of `9504769` alone on `main` `d6b9722`
with a new independent `edge` page (722 readings, 112 mended, **23 LOST**).
The 23 came from four doors, and all four are what the second round fixed:
a page-declared margin written in a stylesheet, with a space before the colon,
in uppercase, or on a nested child; the quirks chain reading through a bordered
container; `columns` not resetting what it does not name; and a width alone not
computing its count.

`main`'s own count on the same two pages: 5,254 differing lines of `pm` and 202
of `edge`.
