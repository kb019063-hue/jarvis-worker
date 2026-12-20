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
other unimplemented ops); `toLocaleString`'s locale-aware digit
grouping beyond the plain path; and every test262 directory outside the
run's twenty-one that this task's suite does not reach.

## Files

`src/js/JsLexer.cpp`, `src/js/JsParser.cpp`, `src/js/JsOps.cpp`,
`src/js/JsValue.cpp`, `src/js/Heap.cpp`, `src/js/BuiltinsBigInt.cpp`
(new), `include/litebird/js/…` as the value shape needs,
`tests/suites/1292-bigint-exists.cpp`, this file, and the row of
`AGENTS.md`.

## Described in

Phase 1292 / finding 1292 of this pull request's number
(`docs/phases/1292-….md`, `docs/findings/1292-….md`).

## Note

Sized M on the ROADMAP (row 8, "Language tier 1"). Oracle: test262's own
BigInt directories through `tools/conformance/run_test262.py` as a
two-binary difference, plus `make js-conformance` and the suite.
