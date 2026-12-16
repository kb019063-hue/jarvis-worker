# Measure min-content words with their font

`longest_word_width` counted UTF-8 bytes at 0.55em each. A float of `host`
in `16px monospace` under a 30px parent was 35.2px wide, although its word
and Chromium's float were 38.53px. Table cells and other intrinsic-size users
inherited the same error; variable-width fonts could be overestimated as well.

The min-content pass now shapes each word with `FontRenderer::measure_text`,
using the same family, size, weight, italic, kerning, ligature, direction and
script context arguments as the max-content pass. It recognizes common ASCII
hyphen breaks, and carries the inherited `word-break` and `overflow-wrap`
settings into intrinsic sizing so `break-all` and `anywhere` do not force a
table wider than its available width. A later `normal` declaration resets
them. This does not implement those properties in the line breaker.

Lander returned the first head for the cost of shaping the same words on every
layout. Short measured runs are now cached, with the resolved family, size,
weight, width class, slant, kerning, direction, reversal, ligatures and script
in the key. The 8,192-entry cache retains no run longer than 64 bytes and is
cleared when a font file or webfont is registered, webfonts are removed, or
fallbacks change. Tests compare cold and warm answers to independently shaped
glyphs and exercise registration and removal of different webfonts.

## Verification

On main `97d3ec46bee24d3624d11ba6f2e2226b80b8edb8`, Chromium 158 and this
change, run each of `tools/computed/1164-min-content-{words,neighbours,contexts}.py`
in a scratch directory; put main's executable at `$WATCH_STATE/pm/litebird`,
then run `TRY_LOT=build/litebird tools/watch/try.sh --cases ' | ' DIR/words`
(and `DIR/neighbours`, `DIR/contexts`). Respectively, 2,497, 9,361 and
9,121 readings mended 181, 1,161 and 1,296, with **zero lost** on each page.
These ask floats, tables, inline blocks and flex items, several fonts, style
and cascade settings, widths, text, heights and following content. The
focused `make -j2 suite SUITE=tests/suites/1164-min-content-word-width.cpp`
checks the measured float and cell, proportional and UTF-8 words, font style,
inheritance and reset cases. `make test` passed 1,043 suites and 114
cross-origin checks; HTML, JS, DOM, URL and XML conformance, WPT, reftests,
and both tree differentials passed their floors. The reftest ledger remains
138 disagreements out of 502 pairs. XML differential was run with lxml;
4,000 documents had zero disagreements where its two references agree, and
3,000 round trips matched.

On the returned head Lander's `mw` page mended 339 of 3,224 readings to the
hundredth, with none lost; the nine neighbouring pages lost none either.
The same `mw` page against original main and the cached head still mends 339,
with none lost. The three original browser comparisons are unchanged.

`tools/computed/1164-min-content-timing.py` generates three timing pages.
Before caching, five paired `--dump-layout` runs, pinned to one core, gave
median milliseconds of 165/215 for 1,500 floats, 165/265 for 200 ten-row
tables and 114/165 for 1,000 anywhere tables (baseline/change). Lander's own
15,000-word relayout page took 385–401ms on main and 537–637ms on the returned
head for its first layout. `tools/computed/1164-min-content-relayout-timing.py`
generates an independently reconstructed page with the same table, float and
word counts; run `taskset -c 0 BINARY --run-script lander-time.js lander-time.html`
three times on each binary. On original main / the cached head, the median
first layout is 493/151ms, font-size relayout 492/143ms, 20 appended-row
relayouts 10,197/3,096ms, and width relayout 546/162ms. Answers differ as
expected from the corrected widths. The exact page Lander used is in its PR
return note; this reconstruction uses its description, not its random seed.

## Still open

Min-content is not yet a Unicode line-breaking algorithm: soft hyphens,
zero-width spaces, CJK opportunities, grapheme clusters and many punctuation
rules are not fully represented. Even when min-content recognizes a break,
the line breaker does not yet break inside a word for hyphens, `break-all` or
`anywhere`: in a zero-width monospace host `host` under `anywhere`, the float
is 20px tall here against 80px in Chromium. `nowrap` and `pre` containing
spaces, inline boundaries, spacing and text-transform need further work as
well. Some font advances differ by around 0.01px due to rounding, and flex
items can still shrink below their automatic min-content floor. These are not
claimed as fixed by measuring words.
