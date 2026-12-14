# Phase 1111: computed styles in windowless documents

`createHTMLDocument` and `DOMParser` make documents without a browsing
context. Connected elements in them nevertheless received default and author
styles. Chromium 158 answers an empty declaration, just as for a disconnected
element. The same applies to an element whose frame has been removed.

The computed declaration's existing empty path now checks its element's
current owner document with `browsing_realm_of`, as well as connectivity.
For declarations made in a still-live realm it checks on each read, not once
at creation: a retained declaration is empty in a windowless document, has
values after its element is adopted into the page, and empties again after
adoption back. No inline or stylesheet serialization or cascade rules change.
Empty computed styles remain read-only. A declaration created by the frame's
own realm is not covered once that realm shuts down (below).

## Verification

- `make -j2 suite SUITE=tests/suites/1111-windowless-computed-style.cpp`:
  1 suite passed, covering detached, created, parsed, pseudo, live, adopted
  and removed-frame elements and read-only access.
- `WATCH_SANDBOX=$PWD TRY_LOT=$PWD/build/litebird bash tools/watch/try.sh tests/dom/1111-windowless`
  with the baseline binary at `/tmp/watch/pm/litebird`: 89 lines, baseline
  51 differing, candidate 9 differing, 42 mended and **0 LOST** against
  Chromium 158. The recorded probe is independent of the unit suite.
- `python3 tools/conformance/compare_with_jsdom.py tests/dom/1111-windowless.html tests/dom/1111-windowless.js`:
  81 of 89 lines agree after; the initial 87-line probe agreed on 39. jsdom
  and Chromium both answer empty here; the suite uses the browser's answers.
- `make -j2 asan-suite SUITE=tests/suites/1111-windowless-computed-style.cpp`:
  1 suite passed with address and undefined-behaviour sanitizers.
- `make -j2 all && make -j2 test`: 1,006 engine suites and 114 cross-origin
  checks passed. `make conformance`, `js-conformance`, `dom-conformance`,
  `url-conformance`, `xml-conformance`, `wpt`, `diff-trees`, `diff-xml` and
  `fuzz` all passed. WPT: 9,570/9,824, 0 unlisted failures; tree and XML
  differentials reported 0 new differences.

- Junco's independent 225-reading Chromium trial: 31 mended, 0 LOST, 11
  wrong on both baseline and candidate. Eight of those are a child-realm
  declaration read after its frame is removed. A smaller independent page,
  `WATCH_SANDBOX=$PWD TRY_LOT=$PWD/build/litebird bash tools/watch/try.sh
  tests/dom/1111-child-realm`, gives 31 readings, 5 mended, 0 LOST, 6 wrong
  on both. jsdom agrees on 25/31 candidate readings.

## Still open

The original task remains open for declarations created in a frame's own
realm, which retain stale values after removal instead of becoming empty; their
methods also stop working. See the [task](../tasks/a-document-without-a-window-has-computed-styles.md).
The removed frame's retained document and element also lose their accessors
([task](../tasks/1111-a-removed-frames-document-loses-its-accessors.md));
a connected computed declaration's `cssText` is serialized instead of empty
([task](../tasks/1111-computed-style-csstext-is-not-empty.md)). These are
pre-existing differences, not regressions from this phase.
