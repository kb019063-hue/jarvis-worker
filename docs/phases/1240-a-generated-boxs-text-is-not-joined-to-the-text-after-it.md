# Phase 1240: a generated box's text is not joined to the text after it when a line breaks

`<div class="a">xy</div>` with `.a { font: 16px/20px monospace; width: 60px }` and
`.a::before { content: "ab cd ef gh" }` broke as `ab cd` / `ef gh` / `xy` where
Chromium 158 breaks `ab cd` / `ef` / `ghxy`. The generated run's last word and
the element's text are one word — an inline box's end is not a soft wrap
opportunity (CSS Text 3 §5.1) — and the engine broke between them. The same
door stood open at every item boundary that held two words: a real
`<span>ab cd ef gh</span>xy` broke at the span's end too, though Chromium joins
it (`19.27 40` both doors; the engine read `0 40` at each).

The words were already one `Text` before layout: `collect_items`'s word
splitter joins across the `InlineNode` boundary (`{"cd", "ef"}` merged into one
`"cdef"`). The break crept in afterwards, at the items: the splitter's fallback
branch emits each of a joined word's syllables as its own `InlineItem`, and
`break_lines` treats any two items as a break opportunity.

What did not change: a break at a real space (`content: "ab cd ef gh "` + `xy`
breaks to `xy` alone), a word longer than its line overflows in one piece, and
the float-side glue of `collect_items` (`glue` after an inline float), all
pinned in the suite and the trial. `tests/suites/1240-generated-box-text-joins-the-text-after-it.cpp`
holds the joins at the generated box's end, an inline element's end, and a
generated box's start (`::after`), the two controls, and the wrap-as-unit
heights (`ab` + `cdefgh` = 40px where the broken `ab`/`cde`/`fgh` is 60px).

The mend is two places in `src/layout/LayoutBox.cpp`, one rule at both sides of
the same walk:

1. `collect_items` glues a word that continues the previous one: a Text word
   whose `items.back()` is a Text word from a text node is `glue` — nothing
   breakable between them (whitespace and atomic inlines delimit, as the
   `unbroken_width` comment above `break_lines` already said: "Adjacent text
   fragments can be one word even across inline element boundaries… Atomic
   inlines and whitespace delimit it").
2. `break_lines` measures a run's start for the break by its whole unbroken
   width — `max(item_advance, unbroken_width[i])`, the same measure the float
   bands already ask (`std::max(item.width, unbroken_width[item_index])`) — so
   the run wraps as one unit: `ef` goes to its own line and `ghxy` to the next,
   rather than `ef gh` and `xy`. Greedy whole-word wrapping, as Chromium does
   (`gh` alone would fit line 2; the browser sends it down with its word).
   The suffix chain crosses only a word that is `glue`d to the one before it —
   `glue` is what says a word has no breakable point before it — so a word
   that may break is its own unit. Virel's trial of the two open wrapping
   pull requests together found the other half of that gate: #1216's
   `word-break: break-all` pieces are unglued single-code-point words, and an
   unchained-wide suffix would wrap every character onto its own line.

The neighbourhood where lines wrap: 15-line trial through `tools/watch/try.sh`,
main's binary at `0d0dd910` against it, `mended 1, LOST 0` — the one mended
line is the row's marker at `2 × advance, 40` (the browser's `19.27`), and the
one remaining difference is the known advance hundredth at the wide host
(`105.96` / `105.97`, before this phase too). Float glue, trailing-space
breaks, plain multi-word wraps, `nowrap`, `pre`, and a long word's overflow all
read as on main.

The row's marker measure is a span's rect offset from its parent — the engine's
`Range.getBoundingClientRect()` answers with zero rects (a step in
`tests/cases/818.4.html`, not this phase's), so the marker span does the
measuring; it is invisible to the question, Chromium joins across it and the
engine joins across it now.

`AGENTS.md` was 80,017 bytes — 17 over the 80,000-byte table budget — before
this phase's row strike could land (the row-166 precedent): the task file's
`[-]` marker carries the done-ness this time, and the row stays as it is until
the table can afford its four bytes.

The find tool (finding 1240): the fix came from the code reading itself —
`unbroken_width`'s comment above `break_lines` ("Adjacent text fragments can be
one word even across inline element boundaries… Atomic inlines and whitespace
delimit it") and the word-item branch's `continue_syllables` join said the words
were one word already, in the text tree and in the measure the float bands
trust; only the word items and the wrap test did not use it. CSS Text 3 §5.1
settles the direction: an inline box's end is not a break.
