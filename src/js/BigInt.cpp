// BigInt arithmetic, parsing and formatting: ECMA-262 §32 for the value the
// JsValue holds. Everything here works on BigIntData (sign + little-endian
// 32-bit limbs); JsValue.cpp, JsOps.cpp and BuiltinsBigInt.cpp are the seams
// to script.

#include "litebird/js/BigInt.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>

#include "litebird/js/JsOps.hpp"
#include "litebird/js/JsValue.hpp"

namespace litebird {

namespace {

constexpr char kDigits[] = "0123456789abcdefghijklmnopqrstuvwxyz";

// StrWhiteSpace's ASCII half: what `BigInt("  42  ")` trims.
bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

[[noreturn]] void syntax_error(std::string_view text) {
    js_throw_error(JsErrorKind::SyntaxError,
                   "Cannot convert " + std::string(text) + " to a BigInt");
}

std::vector<uint32_t> normalise(std::vector<uint32_t> limbs) {
    while (!limbs.empty() && limbs.back() == 0) limbs.pop_back();
    return limbs;
}

// ---------------------------------------------------------------------
// Magnitude arithmetic
// ---------------------------------------------------------------------

int mag_compare(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {
    if (a.size() != b.size()) return a.size() < b.size() ? -1 : 1;
    for (size_t i = a.size(); i-- > 0;) {
        if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    }
    return 0;
}

std::vector<uint32_t> mag_add(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {
    std::vector<uint32_t> out;
    out.reserve(std::max(a.size(), b.size()) + 1);
    uint64_t carry = 0;
    size_t n = std::max(a.size(), b.size());
    for (size_t i = 0; i < n || carry; ++i) {
        uint64_t sum = carry;
        if (i < a.size()) sum += a[i];
        if (i < b.size()) sum += b[i];
        out.push_back(static_cast<uint32_t>(sum));
        carry = sum >> 32;
    }
    return normalise(std::move(out));
}

// Requires |a| >= |b|.
std::vector<uint32_t> mag_sub(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {
    std::vector<uint32_t> out;
    out.reserve(a.size());
    int64_t borrow = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        int64_t diff = static_cast<int64_t>(a[i]) - borrow - (i < b.size() ? b[i] : 0);
        if (diff < 0) {
            diff += static_cast<int64_t>(1) << 32;
            borrow = 1;
        } else {
            borrow = 0;
        }
        out.push_back(static_cast<uint32_t>(diff));
    }
    return normalise(std::move(out));
}

std::vector<uint32_t> mag_mul(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {
    if (a.empty() || b.empty()) return {};
    std::vector<uint64_t> acc(a.size() + b.size(), 0);
    for (size_t i = 0; i < a.size(); ++i) {
        uint64_t carry = 0;
        uint64_t ai = a[i];
        for (size_t j = 0; j < b.size() || carry; ++j) {
            uint64_t cur = acc[i + j] + carry;
            if (j < b.size()) cur += ai * static_cast<uint64_t>(b[j]);
            acc[i + j] = static_cast<uint32_t>(cur);
            carry = cur >> 32;
        }
    }
    std::vector<uint32_t> out(acc.size());
    for (size_t i = 0; i < acc.size(); ++i) out[i] = static_cast<uint32_t>(acc[i]);
    return normalise(std::move(out));
}

// Left by `s` bits (0 <= s < 32) — the normalisation step of Algorithm D
// shares it with nothing else; shifts have their own path.
std::vector<uint32_t> mag_shl_small(const std::vector<uint32_t>& a, unsigned s) {
    if (a.empty()) return a;
    if (s == 0) return a;
    std::vector<uint32_t> out;
    out.reserve(a.size() + 1);
    uint64_t carry = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        uint64_t cur = (static_cast<uint64_t>(a[i]) << s) | carry;
        out.push_back(static_cast<uint32_t>(cur));
        carry = cur >> 32;
    }
    if (carry) out.push_back(static_cast<uint32_t>(carry));
    return normalise(std::move(out));
}

unsigned mag_top_clz(const std::vector<uint32_t>& a) {
    return a.empty() ? 32 : static_cast<unsigned>(std::countl_zero(a.back()));
}

// Drop the low `s` bits (0 <= s < 32).
std::vector<uint32_t> mag_shr_small(const std::vector<uint32_t>& a, unsigned s) {
    if (a.empty()) return {};
    if (s == 0) return a;
    std::vector<uint32_t> out(a.size());
    uint32_t carry = 0;
    for (size_t i = a.size(); i-- > 0;) {
        uint32_t cur = a[i];
        out[i] = static_cast<uint32_t>((static_cast<uint64_t>(cur) >> s) |
                                       (static_cast<uint64_t>(carry) << (32 - s)));
        carry = cur;
    }
    return normalise(std::move(out));
}

// Knuth, TAOCP vol.2, Algorithm D (base B = 2^32), after Wikipedia's
// pseudocode: u / v over magnitudes; q and r out. v non-empty.
void mag_divmod(const std::vector<uint32_t>& u_in, const std::vector<uint32_t>& v_in,
                std::vector<uint32_t>& q_out, std::vector<uint32_t>& r_out) {
    if (v_in.empty()) js_throw_range_error("Division by zero");
    if (mag_compare(u_in, v_in) < 0) {
        q_out.clear();
        r_out = u_in;
        return;
    }
    if (v_in.size() == 1) {
        uint64_t divisor = v_in[0];
        q_out.assign(u_in.size(), 0);
        uint64_t rem = 0;
        for (size_t i = u_in.size(); i-- > 0;) {
            uint64_t cur = (rem << 32) | u_in[i];
            q_out[i] = static_cast<uint32_t>(cur / divisor);
            rem = cur % divisor;
        }
        q_out = normalise(std::move(q_out));
        r_out = rem ? std::vector<uint32_t>{static_cast<uint32_t>(rem)} : std::vector<uint32_t>{};
        return;
    }

    unsigned s = mag_top_clz(v_in);
    std::vector<uint32_t> v = mag_shl_small(v_in, s);
    std::vector<uint32_t> u = mag_shl_small(u_in, s);
    u.push_back(0);  // the top slot Algorithm D reads u[j+n] into
    const size_t n = v.size();
    const size_t m = u.size() - 1 - n;

    q_out.assign(m + 1, 0);
    const uint64_t v_top = v[n - 1];
    const uint64_t v_second = v[n - 2];
    for (size_t j = m + 1; j-- > 0;) {
        uint64_t numerator = (static_cast<uint64_t>(u[j + n]) << 32) | u[j + n - 1];
        uint64_t qhat;
        uint64_t rhat;
        if (u[j + n] == v_top) {
            qhat = 0xFFFFFFFFull;
            rhat = numerator - qhat * v_top;
        } else {
            qhat = numerator / v_top;
            rhat = numerator - qhat * v_top;
        }
        while (qhat * v_second > ((rhat << 32) | u[j + n - 2])) {
            --qhat;
            rhat += v_top;
            if (rhat > 0xFFFFFFFFull) break;
        }
        // u[j..j+n] -= qhat * v
        int64_t borrow = 0;
        uint64_t carry = 0;
        for (size_t i = 0; i < n; ++i) {
            carry += qhat * v[i];
            int64_t diff = static_cast<int64_t>(u[i + j]) - static_cast<int64_t>(carry & 0xFFFFFFFFull) -
                           borrow;
            if (diff < 0) {
                diff += static_cast<int64_t>(1) << 32;
                borrow = 1;
            } else {
                borrow = 0;
            }
            u[i + j] = static_cast<uint32_t>(diff);
            carry >>= 32;
        }
        int64_t diff = static_cast<int64_t>(u[j + n]) - static_cast<int64_t>(carry) - borrow;
        if (diff < 0) {
            // qhat was one too large: add v back and count it.
            uint64_t c = 0;
            for (size_t i = 0; i < n; ++i) {
                uint64_t sum = static_cast<uint64_t>(u[i + j]) + v[i] + c;
                u[i + j] = static_cast<uint32_t>(sum);
                c = sum >> 32;
            }
            u[j + n] = static_cast<uint32_t>(static_cast<uint64_t>(u[j + n]) + c);
            --qhat;
        } else {
            u[j + n] = static_cast<uint32_t>(diff);
        }
        q_out[j] = static_cast<uint32_t>(qhat);
    }
    q_out = normalise(std::move(q_out));
    r_out = normalise(mag_shr_small(u, s));
}

// The bits of a magnitude from `start`, at most 64: bit `start` of the number
// is bit 0 of the answer.
uint64_t mag_extract(const std::vector<uint32_t>& limbs, size_t start, unsigned count) {
    uint64_t out = 0;
    unsigned got = 0;
    size_t i = start / 32;
    unsigned off = start % 32;
    while (got < count && i < limbs.size()) {
        uint64_t word = limbs[i] >> off;
        unsigned take = std::min<unsigned>(32 - off, count - got);
        if (take < 32) word &= (1ull << take) - 1;
        out |= word << got;
        got += take;
        ++i;
        off = 0;
    }
    return out;
}

bool mag_bit(const std::vector<uint32_t>& limbs, size_t index) {
    size_t i = index / 32;
    if (i >= limbs.size()) return false;
    return ((limbs[i] >> (index % 32)) & 1u) != 0;
}

// Any set bit below `index` — the sticky bit of a rounded extraction.
bool mag_any_below(const std::vector<uint32_t>& limbs, size_t index) {
    size_t whole = index / 32;
    unsigned off = index % 32;
    if (off != 0 && whole < limbs.size()) {
        uint32_t mask = (1u << off) - 1;
        if (limbs[whole] & mask) return true;
    }
    for (size_t i = 0; i < std::min(whole, limbs.size()); ++i) {
        if (limbs[i] != 0) return true;
    }
    return false;
}

// 2^bits as a magnitude.
std::vector<uint32_t> mag_pow2(uint64_t bits) {
    std::vector<uint32_t> out(bits / 32 + 1, 0);
    out[bits / 32] = 1u << (bits % 32);
    return out;
}

// ---------------------------------------------------------------------
// Two's-complement view, for &, |, ^ over mathematical values
// ---------------------------------------------------------------------

void to_twos(const BigIntData& value, size_t n, std::vector<uint32_t>& out) {
    out.assign(n + 1, 0);
    for (size_t i = 0; i < value.limbs.size() && i <= n; ++i) out[i] = value.limbs[i];
    if (value.negative && !value.is_zero()) {
        uint64_t carry = 1;
        for (size_t i = 0; i <= n; ++i) {
            uint64_t cur = (~static_cast<uint64_t>(out[i]) & 0xFFFFFFFFull) + carry;
            out[i] = static_cast<uint32_t>(cur);
            carry = cur >> 32;
        }
    }
}

BigIntData from_twos(const std::vector<uint32_t>& twos, size_t n) {
    BigIntData out;
    bool negative = (twos[n] & 0x80000000u) != 0;
    if (!negative) {
        out.limbs.assign(twos.begin(), twos.end());
        out.limbs = normalise(std::move(out.limbs));
        return out;
    }
    std::vector<uint32_t> mag(twos.begin(), twos.end());
    uint64_t carry = 1;
    for (size_t i = 0; i < mag.size(); ++i) {
        uint64_t cur = (~static_cast<uint64_t>(mag[i]) & 0xFFFFFFFFull) + carry;
        mag[i] = static_cast<uint32_t>(cur);
        carry = cur >> 32;
    }
    out.negative = true;
    out.limbs = normalise(std::move(mag));
    if (out.is_zero()) out.negative = false;
    return out;
}

BigIntData bit_op(const BigIntData& a, const BigIntData& b, char op) {
    size_t n = std::max(a.limbs.size(), b.limbs.size());
    std::vector<uint32_t> ta, tb, tc;
    to_twos(a, n, ta);
    to_twos(b, n, tb);
    tc.resize(n + 1);
    for (size_t i = 0; i <= n; ++i) {
        switch (op) {
            case '&': tc[i] = ta[i] & tb[i]; break;
            case '|': tc[i] = ta[i] | tb[i]; break;
            default: tc[i] = ta[i] ^ tb[i]; break;
        }
    }
    return from_twos(tc, n);
}

// Is |a| exactly 2^bit_index? — the one question asIntN asks of a value
// whose bit length already says it sits on the boundary.
bool mag_is_pow2(const std::vector<uint32_t>& limbs, uint64_t bit_index) {
    size_t want_words = static_cast<size_t>(bit_index / 32) + 1;
    if (limbs.size() != want_words) return false;
    for (size_t i = 0; i + 1 < limbs.size(); ++i) {
        if (limbs[i] != 0) return false;
    }
    return limbs.back() == (1u << (bit_index % 32));
}

}  // namespace

size_t BigIntData::bit_length() const {
    if (limbs.empty()) return 0;
    return (limbs.size() - 1) * 32 + (32 - static_cast<size_t>(std::countl_zero(limbs.back())));
}

JsValue bigint_make(bool negative, std::vector<uint32_t> limbs) {
    limbs = normalise(std::move(limbs));
    auto data = std::make_shared<BigIntData>();
    data->negative = !limbs.empty() && negative;
    data->limbs = std::move(limbs);
    return JsValue::make_bigint(std::move(data));
}

// ---------------------------------------------------------------------
// Parsing and conversion
// ---------------------------------------------------------------------

bool bigint_try_parse(std::string_view text, BigIntData* out) {
    try {
        JsValue parsed = bigint_from_string(text);
        *out = *parsed.big_int_value();
        return true;
    } catch (const JsThrow&) {
        return false;
    }
}

JsValue bigint_from_string(std::string_view text, bool allow_separators) {
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && is_space(text[begin])) ++begin;
    while (end > begin && is_space(text[end - 1])) --end;
    std::string_view body = text.substr(begin, end - begin);

    if (body.empty()) return bigint_make(false, {});  // BigInt("") and BigInt("   ") are 0n

    bool negative = false;
    if (body[0] == '+' || body[0] == '-') {
        negative = body[0] == '-';
        body.remove_prefix(1);
    }

    int radix = 10;
    bool prefixed = false;
    if (body.size() >= 2 && body[0] == '0') {
        char c = body[1];
        int base = (c == 'x' || c == 'X') ? 16 : (c == 'b' || c == 'B') ? 2
                 : (c == 'o' || c == 'O') ? 8 : 0;
        if (base != 0) {
            // A sign before a prefix is not a StrIntegerLiteral:
            // `BigInt("-0x10")` is a SyntaxError where `BigInt("0x10")` is 16n.
            if (negative) syntax_error(text);
            radix = base;
            prefixed = true;
            body.remove_prefix(2);
        }
    }

    auto digit_value = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'z') return c - 'a' + 10;
        if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
        return -1;
    };

