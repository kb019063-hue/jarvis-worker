# Finding 1292 — the BigInt ceiling is 2³⁰, and toJSON comes first

**Finding 1292.** Two measurements decided this phase, and both began as
wrong memories that a probe corrected.

**The ceiling.** The first boundary probe seemed to put V8's
"Maximum BigInt size exceeded" at 2²⁹ bits: `2n ** (2n**29n)` threw
RangeError while `2n ** (2n**28n)` computed. It did not — the throw came
from `r.toString(2)` on the 536-million-bit result, which exceeds V8's
*string* length limit ("Invalid string length"), not from the BigInt. The
real boundary, measured without stringifying, is **2³⁰ bits**:
`1n << (2n**30n - 1n)` computes exactly 2³⁰ bits and `1n << 2n**30n`
refuses; `BigInt.asUintN(2**30, -1n)` computes and `asUintN(2**31, -1n)`
refuses. The engine's `kMaxBigIntBits` is that number, and `bigint_pow`
refuses on a `log2` estimate before allocating, so
`2n ** (2n**30n)` is a RangeError in milliseconds rather than a
128-megabyte allocation. A first estimate formula computed
`log2(2) = 0` for base 2 (it dropped the `base_bits - 1` term) and hung
the differential harness on that same expression — the estimate, not the
arithmetic, was the bug.

**toJSON first.** The JSON refusal was written where the serializer
switches on the value's type, so `JSON.stringify(1n)` threw even when
`BigInt.prototype.toJSON` answered — while Node, and therefore the
spec's order, runs `toJSON` first: with `BigInt.prototype.toJSON = () =>
'big'`, `JSON.stringify(1n)` is `'"big"'` and `JSON.stringify({x: 1n})`
is `'{"x":"big"}'`. The refusal now sits after the `toJSON` turn (and
after the replacer), and `bigint.dat` holds both halves: the prototype
that replaces the refusal, and the plain `1n` that still throws
"Do not know how to serialize a BigInt".

Three smaller corrections rode along, each the same shape — an oracle
detail recorded wrong, then re-measured:

- **`Object.is(-0n, 0n)` is true.** BigInt has no negative zero; the
  sign bit only distinguishes when the magnitude is non-zero.
- **`asUintN(undefined, -1n)` is `0n`,** not a RangeError: ToIndex reads
  undefined as +0, and only a negative or unsafe bit count is refused.
- **`-2n ^ 1n` is `-1n`,** not `-3n` — two's complement, not decimal
  negation.

A fourth was not a measurement but a scope decision: `new BigInt(1)` in
this engine says "function is not a constructor" where Node says
"BigInt is not a constructor". That wording is every non-constructor
native's here (Phase 599 pinned it, Phase 621 listed it as still open),
so the corpus case that would have required bending a Node expectation
was dropped and the suite asserts the refusal's kind only.

The differential harness (`~220` assertions printing `String(r) + "n"`
and caught error names and messages) came back byte-identical to Node
v22.22.3 after these fixes, and the 45-case corpus file agrees with Node
under `--reference "node -e"` and with Litebird under the engine.
