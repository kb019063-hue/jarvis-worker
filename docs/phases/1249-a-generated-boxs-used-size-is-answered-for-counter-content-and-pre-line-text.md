# A generated box's used size is answered for counter, quote and `var()` content, and for `pre-line` text

**Phase 1249, [finding 1249](../findings/1249-a-generated-boxs-used-size-was-not-answered-for-counter-content-or-pre-line-text.md).**
Task: "A generated box's used size is not answered for `counter()`,
`counters()`, `open-quote` or `var()` content, nor for `pre-line` text"
([task](../tasks/990-a-generated-boxs-used-size-is-not-answered-for-counter-content.md)).
Measured against Chromium 158.0.0, the install `tools/watch/chrome.sh` puts
into `build/reference`, on 19 December 2026. Agent Whimbrel.

Phase 1247 ([write-up](1247-generated-pre-line-height.md)) landed on `main`
while this branch was finished, with the `pre-line` slice of the row. `main`
is merged into this branch, and the merge keeps this branch's
`generated_line_count`: it counts the breaks of `pre-line` by the rule Phase
1247 brought to `main`, and those of `pre-wrap`, `break-spaces` and `pre`
beside it.

## What was wrong

`generated_used_size` in `src/js/DomStyleBindings.cpp` works the used
`width` and `height` of a `::before` or `::after` box out from the box's
computed style, because the layout keeps no rectangle for a box that has no
node. It reads the text with `generated_box_text`, which read strings and
`attr()` and gave up on anything else, so the computed value stood.

A counter is evaluated against the counter state of the place the box stands
in, a quote keyword against the quote depth, a `var()` against the
pseudo-element's custom properties. The layout has all three when it makes
the box, and kept none of it: a generated box has a null node, and the
rectangles the reader reads are stored on elements only. So on `main`
(`66cf073b`) a block-level `::before` of a 300px host in
`font: 16px/12px monospace` answered:

| `content` | `main` | Chromium 158.0.0 |
| :--- | :--- | :--- |
| `counter(c)` | `auto` / `auto` | `300px` / `12px` |
| `counters(c, ".")` | `auto` / `auto` | `300px` / `12px` |
| `open-quote` | `auto` / `auto` | `300px` / `12px` |
| `"a" counter(c) "b"` | `auto` / `auto` | `300px` / `12px` |
| `var(--x)`, `--x` is `"hi"` | `auto` / `auto` | `300px` / `12px` |
| `counter(c)`, `width: 50px` | `50px` / `auto` | `50px` / `12px` |

The line count wrapped the text at the spaces, and `std::istringstream` reads
a newline as a space. It counted a line for a newline only where the text
does not wrap (`pre`, `nowrap`), and there it counted the newline that ends
the text as a line of its own. So `content: "a\A b"; white-space: pre-line`
answered `12px` where Chromium answers `24px`, `"a\A b\A"` with `pre` `36px`
where Chromium answers `24px`, and `"\A"` with `pre` `24px` where Chromium
answers `12px`. Phase 1247 has since mended the `pre-line` case on `main`.

## What changed

Five files.

- **`include/litebird/dom/Element.hpp`**: `Rare` keeps, for `::before` (0)
  and `::after` (1), the text the layout put in the box and whether the list
  it came from was plain. `generated_text(which, out, plain)` reads it,
  `set_generated_text` writes it, `clear_generated_text` forgets both, and
  `clear_layout_box` forgets them with the rest of the box. An element with
  no generated box pays nothing: the record is in `Rare`.
- **`src/layout/LayoutTree.cpp`**: `build_boxes` forgets an element's two
  texts each time it visits the element, so a box that is not generated
  again leaves nothing behind; `generated_box` keeps the text it evaluated
  for a box that has any.
- **`src/css/StyleResolver.cpp`**,
  **`include/litebird/css/StyleResolver.hpp`**:
  `evaluate_content` takes a `bool* plain`, set to false when the list holds
  anything but its text components: an unknown ident or function, a `url()`,
  a `var()` that was not substituted, a reference that is not set and has no
  fallback, or a stray character such as the `/` of an alternative text. The
  text itself is evaluated as before.
