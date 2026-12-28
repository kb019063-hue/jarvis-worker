# Phase 989 — computed legacy WebKit properties

Phase 962 gave four independent legacy properties declaration grammars but
left their computed global values unmapped. Initial and inherited reads could
be empty, and `-webkit-box-orient` retained logical axis keywords.

Computed style now supplies the Chromium initial values: text fill
`currentcolor`, box orient `horizontal`, line clamp `none`, and tap highlight
`rgba(0, 0, 0, 0.18)`. Fill and tap highlight inherit; box orient and line
clamp do not. Currentcolor, including inside a color expression, resolves on
the element being read. `inline-axis` and `block-axis` serialize as
`horizontal` and `vertical` even for vertical writing modes. The authored
inline declaration is unchanged. An inherited property's ancestor `revert`
continues to the next ancestor in the absence of a UA declaration.

## Verification

* `make -j2 suite SUITE=tests/suites/989-computed-webkit-properties.cpp`:
  one suite passes, covering inheritance, CSS-wide keywords, currentcolor,
  color-mix, axis mapping, and declaration preservation.
* `python3 tools/conformance/compare_with_jsdom.py tests/computed/989-legacy-webkit.html tests/computed/989-legacy-webkit.js`
  compares the 186-line shared probe: 127/186 lines matched before, 186/186
  now. `WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/989-watch TRY_LOT=$PWD/build/litebird
  bash tools/watch/try.sh tests/computed/989-legacy-webkit` compares Chromium
  with a fresh main binary at `$WATCH_STATE/pm/litebird`: 59 differences
  before, zero now, zero lost. The two shared properties are text fill and
  box orient.
* The additional Chromium-only inheritance matrix is reproducible with
  `WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/989-watch TRY_LOT=$PWD/build/litebird
  bash tools/watch/try.sh tests/computed/989-webkit-inheritance`: 144 lines,
  140 differences before, zero now, zero lost. Independent exploratory
  browser matrices also improved 102 to 0 of 154, 117 to 0 of 372, and 54 to
  0 of 144 differences, with zero lost in each.
* `make diff-computed diff-style-api diff-declarations diff-values diff-rules
  diff-refusals` retain their ledgers: respectively 13, 7, 7, 602, 0 and 0
  disagreements; no new answers lost.

## Boundaries

jsdom refuses tap highlight and differs from Chromium on line clamp's initial
and other values, so those properties are not in the shared-reference probe;
their computed behavior is checked against Chromium instead. This phase does
not claim layout, painting or full WebKit compatibility. General CSS variables
and cascade-layer behavior remain separate engine-wide work.
