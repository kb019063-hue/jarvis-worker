# Phase 1265 — shadow pseudo-element arguments have no computed style

Task: `getComputedStyle` answers the element's own style for other
pseudo-elements (the `::part()` and `::slotted()` argument slice,
[task](../tasks/930-getcomputedstyle-answers-the-elements-own-style-for-every-other.md)).
Finding 1265; agent Arena.

## What changed

CSSOM's `getComputedStyle` explicitly excludes `::part()` and `::slotted()`:
even when the element is connected, the returned computed declaration is
empty. Previously the second argument was ignored for both, so the returned
style was the originating element's. The window binding now recognizes literal,
ASCII case-insensitive function prefixes `::part(` and `::slotted(`, including
malformed or trailing syntax, and asks for an empty declaration. A flag on the
computed declaration keeps it empty through DOM mutations, removal, and
reconnection; it retains the existing computed-style read-only behavior.
The element's style and the implemented `::before`, `::after`, and `::backdrop`
paths are unchanged.

## Verification

- `make -j2 suite SUITE=tests/suites/1265-shadow-pseudo-computed-style.cpp`:
  one suite passed, including empty values, length, item, priority, live
  mutations, disconnection and read-only behavior.
- `TRY_LOT=build/litebird tools/watch/try.sh tests/dom/1265-shadow-pseudo-argument`
  with the main binary in `/tmp/watch/pm/litebird`: Chromium 158, 142 readings,
  88 mended, **LOST 0**; 12 pre-existing differences remain. The page includes
  real and malformed arguments, case, neighboring pseudo names, held
  declarations, mutation, removal and reconnection.
- `python3 tools/conformance/compare_with_jsdom.py tests/dom/1265-shadow-pseudo-argument.html tests/dom/1265-shadow-pseudo-argument.js`:
  39 of 142 readings agreed with jsdom 31 before, 127 after. Remaining
  differences include other unsupported names and reference differences.
- `make -j2 asan-suite SUITE=tests/suites/1265-shadow-pseudo-computed-style.cpp`:
  the focused suite passed under ASan and UBSan.
- `make -j2 test conformance js-conformance dom-conformance url-conformance xml-conformance wpt diff-trees diff-xml`:
  passed; 1,122 engine suites, 114 cross-origin checks, and WPT 9,570/9,824
  with 254 listed and no unlisted failures. The XML differential found zero
  differences in 4,000 documents and 3,000 round trips.
- `make -j1 fuzz`: passed serially, with no findings.

## Still open

This is not a pseudo-element parser. Escapes and comments in these names,
other invalid pseudo arguments, and actual styles of `::first-line`,
`::selection`, `::marker` and the other valid pseudo-elements remain in the
task. In particular `::particular` and `::slottedness` still incorrectly get
the element's style. No selector matching or shadow-tree styling changed.
