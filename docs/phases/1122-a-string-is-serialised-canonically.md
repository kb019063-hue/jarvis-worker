# Phase 1122 — a string is serialised canonically, everywhere a string is read

Phase 847 found that declaration strings kept the author's quotes and
escapes; Phase 961 closed that for `content` values made wholly of strings
and left the rest open: mixed `content` values, other property grammars,
URL handling, bad-string/newline recovery, and the trailing whitespace of an
EOF-closed string. This phase closes those rows against Chromium 158, which
is the oracle the task's probes grade.

## Measurement and change

Seven probe pages (`/tmp/watch/probe4`, regenerated from the recorded
ground-truth tables) ask 69 lines of inline declarations through
`d.setAttribute('style', …) -> style.cssText` in Chromium 158, this engine
and main's binary with `tools/watch/try.sh`. On main, 29 lines disagree with
the browser; with this change all 29 are mended and **zero are lost**, and
every page's engine answer is the browser's answer exactly.

The change, one fix per row of task 847:

* **Bad-string recovery** (`parse_declarations`): a raw newline inside an
  open string ends the token; the declaration it is in is invalid, and so is
  every declaration after it — the ones before it survive. A newline between
  declarations is ordinary whitespace.
* **EOF-closed strings** (`trim_declaration_value`): the value is always
  trimmed at the front, and at the back only when it does not end inside an
  open string, so `content: "x ` keeps its trailing space the way both
  references keep it.
* **`quotes`** (`normalize_quotes`): each string token is read whole and
  handed to the same decoder `content` uses, so `"\2018"` answers `"‘"`
  instead of echoing the hex digits with their backslash dropped.
* **`grid-template-areas`** (`grid_parse_areas`): the row string is decoded
  before its cells are validated, so `"a\31 b"` is the row `a1b`.
* **URLs** (`canonicalize_css_value`, `css_decode_escapes_outside_urls`,
  `css_keyword_value_is_valid`): the function's body is scanned
  escape-aware, the declaration-level decode leaves a `url()` body as
  written, and the address is decoded and written inside `url("…")` —
  `url(x\).png)` answers `url("x).png")` on every property, `cursor`
  included.
* **`font-family` and `font`** (`font_family_name`): a string family is the
  name it spells — bare when the name is an identifier (`'Arial'` →
  `Arial`), canonical double-quoted when it is not (`"Times New Roman"`
  stays quoted) — applied both by `normalize_value` and by the `font`
  shorthand expander.

Mixed `content` values, custom properties and `var()` contents were probed
and already keep their source as written; the suite pins that. jsdom
disagrees with Chromium on a quoted family with spaces and on `font`
spacing; where the references disagree nothing is graded, and the suite
holds Chromium's answer.

## Verification

* `tests/suites/1122-a-string-is-serialised-canonically.cpp` passes; every
  expectation in it was first played to Chromium 158 through
  `tools/watch/chrome.sh` (the page's failure list is `none`), and the same
  script through `tools/watch/try.sh` shows main wrong on its line and this
  branch agreeing with the browser.
* `make test`: 1019 suites, all pass; the cross-origin suite's 114 checks
  too.
* `make diff-declarations`: 200 cases, 5,937 graded, 0 disagreements —
  the lane Phase 961 left at 110 is now exact; its mutation control moves
  every case it perturbs.
* `diff-computed`, `diff-style-api`, `diff-rules`: 0 disagreements;
  `diff-selectors`: 0 cascade drift; all three mutation controls report
  what they moved and nothing else.
* `make diff-render BEFORE=<main binary> AFTER=build/litebird`: 78 pages,
  0 differ — layout and painting are untouched.
