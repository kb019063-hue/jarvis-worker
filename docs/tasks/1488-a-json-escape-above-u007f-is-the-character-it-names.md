# A JSON escape above U+007F is the character it names

**A JSON escape above U+007F is the character it names**: the private parser
behind `fetch().json()`, a `type: "json"` module and an import map reads
`\uXXXX` as a code point, joining a surrogate pair written as two escapes, and
writes it as UTF-8 — where it wrote `?` for everything above U+007F and `??` for
a pair, which in a URL opened a query — **Phase 1488**
([phase](../phases/1488-a-json-escape-above-u007f-is-the-character-it-names.md),
[finding](../findings/1488-the-parser-wrote-a-question-mark.md)).

Still open beneath it: the engine keeps two JSON readers, and the private one's
numbers, duplicate keys and depth have not been held against `JSON.parse`.
