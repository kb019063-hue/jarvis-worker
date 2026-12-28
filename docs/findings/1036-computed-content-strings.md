# Finding 1036 — computed content kept its string tokens and attr() as written

A declared `content: "a" "b"` read as two strings on computed style, and
`attr(title)` was not evaluated. `none` on an element read as `none`; Chromium
158 computes it to `normal`. Pseudo-elements already computed `normal` to
`none`.

The computed reader now combines string-only lists and plain lowercase ASCII
`attr(name)` tokens, using the source element's attribute and CSSOM string
escaping, and maps element `none` to `normal`. The declared value is not
changed. `make -j2 suite SUITE=tests/suites/1036-content-computed.cpp` passes.
`tools/watch/try.sh tests/computed/1036-content-matrix` compares 336 lines
with Chromium: 150 to 18 differences, 132 mended and zero lost, using the
baseline and changed binaries described in the phase.

Still open: mixed counters/URLs/quotes, slash alternative text, typed and
fallback attr(), escaped and uppercase attribute names, URL serialization and
declaration grammar rejection and replacement-element/pseudo inheritance; see
the task and phase for the boundaries.