    std::vector<uint32_t> limbs;
    bool any_digit = false;
    bool last_was_underscore = false;

    if (radix == 10) {
        // Decimal accumulates at most 19 digits in `acc` (10^19 < 2^64) and
        // flushes them into the limbs: value = limbs * 10^k + acc, so the
        // flush multiplies by 10^k with k the digits acc holds — 19 in the
        // loop, and whatever is left at the end.
        uint64_t acc = 0;
        unsigned acc_digits = 0;
        auto flush = [&](uint64_t scale) {
            limbs = mag_mul(limbs, {static_cast<uint32_t>(scale), static_cast<uint32_t>(scale >> 32)});
            limbs = mag_add(limbs, {static_cast<uint32_t>(acc), static_cast<uint32_t>(acc >> 32)});
            acc = 0;
            acc_digits = 0;
        };
        for (char c : body) {
            if (c == '_') {
                // A separator in a string is a SyntaxError, always: they are
                // a feature of the literal's spelling only (V8: BigInt("1_0")).
                if (!allow_separators || !any_digit || last_was_underscore) syntax_error(text);
                last_was_underscore = true;
                continue;
            }
            int d = digit_value(c);
            if (d < 0 || d >= 10) syntax_error(text);
            any_digit = true;
            last_was_underscore = false;
            if (acc_digits == 19) flush(10000000000000000000ull);  // 10^19
            acc = acc * 10 + static_cast<uint64_t>(d);
            ++acc_digits;
        }
        if (last_was_underscore) syntax_error(text);
        if (!any_digit) syntax_error(text);  // "-" or "0x" with no digits
        if (acc_digits != 0) {
            uint64_t scale = 1;
            for (unsigned i = 0; i < acc_digits; ++i) scale *= 10;
            flush(scale);
        }
    } else {
        unsigned per = std::bit_width(static_cast<unsigned>(radix)) - 1;
        std::vector<uint32_t> digits;
        for (char c : body) {
            if (c == '_') {
                if (!allow_separators || !any_digit || last_was_underscore) syntax_error(text);
                last_was_underscore = true;
                continue;
            }
            int d = digit_value(c);
            if (d < 0 || d >= radix) syntax_error(text);
            any_digit = true;
            last_was_underscore = false;
            digits.push_back(static_cast<uint32_t>(d));
        }
        if (last_was_underscore || !any_digit) syntax_error(text);

        // The limbs are little-endian, but the source digits are written
        // most-significant first. Assemble from the right: each 32-bit chunk
        // then contains the low digits, and a final partial chunk is the high
        // limb rather than a low limb with the remaining digits misaligned.
        uint64_t acc = 0;
        unsigned bits = 0;
        for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
            acc |= static_cast<uint64_t>(*it) << bits;
            bits += per;
            while (bits >= 32) {
                limbs.push_back(static_cast<uint32_t>(acc));
                acc >>= 32;
                bits -= 32;
            }
        }
        if (bits != 0) limbs.push_back(static_cast<uint32_t>(acc));
        (void)prefixed;
    }
    return bigint_make(negative, std::move(limbs));
}

