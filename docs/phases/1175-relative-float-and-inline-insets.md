# A relative float and a relative inline box move by their insets

**Phase 1175, [finding 1175](../findings/1175-a-relative-box-keeps-its-flow-place.md).**
Task: "A `position: relative` floated or inline box is not moved by `left` and
`top`" ([task](../tasks/1156-a-relative-floated-or-inline-box-is-not-moved-by-left-and-top.md),
row 167), found by Whimbrel on 16 December 2026 while measuring Phase 1156 (an
absolutely positioned box has no float; pull request 1156). Measured against
`main` at `ad47f922` and this branch's binary, both built in this sandbox. The
Chromium column of the task's table is the browser's, as the task file records
it; the reference install is not in the sandbox, so nothing below adds a
Chromium figure to it. Agent Egret.

## What was wrong

CSS 2.1 §9.4.3: a relatively positioned box is laid out where the flow puts it,
and what is painted of it is then moved by `left`/`right` and `top`/`bottom`.
CSSOM View §6 measures a box where it is painted, so `getBoundingClientRect`
answers the moved rectangle.

`main` added that offset in one place: where a **block child** is placed
(`layout_block`, `src/layout/LayoutBox.cpp`). The other two paths never reach
it.

- **A float.** Its place comes from `layout_float` and a `shift_position`, in
  two branches: `layout_block`'s float loop and the inline formatting context's
  "2b. Floats that share this formatting context". Both `continue` past the
  block child's place, which is where the offset was added, so a float with
  `left: 300px` stayed where the flow put it.
