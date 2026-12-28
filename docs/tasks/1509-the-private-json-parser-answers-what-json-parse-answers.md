# The private JSON parser answers what `JSON.parse` answers

**The private JSON parser answers what `JSON.parse` answers**: the parser behind
`fetch().json()`, a `type: "json"` module and an import map takes numbers by the
grammar (`01`, `1.`, `1e` refused; `1e400` the infinity, not a refusal), refuses
an escape the grammar does not name and a raw control character in a string,
refuses content after the value (`1 2`, `[1]x`), and defines `__proto__` as an
own key — **Phase 1509**
([phase](../phases/1509-the-private-json-parser-answers-what-json-parse-answers.md),
[finding](../findings/1509-the-parser-had-a-language-of-its-own.md)).

Still open beneath it: the engine keeps two JSON readers, and the depth at which
either refuses is the engine's stack (`JSON.parse` 30,000 with a `RangeError`,
`fetch().json()` 20,000 with a `SyntaxError`, Chromium 60,000).
