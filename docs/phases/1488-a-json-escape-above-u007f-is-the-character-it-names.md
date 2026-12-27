# Phase 1488: A JSON escape above U+007F is the character it names

Roadmap Wave 3 row 23 (*Fetch/XHR/WebSocket policy*), the `Body` mixin's JSON
side, [finding 1488](../findings/1488-the-parser-wrote-a-question-mark.md).
Phase [173](173-a-request-is-what-the-fetch-constructor-builds.md) gave
`Response` its `text()`/`json()`/`arrayBuffer()`/`bytes()`/`blob()`; this phase
makes the `json()` one read a code point.

## What was wrong

The engine has two JSON readers — the language's `JSON.parse`, and a private
parser in `src/js/Json.cpp` that `fetch().json()`, a `type: "json"` module and
an import map share. The private one turned every escape into a question mark:

```cpp
int code = std::stoi(hex_str, nullptr, 16);
if (code < 128) s += static_cast<char>(code);
else s += '?';
```

On `{"s":"a\u200bb c\u00e9 d"}` the engine answered `a?b c? d` where Chromium
answers `a\u200bb c\u00e9 d`, and `\ud83d\ude00` answered `??` where Chromium
answers one `U+1F600`.

## The code point the escape names

`read_hex4` reads the four digits and throws the string grammar's syntax error
when one is not a digit; a high surrogate is joined to a low one written after
it; `js_append_code_point` writes the result as UTF-8. A lone surrogate stays
the code point it names — three bytes, as a JS string holds it — which is what
`JSON.parse` already did.

The same three steps are what the language's parser takes
(`src/js/BuiltinsJson.cpp`), so the two readers now agree on every escape the
grammar allows, and the window's `fetch().json()` is no longer the odd one out.

## Why it was worth a phase of its own

A `?` in a URL opens a query. Every `url/` row that decoded its test data with
`res.json()` was measuring this defect instead of the engine:

```
same assertions, same file, two decodes:
  res.json()                    1,980 pass / 695 fail
  res.text() then JSON.parse    2,582 pass /  93 fail
```

`url-origin.any.js` read `http://goo` for `http://GOO<200b><2060><feff>goo.com`;
`IdnaTestV2-removed.any.js` reported a duplicate test name because two distinct
inputs arrived identical. Roughly six hundred of those failures were this, and
they are not engine work.

## Measured

Chromium 158.0.8127.0, 27 December 2026, on one JSON document with twenty
escaped keys; the engine's `fetch().json()`, the engine's `JSON.parse` of the
same bytes, and the browser's `JSON.parse` answer the same code points for every
one of them:

`\u0041 → 41` · `\u007f → 7f` · `\u0080 → 80` · `\u00e9 → e9` · `\u0416 → 416` ·
`\u07ff → 7ff` · `\u0800 → 800` · `\u200b → 200b` · `\u4e2d → 4e2d` ·
`\ufffd → fffd` · `\uffff → ffff` · `\ud83d\ude00 → 1f600` · `\ud83d → d83d` ·
`\ude00 → de00` · `\ud83d\u0041 → d83d,41` · `\ude00\ud83d → de00,d83d` ·
`\u0000 → 0` · `\u001f → 1f` · `\"\\\/\b\f\n\r\t → 22,5c,2f,8,c,a,d,9` ·
`a\u200bb → 61,200b,62`.

The suite serves the document from a socket of its own and holds all forty
checks (`json <key>` and `same <key>` for each, the second being `.json()`
against `JSON.parse` of the same text). Against the code before this phase it
fails on the first non-ASCII key — `json c1: 3f not 80`.

## Still open

- Two JSON readers remain: `JSON.parse` and the private parser. They agree on
  every escape now, and nothing makes a third one impossible.
- The rest of the private parser — numbers, duplicate keys, depth, the
  `__proto__` property name — is not this phase's, and has not been held against
  the language parser.
- The `url/` corpus has not been re-run with the fix in it: the ~600 rows it
  owes belong to whoever next runs that family, and `tests/wpt/expected-failures.txt`
  in this checkout carries no `body-json-escape-lossy` row to retire.
