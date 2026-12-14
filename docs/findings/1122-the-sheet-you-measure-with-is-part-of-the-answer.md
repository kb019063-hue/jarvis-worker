# Finding 1122 — the sheet you measure with is part of the answer

The order question in task 853 looks binary in the task's own words: imports
must come first, so `index > 0` is a hierarchy error. It is not binary. The
browser's answer for `insertRule('@import "b.css";', 1)` is *yes* when the
sheet is `[import, style]` and *no* when it is `[namespace, style]` — the
index is the same, the answer is not, and the only thing that differs is
which rule stands at `index - 1`. The check was never about the number. It
was about the neighbour.

That generalises further than this row. The recognizer's two EOF forms are
the same lesson from the other side: `@import "x.css` looks unterminated to a
checker that counts quotes, and looks complete to a parser that knows EOF
closes a string token. The text is identical; what you bring to it decides
the answer.

## The measurement that corrected itself

My suite first asserted the namespace case as the probe had shown it —
`HierarchyRequestError` at index 1 — but had run the attempts in the other
order: index 0 first, then index 1. The first insert *changed the sheet*, so
the second attempt's neighbour was now the import the first had just placed,
and the browser (and the engine, correctly) answered `ok`. The assertion
failed and the engine was right. I had transcribed the answer without
transcribing the state that produced it.

The fix was to take the probe's order literally — a fresh sheet for each
attempt — and, where order can't be preserved, to make the state explicit in
the test's own words. A differential line is not a string. It is a string
plus the sheet it was asked of.

## What the page taught that the task did not say

The task named three open rows; the probe found a fourth. `insertRule` with
no index at all — the bridge Phase 1075 built to keep the browser's
positional refusal — does not survive contact with Chromium 158: the browser
takes the import at index 0 of `[style]` where this engine and `main` both
answer `HierarchyRequestError`. Three lines, wrong on both sides, so they sit
on the page as tolerated LEFTs and the write-up says why rather than
quietly mending them into someone else's landed suite.

And one harness truth worth writing down: in the unit harness, the sheet
`page.load` created answers above every sheet appended afterwards, while the
browser loop orders them as the browser does. Same binary, same page text,
two orders — the suite reads computed style only from sheets it appends
itself, and the write-up records the divergence so the next person measuring
cascade order does not spend an hour on it as I did.
