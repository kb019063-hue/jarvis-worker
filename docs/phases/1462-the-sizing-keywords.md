# Phase 1462 — the sizing keywords

The layout comment a fixed-layout table carries said it plainly: "`min-content`
and `max-content` do not parse here at all (the keyword rows, PR comment)", and
the task row
(`docs/tasks/990-the-widest-word-is-estimated-at-0-55em-a-character.md`, the row
of finding 1164) carried the same gap in its family. The cascade already knew
`width: fit-content` — a boolean the layout resolved through
`min_content_width` and `max_content_width` — so a block with
`width: min-content` answered its containing block's width: 800 where Chromium
158.0.8127.0 answers the widest word (127.23 for `extraordinary` with a 1px
border, 50.17 for the widest of "one two three four").

Measured against Chromium 158.0.8127.0 on 27 December 2026, the whole keyword
matrix is one rule: **a keyword is the size itself, where `fit-content` clamps
the content's size against the available width** (CSS Sizing 3 §5.1).
`width: min-content` is the widest word and `width: max-content` is one line
however wide or narrow the containing block is — a `width: min-content` block
in a 100px parent overflows it (48.17 against the parent's 100, 135px tall for
the four lines), as `fit-content` never would. The engine answered every case
of the matrix to the hundredth of a pixel — the font advance's hundredth on
the min-content widths (50.16 against 50.17, as Phase 1181's inline-block
cases recorded), the same number on the rest.

## What changed

`ComputedStyle` carries a `SizeKeyword` for `min-content` and `max-content` on
`width`, `height`, `min-width` and `max-width`
(`include/litebird/css/StyleResolver.hpp`). `apply_longhand` records the
keyword and clears the length a previous declaration of the property wrote,
and clears the keyword when a later declaration wins — `max-width: 100px;
max-width: min-content` is not both at once (CSS Cascading 4 §3). Layout
resolves it:

1. **The measured-width path** (`layout_block` and the inline-content
   counterpart): a keyword `width` joins `fit-content`'s branch and takes
   `min_content_width` or `max_content_width` directly, without the clamp
   against what is left over.
2. **The constraints** (`layout_block`, `layout_flex`, `layout_grid` and the
   inline formatting context): a keyword `min-width` or `max-width` applies
   beside a length `width` — an `800px` block with `max-width: min-content`
   is 50.17 wide — and is read in content-box terms whatever `box-sizing`
   says: with a 1px border, Chromium's 50.17 is the 48.17 word plus the two
   borders, where a length under `border-box` would subtract them. The
   maximum is applied before the minimum, as the lengths do (CSS 2.1 §10.4).
3. **A float** takes the keyword's size before the shrink-to-fit formula: a
   floated `width: max-content` box holding seven words in a 100px parent is
   319.89 wide and overflows it, where the formula would clamp it to 100.
4. **An absolutely positioned box** resolves a keyword `width` to the size
   itself in the §10.3.8 leftover path, not to a shrink-to-fit against it.
5. **A flex item's base size** is the keyword (CSS Flexbox 1 §4.1 takes the
   `width`): a row's `width: min-content` item is 50.17 wide and three lines
   tall, where the content's max-content answer made it one line.
6. **A grid item with a keyword `width` is not stretched over its area**
   (CSS Grid 1 §6.6, the same `width` beats `stretch` a length is): 127.23
   wide inside an 800px area, where the stretch filled it.
7. **A run whose `white-space` gives it no opportunity at its spaces** —
   `nowrap` and `pre` — is one word as long as its line: `width: min-content;
   white-space: nowrap` is 125.23, the whole line, where the word-splitting
   summary answered its widest word (48.17). `pre-wrap`, `pre-line` and
   `break-spaces` wrap and keep the word.

`max_content_width` grew the `ignore_width` parameter `min_content_width`
already had (finding 1462: without it a keyword constraint read the box's
definite width back and capped nothing).

## What is measured, and by what

`tests/suites/1462-the-sizing-keywords.cpp` holds the matrix on one page: the
four properties alone, beside a length `width`, under both `box-sizing`es,
with `padding` and `border`, as an `inline-block`, a float, an absolutely
positioned box, a flex item and a grid item, `extraordinary` against
"one two three four", `pre` and `nowrap`, and the computed style's own
answers — the used size for a keyword `width` (48.1641px) and `height` (57px,
where a keyword `height` lays a plain block out as `auto` does, as Chromium's
own 57px says), the keyword itself for `min-width` and `max-width`. Every
string is the engine's answer beside Chromium 158.0.8127.0's, the same to the
hundredth of a pixel.

Before this phase the suite fails at its first assertion (800 against 50.16);
after it, the whole engine suite passes.

## Still open

A fixed-layout table with a keyword width keeps the automatic algorithm: the
row comment's own probe (`width: min-content` + `table-layout: fixed`) reads
6.0px in Chromium 158 — a mid-word overflow answer the row family has no
breaker for yet — where the engine's automatic grid gives 191.02. The row's
other pieces are where they were: `overflow-wrap: break-word` still does not
break, a hyphen and a CJK ideograph are still not opportunities, and the
zero-width float still lays its lines out in an 800px fallback. All of it
stays in the task row.