BigIntData bigint_from_exact_double(double value) {
    BigIntData out;
    if (value == 0.0 || !std::isfinite(value)) return out;
    double magnitude = std::fabs(value);
    int exponent = 0;
    double frac = std::frexp(magnitude, &exponent);  // magnitude = frac * 2^exponent
    uint64_t mantissa = static_cast<uint64_t>(std::ldexp(frac, 53));  // exact, in [2^52, 2^53)
    int64_t shift = static_cast<int64_t>(exponent) - 53;
    // magnitude == mantissa * 2^shift, and the callers only hand over
    // integral doubles, so a negative shift never drops a set bit.
    if (shift >= 0) {
        size_t base = static_cast<size_t>(shift) / 32;
        unsigned off = static_cast<unsigned>(shift % 32);
        out.limbs.assign(base + 3, 0);
        uint64_t placed = mantissa << off;
        out.limbs[base] |= static_cast<uint32_t>(placed);
        if (off == 0) {
            out.limbs[base + 1] |= static_cast<uint32_t>(mantissa >> 32);
        } else {
            uint64_t high = mantissa >> (32 - off);
            out.limbs[base + 1] |= static_cast<uint32_t>(high);
            out.limbs[base + 2] |= static_cast<uint32_t>(high >> 32);
        }
        out.limbs = normalise(std::move(out.limbs));
    } else {
        uint64_t m = mantissa >> (-shift);  // exact for an integral value
        while (m != 0) {
            out.limbs.push_back(static_cast<uint32_t>(m));
            m >>= 32;
        }
    }
    out.negative = std::signbit(value) && !out.is_zero();
    return out;
}