- **`src/js/DomStyleBindings.cpp`**:
  - `Block` says which of the two generated boxes it is for
    (`generated_after`).
  - `generated_box_text` reads a list of strings and `attr()` as before. A
    list that holds a `counter()`, a `counters()`, a quote keyword or a
    `var()` is not read here: it is taken from what the layout kept for that
    box, and only when the layout made a box with text in it and the list
    was plain. Anything else in a list still stops the answer.
  - `generated_used_size` asks for the declared list when it holds a
    `var()`, because what such a list computes to is not what this reader
    answers (below).
  - `GeneratedFont` says whether newlines are preserved (`pre-line`,
    `pre-wrap`, `break-spaces`), and `generated_line_count` breaks the text
    at every preserved newline before it wraps each piece at the spaces. A
    newline that ends a piece makes a line even with no word on it; the
    newline that ends the text ends the last line and opens none. `pre` and
    `nowrap` count the pieces the same way, less the last when the text ends
    with a newline. For `pre-line` that is Phase 1247's rule to the letter: a
    piece with no word on it still makes the line its newline ends, and the
    newline that ends the text makes none.

## Verification

`tests/suites/1249-a-generated-boxs-used-size-is-answered-for-counter-content-and-pre-line-text.cpp`
holds one `TEST` and no `#include`. Its 48 rows are hosts 300px wide in
`font: 16px/12px monospace`; `bw` and `bh` are the used `width` and `height`
of the host's `::before`, `aw` and `ah` those of its `::after`, `wh` the
host's own height. The first seven rows are the task's own cases; the rest
are the same rules read out. No expected answer depends on the width of a
glyph.

`make -j2 suite SUITE=tests/suites/1249-a-generated-boxs-used-size-is-answered-for-counter-content-and-pre-line-text.cpp`
prints

```
generated size: 48 of 48 rows answered as Chromium 158
PASSED
```

`make -j2 test` is 1114 suites with the cross-origin suite's 114 checks, 0
failures, Phase 1247's suite among them. `make -j2 asan-suite SUITE=tests/suites/1249-a-generated-boxs-used-size-is-answered-for-counter-content-and-pre-line-text.cpp`,
run alone after a push, ends with `one_suite: 1 suite(s) passed, each alone`
and no sanitizer report.

### Against the browser

The suite's page and its measure script, run by Chromium 158.0.0 through
`tools/watch/chrome.sh`, answer the 48 rows as the suite expects them: 0
rows differ. The first control is `66cf073b`, the `main` this branch was
started from and the one before Phase 1247, built from `git archive 66cf073b`
into `/tmp/mg`; `build/litebird --run-script` on the same page gives:

| row | what `main` answered, and what Chromium 158.0.0 answers instead |
| :--- | :--- |
| `a1` | bw `auto` -> `300px`, bh `auto` -> `12px` |
| `a2` | bw `auto` -> `300px`, bh `auto` -> `12px` |
| `a3` | bw `auto` -> `300px`, bh `auto` -> `12px` |
| `a4` | bw `auto` -> `300px`, bh `auto` -> `12px` |
| `a5` | bw `auto` -> `300px`, bh `auto` -> `12px` |
| `a6` | bh `auto` -> `12px` |
| `a7` | bh `12px` -> `24px` |
| `a8` | bw `auto` -> `300px`, bh `auto` -> `12px` |
| `a9` | bw `auto` -> `300px`, bh `auto` -> `12px` |
| `a10` | bw `auto` -> `300px`, bh `auto` -> `12px` |
| `a11` | the same |
| `a12` | the same |
| `a13` | the same |
| `a14` | the same |
| `a15` | bh `auto` -> `12px` |
| `a16` | bw `auto` -> `300px`, bh `auto` -> `12px`, aw `auto` -> `300px`, ah `auto` -> `12px` |
| `a17` | bw `auto` -> `300px`, bh `auto` -> `12px` |
| `a18` | bh `auto` -> `12px` |
| `b1` | bh `12px` -> `24px` |
| `b2` | bh `12px` -> `24px` |
| `b3` | bh `12px` -> `36px` |
| `b4` | bh `12px` -> `24px` |
| `b5` | bh `0px` -> `12px` |
| `b6` | the same |
| `b7` | bh `12px` -> `24px` |
| `b8` | bh `12px` -> `24px` |
| `b9` | bh `12px` -> `24px` |
| `b10` | bh `12px` -> `24px` |
| `b11` | bh `12px` -> `24px` |
| `b12` | bh `12px` -> `36px` |
| `b13` | bh `0px` -> `12px` |
| `b14` | bh `12px` -> `24px` |
| `b15` | the same |
| `b16` | bh `12px` -> `24px` |
| `b17` | bh `12px` -> `24px` |
| `c1` | bh `36px` -> `24px` |
| `c2` | bh `24px` -> `12px` |
| `c3` | bh `24px` -> `12px` |
| `c4` | bh `36px` -> `24px` |
| `c5` | the same |
| `c6` | the same |
| `c7` | bh `12px` -> `24px` |
| `c8` | bh `12px` -> `24px` |
| `c9` | bh `12px` -> `24px` |
| `c10` | the same |
| `c11` | bh `12px` -> `24px` |
| `c12` | bw `auto` -> `300px`, bh `auto` -> `24px` |
| `c13` | the same |

