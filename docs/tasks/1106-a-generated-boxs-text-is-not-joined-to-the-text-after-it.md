# A generated box's text is not joined to the text after it when a line breaks [-]

**Fixed in Phase 1240, finding 1240.** `<div class="a">xy</div>` with `.a { font:
16px/20px monospace; width: 60px }` and `.a::before { content: "ab cd ef gh" }`
broke as `ab cd` / `ef gh` / `xy` where Chromium 158 breaks `ab cd` / `ef` /
`ghxy`: the generated run's last word and the element's text are one word (an
inline box's end is not a soft wrap opportunity), and the engine broke at the
item boundary. A real `<span>`'s end broke the same way
(`<span>ab cd ef gh</span>xy`), though Chromium joins it: both doors read
`19.27 40` (the marker's `xy` at two letters in, third line) where the engine
read `0 40`. What did not change: `content: "ab cd ef gh "` + `xy` still breaks
to `xy` alone at the space (`0 40`), a word longer than its line overflows in
one piece, and the float-side glue stands.

`collect_items` glues a word that continues the previous one (whitespace and
atomic inlines delimit), and `break_lines` measures a run's start by its whole
unbroken width, so a joined word wraps as one unit — `ab` / `cdefgh` (40px)
where the broken words were `ab` / `cde` / `fgh` (60px). The neighbourhood trial
(`tools/watch/try.sh`, main at `0d0dd910`) reads `mended 1, LOST 0`, the residue
the known advance hundredth. The row is struck in `AGENTS.md`: the table was 75
KB after the landing that took row 1212's phase in, under the 80,000-byte
budget for once.
