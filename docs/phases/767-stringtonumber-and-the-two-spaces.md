# `StringToNumber` and the two spaces it did not know

**Phase 767, finding 767.** ECMA-262 §12.2 defines `WhiteSpace` as TAB, VT,
FF, SP, NBSP, ZWNBSP, and `<USP>` — "any other Unicode `Space_Separator` code
point". `Space_Separator` is Unicode's `Zs` category, which is U+0020, U+00A0,
**U+1680 OGHAM SPACE MARK**, U+2000–U+200A, U+202F, **U+205F MEDIUM
MATHEMATICAL SPACE** and U+3000. §7.1.4.1 `StringToNumber` trims the whole run
of them before it reads a numeral.

The engine writes that table four times. Three copies were right:

| where | form | U+1680 | U+205F |
| :--- | :--- | :---: | :---: |
| `src/js/JsLexer.cpp` `is_unicode_whitespace` | code point | ✓ | ✓ |
| `src/js/BuiltinsString.cpp` `is_space_unit` (UTF-16, `trim`) | switch | ✓ | ✓ |
| `src/js/BuiltinsNumber.cpp` literal reader | byte prefix, spelled out | ✓ | ✓ |
| `src/js/JsOps.cpp` `is_js_space` | byte prefix | ✗ | ✗ |

The fourth is the one every `ToNumber` on a string goes through, and it
covered every code point that shares a prefix with U+2000's block — three
bytes beginning `E2 80` — and neither character whose third byte is not `0x80`
or `0x81`. A string made only of one of them became `NaN`:

```
Number("\u1680")        // Node 0,     engine NaN
Number("12\u205F")      // Node 12,    engine NaN
+("\u205F")             // Node 0,     engine NaN
"\u205F" < 1            // Node true,  engine false
```

The last two matter more than a `Number()` call: `js_string_to_number` is
what `+x`, the abstract relational comparison, `==`, `sort`'s default
comparator and every other implicit numeric conversion of a string go
through. A page that had copied a figure out of a document with a thin space
in it — U+205F is what word processors emit for one — got `NaN` here and
`12` in every browser.

## The fix

`is_js_space` gains the two sequences, and the block is rewritten so the
decoded bytes are named once instead of being tested in the condition:

```cpp
if (c == 0xE2 && i + 2 < s.size()) {
    const unsigned char b1 = static_cast<unsigned char>(s[i + 1]);
    const unsigned char b2 = static_cast<unsigned char>(s[i + 2]);
    if (b1 == 0x80 && ((b2 >= 0x80 && b2 <= 0x8A) || b2 == 0xA8 || b2 == 0xA9 || b2 == 0xAF)) { width = 3; return true; }
    if (b1 == 0x81 && b2 == 0x9F) { width = 3; return true; }   // U+205F
}
if (c == 0xE1 && ... 0x9A ... 0x80) { width = 3; return true; }  // U+1680
if (c == 0xE3 && ... 0x80 ... 0x80) { width = 3; return true; }  // U+3000
```

The comment above it names the other three copies and says why this one went
stale, so the next person to add a `Zs` code point knows there are four places
and which are already right.

## How it was verified

```
python3 tools/conformance/run_test262.py --suite build/test262/t262 built-ins/Number
  litebird   337 pass (99.1%)        # 334 of 340 before; the three left need BigInt/$262
python3 tools/conformance/run_js_conformance.py
  JS conformance, full corpus: 1154/1158 (99.7%)   # unchanged
python3 tools/conformance/run_dom_conformance.py
  DOM conformance, full corpus: 678/678 (100.0%)   # unchanged
python3 tools/conformance/run_test262.py --suite build/test262/t262 built-ins language annexB
  litebird   37833 pass (78.9%)      # 37,830 on main's tree; the three cases above
make test
  All 774 engine test suites passed successfully!
```

`tests/suites/767-stringtonumber-trims-every-whitespace.cpp` runs the whole
table — all 21 `WhiteSpace` code points, alone and on either side of a
numeral — and the five statements of the standard that must not move:
`Number("")` is 0, a sign still parses, `0x`/`0o`/`0b` still work,
`Number("+")` is `NaN`, and the operators (`<`, `==`, `sort`) convert the same
way. Every expectation was produced in Node v22.22.3 first; one of them was
wrong on the first try — `Number("\u1680-\u205F1\u1680")` is `NaN` and not
`-1`, because WhiteSpace between a sign and its digits is not allowed — and
the engine was already right about it.

## What is still open

`built-ins/Number` is 337 of 340. The three that remain need `BigInt`
(`bigint-conversion.js`, `toFixed-tonumber-throws-typeerror-bigint.js`) and
`$262` (`proto-from-ctor-realm.js`), so this row has nothing left that a fix
can reach.

The four copies of the table are the finding. `BuiltinsRegExp.cpp` has a
fifth, for `\s`, built from the same `Zs` set and correct today; nothing ties
the five together, and the next Unicode `Zs` addition — there has not been one
since Unicode 3.0 — would have to be made in all of them. A shared
`js_is_whitespace(uint32_t)` in one header is the honest fix for that, and it
is not done here because it means touching the lexer, which #747 holds.
