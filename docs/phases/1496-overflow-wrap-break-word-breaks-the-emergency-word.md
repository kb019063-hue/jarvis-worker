# Phase 1496 — `overflow-wrap: break-word` breaks the emergency word

Phase 1462's paragraph on the row left one sentence: "`overflow-wrap:
break-word` still does not break … because the computed style keeps neither
`normal` nor `break-word`". Measured against Chromium 158.0.8127.0 on 27
December 2026, on isolated pages (the row's own lesson about a float's
overhang reaching into the cases below it): a 50px block holding
`abcdefghij` under `break-word` is 20px tall here where Chromium answers 40 —
the word broken abcde|fghij — `hi abcdefghij` 40 against 60, and `abcd efgh`
in a 19.28px box 40 against 80.

The value is the emergency Phase 1216 gave `anywhere`, and nothing more (CSS
Text 4 §5.5): the word that is first on a line and still does not fit becomes
one item per character unit. What was missing besides the storage is what
happens *after* the emergency — the pieces it makes carry the element's style,
which says the word is not breakable, so they overflowed on one line together.
The break the emergency made is a soft wrap opportunity of its own: the pieces
are marked, and wrap like words of their own, so `abcd efgh` in a 19.28px box
is ab|cd|ef|gh, four lines, as Chromium paints it, and `abcdefghij klmno` in
50px is abcde|fghij|klmno.

What the value is **not** is a part of the min-content sizing: a zero-width
float holding `host` under `break-word` is 38.53x20 — the whole word on its
own line, where `anywhere` gives the 9.64-wide character and 80px of lines —
and the row's zero-width float piece is already on main besides.

## What changed

`ComputedStyle` keeps `overflow_wrap_break_word`
(`include/litebird/css/StyleResolver.hpp`), hashed with the rest,
carried by the style-key copy and the inherit fallback. The parser
(`src/css/StyleResolver.cpp`) stores it for `overflow-wrap: break-word` and
the `word-wrap` alias, where `break-word` used to fall into the
`initial`/`normal` branch and be forgotten; `anywhere` clears it and it
clears `anywhere`, and `inherit`/`unset` carry both.

The breaker (`src/layout/LayoutBox.cpp`) opens its emergency for the value —
the same first-on-a-line-and-still-does-not-fit condition — and the pieces it
splits carry `emergency_breakable`, an `InlineItem` field: they wrap like
words of their own in the wrap-before-item test and are no unbroken run.
Nothing else reads the value: the eager `break-all` split, the min-content
word summary and the float paths stay as Phase 1216 left them, which is what
the zero-width float's whole word says they should.

## What is measured, and by what

`tests/suites/1496-overflow-wrap-break-word-breaks-the-emergency-word.cpp`
holds the page: the emergency alone, after a word, twice broken, under
`break-all` beside it, with a second word, with words that all fit, a word
that exactly fits its line, a span whose own value is `normal` beside a word
that breaks, the zero-width float, `anywhere` and both `break-word` aliases,
the span inside a breaking parent, and the computed style's echo. Every
string is the engine's answer beside Chromium 158.0.8127.0's, the same to the
hundredth of a pixel — the font advance's hundredth on the 19.28, 96.4 and
48.17 widths, the same number on the rest.

Before this phase the suite fails at its first assertion (20 against 40);
after it, the whole engine suite passes.

## Still open

`word-break: break-word` maps to the eager `break-all` split here, and on
every case of the page it answers Chromium's height — the values differ in
where the characters sit, not in how tall the box is, and no case of this
suite pins the difference. A hyphen and a CJK ideograph are still not
opportunities for the breaker, and the zero-width spaces, grapheme clusters
and spacing of the row's list are where they were: all of it stays in the
task row.
