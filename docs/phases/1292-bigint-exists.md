# Phase 1292 — BigInt exists

**Phase 1292** ([task](../tasks/1292-bigint-exists.md), finding
[1292](../findings/1292-the-bigint-ceiling-is-two-to-the-thirty.md))
gives the engine BigInt as ECMAScript describes it: the `n` suffix on a
numeric literal, the `BigInt` function and `BigInt.prototype`, arithmetic,
shift, bitwise and comparison semantics, the conversions that accept a
BigInt and the ones that refuse it, `asIntN`/`asUintN`, wrapper objects,
object keys and Map/Set value equality, and the JSON refusal. test262's own
reading of the suite named BigInt among "whole features the suite tests do
not exist"; this phase makes that sentence false.

## What was wrong

The lexer refused the `n` suffix ("BigInt literals are not supported"),
`BigInt` was not a global, no operator answered a BigInt operand, and the
JSON writer would have serialised one through `toString`. test262
passed 0 of `built-ins/BigInt`.

## Representation

A BigInt value is a `JsType::BigInt` carrying `shared_ptr<const BigIntData>`
— a sign bit and little-endian 32-bit limbs with no trailing zeros —
sharing the payload's copy-on-write discipline with the other primitive
kinds. `kMaxBigIntBits` is the value's ceiling (see below); everything past
it refuses with V8's words, "Maximum BigInt size exceeded", rather than
taking the machine's memory.

## What the oracle said (Node v22.22.3, locked before the code)

- **Parse**: `0x10n`/`0b101n`/`0o17n`/`1_0n` are literals; `08n`, `09n`,
  `018n`, `1.0n`, `1e3n`, `1n2`, `0n8` are SyntaxErrors; `2n**2n**3n` is
  256n; `BigInt("1_0")` is a SyntaxError — underscore separators are
  lexical, only the literal reader gets them; `BigInt()` refuses undefined,
  `BigInt(null)` refuses null, `BigInt(1.5)` refuses with "The number 1.5
  cannot be converted to a BigInt because it is not an integer",
  `BigInt("abc")` is "Cannot convert abc to a BigInt"; objects convert with
  the Number hint (valueOf before toString).
- **Conversions**: `Number(2n**53n+1n)` is 9007199254740992,
  `Number(2n**1024n)` is Infinity; unary `+`, `Math.max(1n, 2)`,
  `Math.pow(2n, 2)` throw "Cannot convert a BigInt value to a number".
- **Operators**: strings come before BigInt in `+` (`'a'+1n` is `"a1"`);
  one BigInt and one not is "Cannot mix BigInt and other types, use
  explicit conversions" (a valueOf that answers a BigInt is converted once,
  then the branch is taken); division truncates toward zero
  (`-7n/2n` is `-3n`), remainder keeps the dividend's sign
  (`7n % -3n` is `1n`); `1n/0n` is RangeError "Division by zero";
  `>>>` is "BigInts have no unsigned right shift, use >> instead".
- **Equality and comparison**: `===` and `Object.is` are by value and
  `Object.is(-0n, 0n)` is **true** — there is no negative zero BigInt;
  `==` converts across Number, string (StringToBigInt: `' 1 '` and `'0x1'`
  are 1n, `'1e0'` is not) and boolean; relational comparison converts both
  to Number when either is not a BigInt and is false for NaN.
- **Surface**: `typeof 1n` is `"bigint"`; the prototype's own keys, in
  V8's order, are `constructor, toLocaleString, toString, valueOf`, all
  `{writable: true, enumerable: false, configurable: true}`, and
  `BigInt.prototype` itself is `{writable: false, enumerable: false,
  configurable: false}`; `toString` refuses a radix outside 2–36 with
  "toString() radix argument must be between 2 and 36" and checks its
  `this` with "BigInt.prototype.toString requires that 'this' be a
  BigInt"; `asUintN`/`asIntN` follow ToIndex (1.5 → 1, undefined/NaN → 0)
  and refuse a negative or unsafe bit count with "Invalid value: not
  (convertible to) a safe integer"; `JSON.stringify(1n)` is
  "Do not know how to serialize a BigInt" — **after** `toJSON` has had its
  turn, so `BigInt.prototype.toJSON` replaces the refusal entirely; a
  wrapper's `[object BigInt]` comes from `@@toStringTag`; `1n in obj` is
  true, an object key spells itself (`o[1n] = 5` is `o["1"]`), Map and Set
  compare BigInt keys by value, and `for...of`/spread refuse with a
  TypeError while `Array.from(1n)` is `[]`.
- **Ceiling**: measured, not remembered — `1n << (2n**30n - 1n)` computes
  (exactly 2³⁰ bits), `1n << 2n**30n` refuses; `asUintN(2**30, -1n)`
  computes, `asUintN(2**31, -1n)` refuses; `2n ** (2n**30n)` refuses on an
  estimate before allocating. An earlier probe that seemed to put the
  ceiling at 2²⁹ was wrong: the RangeError there came from `toString`
  hitting V8's string-length limit, not from the BigInt.

## What changed

