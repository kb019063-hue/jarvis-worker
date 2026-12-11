# Phase 1045 — computed content strings around counters and quotes

Phases 1036 and 1040 compute values made entirely of strings and plain
`attr()` tokens, but `content: "a" "b" counter(n)` still read as two strings.
Chromium 158 combines adjacent string/attribute runs on either side of a
counter or quote token, preserving the intervening token. Declared CSSOM is
not the same question and remains as it was.

The computed reader now recognizes a bounded complete sequence of strings,
plain supported `attr()` functions, `counter()` / `counters()` functions,
and the four quote keywords. Each consecutive string/attribute run uses the
existing string computation and serialization; counters and quotes stay
separate. The tokenizer respects parentheses inside quoted function arguments
and nested counter-style functions. Unsupported tokens make the entire reader
decline the value rather than rewrite a partial value; nesting is bounded.

## Verification

* `make -j2 suite SUITE=tests/suites/1045-computed-content-mixed.cpp`:
  one suite passes for adjacent strings, counter and quote boundaries,
  `counters()` string arguments, escaping, attr fallback, pseudo-elements,
  declared-value preservation and attribute mutation.
* With the main binary at `$WATCH_STATE/pm/litebird`, run
  `WATCH_STATE=/tmp/1045-watch WATCH_SANDBOX=$PWD TRY_LOT=$PWD/build/litebird bash tools/watch/try.sh tests/computed/1045-content-matrix`:
  Chromium 158 disagreements on 729 lines go from 459 to 27, 432 mended,
  none lost. `1045-content-mixed` asks 84 lines: 42 to 21, 21 mended, none
  lost. `1045-content-controls` asks 84: 30 to 21, 9 mended, none lost.
  The earlier `1040-content-combinations` asks 324: 80 to 62, 18 mended,
  none lost; `1036-content-matrix` remains 0 to 0.
* `python3 tools/conformance/compare_with_jsdom.py tests/computed/1045-content-matrix.html tests/computed/1045-content-matrix.js`:
  jsdom 31 agrees on 378/729 before and 324/729 after. It retains adjacent
  string tokens where Chromium combines them; jsdom also has no computed
  pseudo-element support. The browser trial is the reference for this slice.

## Still open

Counter argument and declaration serialization, URL and alternative-text
lists, typed/non-string fallback `attr()`, escaped identifiers, the actual
rendering/sizing of counter content, and invalid declarations remain open.
The declaration grammar belongs to the separate #922 work.
