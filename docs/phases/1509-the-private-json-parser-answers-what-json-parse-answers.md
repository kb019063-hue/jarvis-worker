# Phase 1509: The private JSON parser answers what `JSON.parse` answers

Roadmap Wave 3 row 23 (*Fetch/XHR/WebSocket policy*), the parser
[finding 1488](../findings/1488-a-json-escape-above-u007f-is-the-character-it-names.md)
named as its open line —
[finding 1509](../findings/1509-the-parser-had-a-language-of-its-own.md). Phase
[1488](1488-a-json-escape-above-u007f-is-the-character-it-names.md) gave the
`\u` escape its code point; this phase gives the rest of the grammar its rules.

## What was wrong

The engine has two JSON readers: the language's `JSON.parse`, and a private
parser in `src/js/Json.cpp` that `fetch().json()`, a `type: "json"` module and an
import map all use. The private one had a language of its own, and it was
lenient in seven places and strict in one:

```cpp
while (std::isdigit(...)) advance();          // 01 is a number, and so is 1e
if (peek() == 'e') { ... }                    // ... with no digits after it
default: s += esc; break;                     // "\q" is "q"
s += c;                                       // a raw newline is a character
JsValue res = parse_value(); return res;      // 1 2 is 1
obj.set_property(key, val);                   // __proto__ is the prototype
std::stod(num_str);                           // 1e400 throws instead of Infinity
```

## The grammar, and the numbers

Each rule is the spec's, not an invention:

- **Numbers** — `-?(0|[1-9][0-9]*)(\.[0-9]+)?([eE][+-]?[0-9]+)?`. A leading
  zero, a point with no digit after it, and an exponent with no digit are
  refused; the value comes from `strtod`, which answers the infinity of an
  out-of-range exponent rather than failing (`1e400` is `Infinity`, which
  `JSON.stringify` then writes as `null`).
- **Strings** — an escape must be one the grammar names (`\" \\ \/ \b \f \n \r
  \t \uXXXX`), and a raw control character below U+0020 is refused.
- **The whole input** — the value is parsed, whitespace skipped, and the input
  must be at its end: `1 2`, `[1]x` and `{"a":1}x` are not JSON.
- **Members** — `define_property(..., PropertyMap::Default)`, which is what the
  language parser does: `__proto__` becomes an own key and the object's
  prototype is left alone. A duplicate key takes the last value, and an escaped
  duplicate (`{"a":1,"\u0061":2}`) is the same key.

## Measured

Chromium 158.0.8127.0, 27 December 2026. Thirty-four texts, each served as
`application/json` and read with `fetch().json()`, against `JSON.parse` of the
same text in the same build:

`1e400` and `-1e400` → `null` (the infinity) · `{"__proto__":1}` and
`{"__proto__":{"x":1}}` → own keys · `01`, `1.`, `1e`, `1e+`, `1.e3`, `+1`,
`"\q"`, a raw newline in a string, `nulll`, `1 2`, `[1]x`, `{"a":1}x`,
`[1,]`, `{"a":1,}`, `"a` → `SyntaxError` · `{"a":1,"a":2}` → `{"a":2}` ·
`{"a":1,"\u0061":2}` → `{"a":2}` · `-0` → `0` · `123456789012345678901234567890`
→ `1.2345678901234568e+29` · `1e-400` → `0` · `5e-324` → `5e-324` · a
1000-deep array → its 2000 characters · `{"b":1,"a":2,"c":3}` → its order ·
`{"":1}` → `{"":1}` · NBSP and a BOM → `SyntaxError` · a lone surrogate →
`"\ud83d"` · `[ ]` → `[]` · `"a\u0000b"` and `"\u001f"` → their escapes.

The hundred-and-three-text battery behind the suite — the thirty-four above plus
sixty-nine on escapes, duplicates, `__proto__` inside an array, object and array
depth to 4000, raw UTF-8 in strings and keys, index-like keys, `5e-324`,
`1.7976931348623157e308`, `1E+3`, `0.0e0` — answers identically three ways: the
private parser, the engine's `JSON.parse`, and Chromium's `JSON.parse`.

## Still open

- Two JSON readers remain, and nothing makes a third one impossible: `Json.cpp`
  and `BuiltinsJson.cpp` implement the same grammar twice.
- Depth is the engine's stack, not the grammar's: `JSON.parse` takes 20,000
  nested arrays and refuses 30,000 with a `RangeError`; `fetch().json()` refuses
  20,000 with a `SyntaxError`, because the `Body` path turns any C++ exception
  into one; Chromium 158 takes 60,000. Whoever gives the engine a parse that is
  not one C++ frame per level closes all three.
- The reviver (`JSON.parse(text, reviver)`) is the language parser's alone: the
  `Body` mixin has no reviver to run, and none of this phase's texts use one.
