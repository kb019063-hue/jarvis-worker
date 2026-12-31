# Phase 1573: `JSON.parse` walks a million levels of nesting

Roadmap Wave 3 row 23 (*Fetch/XHR/WebSocket policy*) — the line
[phase 1509](1509-the-private-json-parser-answers-what-json-parse-answers.md)
recorded as still open:
[finding 1573](../findings/1573-both-json-readers-walked-the-native-stack.md).
Phase 1509 gave the private JSON parser the grammar's rules; this phase gives
both readers the depth the browser takes.

## What was wrong

The engine has two JSON readers — the language's `JSON.parse` in
`src/js/BuiltinsJson.cpp` and a private one in `src/js/Json.cpp` that
`fetch().json()`, a `type: "json"` module and an import map use — and both
descended one C++ frame per level:

```cpp
JsValue parse_value() {                       // one frame per `[`, `{`
    if (stack_is_exhausted()) js_throw_range_error("JSON is nested too deeply");
```

A JSON document nests as deeply as its text is long, and the browser takes a
million levels — Chromium 158.0.8127.0 parses `[`×1,000,000 + `]`×1,000,000 in
**145 ms**. This engine refused at **30,000** with a `RangeError`, and
`fetch().json()` at **20,000** with a `SyntaxError` — a refusal of documents the
web delivers.

## The mend, and the shapes it keeps

Both readers now keep the containers under construction in a `Frame` vector and
run one loop — the state a recursive descent keeps in the native stack, held in
the heap instead:

```cpp
struct Frame { JsValue holder; char kind; std::string key; bool has_key; };
std::vector<Frame> stack;
```

Everything the descent decided on the way down is now decided by the loop:

- **A value in place** goes into the innermost frame's array (`push_back`) or
  object (`define_property`, so `__proto__` is still an ordinary own key), or
  out as the root; a comma resets an object's pending key.
- **A closing bracket ends every container that ends there** — `[[[]]]` ends
  three — and each finished container is a value for its parent, so
  `[[[1]],[]]` needs no special case.
- **`[]` and `{}` are complete values at once**, so an empty container is
  attached rather than pushed and immediately popped.
- **The source spans the reviver reads** are recorded when each value is
  attached, keyed by holder and key as before: a primitive keeps its text, a
  container has none, and a duplicate key's last span wins.
- **One value and nothing after it**: `1 2`, `[1]x` and `nulll` are refused
  (the loop has to keep the check the descent ended with — the first cut of
  this mend lost it, and the suite says so).
- **The reviver walk is still recursive**, and both engines refuse it at the
  same few thousand levels: 2,000 taken, 5,000 refused with a `RangeError`
  (Chromium the same). What changed is that the *parse* underneath it no longer
  fails first.

## Measured

Chromium 158.0.8127.0, 28 December 2026: eighteen calls, the browser's answers
the suite's expected lines.

`JSON.parse` of 30,000, 200,000 and **1,000,000** nested arrays → an array whose
depth is that number (engine 1,947 ms at a million; the browser 145 ms) ·
300,000 nested objects → the object · a reviver at 2,000 → taken, at 30,000 →
`RangeError` · `{"a":1,"a":22}` → `{"a":22}` · `{"__proto__":1}` → an own key,
the prototype untouched · `{}` and `[]` → themselves · the reviver's `source`
at the root (`undefined`), at `"a"` (`"1"`) and at `"x"` (`undefined`) ·
`''`, `[1,2`, `{"a" 1}`, `[1,]`, `{"a":1,}`, `nulll`, `1 2` → `SyntaxError`.

The private reader through `new Response(...).json()`: a million levels → taken
(it refused at 20,000 with a `SyntaxError` before), and `[1,2` → `SyntaxError`
still. The browser's own reader is the same parser as its `JSON.parse`, so the
eighteen lines are the reference for both; the response line is the engine's
own and is asserted beside them.

The suite was run against the base build first: it failed on the four depth
lines (`arr30000: throw RangeError not ok 30000`, and the three beside it), then
passed on the mended build.

## Still open

**`JSON.stringify` is the same problem in the other direction, and it is not
mended here.** A hundred-thousand-level array is written by Chromium 158 as
200,000 characters, and at a million as 2,000,000; this engine refuses at
100,000 with `RangeError` (`["Value is nested too deeply to serialise"]`, the
check `JsonWriter` and `Json::stringify` make on the way down). The writer's
walk carries the replacer, `toJSON`, indentation and `JSON.rawJSON` with it, so
it is a phase of its own — measured here so that it can be.