JsValue bigint_from_number(double value) {
    if (std::isnan(value) || std::isinf(value) || std::trunc(value) != value) {
        js_throw_range_error("The number " + js_number_to_string(value) +
                             " cannot be converted to a BigInt because it is not an integer");
    }
    if (value == 0.0) return bigint_make(false, {});
    return bigint_make(std::signbit(value), bigint_from_exact_double(value).limbs);
}

double bigint_to_double(const BigIntData& value) {
    if (value.is_zero()) return 0.0;
    size_t bits = value.bit_length();
    double sign = value.negative ? -1.0 : 1.0;
    if (bits > 1025) return sign * std::numeric_limits<double>::infinity();
    if (bits <= 53) {
        uint64_t exact = mag_extract(value.limbs, 0, static_cast<unsigned>(bits));
        return sign * static_cast<double>(exact);
    }
    // 54 bits: 53 of significand plus the rounding bit, sticky for the rest —
    // round to nearest, ties to even, as Number's conversion does. The top
    // bit of the value sits at index bits-1, so the 53-bit significand scales
    // by 2^(bits-53) = 2^(start+1).
    size_t start = bits - 54;
    uint64_t window = mag_extract(value.limbs, start, 54);
    bool sticky = mag_any_below(value.limbs, start);
    uint64_t significand = window >> 1;
    bool round_bit = (window & 1) != 0;
    if (round_bit && (sticky || (significand & 1))) ++significand;
    int exponent = static_cast<int>(start) + 1;
    if (significand >= (1ull << 53)) {
        significand >>= 1;
        ++exponent;
    }
    double result = std::ldexp(static_cast<double>(significand), exponent);
    return sign * result;
}

