# Finding 1450: BigInt word-aligned conversions, `ToBigInt`/`[[Construct]]`, property keys, and brace/paren division context

**Date:** 2026-12-05
**Phase:** [`1450`](../phases/1450-bigint-exactness-and-division-context.md)

Five separate bugs caused conformance failures across BigInt numeric conversions,
two's-complement bitwise operations, `BigInt` constructor/builtin coercion,
BigInt literal property names, and `/` disambiguation after braces and
parentheses.

## Measurements against Node v22.22.3 and test262

Cross-checks against **Node v22.22.3** (55 differential probes, **0 diffs**)
and `tc39/test262` (`2e58f87d8350`) isolated each mechanism:

1. **Word-aligned `bigint_from_exact_double` truncation (`src/js/BigInt.cpp`)**:
   When `shift = exponent - 53` was a non-negative multiple of `32` (such as
   `Number.MAX_SAFE_INTEGER`, `exponent = 53`, `shift = 0`, or `2 ** 85`,
   `shift = 32`), `bigint_from_exact_double` skipped the `if (off != 0)` branch
   and dropped bits `32..52` of the 53-bit significand (`BigInt(9007199254740991)`
   became `4294967295n`). Writing `static_cast<uint32_t>(mantissa >> 32)` into
   `out.limbs[base + 1]` when `off == 0` preserves all 53 bits and also fixes
   `bigint_compare_double` comparisons around `Number.MAX_SAFE_INTEGER`.
2. **Negative two's-complement carry truncation (`src/js/BigInt.cpp`)**:
   `to_twos` computes `(n + 1)`-limb two's-complement buffers (`0..n`), but
   `from_twos` inspected only `twos[0..n-1]`, dropping bit `32 * n` when a
   two's-complement carry crossed the top word (e.g. `0xffffffffn ^ -1n`
   truncated `-0x100000000n` to `0n`). Reading all `n + 1` limbs in `from_twos`
   preserves negative powers of two at word boundaries.
3. **`BigInt` `[[Construct]]` and `ToBigInt` (`src/js/BuiltinsBigInt.cpp`)**:
   `BuiltinsBigInt.cpp` marked `BigInt` as `mark_not_constructor()` and routed
   both `BigInt(v)` and `BigInt.asIntN`/`asUintN` through one helper that
   accepted `Number` values. Per ECMA-262 §21.2.1.1 and §7.1.13:
   - `BigInt` must expose `[[Construct]]` (`isConstructor(BigInt) === true`,
     allowing `Reflect.construct(..., [], BigInt)` and `class C extends BigInt`)
     while throwing `TypeError` via `JsValue::current_is_construct()` before
     evaluating `ToPrimitive` on `new BigInt(...)` (matching `Symbol`).
   - `BigInt.asIntN` and `BigInt.asUintN` call `ToBigInt` (not `BigInt()`),
     which rejects `Number` primitives and `Number`-boxed/coerced objects with
     `TypeError`.
4. **BigInt `LiteralPropertyName` precision (`src/js/JsParser.cpp`)**:
   `parse_property_name` formatted `JsTokenType::Number` tokens through
   `js_number_to_string(tok.number_value)`, rounding `999999999999999999n` in
   `{ 999999999999999999n: true }` to `"1000000000000000000"`. Handling
   `tok.is_bigint` via `bigint_from_string(..., true)` and
   `bigint_to_string(..., 10)` preserves exact decimal property keys across
   object literals, destructuring patterns, and class fields/methods.
5. **Brace and parenthesis `/` disambiguation (`src/js/JsLexer.cpp`)**:
   `JsLexer::regex_allowed()` unconditionally returned `true` after `}` and
   `false` after `)`. Tracking a scope stack (`Root`, `Paren`, `Bracket`,
   `Brace` roles `Block`/`ObjectExpr`/`FunctionExpr`/`ClassExpr`/`ClassDecl`,
   `TemplateExpr`, plus ASI, ternary `?:`, member `.keyword`, class field
   initializers, and `in_generator` for `yield`) distinguishes division after
   expression-ending braces (`{ ... } / 2`, `function() {} / 2`,
   `class {} / 2`) from RegExp literals after statement blocks/declarations and
   statement headers (`if (c) /re/`, `while (c) {} /re/`, `for (...) /re/`,
   `with (o) /re/`, `function f() {} /re/`, `class C {} /re/`).
