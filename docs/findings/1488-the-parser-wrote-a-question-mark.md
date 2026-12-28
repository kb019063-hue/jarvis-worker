# Finding 1488 — the parser wrote a question mark

- **Phase:** [1488 — a JSON escape above U+007F is the character it names](../phases/1488-a-json-escape-above-u007f-is-the-character-it-names.md)
- **Suite:** `tests/suites/1488-a-json-escape-above-u007f-is-the-character-it-names.cpp`
- **Roadmap:** Wave 3 row 23, *Fetch/XHR/WebSocket policy*
- **Date:** 2026-12-27

## What a page saw

```js
// esc.json is {"s":"a\u200bb c\u00e9 d"}
await (await fetch('esc.json')).json();   // s: a?b c? d      Chromium: a\u200bb c\u00e9 d
JSON.parse(await (await fetch('esc.json')).text());  // right, on the same bytes
```

The engine has two JSON readers. `JSON.parse` is the language's own, in
`src/js/BuiltinsJson.cpp`; the other is a small private parser in
`src/js/Json.cpp` that `fetch().json()`, a `type: "json"` module and an import
map all use. The private one decoded an escape like this:

```cpp
int code = std::stoi(hex_str, nullptr, 16);
if (code < 128) s += static_cast<char>(code);
else s += '?';                       // every code point above U+007F
```

So `\u200b` became `?`, `\u00e9` became `?`, and a surrogate pair
`\ud83d\ude00` became `??` instead of one `U+1F600`.

## Why it mattered more than it looked

A `?` in a URL opens a query, so the host is cut at the first one. In the
`url/` corpus that made the engine look as though it had no IDNA at all:

```
same assertions, same file, two decodes:
  res.json()                    1,980 pass / 695 fail
  res.text() then JSON.parse    2,582 pass /  93 fail
```

Some 600 of those failures were this defect, not engine work; `url-origin` read
`http://goo` for a host with zero-width characters in it, and
`IdnaTestV2-removed` reported one duplicate test name because two distinct
inputs arrived identical.

## What it fixed, and what it did not

`read_hex4` reads the four digits, a high surrogate is joined to the low one
written after it, and `js_append_code_point` writes UTF-8 — the same three steps
`JSON.parse` takes, so the two readers cannot drift apart again. A lone
surrogate stays the code point it names, as it does in a JS string.

Twenty escapes on one page — `\u0041`, `\u007f`, `\u0080`, `\u00e9`, `\u0416`,
`\u07ff`, `\u0800`, `\u200b`, `\u4e2d`, `\ufffd`, `\uffff`, a pair, a lone high,
a lone low, a high followed by `\u0041`, a reversed pair, `\u0000`, `\u001f`,
the seven two-character escapes, and `a\u200bb` — now answer the same code
points three ways: the engine's `fetch().json()`, the engine's `JSON.parse` of
the same text, and Chromium 158.0.8127.0's `JSON.parse`.

It does not touch `Request`/`Response` bodies that are not JSON, and it does not
make `.json()` stop being the private parser: the two readers are still two
readers, and the phase's *Still open* says so.
