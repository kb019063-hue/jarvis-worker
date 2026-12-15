# Phase 1128: a computed declaration's cssText is empty

Chromium 158 and jsdom 31 return `""` for a computed declaration's
`cssText` even when that declaration exposes resolved values. The engine
instead serialized the computed block, although a disconnected element's
empty block happened to answer `""` already.

The `cssText` getter returns the empty string for a computed `StyleState`;
it does not clear or recompute the block. Inline and stylesheet rule
styles still serialize normally. The computed declaration's properties,
length, live updates and read-only setter behaviour stay as they were.
Receiver validation is still done before the computed check.

## Verification

- Before the fix `make -j2 suite SUITE=tests/suites/1128-computed-csstext.cpp`
  failed on ten computed `cssText` assertions; after, one suite passed.
- `WATCH_SANDBOX=$PWD TRY_LOT=$PWD/build/litebird bash tools/watch/try.sh tests/dom/1128-computed-csstext`
  with the baseline binary at `/tmp/watch/pm/litebird`: 36 Chromium 158
  readings, baseline 12 wrong, candidate 1 wrong, 11 mended and **0 LOST**.
  `python3 tools/conformance/compare_with_jsdom.py tests/dom/1128-computed-csstext.html tests/dom/1128-computed-csstext.js`
  agrees on 35/36 after, up from 24/36.
- The same `try.sh` command with `tests/dom/1128-cssom-neighbours` asks
  24 different readings of pseudo styles, writable inline, style rule,
  font-face and keyframe declarations, borrowed and illegal getters, and
  a declaration from a removed frame through a surviving getter. Chromium:
  6 mended, 0 LOST, 0 still wrong; jsdom agrees on 24/24.
- `make -j2 asan-suite SUITE=tests/suites/1128-computed-csstext.cpp`:
  1 suite passed under address and undefined-behaviour sanitizers.
- `make -j2 all && make -j2 test`: all 1,021 suites and 114 cross-origin
  checks passed. `make conformance`, `js-conformance`, `dom-conformance`,
  `url-conformance`, `xml-conformance`, `wpt`, `diff-trees`, `diff-xml` and
  `fuzz` passed. WPT: 9,570/9,824, zero unlisted failures; the tree and XML
  differentials reported zero new differences.
- `make diff-style-api` and `make diff-computed`: 4,340 and 2,646 graded
  answers respectively, each with 0 disagreements and an exact empty ledger.

## Still open

A declaration created in a frame's own realm loses its *original accessor*
when that realm is destroyed: reading its `cssText` after removing the frame
returns `undefined` instead of `""`. A getter borrowed from the live parent
returns `""` as the browser does. This pre-existing general dead-realm
accessor problem is [a separate task](../tasks/1111-a-removed-frames-document-loses-its-accessors.md).
