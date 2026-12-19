# Finding 1216 — The breaker had no opportunity inside a word

- **Phase:** [1216 — `break-all` and `anywhere` break a word inside itself](../phases/1216-break-all-and-anywhere-break-a-word-inside-itself.md)
- **Task:** [The widest word is estimated at 0.55em a character](../tasks/990-the-widest-word-is-estimated-at-0-55em-a-character.md) (row 129)
- **Suite:** `tests/suites/1216-break-all-and-anywhere-break-a-word-inside-itself.cpp`
- **Date:** 2026-12-19

## What a page saw

`word-break: break-all` and `overflow-wrap: anywhere` are the two values a
page reaches for when it holds an unbroken string it cannot let overflow — a
hash, a URL, a file name. Neither did anything:

```html
<div style="width:50px; font:16px monospace; word-break:break-all">abcdefghij</div>
```

```text
                           Chromium 158   main (8e5b25a)
the box's height                      38   19      (one line, 96px of text in
overflow-wrap: anywhere, the same     38   19       50px, on both)
the box's height, `normal`            19   19
```

Both values were already parsed and already in `ComputedStyle`, and the
min-content width already honoured them (Phase 1164 measured a breakable word
as its widest character). So the row this phase takes read as *done* from its
own table: `longest_word_width` gave the browser's number. What no test in the
repo asked was what a *line* did, and a line did nothing.

## Why

The inline formatting context builds one item per word, measures it, and breaks
lines between items: `current_x + item_width > line_capacity` starts a new
line. An opportunity inside an item did not exist, so no value that only
creates such opportunities could matter. The gap was not in the style, nor in
the measurement, but in the shape of the item list.

## The fix, and the three rules inside it

A splitter makes one item per code point, measured with the item's own options.
Where it runs is the difference between the two values, and the difference is
the whole of the fourth rule below:

- **`break-all` splits before the breaker** — its opportunities are on every
  line, and the greedy breaker takes them.
- **`anywhere` splits inside the breaker, only as an emergency** — a word that
  fits is never split, one that would fit after a break at the space before it
  moves whole to the next line, and only a word that is first on a line and
  still does not fit is cut. CSS Text 4 §5.5 says "only if there are no
  otherwise-acceptable break points in the line", and the browser's answers
  show it: `aaaa bbbb cccc` in 75px is three lines at 20px each, and
  `hi abcdefghijkl` in 80px is three lines with the word starting the second.
- **A no-break character glues** under `break-all` — U+00A0, U+202F, U+2060,
  U+FEFF — so a 20px block holding `a&nbsp;b&nbsp;c` is one line; the emergency
  of `anywhere` breaks it into three, as Chromium 158 does.
- **A code point is the unit, not a byte** — ten two-byte `é` in 50px are two
  lines, and no UTF-8 sequence is ever cut in half. `nowrap` and `pre` keep
  their no-opportunity rule, which neither value creates.

## Bite, and what it cost

An independent 216-case page, `build/litebird --run-script` against Chromium
158 through `tools/watch/chrome.sh`, `main` `d00f973` built beside the head:
**35 mended, 0 LOST**, 21 still wrong on both. The suite holds a ten-line page
that is the browser's line for line, and the five-case page of the first
head's regression, and its line height (19px for a 16px monospace face; 20px
where the page sets it) is the browser's too, so each height is a line count.

Nothing else moved: the full engine suite passes with this head, and the
cross-origin suite's 114 checks pass. A word that fits its line is not split —
the opportunity is taken only when the room runs out — so pages that never
overflow are laid out exactly as before.

## The thing not to undo

The split happens **around** the breaker's arithmetic (in front of it for
`break-all`, inside it and only for a word with a line of its own for
`anywhere`), never in the arithmetic itself: bands, floats, bidi per line,
`text-indent` and atomic inlines read the same code. The first head of this
phase split `anywhere` in front of the breaker like `break-all`, and a
multi-word page caught it at once — the emergency is the value's whole point.
