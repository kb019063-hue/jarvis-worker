# 1286. Eleven of the forty-five were green because the method was missing

`DataView.prototype.getFloat16` and `setFloat16`, added by
[phase 1286](../phases/1286-dataview-binary16.md).

## What was wrong

`Math.f16round` has rounded to binary16 since Phase 284 and nothing could store
one in a buffer: `DataView.prototype.getFloat16` and `setFloat16` did not
exist, which cost the standard's suite 34 failures across the two directories
and one named line in the next row's file ("`Float16Array` and DataView float16
methods remain separate").

The number that matters is not 34. It is **45**: forty-five tests exist, and
**eleven of them passed while the functions did not exist**. Each of the eleven
asks for a `TypeError` — `DataView.prototype.getFloat16.call({}, 0)`,
`getFloat16.call(1, 0)`, a detached buffer, a `Symbol` byte offset — and a
method that is `undefined` throws a `TypeError` when it is called, so the test
is satisfied by the absence it is meant to detect. `detached-buffer.js`,
`this-is-not-object.js`, `this-has-no-dataview-internal.js` and
`return-abrupt-from-tonumber-byteoffset-symbol.js` were green, twice over, for
a method nobody had written.

That is worth keeping because it is how a missing built-in reads on a
scoreboard: 34 failures and 11 silent passes, where the honest count is 45
missing. A suite that pins a method's *shape* — `length`, `name`,
`[[Construct]]` — would have gone red on day one; the standard's own tests do
not all ask that, and the ones that do not were the ones that lied.

## The three things worth keeping

**A store is two conversions, and the standard fixes which comes first.** The
value a `setFloat16` keeps is `ToFloat16(ToNumber(value))`, and the order of
the steps around it is observable: `setFloat16(-1.5, valueOfThatThrows)` must
be a `RangeError` with no `valueOf` call (`index-check-before-value-conversion.js`),
while on a *detached* buffer `setFloat16(0, valueOfThatThrows)` must run the
`valueOf` and throw its error (`detached-buffer-after-number-value.js`) — the
buffer is checked after the conversion, not before. Both are one line's
ordering in the engine and neither is guessable from the prose.

**The rounding already existed, and it had to be shared, not copied.** The
temptation is a second implementation of ToFloat16 inside the store path, which
is two answers to one question. `js_to_float16` moved out of `Math.f16round`'s
lambda into a declared function and both callers use it, so the suite can
assert that `getFloat16` after `setFloat16` equals `Math.f16round` for
forty-eight values and be checking something: one algorithm, two doors. The
bits themselves are not rounding at all — a binary16 value is exact in binary64
— so `binary16_bits` only rearranges what `js_to_float16` returned, and the
significand field is what tells a NaN from an infinity (`0x7e00` and `0xfe00`
are NaNs; `0x7c00` and `0xfc00` are the infinities).

**`-0` survives a joined string, and a suite that prints does not see it.**
`[1 / -Infinity].join('|')` is `"0"`: the first version of the suite asserted
`-Infinity` and failed, and the engine was right. The pinned answer is
`Object.is(1 / getFloat16(0), -0)`. Same for the pair of values
`getFloat16(2, false)` and `getFloat16(2, true)`, which read `2.4375` and
`-544` from the same bytes in the two directions: an expectation written from
memory had them the other way round, and the standard's own file had them
right. A test that is *derived* from the rule is an opinion; the one that is
copied from the oracle is a measurement.

## What is still open

`Float16Array` — the typed array, `fromBits`, `toFloat16Bits` and the
`%TypedArray%` chain behind it — is untouched, and is a phase of its own. The
other 99 failures in `built-ins/DataView` are the sixteen pairs that were there
before this one.
