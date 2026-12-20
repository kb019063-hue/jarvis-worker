# Generated pre-line text keeps its line breaks in resolved height

A block `::before` with `content:"a\A b"`, `white-space:pre-line` and
`font:10px/12px monospace` was reported as 12px high by `getComputedStyle`,
although Chromium reports 24px. The generated-box size estimator collapsed
all whitespace while wrapping, discarding the segment break.

For `pre-line`, the estimator now wraps each newline-separated segment with
collapsible spaces. Each preserved break ends at least one line, including an
empty one; a final break does not add a further empty line. Other whitespace
modes retain their previous handling. `::before` and `::after`, block and
inline-block boxes, and supported string and `attr()` content share this path.

## Verification

`make -j1 suite SUITE=tests/suites/1247-generated-pre-line-used-height.cpp`
passes one suite: leading, trailing and consecutive breaks, whitespace-only
segments, wrapping, empty text, both pseudo-elements, block and inline-block,
auto width, `attr()`, inherited and dynamically changed white-space. The same
suite passes `make -j2 asan-suite SUITE=tests/suites/1247-generated-pre-line-used-height.cpp`.
`make -j2 test` passes 1,106 engine suites and 114 cross-origin checks. HTML,
JS, DOM, URL and XML conformance, WPT, `diff-trees`, `diff-xml` and serial
`make -j1 fuzz` all pass their floors; WPT reports 9,570/9,824 with 254 listed
failures, and XML differential reports zero differences in 4,000 documents
and 3,000 round trips.

Generate the browser pages by running
`python3 tools/computed/1247-generated-pre-line.py` in a scratch directory.
With main `66cf073b6e545ded7925c171e9b4c9a46e83a967` built at
`$WATCH_STATE/pm/litebird` and this change built at `build/litebird`, run
`TRY_LOT=build/litebird tools/watch/try.sh DIR/preline` and `DIR/attr`.
Against Chromium 158, the first has 960 cases and 2,881 readings: 122 mended,
zero lost. The second changes an attribute after layout and has four readings:
three mended, zero lost. The pages include normal, nowrap, pre and pre-wrap
controls; the first also compares host rectangles, not only computed values.
Widths and font rounding vary by environment.

## Still open

Generated `counter()`, `counters()`, quote and `var()` content is not measured
by this estimator. Its `nowrap`, `pre`, and `pre-wrap` line handling and its
intrinsic-width estimates have independent discrepancies; some actual layout
rectangles also differ. This change does not repair those or claim complete
CSS text layout.
