# BigInt exists: a literal, the constructor, arithmetic and conversions

The engine has no BigInt at all: the lexer refuses the `n` suffix of a
numeric literal ("BigInt literals are not supported", `src/js/JsLexer.cpp`),
`BigInt` is not a global, and no operator answers a BigInt operand. test262
says the same — `run_test262.py`'s own reading of the suite names BigInt
among "whole features the suite tests do not exist". The ROADMAP row
(Language tier 8, Wave 2) keeps `SharedArrayBuffer` and `BigInt` as what is
left of the row.

This task is BigInt itself, as the standard describes it:

- a numeric literal with the `n` suffix, in decimal, hexadecimal, octal and
  binary, and `-1n` as unary minus applied to one;
- the `BigInt()` global: a string (or a value with `toString`) read as
  digits, a number converted only when it is an integer value (otherwise
  `RangeError`), a BigInt returned as it is; not callable without `new`
  (a `TypeError` in the engine's own words for a built-in constructor);
- arithmetic `+ - * / % **` with the standard's truncating division and
  exact `**`; both operands must be BigInt or both must not be — one of
  each is a `TypeError`, never a coercion; comparisons `< <= > >= ==`
  compare across Number and BigInt by mathematical value; `===` never
  crosses;
- bitwise `& | ^ ~ << >>` (and `>>>` refused: BigInt has no unsigned
  right shift) with BigInt shift counts taken modulo as the standard says;
- `typeof 1n === "bigint"`, `String(1n)`, `Number(1n)` (and the implicit
  Number conversion that throws where precision would be lost is *not* the
  rule: `Number()` converts, operators refuse);
- `BigInt.prototype.toString(radix)` for radix 2–36, `toLocaleString`
  beside it, `valueOf`, `constructor`, and the prototype's own
  `Symbol.toPrimitive` path so `1n + ""` still throws rather than stringifies;
- `BigInt.asUintN(bits, x)` and `BigInt.asIntN(bits, x)`;
- `JSON.stringify(1n)` throws a `TypeError` (the JSON writer must not call
  `toString` on it).

**Still open:** `DataView`'s `BigInt64`/`BigUint64` views and
`BigInt.prototype.toJSON` (the `TypedArray.cpp` file is held by #1286);
`SharedArrayBuffer`; `Symbol.species`; BigInt in the bytecode VM (the
compiler path stays refused or routed to the tree-walker as it does for
other unimplemented ops); cross-realm `Object(1n)` `ToObject` prototype
identity (`built-ins/JSON/stringify/value-bigint-cross-realm.js`); and
every test262 directory outside the run's twenty-one that this task's
suite does not reach.

## Files

`include/litebird/js/BigInt.hpp`, `src/js/BigInt.cpp`,
`src/js/BuiltinsBigInt.cpp` (the three new ones), `src/js/JsLexer.cpp`,
`include/litebird/js/JsLexer.hpp`, `src/js/JsParser.cpp`, `src/js/JsEval.cpp`,
`src/js/JsValue.cpp`, `include/litebird/js/JsValue.hpp`,
`src/js/JsOps.cpp`, `include/litebird/js/JsOps.hpp`,
`include/litebird/js/JsBuiltins.hpp`, `include/litebird/js/Heap.hpp`,
`src/js/BuiltinsObject.cpp`, `src/js/BuiltinsCollections.cpp`,
`src/js/BuiltinsJson.cpp`, `src/js/BuiltinsNumber.cpp`, `Makefile`,
`tests/suites/1292-bigint-exists.cpp`,
`tests/suites/1450-bigint-exactness-and-division-context.cpp`,
`tests/js-conformance/bigint.dat`, this file, and `ROADMAP.md` row 8.
(No row of `AGENTS.md`: at landing the file had ten bytes of its
80,000-byte budget left and main's own commit of the day had said
"AGENTS.md has no room for their rows" — the task's text is here, and
the pull request's body names the file.)

## Described in

Phase 1292 / finding 1292 of this pull request's number
(`docs/phases/1292-bigint-exists.md`,
`docs/findings/1292-the-bigint-ceiling-is-two-to-the-thirty.md`).

Follow-up Phase 1450 / finding 1450
([`../phases/1450-bigint-exactness-and-division-context.md`](../phases/1450-bigint-exactness-and-division-context.md),
[`../findings/1450-bigint-conversion-two-complement-and-lexer-division-context.md`](../findings/1450-bigint-conversion-two-complement-and-lexer-division-context.md))
fixed word-aligned `bigint_from_exact_double`, negative two's-complement
`from_twos` carries, `BigInt` `[[Construct]]` + `ToBigInt` in `asIntN`/`asUintN`,
exact BigInt literal property names in `JsParser::parse_property_name`, and
brace/parenthesis division-vs-RegExp disambiguation in `JsLexer` (`77/77`
`built-ins/BigInt`, `16/16` `language/expressions/division`, `35/35`
`language/expressions/bitwise-xor`, and `object/literal-property-name-bigint.js`).

## Results

- Suite `tests/suites/1292-bigint-exists.cpp`: green, five blocks
  (literals/arithmetic, comparison/conversion, prototype/constructor,
  syntax/keys/wrappers, ceiling/GC).
- Corpus `tests/js-conformance/bigint.dat`: 45 cases, **45/45 under
  Node** (`--reference "node -e"`) and **45/45 under Litebird**;
  `make js-conformance` **1201/1203** — including the two BigInt cases
  the corpus already held, which this phase fixes; the two remaining
  failures are the pre-existing Proxy and `Symbol.iterator` cases.
- Differential harness against Node v22.22.3: ~215 assertions of values,
  error names and messages, own-key order — byte-identical.
- test262 two-binary difference against the branch point b449249
  (`built-ins language annexB`, test262 at 2e58f87d8350): **39463 →
  39791, 328 gained, 0 lost** — 68 of them all of `built-ins/BigInt`.
  The first reading lost ten `order-of-evaluation.js` tests to a
  ToPrimitive-before-ToNumber reordering in `apply_binary`; the order is
  the standard's now (ToNumeric the left operand completely before the
  right is touched) and the ten are back.
- `make test` all 1139 suites green; conformance 1973/1973, dom 678/678,
  url 1188/1188, xml 1718/1718, wpt 9570/9824 (0 unlisted), diff-trees
  and diff-xml clean; `make metrics` and `make check-numbers` pass.
- ASan: `make -j2 asan-suite SUITE=tests/suites/1292-bigint-exists.cpp`
  — `bigint_exists` passes alone under AddressSanitizer and UBSan.
  `make fuzz` (all seven parts, against the sanitizer build): clean.

## Note

Sized M on the ROADMAP (row 8, "Language tier 1"). Oracle: Node v22.22.3
for semantics and messages, plus test262's `built-ins/BigInt` through
`tools/conformance/run_test262.py` as a two-binary difference, `make
js-conformance`, and the suite. The `new BigInt` refusal keeps the
engine's wording (Phase 621's open item); its corpus case was dropped
rather than bend a Node expectation.