- `include/litebird/js/BigInt.hpp`, `src/js/BigInt.cpp` (new): the
  magnitude arithmetic — schoolbook add/sub/mul, Knuth-D division,
  `bigint_to_string`/`bigint_from_string` (radix 2–36, decimal flush by
  exact digit count), bit ops, shifts (a negative count shifts the other
  way over the signed value), `bigint_pow` with a log2 estimate against
  `kMaxBigIntBits`, `bigint_to_double` (exact where the double is, ±Inf
  past it), and the `asIntN`/`asUintN` wraps.
- `src/js/BuiltinsBigInt.cpp` (new): the constructor (Number hint,
  boolean digits, RangeError/SyntaxError/TypeError in the oracle's words,
  `mark_not_constructor`), the prototype methods in the standard's order,
  `asUintN`/`asIntN`.
- `src/js/JsLexer.cpp`, `JsLexer.hpp`, `JsParser.cpp`: the `n` suffix with
  underscores allowed inside the literal only, legacy-octal-with-`n`
  refused, and `bigint_from_string(..., allow_separators)` defaulting to
  false so `BigInt("1_0")` stays a SyntaxError.
- `src/js/JsValue.cpp`, `JsValue.hpp`: the payload, `===`, truthiness,
  `String`, `Number` (exact, ±Infinity), the primitive prototype lookup
  (a BigInt reads `BigInt.prototype`), `inspect` (console prints `16n`),
  and the `to_number` host path.
- `src/js/JsOps.cpp`: conversions, `typeof`, `js_to_object`/wrapper,
  `==`, relational, `js_add` (string, then same-kind, then refusal),
  the install path and the GC roots (`bigint_proto`).
- `src/js/JsEval.cpp`: the binary and unary operators, `update` (++/--),
  and `eval`'s own read of a literal. The binary arithmetic keeps the
  standard's coercion order while it gained the BigInt branch: ToNumeric
  the **left** operand — ToPrimitive then ToNumber — before the right
  operand is touched at all, so a Symbol out of the left `valueOf` stops
  the run before the right `valueOf` can fire. A first version
  ToPrimitive'd both operands up front, which passed every BigInt
  assertion and cost ten `order-of-evaluation.js` tests in test262's
  paired run; they are back to green.
- `src/js/BuiltinsJson.cpp`: the refusal, asked **after** `toJSON`.
- `src/js/BuiltinsObject.cpp`, `BuiltinsCollections.cpp`,
  `BuiltinsNumber.cpp`: keys and iteration rules, Map/Set SameValueZero,
  `parseInt` already reads `js_to_string`.
- `Makefile`: the two new files.

## Measured

- Suite `tests/suites/1292-bigint-exists.cpp`: passes; five blocks —
  literals/arithmetic, comparison/conversion, prototype/constructor,
  syntax/keys/wrappers, ceiling/GC. Green in the normal build; the
  sanitizer run is recorded on the pull request.
- Corpus `tests/js-conformance/bigint.dat`: **45/45 under Node
  (`--reference "node -e"`) and 45/45 under Litebird**. `make
  js-conformance` **1201/1203** — the 45 new cases plus the two BigInt
  cases the corpus already held (numbers-math.dat's "BigInt basics",
  operators.dat's "typeof results"), which were SyntaxErrors before the
  lexer read the `n` suffix: 1156 of the 1158 that existed before this
  phase, 1201 of 1203 with the new file. The two remaining failures are
  the pre-existing Proxy and `Symbol.iterator` cases.
- test262, two-binary difference against the branch point b449249,
  test262 at 2e58f87d8350, `built-ins language annexB`: before **39463**
  → now **39791** — **328 gained, 0 lost**. 68 of them are the whole of
  `built-ins/BigInt` (0 → 68 of 77); the rest are the BigInt cases those
  directories hold behind the feature flag. The first reading of the same
  pair showed 10 lost in `language/expressions/*/order-of-evaluation.js`
  and was mended (see "What changed") before this figure; the ledger in
  `docs/metrics.json` carries the run.
- `make test`: **all 1139 suites passed**, cross-origin 114/114;
  `make conformance` 1973/1973; `make dom-conformance` 678/678; `make
  url-conformance` 1188/1188; `make xml-conformance` 1718/1718; `make
  wpt` 9570/9824 (0 unlisted); `make diff-trees` 0 differ (three seeds);
  `make diff-xml` 3000/3000; `make fuzz` all seven parts clean against
  the sanitizer build; `make -j2 asan-suite
  SUITE=tests/suites/1292-bigint-exists.cpp` — `bigint_exists` passes
  alone under AddressSanitizer and UBSan.

## Still open

- `DataView`'s `BigInt64`/`BigUint64` views and BigInt in `TypedArray.cpp`
  (that file is held by #1286); `SharedArrayBuffer`; `Symbol.species`;
  BigInt in the bytecode VM (the compiler routes to the tree-walker as it
  does for other unimplemented ops); `toLocaleString`'s locale-aware
  grouping (the plain digits only, so a corpus run never depends on ICU);
  and the `new BigInt` refusal wording, which stays the engine's
  "function is not a constructor" where Node spells the function out —
  Phase 621's open item, asserted in kind here and recorded in the task.
