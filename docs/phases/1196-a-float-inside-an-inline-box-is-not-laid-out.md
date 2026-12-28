# A float inside an inline box is not laid out

**Phase 1196, [finding 1196](../findings/1196-a-float-inside-an-inline-box-is-laid-out.md).**
Task: "A float inside an inline box is not laid out"
([task](../tasks/990-a-float-inside-an-inline-box-is-not-laid-out.md)), which the
landing session found on 10 December 2026 on its page of floated generated
boxes in a `span` host. Measured against Chromium 158.0.8127.0, the install
`make diff-selectors` uses (`build/reference`), on 18 December 2026. Agent
Whimbrel.

## What was wrong

CSS 2.1 §9.5: a float is placed in the block formatting context its box is
in, whatever inline box holds it. `main` (`e310ba64`) placed a float that is
a child of an inline box nowhere, and never painted it:

- **the layout.** `collect_items` (`src/layout/LayoutBox.cpp`) returned at a
  floated box, and step 2b of `layout_inline_formatting_context` ("Floats
  that share this formatting context") walks the `children` of the box that
  has the lines, where an inline box's children are not. The block path does
  not see it either. The box was in the tree and was never laid out: 0 by 0.
- **a generated box.** A `::before` or `::after` that floats in a `span`
  host was dropped the same way: `BlockBox [x=0 y=0 w=0 h=0]` in
  `--dump-layout`.
- **the paint.** `paint_floats` (`src/render/PaintCommand.cpp`) stops at a
  box with lines, and the lines paint the fragments of the inline boxes and
  nothing else, so a float inside an inline box was painted by nobody. With
  no size that was invisible; once the float is laid out, the words stand
  20px to the right over a rectangle that is not drawn.

The row's page, `<div style="display:inline-block"><span>one<i
style="float:left;width:20px;height:10px"></i>two</span></div>` in `font:
16px/20px monospace`:

| asked | Chromium 158 | `main` | here |
| :--- | :--- | :--- | :--- |
| the host: width, height | 77.81, 20 | 57.8, 20 | 77.8, 20 |
| the float: left, top, width, height | 0, 0, 20, 10 | 0, 0, 0, 0 | 0, 0, 20, 10 |
| the word `one`: left, top | 20, 0 | 0, 0 | 20, 0 |
| the word `two`: left, top | 48.91, 0 | 28.9, 0 | 48.9, 0 |

## What changed

Four files of the engine and a suite. The row names
`src/layout/LayoutBox.cpp`, `src/layout/LayoutTree.cpp` and
`tests/suites/`; `LayoutTree.cpp` needed nothing, since
`normalize_block_children` keeps a float where it is and
`split_inline_box_around_blocks` leaves it inside the inline run. Three
files are outside the row's list: the header of `LayoutBox.cpp`, the
intrinsic widths, and the painter, without which the float is laid out and
not there.

- **`src/layout/LayoutBox.cpp`.**
  - `InlineItem` has a `Float` type and a `glue` flag. `collect_items` pushes
    a `Float` item for a floated box inside an inline box, in the order the
    inline content comes, and the inline box's fragment loop skips it. A
    pass after it marks with `glue` the word that follows such a float when
    no space and no break stand between them: a float is not a break
    opportunity, so the words on either side of it are one word.
  - The line breaker is a step of its own, `break_lines(items, record)`, so
    that it can run twice. The first pass records where each float comes
    (the top of its line, the width of the content before it on that line,
    that line's index) and the top of every line. The inherited bands are
    then merged into this box's own, every float is laid out, and each is
    placed at the top of its line (CSS 2.1 §9.5.1) and moved down a line at
    a time while it does not fit beside what is on that line or beside the
    floats already there; a float wider than the line fits nowhere and
    stays. The lines are broken again around the bands the floats make.
  - A line whose first box comes after the float in the source and does not
    fit beside it starts under it, at the next place where it fits. A box
    that comes before the float stays on its line and is shifted by it. This
    is the second pass only, where the bands of these floats are known: a
    float of the box itself keeps `main`'s line breaking, which is the row
    "A word that does not fit beside a float stays on the float's line"
    ([task](../tasks/990-a-word-that-does-not-fit-beside-a-float-stays-on-its-line.md)).
  - A right float is moved to the right edge of the width the box has after
    the shrink-to-fit pass, which an `inline-block` of an automatic width
    may not keep.
  - The automatic height grows to the lowest float of the box when the box
    establishes a block formatting context, as it does for a float of the
    box itself.
- **`include/litebird/layout/LayoutBox.hpp`**: `LineBox::push_down`, how far
  a line was moved down before its first box.
- **`src/layout/FloatTableLayout.cpp`**: `max_content_width` counts a float
  inside an inline box like an atomic inline (77.8px for the row's page in
  a wide block, 77.81px in Chromium); `min_content_width` takes it as a floor
  beside the words and not as a part of their sum (57.8px in a 10px
  container, 60px with a 60px float).
- **`src/render/PaintCommand.cpp`**: `emit_contents` paints the floats its
  inline boxes hold, in document order, before the lines (CSS 2.1 Appendix
  E, step 5 before step 7).
- **`tests/suites/1196-a-float-inside-an-inline-box-is-not-laid-out.cpp`**.

## Verification

The suite is one `TEST` in two blocks: 42 hosts held to the browser within
0.06px, the width of the rounding between the two text measurements, and
five painted pages — an element's float, a `::before` with text, a
`::before` with `content: ""`, an `::after` floated right, and a span with
no float in it as the control.

A number that holds a word is written with the word (`20+one`,
`aaaa+sp+bbbb`, `210-(one+two)/2`): the pixels are the browser's and the word
is as wide as the host's face draws it. The hosts ask for `DejaVu Sans Mono`
first, the face the browser's `monospace` was here, and for `monospace` where
a host has no such face; the 42 run where the face is 8.9px to 10px a
character, which takes in every 0.6em monospace face, and a host with
another one is told that they were not run. The first two runs of CI failed
the suite, which then held the browser's pixels: it passed here in
`make test` and failed on the runner at the comparison of the numbers. A
host's `monospace` is not every host's — the engine takes the first family
with `mono` in its name among the `.ttf` files it walks to, and this sandbox
has six of them, all DejaVu — so the table is written in words.

    make -j2 suite SUITE=tests/suites/1196-a-float-inside-an-inline-box-is-not-laid-out.cpp
    one_suite: 1 suite(s) passed, each alone: a_float_inside_an_inline_box_is_not_laid_out

`main`'s binary of `e310ba64` answers the first case `host 57.8 20; a 0 0;
b 28.9 0; f 0 0 0 0`; this build answers `host 77.8 20; a 20 0; b 48.9 0;
f 0 0 20 10`, and the suite holds it to the browser's `host 77.81 20; a 20
0; b 48.91 0; f 0 0 20 10`.

Four probes, beside `main`'s binary and the browser
(`WATCH_STATE=/tmp/watch TRY_LOT=build/litebird tools/watch/try.sh
DIR/NAME`; the sources are in the note on pull request 1196):

| page | what it holds | lines | wrong on `main` | wrong here | mended | lost |
| :--- | :--- | ---: | ---: | ---: | ---: | ---: |
| `fi` | 15 hosts: 400px, 100px, 60px, `inline-block` | 64 | 48 | 22 | 26 | 0 |
| `fi2` | 15 hosts: 70px, 100px, 40px, right floats, two floats | 64 | 47 | 14 | 33 | 0 |
| `fi3` | 12 `inline-block` hosts in a 10px container | 52 | 41 | 20 | 21 | 0 |
| `fi4` | 16 hosts from 100px down to 28.91px | 68 | 52 | 24 | 28 | 0 |

108 lines mended, none lost. "Wrong here" counts a line that differs by a
hundredth of a pixel: in `fi` and `fi2` all 36 are that (the browser's 48.91
against 48.9). Beyond 0.06px, 9 lines of `fi3` and 17 of `fi4` differ; they
are under "What is still open".

### The gates

On the head this pull request ends on:

- `make -j2 all && make -j2 test`: all 1075 engine test suites pass, with
  the cross-origin suite's 114 checks;
- `make -j2 suite SUITE=tests/suites/1196-a-float-inside-an-inline-box-is-not-laid-out.cpp`:
  the suite passes alone;
- `make -j2 asan-suite SUITE=tests/suites/1196-a-float-inside-an-inline-box-is-not-laid-out.cpp`:
  the suite passes in the sanitizer build, with no finding of AddressSanitizer
  or UndefinedBehaviorSanitizer;
- `python3 tools/ci/check_suites.py` and `python3 tools/ci/check_docs.py
  --base origin/main`: 0 failures each.

## What is still open

Nothing of the row's own: the float is laid out and painted, in a block, in
an `inline-block`, and as a generated box of a `span` host. The row is not
struck through for what follows: `AGENTS.md` has 433 bytes left of its
80,000 and eleven open pull requests name or change the same files, so
nothing is added to it. The task's file says what this phase did and what is open.

What the probes found beside the row, all of it in boxes too narrow for
their words:

- **A shrink-to-fit box whose words stand in separate inline elements is
  too wide** (`fi3` h2, h3, h4, h7, h11, h12: 9 lines). For `<span><b>one</b>
  <i style="float:left;width:20px;height:10px"></i> <b>two</b></span>` in a
  10px container the browser gives 28.91 by 50 and this gives 57.8 by 50:
  `min_content_width` adds the min-content widths of neighbouring inline
  elements, 28.91 and 28.91. The heights and the places are the browser's.
  It is `main`'s own and has nothing to do with the float: `main`'s binary
  gives `<span>one <b>two</b></span>` in a 10px box 57.8 wide, and 28.9 for
  `<span>one two</span>` in one text node.
- **A float that is a direct child of a shrink-to-fit box is counted in its
  width** (`fi3` h5: 1 line): 77.8 here and in `main`, 57.81 in the browser.
  That is not a float inside an inline box, and it is left as `main` has
  it.
- **Four hosts where Chromium stands the float elsewhere** (`fi4` h9, h11,
  h12, h15: 17 lines):

  | host | Chromium 158 | here |
  | :--- | :--- | :--- |
  | h9: 60px, a 20×60 float, then `one two` | float 20,0; words 0,60 and 0,80; host 60×100 | float 0,0; words 20,0 and 20,20; host 60×40 |
  | h11: 40px, `one`, a right float, `two` | words 0,40 and 28.91,40; float 20,60; host 40×60 | words 0,0 and 28.9,0; float 20,20; host 40×20 |
  | h12: 28.91px, `one`, the float, ` two` | `one` 0,10; float 0,30; `two` 0,40; host 28.91×60 | `one` 0,0; float 0,20; `two` 0,30; host 28.91×50 |
  | h15: 60px, `one`, the float, `two three` | float 0,10; words 20,10 and 48.91,10; `three` 0,30; host 60×50 | float 0,0; words 20,0 and 48.9,0; `three` 0,20; host 60×40 |

  In h12 and h15 every box of the browser's answer stands 10px lower than
  here, the float's height. No rule that gives these four and leaves h4, h5
  and h10 of the same page as they are was found, and they are left.
