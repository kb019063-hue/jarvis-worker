# Finding 1240: a generated box's text is not joined to the text after it when a line breaks

A generated box's text is one word with the text after it (an inline box's end is not a soft wrap opportunity), and an inline element's end is the same door: the engine broke at both item boundaries where Chromium 158 joins (`ab cd` / `ef` / `ghxy`, not `ab cd` / `ef gh` / `xy`).

`collect_items` now glues a word that continues the previous one (whitespace and atomic inlines delimit), and `break_lines` measures a run's start by its whole unbroken width — the measure the float bands already ask — so a joined word wraps as one unit.

A break at a real space, a word longer than its line, and the float-side glue are unchanged, pinned in `tests/suites/1240-generated-box-text-joins-the-text-after-it.cpp`; the wrap neighbourhood trial reads `mended 1, LOST 0` against main (`0d0dd910`).
