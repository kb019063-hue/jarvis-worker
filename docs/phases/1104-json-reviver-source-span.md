# Phase 1104: a reviver's source is a span into the parse

With a callable reviver, `JSON.parse` gives every primitive a context Record
whose `source` field is the text the value was written as (ECMA-262 §25.5.1).
`JsonParser::parse_value` recorded that text by copying a substring into a
`std::string` — one string per primitive, whether or not the reviver ever
read the field. A reviver that ignores its third argument, the common
`(key, value) => value`, paid for every copy.

`ParsedSource::text` is now a `std::string_view` into `JsonParser::m_text`,
the `std::string` that `JSON.parse` built from its argument. The string is
built once, in `internalize`, by `JsValue::make_string` — which already takes
a `std::string_view` — and only for a value whose `source` is read. The root's
record is copied into the map as `sources[SourceKey{id, ""}]` and points at
the same buffer.

Lifetime is not a question: `m_text` refers to the argument's `text`, a local
of `JSON.parse` that outlives the whole call; `take_sources()` moves the map
out of the parser before the walk, and `internalize` runs inside the same
call. `parse()` copies `last_source` into `m_root_source` before `skip_space`
advances the cursor; both point into the same string.

## What was measured

The comparison is between `main` and this branch, built with the same flags
(`g++ -std=c++20 -O2 -Wall -Wextra -Iinclude`) and run alternately on one
machine, five alternating runs (base, branch, base, branch, …), with a
reviver that ignores its third argument: `JSON.parse(text, (key, value) => value)`
over a 50,000-element array of 44-character strings. Peak RSS is the child's
`ru_maxrss`; wall time is the parent's.

| | wall (median) | peak RSS (median) |
| :--- | ---: | ---: |
| `main` | 0.377 s | 66.4 MB |
| this branch | 0.367 s | 62.6 MB |

The saving is the 50,000 copies the reviver never read; the map's nodes also
shrink, because a `std::string` (32 bytes) becomes a `std::string_view` (16).
Wall time is within run-to-run noise: this is a memory change, not a claimed
speed-up. A reviver that reads `source` for every value still materialises one
string per value, just later; that case is not improved.

On the same machine, a 100,000-element array of numbers with a reviver that
ignores `source` measured 75.4–75.8 MB on `main` and 74.0–74.2 MB here: the
strings are short, so only the map's node size changes.

## Verification

- `tests/suites/1104-json-reviver-source-is-the-values-own-span.cpp`: 16
  assertions over numbers (`1.0`, `-0.0`, `1E+2`, `1e1000`), strings (escapes,
  quotes, `\/`), literals, the trimmed root, a container with no `source`,
  nested primitives, duplicate keys and a forward replacement.
- `make test`: 998/998 engine suites pass, including the existing
  `405-json-reviver-source`, `471-json-reviver-duplicate-key`, `541-…`,
  `600-…`, `607-…`, `610-…` and `617-…` suites.
- The suite passes on the old implementation too, by construction: it asserts
  the same texts the earlier suites already asserted, so it guards the result
  of this change rather than its mechanism.

**Still open:** a reviver that reads `source` for every value still pays one
copy per value; that is inherent to handing the reviver a JavaScript string,
not a defect.
