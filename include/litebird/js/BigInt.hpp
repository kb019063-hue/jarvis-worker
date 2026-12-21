#pragma once

// BigInt (ECMA-262 §32): sign-and-magnitude integers with the arithmetic,
// conversions and wrapping the standard asks for. The value itself is this
// struct; JsValue carries one of these behind JsType::BigInt, shared and
// never mutated after construction — a BigInt is immutable, so every copy of
// a value that holds one sees the same digits.
//
// The magnitude is little-endian 32-bit limbs with no trailing zero limbs:
// zero is the empty vector, and -0 does not exist (the sign of a zero
// magnitude is always false).

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace litebird {

class JsValue;

struct BigIntData {
    bool negative{false};
    std::vector<uint32_t> limbs;  // little-endian; no trailing zeros; zero == empty

    bool is_zero() const { return limbs.empty(); }
    size_t bit_length() const;
};

/// The most bits any BigInt may hold here: the ceiling V8 enforces
/// (1 << 30 — measured: `1n << (2n**30n - 1n)` computes, `1n << 2n**30n`
/// refuses), beyond which allocation fails with "Maximum BigInt size
/// exceeded" rather than taking the machine's memory.
inline constexpr size_t kMaxBigIntBits = size_t{1} << 30;

/// Builds a value from an exact magnitude. Sign of zero is cleared.
JsValue bigint_make(bool negative, std::vector<uint32_t> limbs);

/// StrIntegerLiteral + StrWhiteSpace: what `BigInt(s)` and the `n` suffix of
/// a literal accept — optional sign directly before the digits, `0x`/`0b`/`0o`
/// prefixes, surrounding whitespace. Throws SyntaxError in the standard's
/// words for anything else ("Cannot convert <s> to a BigInt"). `text` for a
/// literal is its source with the `n` suffix already off.
///
/// `_` separators are lexical: a literal may carry them (pass
/// `allow_separators`), a string may not — V8's `BigInt("1_0")` is a
/// SyntaxError, and so is `'1_0' == 10n`.
JsValue bigint_from_string(std::string_view text, bool allow_separators = false);

/// The same parse without the throw: false when `text` is not a
/// StrIntegerLiteral. The `==` and relational clauses beside a String ask
/// this first — a string that will not parse is not equal to any BigInt and
/// leaves the relation indeterminate.
bool bigint_try_parse(std::string_view text, BigIntData* out);

/// A number the standard converts: an integral Number, or RangeError with
/// V8's words ("The number 1.5 cannot be converted to a BigInt because it is
/// not an integer"). NaN, ±Infinity and fractions all refuse.
JsValue bigint_from_number(double value);

/// The Number value for the integer: nearest, ties-to-even, ±Infinity past
/// the double range — the conversion `Number(bigint)` makes.
double bigint_to_double(const BigIntData& value);

/// The exact integer a double already holds; called only where the caller
/// has established `value` is finite and integral.
BigIntData bigint_from_exact_double(double value);

/// The digits the standard writes: radix 2..36, `-` for a negative value.
/// The caller has already validated the radix (RangeError is its own).
std::string bigint_to_string(const BigIntData& value, int radix = 10);

// ---------------------------------------------------------------------
// Arithmetic. Each takes the standard's operands; the division pair throws
// RangeError "Division by zero" and the power throws RangeError when the
// exponent is negative or the result would exceed kMaxBigIntBits.
// ---------------------------------------------------------------------
JsValue bigint_add(const BigIntData& a, const BigIntData& b);
JsValue bigint_sub(const BigIntData& a, const BigIntData& b);
JsValue bigint_mul(const BigIntData& a, const BigIntData& b);
JsValue bigint_divmod(const BigIntData& a, const BigIntData& b, BigIntData* remainder);
JsValue bigint_pow(const BigIntData& base, const BigIntData& exponent);
JsValue bigint_negate(const BigIntData& a);
JsValue bigint_bit_not(const BigIntData& a);

/// Shifts: `count` is the other operand's magnitude and sign already read —
/// negative counts shift the other way. Left shifts that would cross
/// kMaxBigIntBits throw the standard's RangeError.
JsValue bigint_shift_left(const BigIntData& a, const BigIntData& count);
JsValue bigint_shift_right(const BigIntData& a, const BigIntData& count);

/// Two's-complement bitwise operations over the mathematical values.
JsValue bigint_bit_and(const BigIntData& a, const BigIntData& b);
JsValue bigint_bit_or(const BigIntData& a, const BigIntData& b);
JsValue bigint_bit_xor(const BigIntData& a, const BigIntData& b);

/// -1, 0 or 1 by mathematical order.
int bigint_compare(const BigIntData& a, const BigIntData& b);

/// Mathematical comparison against an integral double (the caller has ruled
/// NaN out: an indeterminate relation answers -1 there, as js_less_than
/// wants). Exact — a BigInt is never rounded to compare with a Number.
int bigint_compare_double(const BigIntData& a, double b);

/// `BigInt.asUintN` / `BigInt.asIntN`: the value folded into `bits` of
/// two's complement. `bits` is a ToIndex result (0 .. 2^53-1).
JsValue bigint_as_uint_n(uint64_t bits, const BigIntData& a);
JsValue bigint_as_int_n(uint64_t bits, const BigIntData& a);

/// SameValueZero for Map and Set keys: equal exactly when the mathematics
/// say so.
bool bigint_equal(const BigIntData& a, const BigIntData& b);

}  // namespace litebird
