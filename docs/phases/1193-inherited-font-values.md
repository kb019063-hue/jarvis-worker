# Inherited font values override a control's user-agent font

A button inside `font:16px/20px monospace` kept the layout cascade's
`Arial 13.3333px/15px` user-agent font when the author wrote `font:inherit`.
The script-facing computed-style reader already answered the parent's font,
so testing that reader alone did not test what layout used. Explicit inherited
longhands similarly kept the lower-tier value or, for `font-style`, reset it.

The layout resolver expands `font:inherit` and `font:unset` into the font
longhands it models. Those longhands restore their value from the actual
inheritance parent rather than assuming that the initial copy still survives
the rest of the cascade. The line-height copy keeps a unitless multiplier as
such. Source order and importance still decide whether a later longhand wins.
When a later `font-size` must be replayed after the shorthand, its relative
units now use the parent's font size, not the already-computed child size.
The inherited shaping settings are carried too; the normal user-agent control
font is unchanged without an author override.

## Verification

`make -j1 suite SUITE=tests/suites/1193-inherited-fonts.cpp` passes: it
checks buttons with shorthand and longhands, inline and stylesheet rules,
`unset`, source order, importance, two families, a unitless line-height,
user-agent control, and the layout style's weight, slant and shaping values.
`make -j2 test` passed 1,075 engine suites and 114 cross-origin checks.
The focused suite also passed with ASan/UBSan (`make -j1 asan-suite
SUITE=tests/suites/1193-inherited-fonts.cpp`); `make -j1 fuzz` passed,
including 600 XML mutations of 3,074 documents and 2,400 media mutations.
HTML, JS, DOM, URL and XML conformance, WPT, `diff-trees` and `diff-xml`
passed their floors. WPT reported 9,570/9,824, with all 254 failures listed;
`diff-xml` found zero differences in 4,000 documents and 3,000 round trips.

With main `e310ba642ff41031f347f11c4ff087b82ca85621` and Chromium 158,
run `tools/computed/1193-inherited-fonts.py` and
`tools/computed/1193-inherited-font-neighbours.py` in a scratch directory;
put the main executable at `$WATCH_STATE/pm/litebird`, then run
`TRY_LOT=build/litebird tools/watch/try.sh DIR/fonts` and `DIR/neighbours`.
The first page has 480 cases and 3,841 readings: 192 mended and four changed
from a correct main height to an incorrect 22.4px. All four are text inputs
with `font:inherit` after or above `font-size:12px`. Its explicit-font control
asks `font:16px/20px monospace` of the same input: **main and this change
both answer 22.4px, Chromium 20px**. That is the existing input minimum of
1.4em in `LayoutTree.cpp` shown by another door; this change does not adjust
it. The neighbour page asks 414 cases and 4,141 readings and mends 104 with
zero lost. Both pages ask layout rectangles and computed font values through
inline and stylesheet declarations. Different installed fonts and rounding
can affect width results.

A third page, `1193-relative-font-cascade.py` and `DIR/relative`, tests 810
cases of relative and absolute sizes before and after `font` and `all`. Of
4,861 readings, 366 mend and three button top offsets are lost: `all:initial;
font-size:150%` under parents of 10, 16 and 24px. The controls on that page
write the equivalent `15px`, `24px` and `36px` sizes after `all:initial`:
main and this change both place the buttons at 0.77, 1.73 and 3.35px,
respectively, while Chromium gives 0 for each. Thus the changed relative-size
cases expose main's existing button baseline positioning through another door.

## Remaining limits

This is not a complete implementation of the font shorthand or of every
CSS-wide keyword. In particular the layout shorthand's `initial` and `revert`
handling and other font subproperties remain separate work. The independent
computed-style cascade does not always mirror the layout user-agent defaults.
The text-input intrinsic width and 1.4em minimum height predate this change.
