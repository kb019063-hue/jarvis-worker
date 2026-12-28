# Phase 1450: BigInt exactness, `ToBigInt`/`[[Construct]]`, property keys, and brace/paren division context

ROADMAP.md Wave 2 row 8;
[task: BigInt exists](../tasks/1292-bigint-exists.md);
[finding 1450](../findings/1450-bigint-conversion-two-complement-and-lexer-division-context.md).

## What was wrong

- `bigint_from_exact_double` in `src/js/BigInt.cpp` dropped bits `32..52`
  whenever `shift % 32 == 0` (`BigInt(Number.MAX_SAFE_INTEGER)` became
  `4294967295n`).
- `from_twos` in `src/js/BigInt.cpp` copied only `n` limbs out of `(n + 1)`-limb
  two's-complement buffers, dropping carries into word `n` on negative results
  such as `0xffffffffn ^ -1n`.
- `src/js/BuiltinsBigInt.cpp` disabled `[[Construct]]` (`mark_not_constructor()`),
  making `isConstructor(BigInt)` `false`, and used one conversion helper that
  accepted `Number` values in `BigInt.asIntN` / `BigInt.asUintN` instead of
  ECMA-262 §7.1.13 `ToBigInt`.
- `JsParser::parse_property_name` (`src/js/JsParser.cpp`) formatted
  `tok.is_bigint` property keys through `tok.number_value` (`double`), losing
  precision on keys like `999999999999999999n`.
- `JsLexer::regex_allowed()` (`src/js/JsLexer.cpp`) looked only at the single
  preceding token, mis-lexing `/` after object/function/class expression braces
  as a RegExp (`{ valueOf() { return 4; } } / 2`) and `/` after `if`/`while`/
  `for`/`with` parentheses as division (`if (true) /a/.test("a")`).

## What changed

- `src/js/BigInt.cpp`:
  - Fixed `bigint_from_exact_double` to write `mantissa >> 32` into
    `out.limbs[base + 1]` when `off == 0`.
  - Fixed `from_twos` to read all `n + 1` limbs (`twos.begin() .. twos.end()`).
- `src/js/BuiltinsBigInt.cpp`:
  - Split `to_bigint(value, allow_number)` so `BigInt(v)` calls it with
    `allow_number = true` while `BigInt.asUintN` and `BigInt.asIntN` enforce
    ECMA-262 §7.1.13 `ToBigInt` (`allow_number = false`, throwing `TypeError`
    on numbers and number-coercing objects).
  - Removed `bigint_ctor.mark_not_constructor()` and added an early
    `JsValue::current_is_construct()` `TypeError("BigInt is not a constructor")`
    guard before `to_bigint` so `isConstructor(BigInt)` is `true` and
    `new BigInt(arg)` throws before `ToPrimitive`.
- `src/js/JsParser.cpp`:
  - Updated `parse_property_name` to parse `tok.is_bigint` keys via
    `bigint_from_string(..., /*allow_separators=*/true)` and
    `bigint_to_string(..., 10)`, preserving exact keys in object literals,
    destructuring patterns, and class bodies.
- `include/litebird/js/JsLexer.hpp` & `src/js/JsLexer.cpp`:
  - Replaced `m_brace_depth` / `m_template_brace_stack` with a scope stack
    (`Root`, `Paren`, `Bracket`, `Brace` roles `Block`/`ObjectExpr`/
    `FunctionExpr`/`ClassExpr`/`ClassDecl`, `TemplateExpr`) tracking statement
    vs expression context, `if`/`while`/`for`/`with`/`switch`/`catch` header
    parens, `function`/`async function`/`class`/arrow bodies, object/class
    property-key vs value/initializer state, ternary `?:` depth, member `.`,
    ASI newlines, and `in_generator` for `yield`.
- `tests/suites/1450-bigint-exactness-and-division-context.cpp`: added unit
  and Node-calibrated differential tests covering all five fixes.

## Verification

- Differential checks against **Node v22.22.3**: **55 / 55** probes match
  (**0 diffs**).
- `tc39/test262` (`2e58f87d8350`):
  - `built-ins/BigInt`: **77 / 77** (up from 73 / 77)
  - `language/expressions/division`: **16 / 16** (up from 12 / 16)
  - `language/expressions/bitwise-xor`: **35 / 35** (up from 34 / 35)
  - `language/expressions/object/literal-property-name-bigint.js`: pass
    (default 21 directories: **15,610 / 15,686**, up from 15,609 / 15,686;
    `annexB`: **1,024 / 1,086**, unchanged)
- `make test`: **1,246 / 1,246** engine suites + **114 / 114** cross-origin checks.
- `make js-conformance`: **1,202 / 1,203** (`bigint.dat` **45 / 45**, everyday **90 / 90**);
  `make dom-conformance`: **678 / 678**; `make url-conformance`: **1,188 / 1,188**;
  `render_check.py`: **94 / 94**; `make test262-runner-self-test`: **14 / 14**.
- `make verify-bytecode`: **1,048 / 1,048** agree (**0 failures**).
- `verify_with_statement.py`: **19 / 19** match Node; `verify_eval_context.py`: **13 / 13** match Node.
- `make -j2 asan-suite SUITE=tests/suites/1450-bigint-exactness-and-division-context.cpp`
  (and `1292-bigint-exists.cpp`): pass under AddressSanitizer + UndefinedBehaviorSanitizer.
