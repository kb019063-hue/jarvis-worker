// §32.6: the BigInt constructor, its prototype's four methods, and the
// asIntN/asUintN wrapping pair. The digits themselves live in BigInt.cpp;
// this file is the seam to script — conversion in, brand checks, radix
// validation, and the exact wording V8 answers with.

#include "litebird/js/BigInt.hpp"
#include "litebird/js/BuiltinsIntl.hpp"
#include "litebird/js/JsBuiltins.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/JsOps.hpp"
#include <cmath>

namespace litebird {

using Args = const std::vector<JsValue>&;

namespace {

// ToBigInt (§7.1.13) when allow_number is false (BigInt.asIntN / asUintN),
// or BigInt(value) (§21.2.1.1) conversion when allow_number is true.
JsValue to_bigint(const JsValue& value, bool allow_number) {
    JsValue v = value;
    if (v.is_object_like()) v = js_to_primitive(v, JsPrimitiveHint::Number);
    switch (v.type) {
        case JsType::BigInt:
            return v;
        case JsType::String:
            return bigint_from_string(v.string_val.view());
        case JsType::Number:
            if (allow_number) return bigint_from_number(v.number_val);
            js_throw_type_error("Cannot convert " + js_describe_thrown(v) + " to a BigInt");
        case JsType::Boolean:
            // true is 1n, false is 0n — the digit, not a sign.
            return v.bool_val ? bigint_make(false, {1}) : bigint_make(false, {});
        default:
            js_throw_type_error("Cannot convert " + js_describe_thrown(v) + " to a BigInt");
    }
}

// The receiver of a BigInt.prototype method: a primitive BigInt, or a
// wrapper of one — the same shape this_number takes in BuiltinsNumber.cpp.
JsValue this_bigint(const char* method) {
    const JsValue& me = JsValue::current_this();
    if (me.type == JsType::BigInt) return me;
    if (const JsValue* inner = js_wrapped_primitive(me); inner && inner->type == JsType::BigInt) {
        return *inner;
    }
    js_throw_type_error(std::string("BigInt.prototype.") + method +
                        " requires that 'this' be a BigInt");
}

// ToIndex (§7.1.13) for the `bits` of asIntN/asUintN: undefined and NaN are
// 0, a negative or over-2^53-1 value is V8's RangeError.
uint64_t to_index_bits(const JsValue& value) {
    if (value.is_undefined()) return 0;
    const double number = js_to_number(value);
    if (std::isnan(number) || number == 0.0) return 0;
    const double integer = std::trunc(number);
    if (integer < 0 || integer > 9007199254740991.0) {
        js_throw_range_error("Invalid value: not (convertible to) a safe integer");
    }
    return static_cast<uint64_t>(integer);
}

}  // namespace

void install_bigint_builtins(JsIntrinsics& realm) {
    JsObject* bp = realm.bigint_proto;

    // §32.6.4: BigInt.prototype has no [[BigIntData]] of its own —
    // `BigInt.prototype.valueOf()` is a TypeError in V8 — so the class stays
    // Plain and the brand reaches it only through the tag JsOps.cpp set at
    // the prototype's creation, next to Symbol.prototype's.

    // ---- Constructor ------------------------------------------------------
    // §21.2.1.1: BigInt implements [[Construct]] (so isConstructor(BigInt) is
    // true and `class extends BigInt` is accepted), and throws TypeError as its
    // very first step whenever NewTarget is not undefined.
    JsValue bigint_ctor = js_make_native("BigInt", 1, [](Args args) {
        if (JsValue::current_is_construct()) {
            js_throw_type_error("BigInt is not a constructor");
        }
        return to_bigint(args.empty() ? JsValue::make_undefined() : args[0],
                         /*allow_number=*/true);
    });
    bigint_ctor.define_property("prototype", js_object_value(bp), 0);
    js_define_hidden(bp, "constructor", bigint_ctor);

    // ---- Prototype methods ------------------------------------------------
    // Defined in the order the standard lists them (§32.6.3), which is the
    // order V8's ownKeys answers in: constructor, toLocaleString, toString,
    // valueOf.
    js_define_method(bp, "toLocaleString", 0, [](Args args) {
        const JsValue receiver = this_bigint("toLocaleString");
        return intl_to_locale_string_number(receiver, js_arg(args, 0), js_arg(args, 1));
    });
    js_define_method(bp, "toString", 0, [](Args args) {
        const BigIntData& digits = *this_bigint("toString").big_int_value();
        int radix = 10;
        const JsValue& radix_value = js_arg(args, 0);
        if (!radix_value.is_undefined()) {
            // ToIntegerOrInfinity, then the range: 36.9 truncates to 36 and
            // NaN truncates to 0, which is out of range like -1 is.
            const double integer = js_to_integer(js_to_number(radix_value));
            if (!(integer >= 2 && integer <= 36)) {
                js_throw_range_error("toString() radix argument must be between 2 and 36");
            }
            radix = static_cast<int>(integer);
        }
        return JsValue::make_string(bigint_to_string(digits, radix));
    });
    js_define_method(bp, "valueOf", 0, [](Args) {
        return this_bigint("valueOf");
    });

    // ---- asUintN / asIntN -------------------------------------------------
    js_define_method(bigint_ctor, "asUintN", 2, [](Args args) {
        const uint64_t bits = to_index_bits(js_arg(args, 0));
        const JsValue integer = to_bigint(js_arg(args, 1), /*allow_number=*/false);
        return bigint_as_uint_n(bits, *integer.big_int_value());
    });
    js_define_method(bigint_ctor, "asIntN", 2, [](Args args) {
        const uint64_t bits = to_index_bits(js_arg(args, 0));
        const JsValue integer = to_bigint(js_arg(args, 1), /*allow_number=*/false);
        return bigint_as_int_n(bits, *integer.big_int_value());
    });

    realm.add_global("BigInt", bigint_ctor);
}

}  // namespace litebird
