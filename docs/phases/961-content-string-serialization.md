# Phase 961 — string-only `content` values serialize as CSS strings

Phase 847 found that declaration strings kept the author's quotes and escapes.
Chromium 158 and jsdom 31 both write `content: 'x'` as `content: "x"`, decode
`"\22 x"` to `"\"x"`, and close an EOF-terminated string. This engine
kept the original bytes.

## Measurement and change

The independent page `tests/computed/961-content-strings.{html,js}` asks 165
lines of inline `content` through an attribute, `setProperty`, and `cssText`,
with both quote styles, escaped quotes and backslashes, hex and non-hex
escapes, invalid code points, line continuations, controls, and unchanged
non-string values. Chromium and jsdom agreed on all 165. On starting main 45
matched; with this change all 165 match. The Chromium comparison with
`tools/watch/try.sh` found 120 lines mended and **zero lost**.

The declaration block normalizer now recognizes the conservative subset of a
`content` value made wholly of string tokens. It decodes CSS escapes and
writes double-quoted CSSOM strings, escaping quotes, backslashes and control
characters. It also handles a string closed by EOF and adjacent strings. It
leaves custom properties, `var()`, URLs, mixed token sequences and other
properties on their existing paths, and does not change layout or painting.
Unescaped newlines are not repaired by this pass. Trailing whitespace in an
EOF-closed string is already trimmed by the declaration path; it remains open.
This is not a complete CSS Syntax tokenizer or `content` grammar.

## Verification

* `make suite SUITE=tests/suites/961-content-strings.cpp` passes; it exercises
  attribute and `setProperty` paths, escapes, controls, EOF, multiple strings,
  custom properties and a stylesheet rule.
* `make diff-declarations`: 200 cases, 5,937 graded, 188 excluded, 0 unanswered
  or refusals; disagreements 239 → 110, exactly 129 healed and none new.
  `make diff-declarations-mutation` is its control.
* `python3 tools/conformance/compare_with_jsdom.py tests/computed/961-content-strings.html tests/computed/961-content-strings.js`:
  165/165, from 45/165 before the change. Chromium's independent trial is
  `WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/watch TRY_LOT=$PWD/build/litebird bash tools/watch/try.sh tests/computed/961-content-strings`,
  with a freshly built main binary at `/tmp/watch/pm/litebird`.