// ---------------------------------------------------------------------
// Formatting
// ---------------------------------------------------------------------

std::string bigint_to_string(const BigIntData& value, int radix) {
    if (value.is_zero()) return "0";
    std::string digits;
    if ((radix & (radix - 1)) == 0) {
        // A power of two: bits per digit, no division.
        unsigned per = std::bit_width(static_cast<unsigned>(radix)) - 1;
        size_t bits = value.bit_length();
        size_t pos = ((bits + per - 1) / per) * per;
        bool started = false;
        while (pos > 0) {
            pos -= per;
            unsigned d = 0;
            for (unsigned b = 0; b < per; ++b) {
                if (mag_bit(value.limbs, pos + b)) d |= 1u << b;
            }
            if (!started && d == 0 && pos != 0) continue;
            started = true;
            digits += kDigits[d];
        }
    } else {
        // Repeated division by the largest radix^k below 2^32: k digits come
        // off each round instead of one.
        uint64_t chunk_divisor = 1;
        unsigned k = 0;
        while (chunk_divisor * static_cast<uint64_t>(radix) <= 0xFFFFFFFFull) {
            chunk_divisor *= static_cast<uint64_t>(radix);
            ++k;
        }
        std::vector<uint32_t> work = value.limbs;
        std::vector<uint32_t> divisor{static_cast<uint32_t>(chunk_divisor)};
        while (!work.empty()) {
            std::vector<uint32_t> q, r;
            mag_divmod(work, divisor, q, r);
            uint64_t rem = r.empty() ? 0 : r[0];
            for (unsigned i = 0; i < k; ++i) {
                digits += kDigits[rem % static_cast<uint64_t>(radix)];
                rem /= static_cast<uint64_t>(radix);
            }
            work = std::move(q);
        }
        std::reverse(digits.begin(), digits.end());
        size_t first = digits.find_first_not_of('0');
        if (first != std::string::npos && first != 0) digits.erase(0, first);
    }
    return value.negative ? "-" + digits : digits;
}