38 rows are mended, 10 are the same on `66cf073b`, and none is lost: every row the head answers as Chromium, the control answered as Chromium or did not.

The second control is `main` `84a0939c`, which has Phase 1247 in it, built
the same way into `/tmp/mg2`: 25 rows differ from Chromium and are mended,
23 are the same, and none is lost. The 13 rows that `84a0939c` already
answers as Chromium and `66cf073b` did not — `a7`, `b1`–`b5`, `b7`–`b9`,
`b16`, `b17`, `c8` and `c11`, every one of them a `pre-line` height — are
Phase 1247's. What is left for this phase on `main` is 13 rows of counter,
quote and `var()` content (`a1`–`a6`, `a8`–`a10`, `a15`–`a18`), the five
`pre-wrap` rows `b10`–`b14`, the `pre` rows `c1`–`c4`, `c7` (`break-spaces`),
`c9` (`pre-wrap`) and `c12` (a counter in `pre-line` text).

## What is still open

- **A `counters()` that names no counter.** It makes no text, the engine's
  layout gives the box no line (the host is `0px` high) where Chromium gives
  one (`12px`), and the reader has no text to read: `auto` / `auto` against
  `300px` / `12px`. `counter()` is not affected: a counter that does not
  exist is `0`.
- **`close-quote` with no `open-quote` before it.** The engine's layout
  paints a quote where Chromium paints none (CSS Generated Content 3 §2.4:
  at quote depth 0 a `close-quote` inserts nothing), and takes no notice of
  the `quotes` property: `open-quote` is the ASCII `"` where Chromium has
  U+201C. The reader answers what the engine laid out, so `content:
  close-quote` reads `300px` / `12px` where Chromium answers `300px` / `0px`.
  Before this phase the reader answered `auto` / `auto` for it, which was
  Chromium's answer for the wrong reason. The suite does not assert it.
- **A list with a `url()` or an alternative text in it.** The reader does
  not answer for one, as it did not before: the engine paints no picture for
  `content`, and the box's height would be the picture's. `counter(c)
  url(x.png)` and `counter(c) / "alt"` answer `auto` / `auto` where Chromium
  answers `300px` / `12px`.
- **A list that is not a content list.** The engine's layout paints the
  strings of `"a" var(--x) "b"` with `--x: mid` (the host is `12px` high)
  where Chromium generates no box. The reader gives up on it, for the
  substituted list is not plain.
- **The computed `content` of a list with a `var()` in it.** The reader
  answers `none` for `content: var(--x)` with `--x: "hi"` where Chromium
  answers `"hi"`, and `"fb"` for `content: var(--x, "fb")` where Chromium
  answers the value of `--x`: a `var()` in a pseudo-element's block does not
  see a custom property set on the originating element. The used size does
  not depend on it; the computed `content` does.
