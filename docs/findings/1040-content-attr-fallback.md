# Finding 1040 — a computed content attr() kept its fallback expression

`content: attr(title, "fallback")` returned the literal expression on both
the element and its pseudo-elements, even when `title` was present or the
fallback was needed. A present empty attribute is not a missing attribute.

The computed-content reader now resolves plain ASCII names with string-token
fallbacks, preserving the declared CSSOM value. It handles quoted parentheses
and commas, CSS escapes and adjacent strings; non-string fallback grammar is
left as it was. `make -j2 suite SUITE=tests/suites/1040-computed-content-attr-fallback.cpp`
passes. The 273-line `tests/computed/1040-content-attr` Chromium trial, run
with `tools/watch/try.sh` as specified in the phase, goes from 199 to 113
disagreements, 86 mended and none lost.

Typed or nested `attr()`, non-string fallbacks, escaped names and uppercase
SVG names remain open, along with mixed content and the task's other rows.