// ---------------------------------------------------------------------
// Arithmetic
// ---------------------------------------------------------------------

JsValue bigint_add(const BigIntData& a, const BigIntData& b) {
    if (a.negative == b.negative) {
        return bigint_make(a.negative, mag_add(a.limbs, b.limbs));
    }
    int cmp = mag_compare(a.limbs, b.limbs);
    if (cmp == 0) return bigint_make(false, {});
    if (cmp > 0) return bigint_make(a.negative, mag_sub(a.limbs, b.limbs));
    return bigint_make(b.negative, mag_sub(b.limbs, a.limbs));
}

JsValue bigint_sub(const BigIntData& a, const BigIntData& b) {
    BigIntData flipped = b;
    flipped.negative = !b.negative;
    if (flipped.is_zero()) flipped.negative = false;
    return bigint_add(a, flipped);
}

JsValue bigint_mul(const BigIntData& a, const BigIntData& b) {
    if (a.is_zero() || b.is_zero()) return bigint_make(false, {});
    return bigint_make(a.negative != b.negative, mag_mul(a.limbs, b.limbs));
}

JsValue bigint_divmod(const BigIntData& a, const BigIntData& b, BigIntData* remainder) {
    if (b.is_zero()) js_throw_range_error("Division by zero");
    if (a.is_zero()) {
        if (remainder) *remainder = BigIntData{};
        return bigint_make(false, {});
    }
    std::vector<uint32_t> q, r;
    mag_divmod(a.limbs, b.limbs, q, r);
    // Truncating division: the quotient takes the xor of the signs, the
    // remainder the sign of the dividend.
    bool q_negative = a.negative != b.negative && !q.empty();
    if (remainder) {
        remainder->negative = a.negative && !r.empty();
        remainder->limbs = std::move(r);
    }
    return bigint_make(q_negative, std::move(q));
}

JsValue bigint_pow(const BigIntData& base, const BigIntData& exponent) {
    if (exponent.negative) js_throw_range_error("undefined must be positive");
    if (exponent.is_zero()) return bigint_make(false, {1});
    if (base.is_zero()) return bigint_make(false, {});
    if (!base.negative && base.limbs.size() == 1 && base.limbs[0] == 1) {
        return bigint_make(false, {1});
    }
    if (base.negative && base.limbs.size() == 1 && base.limbs[0] == 1) {
        return bigint_make((exponent.limbs[0] & 1u) != 0, {1});
    }
    // The result holds about e * log2(x) bits; past the ceiling the
    // allocation itself is the refusal, in V8's words. log2(x) from the top
    // 64 bits: x = mantissa * 2^(base_bits-1) with mantissa in [1,2), so
    // log2(x) = (base_bits-1) + log2(mantissa).
    size_t base_bits = base.bit_length();
    uint64_t top = mag_extract(base.limbs, base_bits > 64 ? base_bits - 64 : 0, 64);
    int top_bits = 64 - static_cast<int>(std::countl_zero(top));
    long double mantissa = static_cast<long double>(top) /
                           static_cast<long double>(uint64_t{1} << (top_bits - 1));
    long double log2_base = static_cast<long double>(base_bits - 1) + std::log2l(mantissa);
    long double exp_value = 0.0L;
    for (size_t i = exponent.limbs.size(); i-- > 0;) {
        exp_value = std::ldexp(exp_value, 32) + static_cast<long double>(exponent.limbs[i]);
        if (exp_value > 1e18L) break;  // far past any exponent the ceiling allows
    }
    if (exp_value * log2_base + 1.0L > static_cast<long double>(kMaxBigIntBits)) {
        js_throw_range_error("Maximum BigInt size exceeded");
    }
    // Square and multiply over the magnitude; the sign survives only for an
    // odd exponent of a negative base.
    BigIntData result{false, {1}};
    BigIntData acc = base;
    acc.negative = false;
    std::vector<uint32_t> e = exponent.limbs;
    while (!e.empty()) {
        if (e[0] & 1u) result.limbs = mag_mul(result.limbs, acc.limbs);
        e = mag_shr_small(e, 1);
        if (e.empty()) break;
        acc.limbs = mag_mul(acc.limbs, acc.limbs);
        if (result.bit_length() > kMaxBigIntBits || acc.bit_length() > kMaxBigIntBits) {
            js_throw_range_error("Maximum BigInt size exceeded");
        }
    }
    bool negative = base.negative && (exponent.limbs[0] & 1u) != 0;
    return bigint_make(negative, std::move(result.limbs));
}

JsValue bigint_negate(const BigIntData& a) {
    if (a.is_zero()) return bigint_make(false, {});
    return bigint_make(!a.negative, a.limbs);
}

