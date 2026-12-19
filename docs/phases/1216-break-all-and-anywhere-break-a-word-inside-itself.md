# Phase 1216: `break-all` and `anywhere` break a word inside itself

Row `docs/tasks/990-the-widest-word-is-estimated-at-0-55em-a-character.md`
(the line breaker's half of it), [finding 1216](../findings/1216-the-breaker-had-no-opportunity-inside-a-word.md).

## What was wrong

CSS Text 3 §5.5 gives `word-break: break-all` a soft wrap opportunity between
every typographic character unit, and CSS Text 4 §5.5 gives
`overflow-wrap: anywhere` the same. The engine's inline formatting context had
one item per word and broke a line only *between* items, so neither value could
ever produce a break: a 50px block holding `abcdefghij` was one line in every
case, overflowing its box by 46px, where Chromium 158 makes two lines of five.

Both values were already in the cascade (`ComputedStyle::word_break_all`,
`overflow_wrap_anywhere`), and the min-content width already read them
(Phase 1164's `longest_word_width`), so a test of the intrinsic width passed
while every line a page painted did not. Nothing implemented the breaking.

## What changed (`src/layout/LayoutBox.cpp`)

Step 2a-bis of `layout_inline_formatting_context`, between the measurement pass
and the line breaking: a text item whose style carries `word-break: break-all`
or `overflow-wrap: anywhere`, in a wrapping white-space, becomes one item per
code point, each measured with the item's own font and shaping options. The
breaker then does what it already did — it breaks between items — and the
opportunities are there.

- A UTF-8 code point is the unit, so a two-byte `é` or a four-byte emoji is
  never cut in half: the boundary is read from the lead byte's length.
- A no-break character — U+00A0, U+202F, U+2060, U+FEFF — glues its neighbours
  to itself, so `word-break: break-all` finds no opportunity in
  `a&nbsp;b&nbsp;c` and the browser's one line is kept. `overflow-wrap:
  anywhere` allows a break at every typographic character unit, glue included,
  and Chromium 158 makes three lines of the same text, so the glue rule is
  applied only where the value is not `anywhere`.
- `white-space: nowrap` and `pre` still have no soft wrap opportunity, and the
  two values create none.

The widths are the room each code point takes, so a character measured alone is
not exactly its share of a shaped word — kerning and ligatures across the
boundary are lost. That is the same approximation `longest_word_width` makes
for the min-content width of a word that may break inside itself.

**Cost.** An item becomes an item per code point, once per page layout, so a
pathological string pays for its characters: a 20,000-character unbroken word
under `word-break: break-all` lays out in about 0.33 s against `main`'s 0.12 s.
Each distinct fragment is measured once for its item — a long random string
repeats a few dozen of them — and the rest is the items themselves. No suite's
time moved by a second, and the page the row is about is 100 characters.

## What it mends

An independent page of **216 cases** — four widths (20, 50, 120, 300px), six
styles (`normal`, `word-break: break-all`, `overflow-wrap: anywhere`,
`overflow-wrap: break-word`, `word-break: break-word`,
`white-space: nowrap; word-break: break-all`) and nine texts (a word, words
with spaces, hyphens, accents, CJK, an emoji, a tab, no-break spaces, thirty
`a`s) — each read as the box's width and height, run here by
`build/litebird --run-script` and in **Chromium 158** by
`tools/watch/chrome.sh`, with `main` `8e5b25a` built beside this head:

| | cases |
| :--- | ---: |
| `main` right, this head right | 159 |
| `main` wrong, this head right (**mended**) | **37** |
| `main` right, this head wrong (**LOST**) | **0** |
| wrong on both | 20 |

The 20 that are still wrong are all wrong on `main` too, and are named in
"What is still open" below. The ten-line page the suite holds is Chromium's
line for line: `breakall 50 38`, `anywhere 50 38`, `normal 50 19`,
`spaces 50 38`, `narrow 120 19`, `glue 20 19`, `glueany 20 57`,
`accent 50 38`, `nowrap 50 19`, `words 50 57`.

## What is still open

- **`overflow-wrap: break-word`** (13 of the 20) does not break: the computed
  style keeps neither `normal` nor `break-word` — both are
  `overflow_wrap_anywhere == false` — so the breaker cannot tell a word that
  may break when it does not fit from one that may not break at all. Mending it
  needs the value kept in `ComputedStyle` and in the style cache key, in
  `src/css/StyleResolver.cpp`.
- **A hyphen and a CJK ideograph** (6) are not opportunities for the breaker
  yet, which is the other half of row 129; `longest_word_width` already reads
  both for the min-content width.
- **A zero-width block** lays its lines out in an 800px fallback
  (`available_width <= 0.0f`), so row 129's own example — a zero-width float
  holding `host` under `overflow-wrap: anywhere` — is still 19px here against
  Chromium's 80px, for that reason rather than this one.
- Grapheme clusters (a flag, a family emoji), other Unicode opportunities and
  style boundaries are untouched.

## Files

`src/layout/LayoutBox.cpp` (`layout_inline_formatting_context`, step 2a-bis),
`tests/suites/1216-break-all-and-anywhere-break-a-word-inside-itself.cpp`,
`docs/tasks/990-the-widest-word-is-estimated-at-0-55em-a-character.md`

## Gates

```text
make test              all 1,090 engine suites passed; cross-origin suite 114 checks, 0 failures
make suite (this one)  passed
make -j2 asan-suite    passed (ASan + UBSan), this suite alone
make js-conformance    1,154/1,158, 0 crashes, 0 timeouts
```
