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
                           Chromium 158   main 8e5b25a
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

## The fix, and the two rules inside it

Step 2a-bis splits such an item into one item per code point, measured with the
item's own options. Two rules are not obvious and both are Chromium's:

- **A no-break character glues.** A 20px block holding `a&nbsp;b&nbsp;c` is one
  line under `word-break: break-all` (the first head broke it into three, and a
  216-case page caught it as the one LOST line: NBSP is glue, and `break-all`
  respects it) and three lines under `overflow-wrap: anywhere` (which allows a
  break at every typographic character unit, glue included). So the glue rule
  applies where the value is not `anywhere`.
- **A code point is the unit, not a byte.** Ten two-byte `é` in 50px are two
  lines, and no UTF-8 sequence is ever cut in half.

## Bite, and what it cost

An independent 216-case page, `build/litebird --run-script` against Chromium
158 through `tools/watch/chrome.sh`, `main` `8e5b25a` built beside the head:
**37 mended, 0 LOST**, 20 still wrong on both. The ten-line page the suite
holds is the browser's line for line, and the line height (19px for a 16px
monospace face) is the browser's too, so each height is a line count.

Nothing else moved: the full engine suite is 1,090 of 1,090 with this head,
and the cross-origin suite's 114 checks pass. A word that fits its line is not
split — the opportunity is taken only when the room runs out — so pages that
never overflow are laid out exactly as before.

## The one thing not to undo

The split happens **after** measurement of the whole word and before the
breaker, never in the breaker itself: the breaker's arithmetic (bands, floats,
bidi per line, `text-indent`, atomic inlines) is unchanged, and the only new
thing in front of it is a longer item list of smaller items.
