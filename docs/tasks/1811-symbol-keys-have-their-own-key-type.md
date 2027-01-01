# Symbol keys have their own key type

**A string that begins `@@` is a symbol key** (this is the row's open item; see
`docs/tasks/what-an-iterator-still-is-not.md`, which it supersedes for the
symbol-key representation). Property keys are `std::string` everywhere, and a
symbol becomes a key as `"@@sym:N"` (`js_new_symbol`, `src/js/JsOps.cpp`), and
the well-known symbols are fixed strings (`"@@iterator"`, `"Symbol.iterator"`).
So a JS string that begins `@@` reaches a symbol.

Measured against Node 22.22.3 (`node` and the engine run the same script):

| Expression | Node | Engine |
| :--- | :--- | :--- |
| `'@@iterator' in []` | `false` | `true` |
| `'Symbol.iterator' in []` | `false` | `true` |
| `'@@sym:1' in {[Symbol('a')]: 7}` | `false` | `true` |

A boundary escape would not be enough: internal code passes user-derived names
(DOM attributes, JSON keys, `Reflect` arguments) into the same maps, so the key
must carry its kind.

## Plan

Design: `PropertyKey { std::string text; uint32_t symbol_id; }`, where
`symbol_id == 0` is a string key. Implicit construction from a string keeps the
string call sites compiling; a symbol key comes only from an explicit
`PropertyKey::symbol(id)`. Equality and hashing use both fields.

1. Introduce `PropertyKey`; `PropertyMap` keyed by it; no behaviour change.
2. Symbols become `symbol(id)` keys (`js_new_symbol`, `js_symbol_for_key`,
   `js_symbol_from_key`).
3. Well-known symbols become ids; the 115 `"@@…"` literals in 31 files and
   `kIteratorKey` / `kAsyncIteratorKey` go.
4. Enumeration (`Object.keys`, `getOwnPropertyNames`, `Reflect.ownKeys`,
   `for-in`, JSON, `structuredClone`, `Object.assign`, spread) reads the symbol
   flag; the `"@@"` prefix tests (for example `src/js/JsValue.cpp`) go.
5. A suite holds the three Node cases above and the enumeration order: string
   keys, then symbol keys in creation order.

Each phase is its own pull request with its own suite.
