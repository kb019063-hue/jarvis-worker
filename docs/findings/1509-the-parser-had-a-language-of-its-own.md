# Finding 1509 — the parser had a language of its own

- **Phase:** [1509 — the private JSON parser answers what `JSON.parse` answers](../phases/1509-the-private-json-parser-answers-what-json-parse-answers.md)
- **Suite:** `tests/suites/1509-a-json-parser-answers-what-json-parse-answers.cpp`
- **Roadmap:** Wave 3 row 23, *Fetch/XHR/WebSocket policy*
- **Date:** 2026-12-27

## What a page saw

```js
await (await fetch('a.json')).json();   // a.json is  01
// Chromium 158: SyntaxError.  The engine, before this phase: 1.
```

Phase [1488](1488-a-json-escape-above-u007f-is-the-character-it-names.md)
mended one rule of the private parser in `src/js/Json.cpp` — the escape — and
named the rest of it as open. There was a great deal of rest. Thirty-four texts
served as `application/json`, read with `fetch().json()`, against `JSON.parse`
of the same text:

| text | `JSON.parse` | the private parser, before |
| :--- | :--- | :--- |
| `01`, `1.`, `1e`, `1e+`, `1.e3` | `SyntaxError` | `1`, `1`, `1`, `1`, … |
| `"\q"` | `SyntaxError` | `"q"` |
| `"a<raw newline>b"` | `SyntaxError` | `"a\nb"` |
| `1 2`, `[1]x`, `{"a":1}x`, `nulll` | `SyntaxError` | `1`, `[1]`, `{"a":1}`, `null` |
| `1e400` | `Infinity` (writes as `null`) | `SyntaxError` |
| `{"__proto__":1}` | own key `__proto__` | `{}`, with the prototype set |

## Why it survived

Every one of those is a *lenient* answer except `1e400`, and lenient answers do
not fail tests: a page that wrote strict JSON never noticed. What noticed was
the `url/` corpus, whose `IdnaTestV2` data is JSON full of escapes — Phase
1488's defect, which looked like a missing IDNA — and the same family's
`failure.html` rows, where a lenient parse turns a refusal into a value.

The `1e400` half is the inverse, and the more surprising one: `std::stod`
throws `out_of_range` on an exponent past `DBL_MAX`, so a number the spec makes
`Infinity` became a syntax error.

## What it fixed, and what it did not

The grammar is now the grammar:

- a number is `-?(0|[1-9][0-9]*)(\.[0-9]+)?([eE][+-]?[0-9]+)?`, and its value
  comes from `strtod`, which puts the infinity of an out-of-range exponent in
  the value and `ERANGE` in `errno`;
- an escape must be one the grammar names, and a raw control character may not
  appear in a string;
- the value must be the whole input (`skip_whitespace()` then end);
- an object member is `define_property(..., PropertyMap::Default)`, so
  `__proto__` is an own key and the prototype is left alone; a duplicate still
  takes the last value, and an escaped duplicate (`{"a":1,"\u0061":2}`) is the
  same key.

Thirty-four texts hold, and so do the hundred and three the battery was run on
(all of `tests/…` battery: numbers, escapes, duplicates, `__proto__`, deep
nesting to 4000, raw UTF-8, BOM and NBSP refusals).

What it did not fix, and the phase's *Still open* names: the engine keeps two
parsers, and the depth at which either refuses is the engine's stack and not
JSON's grammar — `JSON.parse` takes 20,000 nested arrays and refuses 30,000 with
a `RangeError`, `fetch().json()` refuses 20,000 with a `SyntaxError` because the
`Body` path turns any C++ exception into one, and Chromium 158 takes 60,000.
