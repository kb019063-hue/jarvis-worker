# Phase 1056 — computed string runs around URL tokens

Chromium 158 combines adjacent strings and supported `attr()` runs even when
plain `url()` tokens separate them. The computed reader now handles complete
lists of those tokens alongside counters and quote keywords, without changing
the declaration. Each URL is parsed only as its own token: text such as
`"url(a.png)"` is never treated as a URL. Empty URLs and fragments stay as
written; simple absolute URLs are normalized. Unsupported escaped, non-ASCII
or whitespace-bearing URL tokens, slash alternatives and unknown functions
make the whole reader decline instead of rewriting a partial expression.

Relative URLs are intentionally **not** resolved here. Chromium binds their
base when the declaration is parsed, which may precede a subsequent `<base>`
change; the computed reader has only the current base and cannot reconstruct
that provenance. This also matters for declarations in a stylesheet or a
`style` attribute parsed before a base exists. Resolving against the current
base looked attractive on a static page but regressed a no-base and mutation
probe. Correct relative URL resolution requires retaining declaration source
and parse-time base; it remains open.

## Verification

* `make -j2 suite SUITE=tests/suites/1056-computed-content-url.cpp`: one suite
  covers URL boundaries, string and attr runs, counters, fragments, empty and
  absolute URLs, literal URL text, pseudo-elements, base and attribute mutation
  and declaration preservation.
* With baseline main saved as `/tmp/1056-watch/pm/litebird`, run for each page
  `WATCH_STATE=/tmp/1056-watch WATCH_SANDBOX=$PWD TRY_LOT=$PWD/build/litebird bash tools/watch/try.sh tests/computed/1056-content-matrix`.
  Chromium 158: matrix 891 lines, 588 to 423 differences, 165 mended and zero
  lost; URL probe 66, 39 to 36, 3 mended, zero lost; controls 81, 35 to 32,
  3 mended, zero lost; base mutation 15, 15 to 15, zero lost. The no-base
  static-declaration probe has 4 lines, zero differences before and after.
  The URL edge probe asks 90 lines: 41 to 34, seven mended and none lost.
  Previous 1045 mixed matrix/controls and 1040/1036 matrices show zero lost
  across 1,473 answers.
* `python3 tools/conformance/compare_with_jsdom.py tests/computed/1056-content-matrix.html tests/computed/1056-content-matrix.js`:
  jsdom 31 agrees on 372/891 answers; it differs on pseudo-element support
  and string grouping, so Chromium is the reference for this slice.

## Still open

Parse-time base provenance and relative URLs; CSS escapes, non-ASCII and spaces
in URLs; slash alternatives and their computed text; non-URL images, typed or
non-string attr fallbacks, counter argument serialization and escaped names;
invalid declaration rejection and actual image/counter painting. Declaration
grammar is separately claimed by #922.

Full local verification also passed: focused ASan/UBSan, 973 engine suites,
114 cross-origin checks, the HTML/JS/DOM/URL/XML conformance targets, WPT
(9,570/9,824, zero unlisted failures), tree and XML differential checks,
fuzzing, and all six CSSOM differential targets. The documented existing
CSSOM ledgers remain exact.