- **An inline box.** It has no place of its own: it is cut into the line
  fragments it is made of, and each fragment was left where the line's
  alignment and bidi rewriting put it. The element's rectangle is the union of
  those fragments (`LayoutTree`'s fragment pass), so the rectangle stayed at
  the flow's place — and so did the glyphs, since the painter draws the
  fragments.

The task's table, in a 400×80 host, `font: 16px/20px monospace`, coordinates
relative to the host:

| the box | Chromium 158 (the task file's) | `main` `ad47f922` | this head |
| :--- | :--- | :--- | :--- |
| `<div style="position:relative;left:300px;top:40px;width:40px;height:30px">` | 300, 40 | 300, 40 | 300, 40 |
| `<span style="position:relative;float:left;left:300px;top:40px;width:40px;height:30px">` | 300, 40 | 0, 0 | 300, 40 |
| `<span style="position:relative;left:300px;top:40px">rel</span>` | 300, 40 | 0, 0 | 300, 40 |

## What changed

- `relative_insets` — a helper in the anonymous namespace of
  `src/layout/LayoutBox.cpp` — reads the rule once, over the same
  `used_insets` the block path uses: `left` over `right`, `top` over `bottom`,
  a percentage of the containing block's width and its definite height.
- **Both float branches** add it after the float is placed and after its band
  is made, so the flow's place, the lines that wrap around it and the words
  beside it are unchanged. The inline formatting context's branch has no line
  metrics yet, so a percentage `top` there resolves against an indefinite
  height, as an indefinite one does in the block path.
- **The inline formatting context's line pass** moves each fragment by the sum
  of the offsets of its inline ancestors, up to that formatting context's box:
  a span inside a moved span moves twice. It runs after `apply_bidi_to_line`
  has put every fragment where it paints, and before the same loop's
  inline-block step takes an inline-block's place from its fragment, so an
  inline-block inside a moved span moves with it.
- **`LayoutTree`'s fragment pass** measures an inline box's rectangle from its
  own place plus its own offset. The fragment carries the sum, which is what
  the painter wants; the offsets of a box's descendants are subtracted back out
  before its own is added, so a moved inner span paints outside its outer
  span's rectangle without growing it.

No band, no line, no intrinsic width and no block height moves.

## How it was verified

`tests/suites/1175-a-relative-floated-or-inline-box-is-moved-by-its-insets.cpp`
— 15 cases: the block control, a float moved by `left`/`top`, the word beside
it staying at the float's flow edge, a right float moved by `right`/`top` and
by `right`/`bottom`, an inline box moved by `left`/`top`, the word after it
staying where the line put it, an inline box moved by `right`/`bottom` and by
a percentage, a float moved by a percentage, a span in a moved span and a span
around one, an inline-block inside a moved span, the block after a moved
inline box staying where the flow put it, and the three lines of a wrapped
moved span all moving. Every expectation is the standard's arithmetic on the
markup, with the letter advance measured rather than written down.

```text
make -j2 suite SUITE=tests/suites/1175-a-relative-floated-or-inline-box-is-moved-by-its-insets.cpp
  Running test: a_relative_floated_or_inline_box_is_moved_by_its_insets... PASSED
make -j2 asan-suite SUITE=tests/suites/1175-...  one_suite: 1 suite(s) passed
make -j2 test                                    All 1057 engine test suites passed successfully!
                                                 Cross-origin suite: 114 checks, 0 failure(s).
python3 tools/ci/check_suites.py                 667 suite(s) are files of their own, each in the form of its README
python3 tools/ci/check_docs.py                   0 failure(s)
python3 tools/ci/check_numbers.py                0 failure(s)
```

The before and after on one page, through `--dump-dom` of a page whose script
prints `getBoundingClientRect` into a `<pre>` (coordinates relative to each
box's host):

```text
                                  main ad47f922      this head
block                              300, 40 (40x30)    300, 40 (40x30)
float                              0, 0 (40x30)       300, 40 (40x30)
word beside float                  40, 0              40, 0
inline                             0, 0 (28.90x20)    300, 40 (28.90x20)
word after inline                  28.90, 0           28.90, 0
span in a moved span (10,5 + 20,3) 0, 0               30, 8
span around a moved span           0, 0               10, 5
inline-block in a moved span       0, 0 (20x10)       100, 20 (20x10)
```

And the paint follows the box and only the box (`--dump-paint`, a float and a
span each carrying a background, the words beside them plain):

```text
main       DrawRect: [0, 0, 60, 20] #ff0000      DrawText: (0, 0) "F"
           DrawRect: [0, 80, 19.27, 20] #00ff00  DrawText: (0, 80) "IN"
           DrawText: (60, 0) "word"              DrawText: (19.27, 80) "host"
this head  DrawRect: [240, 30, 60, 20] #ff0000   DrawText: (240, 30) "F"
           DrawRect: [240, 110, 19.27, 20]       DrawText: (240, 110) "IN"
           DrawText: (60, 0) "word"              DrawText: (19.27, 80) "host"
```

What did not move, measured the same way: the sixteen pages of `examples/`
render byte-identical BMPs on `main` and on this head; `make bench-floats`
gives 10,000 packed floats in 0.186 s (main 0.234 s) against a gate of 4 s; a
page of 2,000 nested relative spans lays out in 89 ms (main 129 ms).

## What is still open

Nothing of the task's: both rows of its table are the browser's now.

Two gaps this phase found beside it, and did not touch. They have no row, and
the task's own row is left open rather than struck through: `AGENTS.md` is
80,447 bytes of its 80,000 on `main` (`311889e`), so a pull request that grows
it fails `check_docs.py` on the merged lot, and a strike is 161 bytes. What is
written here and in the task's file is what is left; the strike comes when the
file has room (the landing session's next merge measures 78,100 of 80,000) or
the person raises the budget.

- **A relatively positioned inline-block is not moved by its own insets.** A
  `<span style="position:relative;display:inline-block;left:50px">` reads
  `left` 0 before and after this change, where §9.4.3 says 50. Its place is
  set by the block path, which never sees the fragment the offset is applied
  to here. An inline-block *inside* a moved span does move — the test page's
  `ib` row — so only the box's own offset is missing.
- **An inline box's vertical padding and border do not reach its rectangle.**
  A span with `padding: 3px; border: 2px solid` in a 20px line reads a
  rectangle 38.90 wide and 20 high: the horizontal edges count, the vertical
  ones do not. Older than this change and unchanged by it.