JsValue bigint_bit_not(const BigIntData& a) {
    // ~x == -x - 1 over the mathematical values.
    if (!a.negative) return bigint_make(true, mag_add(a.limbs, {1}));
    // a is -m: -a - 1 is m - 1, non-negative.
    if (a.limbs.size() == 1 && a.limbs[0] == 1) return bigint_make(false, {});
    return bigint_make(false, mag_sub(a.limbs, {1}));
}

namespace {

// The count as a bit number; false when its magnitude needs more than two
// limbs (>= 2^64), which the left-shift refusal and the right-shift
// "everything drops" answer read differently.
bool count_to_bits(const BigIntData& count, uint64_t& out) {
    if (count.limbs.size() > 2) return false;
    uint64_t v = count.limbs.empty() ? 0 : count.limbs[0];
    if (count.limbs.size() == 2) v |= static_cast<uint64_t>(count.limbs[1]) << 32;
    out = v;
    return true;
}

}  // namespace

JsValue bigint_shift_left(const BigIntData& a, const BigIntData& count) {
    if (count.negative) {
        // A negative count shifts the other way, over the same signed value.
        return bigint_shift_right(BigIntData{a.negative, a.limbs},
                                  BigIntData{false, count.limbs});
    }
    if (a.is_zero()) return bigint_make(false, {});
    uint64_t bits = 0;
    if (!count_to_bits(count, bits) || a.bit_length() + bits > kMaxBigIntBits) {
        js_throw_range_error("Maximum BigInt size exceeded");
    }
    size_t whole = static_cast<size_t>(bits / 32);
    unsigned part = static_cast<unsigned>(bits % 32);
    std::vector<uint32_t> out(a.limbs.size() + whole + 1, 0);
    for (size_t i = 0; i < a.limbs.size(); ++i) {
        uint64_t cur = static_cast<uint64_t>(a.limbs[i]) << part;
        out[i + whole] |= static_cast<uint32_t>(cur);
        out[i + whole + 1] |= static_cast<uint32_t>(cur >> 32);
    }
    return bigint_make(a.negative, std::move(out));
}

JsValue bigint_shift_right(const BigIntData& a, const BigIntData& count) {
    if (count.negative) {
        return bigint_shift_left(BigIntData{a.negative, a.limbs},
                                 BigIntData{false, count.limbs});
    }
    if (a.is_zero()) return bigint_make(false, {});
    uint64_t bits = 0;
    if (!count_to_bits(count, bits)) {
        // The count is past 2^64: every bit drops. 0n, or -1n — an
        // arithmetic shift of a negative value fills with the sign.
        return a.negative ? bigint_make(true, {1}) : bigint_make(false, {});
    }
    if (bits >= a.bit_length()) {
        // The top bit — always set, and always dropped — decides: floor of a
        // positive is 0, ceil of a negative magnitude is 1, so -1n.
        return a.negative ? bigint_make(true, {1}) : bigint_make(false, {});
    }
    size_t whole = static_cast<size_t>(bits / 32);
    unsigned part = static_cast<unsigned>(bits % 32);
    std::vector<uint32_t> out(a.limbs.size() - whole);
    for (size_t i = whole; i < a.limbs.size(); ++i) {
        uint32_t cur = a.limbs[i] >> part;
        if (part != 0 && i + 1 < a.limbs.size()) {
            cur |= static_cast<uint32_t>(static_cast<uint64_t>(a.limbs[i + 1]) << (32 - part));
        }
        out[i - whole] = cur;
    }
    out = normalise(std::move(out));
    bool negative = a.negative;
    if (negative) {
        // Ceil the magnitude: any dropped bit rounds toward -inf.
        bool dropped_any = false;
        for (uint64_t i = 0; i < bits; ++i) {
            if (mag_bit(a.limbs, static_cast<size_t>(i))) {
                dropped_any = true;
                break;
            }
        }
        if (dropped_any) out = mag_add(out, {1});
    }
    if (out.empty()) negative = false;
    return bigint_make(negative, std::move(out));
}

JsValue bigint_bit_and(const BigIntData& a, const BigIntData& b) {
    BigIntData r = bit_op(a, b, '&');
    return bigint_make(r.negative, std::move(r.limbs));
}

JsValue bigint_bit_or(const BigIntData& a, const BigIntData& b) {
    BigIntData r = bit_op(a, b, '|');
    return bigint_make(r.negative, std::move(r.limbs));
}

JsValue bigint_bit_xor(const BigIntData& a, const BigIntData& b) {
    BigIntData r = bit_op(a, b, '^');
    return bigint_make(r.negative, std::move(r.limbs));
}

