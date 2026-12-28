# Finding 1045 — counters prevented computed content strings combining

`content: "a" "b" counter(n) "c" "d"` read as written on computed style,
while Chromium 158 reads `"ab" counter(n) "cd"`. Plain `attr()` in such a
list likewise stayed as an expression despite Phase 1040.

The computed reader now combines each string/attribute run in complete lists
whose other members are counter functions or quote keywords, without changing
declared values. `make -j2 suite SUITE=tests/suites/1045-computed-content-mixed.cpp`
passes. `tools/watch/try.sh tests/computed/1045-content-matrix`, with the
baseline and candidate binaries described in the phase, compares 729 lines:
459 to 27 Chromium differences, 432 mended and none lost.

URL/alternative-text lists, typed or non-string attr fallbacks, counter argument
serialization, invalid declaration rejection and counter rendering remain open.
