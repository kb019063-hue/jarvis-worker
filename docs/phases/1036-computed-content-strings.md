# Phase 1036 — computed content strings and plain attributes

The computed `content` read returned a string list and `attr()` as written,
and `none` on a real element instead of `normal`. Chromium combines adjacent
strings, substitutes the originating element's attribute text, and maps
`none` to `normal` on elements (while `normal` is `none` on `::before` and
`::after`). The declared CSSOM value remains unchanged.

The computed-value path now handles values made entirely of string tokens and
plain lowercase ASCII `attr(name)` tokens, serializing one CSSOM string. It
substitutes missing attributes with the empty string, and escapes control
characters, quotes and backslashes. On explicit inheritance the value comes
from the ancestor's attribute, rather than the descendant's. It does not
rewrite unsupported compound syntax.

## Verification

* `make -j2 suite SUITE=tests/suites/1036-content-computed.cpp`: one suite
  passes, including computed versus declared reads, both pseudo and element,
  escaped strings, missing attributes, mutation, and NUL.
* With a fresh `origin/main` binary at `$WATCH_STATE/pm/litebird`, run
  `WATCH_STATE=/tmp/1036-watch WATCH_SANDBOX=$PWD TRY_LOT=$PWD/build/litebird bash tools/watch/try.sh tests/computed/1036-content-matrix`:
  on 336 lines Chromium 158 disagreements fall from 150 to 18; 132 mended,
  none lost. `1036-content-computed` asks 105 other lines: 51 to 22, 29
  mended, none lost. The earlier `961-content-strings` trial stays 0 to 0.
* `python3 tools/conformance/compare_with_jsdom.py tests/computed/1036-content-matrix.html tests/computed/1036-content-matrix.js`: jsdom 31 agrees on 246/336 before and 222/336 after. jsdom does not compute `content` as Chromium does and does not implement pseudo-element computed styles: its differing answers are not used as a reference for this computation.

## Still open

The grammar is intentionally bounded: strings adjacent to counters, URLs or
other tokens, alternative text, typed/fallback `attr()`, escaped or uppercase
attribute names, URL serialization and invalid declaration rejection are not
handled here. Other computed-style inheritance and `var()` limitations remain.