int bigint_compare(const BigIntData& a, const BigIntData& b) {
    if (a.is_zero() && b.is_zero()) return 0;
    if (a.negative != b.negative) return a.negative ? -1 : 1;
    int cmp = mag_compare(a.limbs, b.limbs);
    if (a.negative) cmp = -cmp;
    return cmp;
}

int bigint_compare_double(const BigIntData& a, double b) {
    // The caller has ruled NaN out; ±Infinity is decided by the sign alone.
    if (std::isinf(b)) return b > 0 ? -1 : 1;
    int sign_a = a.is_zero() ? 0 : (a.negative ? -1 : 1);
    int sign_b = b == 0.0 ? 0 : (b < 0 ? -1 : 1);
    if (sign_a != sign_b) return sign_a < sign_b ? -1 : 1;
    if (sign_a == 0) return 0;
    if (sign_a > 0) {
        // a < b exactly when a < ceil(b): an integer below b.
        BigIntData ceil_b = bigint_from_exact_double(std::ceil(b));
        int cmp = mag_compare(a.limbs, ceil_b.limbs);
        if (cmp != 0) return cmp;
        // Equal to ceil(b): equal to b only when b was already integral.
        return std::trunc(b) == b ? 0 : 1;
    }
    // Both negative: a < b exactly when |a| > floor(|b|).
    BigIntData floor_b = bigint_from_exact_double(std::floor(std::fabs(b)));
    int cmp = mag_compare(a.limbs, floor_b.limbs);
    if (cmp != 0) return cmp > 0 ? -1 : 1;
    return std::trunc(b) == b ? 0 : 1;
}

JsValue bigint_as_uint_n(uint64_t bits, const BigIntData& a) {
    if (!a.negative) {
        if (a.bit_length() <= bits) return bigint_make(false, a.limbs);
        // Low `bits` bits of a value that is wider: never wider than a.
        size_t whole = static_cast<size_t>(bits / 32);
        unsigned part = static_cast<unsigned>(bits % 32);
        size_t keep = std::min(whole + (part ? 1 : 0), a.limbs.size());
        std::vector<uint32_t> out(a.limbs.begin(), a.limbs.begin() + keep);
        if (part && out.size() > whole) out[whole] &= (1u << part) - 1;
        return bigint_make(false, normalise(std::move(out)));
    }
    // Negative: 2^bits - |a| when |a| fits, which needs the modulus itself —
    // past the ceiling that allocation is the refusal.
    if (a.bit_length() <= bits) {
        if (bits > kMaxBigIntBits) js_throw_range_error("Maximum BigInt size exceeded");
        std::vector<uint32_t> out = mag_sub(mag_pow2(bits), a.limbs);
        return bigint_make(false, std::move(out));
    }
    // |a| >= 2^bits: fold the low bits and subtract from 2^bits.
    size_t whole = static_cast<size_t>(bits / 32);
    unsigned part = static_cast<unsigned>(bits % 32);
    size_t keep = std::min(whole + (part ? 1 : 0), a.limbs.size());
    std::vector<uint32_t> low(a.limbs.begin(), a.limbs.begin() + keep);
    if (part && low.size() > whole) low[whole] &= (1u << part) - 1;
    low = normalise(std::move(low));
    if (low.empty()) return bigint_make(false, {});
    return bigint_make(false, mag_sub(mag_pow2(bits), low));
}

JsValue bigint_as_int_n(uint64_t bits, const BigIntData& a) {
    if (bits == 0) return bigint_make(false, {});
    // In range already: -2^(bits-1) <= a < 2^(bits-1).
    bool in_range;
    if (a.is_zero()) {
        in_range = true;
    } else if (!a.negative) {
        in_range = a.bit_length() <= bits - 1;
    } else {
        size_t bl = a.bit_length();
        if (bl < bits) {
            in_range = true;
        } else if (bl > bits) {
            in_range = false;
        } else {
            in_range = mag_is_pow2(a.limbs, bits - 1);  // |a| == 2^(bits-1)
        }
    }
    if (in_range) return bigint_make(a.negative, a.limbs);
    if (bits > kMaxBigIntBits) js_throw_range_error("Maximum BigInt size exceeded");
    // Wrap through the unsigned fold, then read the sign bit.
    JsValue as_uint = bigint_as_uint_n(bits, a);
    const BigIntData& u = *as_uint.big_int_value();
    bool sign_bit = mag_bit(u.limbs, static_cast<size_t>(bits - 1));
    if (!sign_bit) return bigint_make(false, u.limbs);
    std::vector<uint32_t> out = mag_sub(mag_pow2(bits), u.limbs);
    return bigint_make(true, std::move(out));
}

bool bigint_equal(const BigIntData& a, const BigIntData& b) {
    return bigint_compare(a, b) == 0;
}

}  // namespace litebird
