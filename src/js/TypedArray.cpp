// ArrayBuffer and the typed arrays.
//
// An ArrayBuffer is a byte buffer a script cannot read; a typed array is a
// window of fixed-width elements on one, and every write through it stores the
// element type's conversion of the value. The bytes live in C++ and not in the
// property table, so an instance carries a JsExotic that answers the indexed
// reads and writes, the index keys, `in`, `delete` and the key order — the hook
// Heap.hpp keeps for exactly this ("a NodeList also answers list[3]"). No file
// outside this one and JsInterpreter.cpp changes for the indexed behaviour,
// which is what let this phase be done beside the pull requests holding
// JsValue.cpp, Heap.cpp and JsEval.cpp.
//
// Elements are stored little-endian, as every browser does.

#include "litebird/js/TypedArray.hpp"
#include "litebird/js/BigInt.hpp"
#include "litebird/js/JsBuiltins.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/Heap.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace litebird {

namespace {

using Args = const std::vector<JsValue>&;

// ---------------------------------------------------------------------------
// Element types
// ---------------------------------------------------------------------------

enum class ElementType : uint8_t {
    Int8 = 0, Uint8, Uint8Clamped, Int16, Uint16, Int32, Uint32, Float32, Float64,
    BigInt64, BigUint64
};

constexpr int kElementTypeCount = kTypedArrayElementTypeCount;

constexpr bool is_bigint_element(ElementType type) {
    return type == ElementType::BigInt64 || type == ElementType::BigUint64;
}

constexpr int element_size(ElementType type) {
    switch (type) {
        case ElementType::Int8:
        case ElementType::Uint8:
        case ElementType::Uint8Clamped: return 1;
        case ElementType::Int16:
        case ElementType::Uint16: return 2;
        case ElementType::Int32:
        case ElementType::Uint32:
        case ElementType::Float32: return 4;
        case ElementType::Float64:
        case ElementType::BigInt64:
        case ElementType::BigUint64: return 8;
    }
    return 1;
}

const char* element_name(ElementType type) {
    switch (type) {
        case ElementType::Int8: return "Int8Array";
        case ElementType::Uint8: return "Uint8Array";
        case ElementType::Uint8Clamped: return "Uint8ClampedArray";
        case ElementType::Int16: return "Int16Array";
        case ElementType::Uint16: return "Uint16Array";
        case ElementType::Int32: return "Int32Array";
        case ElementType::Uint32: return "Uint32Array";
        case ElementType::Float32: return "Float32Array";
        case ElementType::Float64: return "Float64Array";
        case ElementType::BigInt64: return "BigInt64Array";
        case ElementType::BigUint64: return "BigUint64Array";
    }
    return "Uint8Array";
}

double to_integer_or_infinity(double value) {
    if (std::isnan(value)) return 0;
    if (std::isinf(value)) return value;
    return std::trunc(value);
}

uint32_t to_uint32(double value) {
    if (!std::isfinite(value) || value == 0) return 0;
    double wrapped = std::fmod(std::trunc(value), 4294967296.0);
    if (wrapped < 0) wrapped += 4294967296.0;
    return static_cast<uint32_t>(wrapped);
}

int32_t to_int32(double value) { return static_cast<int32_t>(to_uint32(value)); }
int16_t to_int16(double value) { return static_cast<int16_t>(static_cast<uint16_t>(to_uint32(value))); }
int8_t to_int8(double value) { return static_cast<int8_t>(static_cast<uint8_t>(to_uint32(value))); }
uint8_t to_uint8(double value) { return static_cast<uint8_t>(to_uint32(value)); }

// Uint8ClampedArray: round half to even, then clamp. Never wraps: 300 is 255
// and -4 is 0, where Uint8Array wraps both.
uint8_t to_uint8_clamped(double value) {
    if (std::isnan(value) || value <= 0) return 0;
    if (value >= 255) return 255;
    return static_cast<uint8_t>(std::nearbyint(value));
}

// ---------------------------------------------------------------------------
// Bytes, little-endian
// ---------------------------------------------------------------------------

double load_element(const uint8_t* base, ElementType type) {
    switch (type) {
        case ElementType::Int8: {
            int8_t v = 0;
            std::memcpy(&v, base, 1);
            return static_cast<double>(v);
        }
        case ElementType::Uint8:
        case ElementType::Uint8Clamped: {
            uint8_t v = 0;
            std::memcpy(&v, base, 1);
            return static_cast<double>(v);
        }
        case ElementType::Int16: {
            uint16_t raw = static_cast<uint16_t>(base[0]) | (static_cast<uint16_t>(base[1]) << 8);
            return static_cast<double>(static_cast<int16_t>(raw));
        }
        case ElementType::Uint16: {
            uint16_t raw = static_cast<uint16_t>(base[0]) | (static_cast<uint16_t>(base[1]) << 8);
            return static_cast<double>(raw);
        }
        case ElementType::Int32:
        case ElementType::Uint32: {
            uint32_t raw = static_cast<uint32_t>(base[0]) | (static_cast<uint32_t>(base[1]) << 8) |
                           (static_cast<uint32_t>(base[2]) << 16) | (static_cast<uint32_t>(base[3]) << 24);
            if (type == ElementType::Int32) return static_cast<double>(static_cast<int32_t>(raw));
            return static_cast<double>(raw);
        }
        case ElementType::Float32: {
            uint32_t raw = static_cast<uint32_t>(base[0]) | (static_cast<uint32_t>(base[1]) << 8) |
                           (static_cast<uint32_t>(base[2]) << 16) | (static_cast<uint32_t>(base[3]) << 24);
            float v = 0;
            std::memcpy(&v, &raw, 4);
            return static_cast<double>(v);
        }
        case ElementType::Float64: {
            uint64_t raw = 0;
            for (int i = 7; i >= 0; --i) raw = (raw << 8) | base[i];
            double v = 0;
            std::memcpy(&v, &raw, 8);
            return v;
        }
        case ElementType::BigInt64:
        case ElementType::BigUint64:
            return 0;
    }
    return 0;
}

void store_element(uint8_t* base, ElementType type, double value) {
    switch (type) {
        case ElementType::Int8: {
            int8_t v = to_int8(value);
            std::memcpy(base, &v, 1);
            return;
        }
        case ElementType::Uint8: {
            uint8_t v = to_uint8(value);
            std::memcpy(base, &v, 1);
            return;
        }
        case ElementType::Uint8Clamped: {
            uint8_t v = to_uint8_clamped(value);
            std::memcpy(base, &v, 1);
            return;
        }
        case ElementType::Int16: {
            uint16_t raw = static_cast<uint16_t>(to_int16(value));
            base[0] = static_cast<uint8_t>(raw & 0xFF);
            base[1] = static_cast<uint8_t>((raw >> 8) & 0xFF);
            return;
        }
        case ElementType::Uint16: {
            uint16_t raw = static_cast<uint16_t>(to_uint32(value) & 0xFFFF);
            base[0] = static_cast<uint8_t>(raw & 0xFF);
            base[1] = static_cast<uint8_t>((raw >> 8) & 0xFF);
            return;
        }
        case ElementType::Int32:
        case ElementType::Uint32: {
            uint32_t raw = static_cast<uint32_t>(to_int32(value));
            base[0] = static_cast<uint8_t>(raw & 0xFF);
            base[1] = static_cast<uint8_t>((raw >> 8) & 0xFF);
            base[2] = static_cast<uint8_t>((raw >> 16) & 0xFF);
            base[3] = static_cast<uint8_t>((raw >> 24) & 0xFF);
            return;
        }
        case ElementType::Float32: {
            float v = static_cast<float>(value);
            uint32_t raw = 0;
            std::memcpy(&raw, &v, 4);
            base[0] = static_cast<uint8_t>(raw & 0xFF);
            base[1] = static_cast<uint8_t>((raw >> 8) & 0xFF);
            base[2] = static_cast<uint8_t>((raw >> 16) & 0xFF);
            base[3] = static_cast<uint8_t>((raw >> 24) & 0xFF);
            return;
        }
        case ElementType::Float64: {
            uint64_t raw = 0;
            std::memcpy(&raw, &value, 8);
            for (int i = 0; i < 8; ++i) base[i] = static_cast<uint8_t>((raw >> (8 * i)) & 0xFF);
            return;
        }
        case ElementType::BigInt64:
        case ElementType::BigUint64:
            return;
    }
}

// ECMA-262 §7.1.13 ToBigInt: unlike BigInt(number), Number/Symbol/null/undefined throw TypeError.
JsValue to_bigint_element(const JsValue& value) {
    JsValue v = value;
    if (v.is_object_like()) v = js_to_primitive(v, JsPrimitiveHint::Number);
    if (v.type == JsType::BigInt) return v;
    if (v.type == JsType::String) return bigint_from_string(v.string_val.view());
    if (v.type == JsType::Boolean)
        return bigint_make(false, v.bool_val ? std::vector<uint32_t>{1} : std::vector<uint32_t>{});
    js_throw_type_error("Cannot convert " + js_describe_thrown(v) + " to a BigInt");
}

uint64_t bigint_to_uint64(const JsValue& value) {
    const BigIntData& integer = *value.big_int_value();
    uint64_t raw = integer.limbs.empty() ? 0 : integer.limbs[0];
    if (integer.limbs.size() > 1) raw |= uint64_t{integer.limbs[1]} << 32;
    if (integer.negative) raw = uint64_t{0} - raw;
    return raw;
}

uint64_t load_bigint_raw(const uint8_t* base) {
    uint64_t raw = 0;
    for (int i = 7; i >= 0; --i) raw = (raw << 8) | base[i];
    return raw;
}

JsValue raw_to_bigint_js(uint64_t raw, bool signed_value) {
    const bool negative = signed_value && (raw >> 63) != 0;
    const uint64_t magnitude = negative ? (uint64_t{0} - raw) : raw;
    return bigint_make(negative, {static_cast<uint32_t>(magnitude),
                                  static_cast<uint32_t>(magnitude >> 32)});
}

void store_bigint_raw(uint8_t* base, uint64_t raw) {
    for (int i = 0; i < 8; ++i) base[i] = static_cast<uint8_t>((raw >> (8 * i)) & 0xFF);
}

JsValue load_element_value(const uint8_t* base, ElementType type) {
    if (is_bigint_element(type))
        return raw_to_bigint_js(load_bigint_raw(base), type == ElementType::BigInt64);
    return JsValue::make_number(load_element(base, type));
}

struct CoercedElement {
    bool is_bigint{false};
    double number{0.0};
    uint64_t raw_bigint{0};
    JsValue js_value;
};

CoercedElement coerce_element(ElementType type, const JsValue& value) {
    if (is_bigint_element(type)) {
        JsValue bi = to_bigint_element(value);
        const uint64_t raw = bigint_to_uint64(bi);
        return CoercedElement{true, 0.0, raw, raw_to_bigint_js(raw, type == ElementType::BigInt64)};
    }
    const double number = js_to_number(value);
    return CoercedElement{false, number, 0, JsValue::make_number(number)};
}

void store_coerced_element(uint8_t* base, ElementType type, const CoercedElement& coerced) {
    if (is_bigint_element(type)) store_bigint_raw(base, coerced.raw_bigint);
    else store_element(base, type, coerced.number);
}

void store_element_raw_value(uint8_t* base, ElementType type, const JsValue& value) {
    if (is_bigint_element(type)) store_bigint_raw(base, bigint_to_uint64(value));
    else store_element(base, type, value.number_val);
}

// ---------------------------------------------------------------------------
// State behind the objects
// ---------------------------------------------------------------------------

struct ArrayBufferData {
    std::vector<uint8_t> bytes;
    std::size_t max_byte_length{0};
    bool resizable{false};
    bool immutable{false};
    bool detached{false};
    /// True for a `SharedArrayBuffer`: the same bytes and the same views, but a
    /// different prototype, a different brand to every method that asks for
    /// one, and a `grow` that may only grow.
    bool shared{false};
    /// A WebAssembly memory works on these bytes ([[ArrayBufferDetachKey]] is
    /// not undefined): only the memory detaches the buffer.
    bool external{false};
    /// A resizable external buffer grows its WebAssembly memory through this
    /// hook instead of resizing the vector behind the memory's back.
    ExternalBufferResize external_resize{nullptr};
    void* external_resize_context{nullptr};
    /// The owner that keeps an external memory (or its instance) alive while
    /// this buffer is reachable. The hook's context is owned by that object.
    JsObject* external_owner{nullptr};
    /// The one script object for these bytes, once one has been made: a buffer
    /// and the `buffer` of a view of it are the same object, as they are in a
    /// browser. Marked by every view that can still reach it, so the cell
    /// cannot be freed while a view of this buffer is alive.
    JsObject* owner_object{nullptr};
};

struct TypedArrayData {
    std::shared_ptr<ArrayBufferData> buffer;
    std::size_t byte_offset{0};
    std::size_t length{0};  // in elements (ignored when length_tracking is true)
    ElementType type{ElementType::Uint8};
    bool length_tracking{false};
};

/// A DataView: a window on a buffer with no element type — every read and
/// write names its own width, offset and byte order.
struct DataViewData {
    std::shared_ptr<ArrayBufferData> buffer;
    std::size_t byte_offset{0};
    std::size_t byte_length{0};  // ignored when length_tracking is true
    bool length_tracking{false};
};

// Effective view geometry over fixed, resizable, and detached buffers
// (ECMA-262 IsTypedArrayOutOfBounds / TypedArrayLength / IsViewOutOfBounds).
bool is_out_of_bounds(const TypedArrayData& data) {
    if (!data.buffer || data.buffer->detached) return true;
    const std::size_t buf_len = data.buffer->bytes.size();
    if (data.byte_offset > buf_len) return true;
    if (data.length_tracking) return false;
    const std::size_t byte_len = data.length * static_cast<std::size_t>(element_size(data.type));
    return data.byte_offset + byte_len > buf_len;
}

std::size_t effective_length(const TypedArrayData& data) {
    if (is_out_of_bounds(data)) return 0;
    if (!data.length_tracking) return data.length;
    const std::size_t remaining = data.buffer->bytes.size() - data.byte_offset;
    return remaining / static_cast<std::size_t>(element_size(data.type));
}

std::size_t effective_byte_length(const TypedArrayData& data) {
    return effective_length(data) * static_cast<std::size_t>(element_size(data.type));
}

std::size_t effective_byte_offset(const TypedArrayData& data) {
    return is_out_of_bounds(data) ? 0 : data.byte_offset;
}

bool is_out_of_bounds(const DataViewData& data) {
    if (!data.buffer || data.buffer->detached) return true;
    const std::size_t buf_len = data.buffer->bytes.size();
    if (data.byte_offset > buf_len) return true;
    if (data.length_tracking) return false;
    return data.byte_offset + data.byte_length > buf_len;
}

std::size_t effective_byte_length(const DataViewData& data) {
    if (is_out_of_bounds(data)) return 0;
    return data.length_tracking ? (data.buffer->bytes.size() - data.byte_offset) : data.byte_length;
}

uint8_t* elements_of(const TypedArrayData& data) {
    return data.buffer->bytes.data() + data.byte_offset;
}

const uint8_t* elements_of_const(const TypedArrayData& data) {
    return data.buffer->bytes.data() + data.byte_offset;
}

JsValue read_live(const TypedArrayData& data, std::size_t index) {
    if (index >= effective_length(data)) return JsValue::make_undefined();
    return load_element_value(
        elements_of_const(data) + index * static_cast<std::size_t>(element_size(data.type)),
        data.type);
}

constexpr std::size_t kMaxArrayBufferByteLength = 1ull << 31; // 2 GiB allocation ceiling

std::shared_ptr<ArrayBufferData> make_fixed_buffer(std::size_t byte_length) {
    if (byte_length > kMaxArrayBufferByteLength)
        js_throw_range_error("Array buffer allocation failed");
    auto buf = std::make_shared<ArrayBufferData>();
    try {
        buf->bytes.assign(byte_length, 0);
    } catch (const std::bad_alloc&) {
        js_throw_range_error("Array buffer allocation failed");
    }
    buf->max_byte_length = byte_length;
    buf->resizable = false;
    return buf;
}

void define_proto_accessor(JsObject* proto, const char* name, JsValue::NativeFn getter) {
    const std::string getter_name = std::string("get ") + name;
    JsValue fn = js_make_native(getter_name.c_str(), 0, std::move(getter));
    if (JsObject* cell = fn.function_cell()) cell->not_constructor = true;
    JsValue::make_object(proto).define_accessor(name, std::move(fn), JsValue::make_undefined(),
                                                PropertyMap::Configurable);
}

void define_non_ctor_method(JsObject* proto, const char* name, int arity, JsValue::NativeFn fn) {
    JsValue method = js_make_native(name, arity, std::move(fn));
    if (JsObject* cell = method.function_cell()) cell->not_constructor = true;
    js_define_hidden(proto, name, std::move(method));
}

// A canonical array index: digits only, no leading zero unless it is "0", and
// within 2^53-1. Anything else is an ordinary named property.
std::optional<std::size_t> parse_index(const std::string& name) {
    if (name.empty() || name.size() > 16) return std::nullopt;
    if (name.size() > 1 && name[0] == '0') return std::nullopt;
    std::size_t value = 0;
    for (char c : name) {
        if (c < '0' || c > '9') return std::nullopt;
        value = value * 10 + static_cast<std::size_t>(c - '0');
    }
    if (value > 9007199254740991ull) return std::nullopt;
    return value;
}

// ECMA-262 §7.1.21 CanonicalNumericIndexString(argument).
bool is_canonical_numeric_index(const std::string& name) {
    if (name.empty()) return false;
    const char c = name[0];
    if (c != '-' && (c < '0' || c > '9') && c != 'I' && c != 'N') return false;
    if (name == "-0" || name == "NaN" || name == "Infinity" || name == "-Infinity") return true;
    if (parse_index(name)) return true;
    const double number = js_to_number(JsValue::make_string(name));
    if (!std::isfinite(number)) return false;
    return js_number_to_string(number) == name;
}

std::shared_ptr<ArrayBufferData> buffer_of(const JsValue& value);
std::shared_ptr<TypedArrayData> view_of(const JsValue& value);

std::shared_ptr<DataViewData> dataview_of(const JsValue& value);
JsValue make_buffer_object(const std::shared_ptr<ArrayBufferData>& bytes);
/// The one script object for a buffer, so two views of it are `===`.
JsValue buffer_object_for(const std::shared_ptr<ArrayBufferData>& bytes);

// ---------------------------------------------------------------------------
// The exotics
// ---------------------------------------------------------------------------

/// The exotic every typed array carries: indexed access, `length`,
/// `byteLength`, `byteOffset`, key order, `in`, and the refusal to delete.
class TypedArrayView : public JsExotic {
public:
    explicit TypedArrayView(std::shared_ptr<TypedArrayData> data) : m_data(std::move(data)) {}

    const std::shared_ptr<TypedArrayData>& data() const { return m_data; }

    void trace(Heap& heap) override {
        // The buffer's script object, if there is one, is reachable from here:
        // `view.buffer` has to answer the same object every time.
        if (m_data->buffer->owner_object) heap.mark_object(m_data->buffer->owner_object);
    }

    bool get(JsObject* self, const std::string& name, JsValue& out) override {
        (void)self;
        if (const auto index = parse_index(name)) {
            if (*index >= effective_length(*m_data)) {
                out = JsValue::make_undefined();
                return true;
            }
            out = load_element_value(
                elements_of_const(*m_data) + *index * element_size(m_data->type), m_data->type);
            return true;
        }
        if (is_canonical_numeric_index(name)) {
            out = JsValue::make_undefined();
            return true;
        }
        return false;
    }

    SetResult set(JsObject* self, const std::string& name, const JsValue& value) override {
        (void)self;
        const auto index = parse_index(name);
        if (!index) {
            if (is_canonical_numeric_index(name)) {
                coerce_element(m_data->type, value);
                return SetResult::Handled;
            }
            return SetResult::NotHandled;
        }
        // An immutable backing store makes the indexed properties read-only;
        // return the refusal before coercing the assigned value.
        if (m_data->buffer->immutable) return SetResult::Refused;
        // §10.4.5.9 TypedArraySetElement: always coerce with ToBigInt/ToNumber first,
        // then check IsValidIntegerIndex against the live length so valueOf()
        // resizing the buffer either into bounds or out of bounds applies.
        const CoercedElement coerced = coerce_element(m_data->type, value);
        if (*index >= effective_length(*m_data)) return SetResult::Handled;
        store_coerced_element(elements_of(*m_data) + *index * element_size(m_data->type),
                              m_data->type, coerced);
        return SetResult::Handled;
    }

    bool define_own_property(JsObject* self, const std::string& name,
                             bool wants_accessor, bool has_writable, bool writable,
                             bool has_enumerable, bool enumerable,
                             bool has_configurable, bool configurable,
                             bool has_value, const JsValue& value, bool& result) override {
        (void)self;
        if (!is_canonical_numeric_index(name)) return false;
        const auto index = parse_index(name);
        if (!index || *index >= effective_length(*m_data)) {
            result = false;
            return true;
        }
        if (m_data->buffer->immutable) {
            const JsValue current = load_element_value(
                elements_of_const(*m_data) + *index * element_size(m_data->type), m_data->type);
            if (wants_accessor ||
                (has_enumerable && !enumerable) ||
                (has_configurable && configurable) ||
                (has_writable && writable) ||
                (has_value && !js_same_value(value, current))) {
                result = false;
                return true;
            }
            result = true;
            return true;
        }
        if (wants_accessor ||
            (has_configurable && !configurable) ||
            (has_enumerable && !enumerable) ||
            (has_writable && !writable)) {
            result = false;
            return true;
        }
        if (has_value) {
            const CoercedElement coerced = coerce_element(m_data->type, value);
            if (*index < effective_length(*m_data)) {
                store_coerced_element(elements_of(*m_data) + *index * element_size(m_data->type),
                                      m_data->type, coerced);
            }
        }
        result = true;
        return true;
    }

    bool has(JsObject* self, const std::string& name) override {
        (void)self;
        const auto index = parse_index(name);
        return index && *index < effective_length(*m_data);
    }

    bool blocks_prototype(JsObject* self, const std::string& name) override {
        (void)self;
        return is_canonical_numeric_index(name);
    }

    bool remove(JsObject* self, const std::string& name, bool& result) override {
        (void)self;
        const auto index = parse_index(name);
        if (!index) {
            if (is_canonical_numeric_index(name)) {
                result = true;
                return true;
            }
            return false;
        }
        if (*index >= effective_length(*m_data)) {
            result = true;
            return true;
        }
        // An in-bounds element is not configurable: `delete ta[0]` is false,
        // and a strict-mode delete throws on it.
        result = false;
        return true;
    }

    void keys(JsObject* self, std::vector<std::string>& out) override {
        (void)self;
        const std::size_t len = effective_length(*m_data);
        out.reserve(out.size() + len);
        for (std::size_t i = 0; i < len; ++i) out.push_back(std::to_string(i));
    }

    bool computed_property(JsObject* self, const std::string& name, bool& enumerable,
                           bool& writable) override {
        (void)self;
        const auto index = parse_index(name);
        if (!index || *index >= effective_length(*m_data)) return false;
        enumerable = true;
        writable = !m_data->buffer->immutable;
        return true;
    }

private:
    std::shared_ptr<TypedArrayData> m_data;
};

/// The exotic an ArrayBuffer carries: the backing byte storage. `byteLength`,
/// `maxByteLength`, `resizable`, and `detached` are prototype accessors on
/// `ArrayBuffer.prototype`.
class ArrayBufferHolder : public JsExotic {
public:
    explicit ArrayBufferHolder(std::shared_ptr<ArrayBufferData> data) : m_data(std::move(data)) {}

    const std::shared_ptr<ArrayBufferData>& data() const { return m_data; }

    void trace(Heap& heap) override {
        if (m_data->owner_object) heap.mark_object(m_data->owner_object);
        if (m_data->external_owner) heap.mark_object(m_data->external_owner);
    }

    bool get(JsObject* self, const std::string& name, JsValue& out) override {
        (void)self;
        (void)name;
        (void)out;
        return false;
    }

private:
    std::shared_ptr<ArrayBufferData> m_data;
};

std::shared_ptr<TypedArrayData> view_of(const JsValue& value) {
    if (!value.is_object_like() || !value.object_val || !value.object_val->exotic) return nullptr;
    auto view = std::dynamic_pointer_cast<TypedArrayView>(value.object_val->exotic);
    return view ? view->data() : nullptr;
}

std::shared_ptr<ArrayBufferData> buffer_of(const JsValue& value) {
    if (!value.is_object_like() || !value.object_val || !value.object_val->exotic) return nullptr;
    auto holder = std::dynamic_pointer_cast<ArrayBufferHolder>(value.object_val->exotic);
    return holder ? holder->data() : nullptr;
}

// The two brands a buffer can have. `buffer_of` answers for either, because a
// view does not care which it is looking through; every method that is only one
// buffer's asks for that one, and §25.1/§25.3 make the other a TypeError.
std::shared_ptr<ArrayBufferData> array_buffer_of(const JsValue& value) {
    auto buffer = buffer_of(value);
    return buffer && !buffer->shared ? buffer : nullptr;
}

std::shared_ptr<ArrayBufferData> shared_buffer_of(const JsValue& value) {
    auto buffer = buffer_of(value);
    return buffer && buffer->shared ? buffer : nullptr;
}

// ---------------------------------------------------------------------------
// Making the objects
// ---------------------------------------------------------------------------

struct TypedArrayRealm {
    JsObject* array_buffer_proto{nullptr};
    JsObject* array_buffer_ctor_cell{nullptr};
    JsObject* shared_array_buffer_proto{nullptr};
    JsObject* shared_array_buffer_ctor_cell{nullptr};
    JsObject* dataview_proto{nullptr};
    JsObject* typed_array_proto{nullptr};
    JsObject* protos[kElementTypeCount]{};
    // The intrinsic constructor of each element type: the default that
    // SpeciesConstructor falls back to in TypedArraySpeciesCreate (§23.2.4.1).
    JsObject* ctor_cells[kElementTypeCount]{};
    JsObject* typed_array_ctor_cell{nullptr};  // %TypedArray%'s function cell
};

// Per-JsIntrinsics typed-array prototypes so main pages, iframes, and Workers
// each get their own ArrayBuffer/TypedArray prototypes without racing on one
// process-wide struct. The map is process-lifetime (raw non-owning pointers,
// rooted by each realm's global environment) so exit never races heap teardown.
TypedArrayRealm& typed_array_realm_for(const JsIntrinsics* key) {
    thread_local const JsIntrinsics* cached_key = nullptr;
    thread_local TypedArrayRealm* cached_val = nullptr;
    if (cached_key == key && cached_val) return *cached_val;
    static auto* mu = new std::mutex();
    static auto* table = new std::unordered_map<const JsIntrinsics*, TypedArrayRealm>();
    std::lock_guard<std::mutex> lock(*mu);
    TypedArrayRealm& entry = (*table)[key];
    cached_key = key;
    cached_val = &entry;
    return entry;
}

TypedArrayRealm& realm() { return typed_array_realm_for(&JsIntrinsics::get()); }

JsValue allocate_buffer_object(const std::shared_ptr<ArrayBufferData>& bytes) {
    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = bytes->shared ? realm().shared_array_buffer_proto
                                    : realm().array_buffer_proto;
    bytes->owner_object = cell;
    cell->exotic = std::make_shared<ArrayBufferHolder>(bytes);
    return JsValue::make_object(cell);
}

// `new ArrayBuffer(4)` and the `buffer` of a view of it are the same object:
// every path to a buffer goes through `buffer_object_for`, which is the only
// place one is made.
JsValue make_buffer_object(const std::shared_ptr<ArrayBufferData>& bytes);

// A buffer has one script object however many views point at it, and whether
// it was reached by `new ArrayBuffer` or by `view.buffer`. The pointer lives on
// the buffer's own data, so there is no table to grow and nothing to prune:
// every view marks the object while it can still reach it (`trace`), which is
// what keeps `dv.buffer === buf` true after the caller drops `buf`.
JsValue buffer_object_for(const std::shared_ptr<ArrayBufferData>& bytes) {
    if (bytes->owner_object) return JsValue::make_object(bytes->owner_object);
    return allocate_buffer_object(bytes);
}

JsValue make_buffer_object(const std::shared_ptr<ArrayBufferData>& bytes) {
    return buffer_object_for(bytes);
}

JsValue make_view_object(std::shared_ptr<TypedArrayData> data, JsObject* proto) {
    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = proto;
    cell->exotic = std::make_shared<TypedArrayView>(data);
    return JsValue::make_object(cell);
}

/// `ToIndex(value)` (§7.1.13), in this engine's sentence: a negative or
/// too-large number is a RangeError, and a Symbol is the TypeError ToNumber
/// gives it. `word` is what the sentence calls the number — an index, a
/// length, a byteOffset — because one message for all three reads wrong on at
/// least two of them. Defined below, with the DataView helpers.
std::size_t to_index(const JsValue& value, const char* what, const char* word = "index");

std::shared_ptr<TypedArrayData> require_view(const JsValue& value, const char* what) {
    auto data = view_of(value);
    if (!data) js_throw_type_error(std::string(what) + ": receiver is not a typed array");
    if (is_out_of_bounds(*data))
        js_throw_type_error(std::string(what) + ": the buffer was detached or resized out of bounds");
    return data;
}

/// The begin/end pair of a method whose first range argument is at `first`.
/// `slice(1)` has begin at 0; `fill(7, 1)` has it at 1, because 7 is the value.
void clamp_range(Args args, std::size_t first, std::size_t length, std::size_t& begin,
                 std::size_t& end) {
    const double relative_begin = args.size() > first && !args[first].is_undefined()
                                      ? to_integer_or_infinity(js_to_number(args[first]))
                                      : 0;
    const double relative_end = args.size() > first + 1 && !args[first + 1].is_undefined()
                                    ? to_integer_or_infinity(js_to_number(args[first + 1]))
                                    : static_cast<double>(length);
    // A relative index counts from the end when it is negative, and is then
    // clamped to [0, length] — the standard's RelativeIndex+Clamp.
    auto clamp = [length](double value) -> std::size_t {
        double index = value;
        if (index < 0) index += static_cast<double>(length);
        if (index < 0) index = 0;
        if (index > static_cast<double>(length)) index = static_cast<double>(length);
        return static_cast<std::size_t>(index);
    };
    begin = clamp(relative_begin);
    end = clamp(relative_end);
    if (end < begin) end = begin;
}

/// A view over a whole buffer (or a window of it), checked as the standard does.
std::shared_ptr<TypedArrayData> make_view_data(std::shared_ptr<ArrayBufferData> buffer,
                                               std::size_t byte_offset, std::size_t length,
                                               bool length_tracking, ElementType type,
                                               const char* what) {
    const std::size_t size = static_cast<std::size_t>(element_size(type));
    if (buffer->detached) js_throw_type_error(std::string(what) + ": the buffer was detached");
    if (byte_offset % size != 0)
        js_throw_range_error(std::string(what) + ": the byteOffset is not a multiple of the element size");
    const std::size_t available = buffer->bytes.size() > byte_offset ? buffer->bytes.size() - byte_offset : 0;
    if (buffer->bytes.size() < byte_offset || (!length_tracking && length > available / size))
        js_throw_range_error(std::string(what) + ": the view is larger than the buffer");
    auto data = std::make_shared<TypedArrayData>();
    data->buffer = std::move(buffer);
    data->byte_offset = byte_offset;
    data->length = length_tracking ? 0 : length;
    data->type = type;
    data->length_tracking = length_tracking;
    return data;
}

ElementType registered_type(const JsValue& constructor, ElementType fallback) {
    JsValue marker = constructor.get_property("__typedarray_kind__");
    if (marker.type != JsType::Number) return fallback;
    const int kind = static_cast<int>(marker.number_val);
    if (kind < 0 || kind >= kElementTypeCount) return fallback;
    return static_cast<ElementType>(kind);
}

/// The element type of the current construction: from `new.target` where there
/// is one (so `new List()` for `class List extends Uint8Array` is a Uint8Array
/// view with List's prototype), else from the constructor itself.
ElementType current_element_type(ElementType self) {
    const JsValue* target = JsValue::current_new_target();
    if (target && !target->is_undefined()) return registered_type(*target, self);
    return self;
}

/// §10.2.1.1 / §23.2.5.1 and the rest: a built-in constructor is not callable,
/// only constructible. `Map()` and `new Uint8Array(4)` without its `new` were
/// both ordinary calls here, which made them make an object out of nothing --
/// where V8 refuses with `Constructor Map requires 'new'`.
///
/// Only the *call* form is refused. A derived construction (`class MyMap
/// extends Map`) reaches this same native through `[[Construct]]` with
/// `new.target` set, and `Reflect.construct(Uint8Array, [4])` reaches it with
/// no `new` in the source at all; both are legal and both must keep working,
/// which is why this asks `requires_new()` and not `current_is_construct()`
/// (the latter is also false for a `Reflect.construct` and would have taken
/// that away).
void require_new(const char* name) {
    if (JsValue::current_requires_new()) {
        js_throw_type_error(std::string("Constructor ") + name + " requires 'new'");
    }
}

JsValue construct_view(Args args, ElementType self_type) {
    const ElementType type = current_element_type(self_type);
    const char* what = element_name(type);
    require_new(what);
    const JsValue& first = js_arg(args, 0);

    // Resolve NewTarget.prototype lazily (only once argument coercion and
    // validation succeed), per §23.2.5.1 AllocateTypedArray ordering.
    const JsValue* derived = nullptr;
    auto resolve_derived = [&]() {
        derived = JsValue::current_is_construct() ? JsValue::current_derived_this() : nullptr;
    };
    auto finish = [&](std::shared_ptr<TypedArrayData> data) {
        if (!derived) resolve_derived();
        if (derived && derived->object_val) {
            JsObject* cell = derived->object_val.get();
            cell->exotic = std::make_shared<TypedArrayView>(data);
            return JsValue::make_object(cell);
        }
        // §23.2.5.1 through §10.1.14: the default prototype is the kind's
        // intrinsic of the realm the newTarget names (or the callee's, or
        // the current one), not whichever realm is current when the view is
        // made.
        JsObject* proto = typed_array_realm_for(JsValue::default_proto_realm())
                              .protos[static_cast<int>(type)];
        if (!proto) proto = realm().protos[static_cast<int>(type)];
        return make_view_object(std::move(data), proto);
    };

    if (first.is_undefined()) {
        resolve_derived();
        auto data = std::make_shared<TypedArrayData>();
        data->buffer = make_fixed_buffer(0);
        data->type = type;
        return finish(std::move(data));
    }
    if (auto buffer = buffer_of(first)) {
        const std::size_t size = static_cast<std::size_t>(element_size(type));
        const std::size_t offset =
            args.size() > 1 ? to_index(args[1], what, "byteOffset") : 0;
        const bool has_length = args.size() > 2 && !args[2].is_undefined();
        std::size_t length = has_length ? to_index(args[2], what, "length") : 0;
        if (buffer->detached)
            js_throw_type_error(std::string(what) + ": the buffer was detached");
        if (offset % size != 0)
            js_throw_range_error(std::string(what) + ": the byteOffset is not a multiple of the element size");
        bool length_tracking = false;
        if (!has_length) {
            if (buffer->resizable) {
                if (buffer->bytes.size() < offset)
                    js_throw_range_error(std::string(what) + ": the byteOffset is past the end of the buffer");
                length_tracking = true;
            } else {
                if (buffer->bytes.size() < offset)
                    js_throw_range_error(std::string(what) + ": the byteOffset is past the end of the buffer");
                if ((buffer->bytes.size() - offset) % size != 0)
                    js_throw_range_error(std::string(what) +
                                         ": the buffer length is not a multiple of the element size");
                length = (buffer->bytes.size() - offset) / size;
            }
        } else {
            if (length > (std::numeric_limits<std::size_t>::max() - offset) / size ||
                offset + length * size > buffer->bytes.size()) {
                js_throw_range_error(std::string(what) + ": the view runs past the end of the buffer");
            }
        }
        // §23.2.5.1.3 step 6: AllocateTypedArray resolves NewTarget.prototype,
        // whose getter may detach or resize the buffer before binding.
        resolve_derived();
        if (!has_length && !buffer->resizable) {
            if (buffer->detached)
                js_throw_type_error(std::string(what) + ": the buffer was detached");
            if (buffer->bytes.size() < offset)
                js_throw_range_error(std::string(what) + ": the byteOffset is past the end of the buffer");
            if ((buffer->bytes.size() - offset) % size != 0)
                js_throw_range_error(std::string(what) +
                                     ": the buffer length is not a multiple of the element size");
            length = (buffer->bytes.size() - offset) / size;
        }
        return finish(make_view_data(std::move(buffer), offset, length, length_tracking, type, what));
    }
    if (auto other = view_of(first)) {
        if (is_out_of_bounds(*other))
            js_throw_type_error(std::string(what) + ": the source buffer was detached or resized out of bounds");
        if (is_bigint_element(type) != is_bigint_element(other->type))
            js_throw_type_error(std::string(what) + ": cannot mix BigInt and other types");
        const std::size_t count = effective_length(*other);
        const std::size_t size = static_cast<std::size_t>(element_size(type));
        if (count > kMaxArrayBufferByteLength / size)
            js_throw_range_error(std::string(what) + ": the length is too large");
        resolve_derived();
        auto data = std::make_shared<TypedArrayData>();
        data->buffer = make_fixed_buffer(count * size);
        data->length = count;
        data->type = type;
        if (is_bigint_element(type)) {
            if (count > 0) std::memcpy(elements_of(*data), elements_of_const(*other), count * size);
        } else {
            for (std::size_t i = 0; i < count; ++i) {
                store_element(elements_of(*data) + i * size, type,
                              load_element(elements_of_const(*other) + i * element_size(other->type),
                                           other->type));
            }
        }
        return finish(std::move(data));
    }
    if (first.is_object_like()) {
        // §23.2.5.1.1 / §23.2.5.1.4: collect raw values or length first,
        // allocate buffer before converting elements with ToBigInt/ToNumber so element
        // coercions cannot alter the iterator length, and validate length limit.
        const std::size_t elem_size = static_cast<std::size_t>(element_size(type));
        std::vector<JsValue> raw_values;
        JsValue iterator_method;
        if (js_iterator_method(first, iterator_method)) {
            iterate_with_method(first, iterator_method, [&](const JsValue& value) {
                raw_values.push_back(value);
                return true;
            });
            if (raw_values.size() > kMaxArrayBufferByteLength / elem_size)
                js_throw_range_error(std::string(what) + ": the length is too large");
        } else {
            const double count_d = to_integer_or_infinity(js_to_number(first.get_property("length")));
            const double clamped = std::min(std::max(count_d, 0.0), 9007199254740991.0);
            if (clamped > static_cast<double>(kMaxArrayBufferByteLength / elem_size))
                js_throw_range_error(std::string(what) + ": the length is too large");
            const std::size_t count = static_cast<std::size_t>(clamped);
            raw_values.reserve(count);
            for (std::size_t i = 0; i < count; ++i)
                raw_values.push_back(first.get_property(std::to_string(i)));
        }
        resolve_derived();
        auto data = std::make_shared<TypedArrayData>();
        data->buffer = make_fixed_buffer(raw_values.size() * elem_size);
        data->length = raw_values.size();
        data->type = type;
        for (std::size_t i = 0; i < raw_values.size(); ++i)
            store_coerced_element(elements_of(*data) + i * elem_size, type,
                                  coerce_element(type, raw_values[i]));
        return finish(std::move(data));
    }

    const std::size_t length_number = to_index(first, what, "length");
    const std::size_t elem_size = static_cast<std::size_t>(element_size(type));
    if (length_number > kMaxArrayBufferByteLength / elem_size)
        js_throw_range_error(std::string(what) + ": the length is too large");
    resolve_derived();
    auto data = std::make_shared<TypedArrayData>();
    data->length = length_number;
    data->type = type;
    data->buffer = make_fixed_buffer(data->length * elem_size);
    return finish(std::move(data));
}

/// The first argument of a method that iterates: a function, or a TypeError
/// naming the method that wanted one.
JsValue require_callback(Args args, const char* what) {
    const JsValue callback = js_arg(args, 0);
    if (!callback.is_function())
        js_throw_type_error(std::string(what) + ": the callback is not callable");
    return callback;
}

JsValue make_iterator(const JsValue& view, int kind) {
    // Array and typed-array iterators have the same intrinsic prototype and
    // next method. Keep the view in the collector-visible iterator roots, not
    // in an opaque native closure: it in turn traces the buffer object.
    auto position = std::make_shared<std::size_t>(0);
    return js_make_iterator([position, kind](const std::vector<JsValue>& roots, JsValue& value) {
        auto data = view_of(roots.front());
        if (is_out_of_bounds(*data))
            js_throw_type_error("TypedArray iterator: the underlying buffer was detached or resized out of bounds");
        if (*position >= effective_length(*data)) return false;
        const std::size_t index = (*position)++;
        if (kind == 0) {
            value = JsValue::make_number(static_cast<double>(index));
        } else {
            const JsValue element = load_element_value(
                elements_of_const(*data) + index * element_size(data->type), data->type);
            value = kind == 1 ? element
                : JsValue::make_array({JsValue::make_number(static_cast<double>(index)), element});
        }
        return true;
    }, {view}, JsIntrinsics::get().array_iterator_proto);
}

// ---------------------------------------------------------------------------
// DataView
// ---------------------------------------------------------------------------

// A typed array fixes three things at construction: its element width, its
// offset and the fact that its bytes are little-endian. A DataView fixes none
// of them — every call names its own offset, and anything wider than a byte
// also names its byte order — so it is the only way to read a buffer that some
// other program wrote big-endian, or to read a `float` at offset 3.

std::uint64_t assemble(const std::uint8_t* base, std::size_t width, bool little_endian) {
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < width; ++i) {
        // Big-endian puts the first byte in the most significant position;
        // little-endian puts it in the least, so it is read last.
        const std::size_t at = little_endian ? width - 1 - i : i;
        value = (value << 8) | base[at];
    }
    return value;
}

void scatter(std::uint8_t* base, std::size_t width, std::uint64_t value, bool little_endian) {
    for (std::size_t i = 0; i < width; ++i) {
        const std::size_t at = little_endian ? i : width - 1 - i;
        base[at] = static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF);
    }
}

// The bytes are assembled into one unsigned integer in the order asked for,
// and only then reinterpreted, so the two byte orders differ in one place.
double dataview_load(const std::uint8_t* base, ElementType type, bool little_endian) {
    const std::uint64_t raw = assemble(base, static_cast<std::size_t>(element_size(type)), little_endian);
    switch (type) {
        case ElementType::Int8:
            return static_cast<double>(static_cast<std::int8_t>(raw));
        case ElementType::Uint8:
        case ElementType::Uint8Clamped:
            return static_cast<double>(static_cast<std::uint8_t>(raw));
        case ElementType::Int16:
            return static_cast<double>(static_cast<std::int16_t>(raw));
        case ElementType::Uint16:
            return static_cast<double>(static_cast<std::uint16_t>(raw));
        case ElementType::Int32:
            return static_cast<double>(static_cast<std::int32_t>(raw));
        case ElementType::Uint32:
            return static_cast<double>(static_cast<std::uint32_t>(raw));
        case ElementType::Float32: {
            const std::uint32_t bits = static_cast<std::uint32_t>(raw);
            float value = 0.0f;
            std::memcpy(&value, &bits, sizeof value);
            return static_cast<double>(value);
        }
        case ElementType::Float64: {
            double value = 0.0;
            std::memcpy(&value, &raw, sizeof value);
            return value;
        }
        case ElementType::BigInt64:
        case ElementType::BigUint64:
            return 0.0;
    }
    return 0.0;
}

// The write side uses the same conversions a typed array of that element type
// uses, so `setUint8(0, 258)` stores 2 and `setInt8(0, 200)` stores -56: a
// DataView has no element type, but a setter names one.
void dataview_store(std::uint8_t* base, ElementType type, double value, bool little_endian) {
    std::uint64_t raw = 0;
    switch (type) {
        case ElementType::Int8:
            raw = static_cast<std::uint8_t>(to_int8(value));
            break;
        case ElementType::Uint8:
            raw = to_uint8(value);
            break;
        case ElementType::Uint8Clamped:
            raw = to_uint8_clamped(value);
            break;
        case ElementType::Int16:
            raw = static_cast<std::uint16_t>(to_int16(value));
            break;
        case ElementType::Uint16:
            raw = static_cast<std::uint16_t>(to_uint32(value));
            break;
        case ElementType::Int32:
            raw = static_cast<std::uint32_t>(to_int32(value));
            break;
        case ElementType::Uint32:
            raw = to_uint32(value);
            break;
        case ElementType::Float32: {
            const float narrowed = static_cast<float>(value);
            std::uint32_t bits = 0;
            std::memcpy(&bits, &narrowed, sizeof bits);
            raw = bits;
            break;
        }
        case ElementType::Float64:
            std::memcpy(&raw, &value, sizeof raw);
            break;
        case ElementType::BigInt64:
        case ElementType::BigUint64:
            return;
    }
    scatter(base, static_cast<std::size_t>(element_size(type)), raw, little_endian);
}

/// The exotic a DataView carries: the backing window. `buffer`, `byteLength`,
/// and `byteOffset` are prototype accessors on `DataView.prototype`.
class DataViewHolder : public JsExotic {
public:
    explicit DataViewHolder(std::shared_ptr<DataViewData> data) : m_data(std::move(data)) {}

    const std::shared_ptr<DataViewData>& data() const { return m_data; }

    void trace(Heap& heap) override {
        if (m_data->buffer->owner_object) heap.mark_object(m_data->buffer->owner_object);
    }

    bool get(JsObject* self, const std::string& name, JsValue& out) override {
        (void)self;
        (void)name;
        (void)out;
        return false;
    }

private:
    std::shared_ptr<DataViewData> m_data;
};

std::shared_ptr<DataViewData> dataview_of(const JsValue& value) {
    if (!value.is_object_like() || !value.object_val || !value.object_val->exotic) return nullptr;
    auto holder = std::dynamic_pointer_cast<DataViewHolder>(value.object_val->exotic);
    return holder ? holder->data() : nullptr;
}

std::shared_ptr<DataViewData> require_dataview_slot(const JsValue& value, const char* what) {
    auto data = dataview_of(value);
    if (!data) js_throw_type_error(std::string(what) + ": receiver is not a DataView");
    return data;
}

std::shared_ptr<DataViewData> require_dataview(const JsValue& value, const char* what) {
    auto data = require_dataview_slot(value, what);
    if (is_out_of_bounds(*data))
        js_throw_type_error(std::string(what) + ": the buffer was detached or resized out of bounds");
    return data;
}

/// ToIndex for an offset or byte length: NaN is 0, a negative or an infinite
/// value is a RangeError, and the result is a whole number of bytes.
std::size_t to_index(const JsValue& value, const char* what, const char* word) {
    if (value.is_undefined()) return 0;
    const double number = js_to_number(value);
    if (std::isnan(number) || number == 0.0) return 0;
    const double integer = std::trunc(number);
    if (integer < 0)
        js_throw_range_error(std::string(what) + ": the " + word + " must not be negative");
    if (integer > 9007199254740991.0)
        js_throw_range_error(std::string(what) + ": the " + word + " is out of range");
    return static_cast<std::size_t>(integer);
}

bool little_endian_of(Args args, std::size_t index) {
    return args.size() > index && args[index].is_truthy();
}

uint8_t* dataview_bytes(const DataViewData& data) {
    return data.buffer->bytes.data() + data.byte_offset;
}

void check_dataview_range(const DataViewData& data, std::size_t offset, std::size_t width,
                          const char* what) {
    if (is_out_of_bounds(data))
        js_throw_type_error(std::string(what) + ": the buffer was detached or resized out of bounds");
    const std::size_t len = effective_byte_length(data);
    if (offset > len || width > len - offset)
        js_throw_range_error(std::string(what) + ": the offset is past the end of the view");
}

JsValue construct_data_view(Args args) {
    auto buffer = buffer_of(js_arg(args, 0));
    if (!buffer)
        js_throw_type_error("DataView: the first argument must be an ArrayBuffer");
    const std::size_t offset =
        args.size() > 1 && !args[1].is_undefined() ? to_index(args[1], "DataView") : 0;
    if (buffer->detached)
        js_throw_type_error("DataView: the buffer was detached");
    std::size_t buffer_byte_length = buffer->bytes.size();
    if (offset > buffer_byte_length)
        js_throw_range_error("DataView: the byteOffset is past the end of the buffer");
    const bool has_length = args.size() > 2 && !args[2].is_undefined();
    std::size_t length = 0;
    bool length_tracking = false;
    if (has_length) {
        length = to_index(args[2], "DataView");
        if (buffer->detached)
            js_throw_type_error("DataView: the buffer was detached");
        buffer_byte_length = buffer->bytes.size();
        if (offset > buffer_byte_length || length > buffer_byte_length - offset)
            js_throw_range_error("DataView: the byteLength runs past the end of the buffer");
    } else if (buffer->resizable) {
        length_tracking = true;
    } else {
        length = buffer_byte_length - offset;
    }
    // §25.3.2.1 step 10: OrdinaryCreateFromConstructor(NewTarget, "%DataView.prototype%", ...).
    // Accessing newTarget.prototype may invoke a getter that detaches or resizes the buffer.
    const JsValue* derived = JsValue::current_is_construct() ? JsValue::current_derived_this() : nullptr;
    // Steps 11-15: re-validate detachment and buffer bounds after NewTarget prototype lookup.
    if (buffer->detached)
        js_throw_type_error("DataView: the buffer was detached");
    buffer_byte_length = buffer->bytes.size();
    if (offset > buffer_byte_length)
        js_throw_range_error("DataView: the byteOffset is past the end of the buffer");
    if (has_length) {
        if (length > buffer_byte_length - offset)
            js_throw_range_error("DataView: the byteLength runs past the end of the buffer");
    } else if (!buffer->resizable) {
        length = buffer_byte_length - offset;
    }
    auto data = std::make_shared<DataViewData>();
    data->buffer = std::move(buffer);
    data->byte_offset = offset;
    data->byte_length = length;
    data->length_tracking = length_tracking;
    if (derived && derived->object_val) {
        JsObject* cell = derived->object_val.get();
        cell->exotic = std::make_shared<DataViewHolder>(data);
        return JsValue::make_object(cell);
    }
    JsObject* cell = Heap::default_heap().allocate_object();
    // §25.3.2.1 step 10 through §10.1.14: %DataView.prototype% of the realm
    // the newTarget names when its own `prototype` was not usable.
    JsObject* default_proto = typed_array_realm_for(JsValue::default_proto_realm()).dataview_proto;
    cell->prototype = default_proto ? default_proto : realm().dataview_proto;
    cell->exotic = std::make_shared<DataViewHolder>(data);
    return JsValue::make_object(cell);
}

// Binary16, ES2025's half-width data-view pair (§25.3.4.6 `getFloat16`,
// §25.3.4.29 `setFloat16`). The value a store keeps is ToFloat16 of the
// number, which is what `Math.f16round` answers (`js_to_float16`), and the two
// bytes it writes are that value's IEEE 754 binary16 encoding. Rounding is not
// done here: a binary16 value is exact in binary64, so the split below only
// rearranges bits.
std::uint16_t binary16_bits(double x) {
    const double value = js_to_float16(x);
    if (std::isnan(value)) return 0x7e00;  // one quiet NaN; no payload is fixed
    const std::uint16_t sign = std::signbit(value) ? 0x8000 : 0;
    if (value == 0.0) return sign;
    if (std::isinf(value)) return static_cast<std::uint16_t>(sign | 0x7c00);
    const double magnitude = std::fabs(value);
    int exponent = 0;
    const double fraction = std::frexp(magnitude, &exponent);
    if (exponent >= -13) {  // 2^-14 and up: a normal number, 1.xxx * 2^(exponent-1)
        const int field = exponent - 1 + 15;
        const int significand = static_cast<int>(std::ldexp(fraction * 2.0 - 1.0, 10));
        return static_cast<std::uint16_t>(sign | (field << 10) | (significand & 0x3ff));
    }
    // Below 2^-14 there is no exponent field: the value is significand * 2^-24.
    const int significand = static_cast<int>(std::ldexp(magnitude, 24));
    return static_cast<std::uint16_t>(sign | (significand & 0x3ff));
}

double binary16_value(std::uint16_t bits) {
    const bool negative = (bits & 0x8000) != 0;
    const int field = (bits >> 10) & 0x1f;
    const int significand = bits & 0x3ff;
    double value;
    if (field == 0) {
        value = std::ldexp(static_cast<double>(significand), -24);
    } else if (field == 31) {
        value = significand ? std::numeric_limits<double>::quiet_NaN()
                            : std::numeric_limits<double>::infinity();
    } else {
        value = std::ldexp(static_cast<double>(significand | 0x400), field - 15 - 10);
    }
    return negative ? -value : value;
}

void install_data_view(JsIntrinsics& intrinsics, JsEnvironment& global) {
    JsObject* proto = Heap::default_heap().allocate_object();
    proto->prototype = intrinsics.object_proto;
    realm().dataview_proto = proto;
    JsValue proto_value = JsValue::make_object(proto);

    JsValue constructor = js_make_native("DataView", 1, [](Args args) -> JsValue {
        require_new("DataView");
        return construct_data_view(args);
    });
    constructor.define_property("prototype", proto_value, 0);
    js_define_hidden(proto, "constructor", constructor);
    // §25.3.4.20: { writable: false, enumerable: false, configurable: true }.
    proto_value.define_property("@@\x01toStringTag", JsValue::make_string("DataView"),
                                PropertyMap::Configurable);

    define_proto_accessor(proto, "buffer", [](Args) {
        auto data = require_dataview_slot(JsValue::current_this(), "get DataView.prototype.buffer");
        return buffer_object_for(data->buffer);
    });
    define_proto_accessor(proto, "byteLength", [](Args) {
        auto data = require_dataview(JsValue::current_this(), "get DataView.prototype.byteLength");
        return JsValue::make_number(static_cast<double>(effective_byte_length(*data)));
    });
    define_proto_accessor(proto, "byteOffset", [](Args) {
        auto data = require_dataview(JsValue::current_this(), "get DataView.prototype.byteOffset");
        return JsValue::make_number(static_cast<double>(data->byte_offset));
    });

    // Sixteen getters and setter pairs, all one shape: the offset, the value
    // for a setter, and the byte order for anything wider than a byte.
    // Re-check bounds after evaluating argument coercions because valueOf() can
    // detach or shrink the buffer.
    auto define_get = [&](const char* name, ElementType type) {
        js_define_method(proto, name, 1, [type, name](Args args) {
            auto data = require_dataview_slot(JsValue::current_this(), name);
            const std::size_t offset = to_index(js_arg(args, 0), name);
            const std::size_t width = static_cast<std::size_t>(element_size(type));
            const bool little = width > 1 && little_endian_of(args, 1);
            check_dataview_range(*data, offset, width, name);
            return JsValue::make_number(dataview_load(dataview_bytes(*data) + offset, type, little));
        });
    };
    auto define_set = [&](const char* name, ElementType type) {
        js_define_method(proto, name, 2, [type, name](Args args) {
            auto data = require_dataview_slot(JsValue::current_this(), name);
            if (data->buffer->immutable)
                js_throw_type_error(std::string(name) + ": the buffer is immutable");
            const std::size_t offset = to_index(js_arg(args, 0), name);
            const double value = js_to_number(js_arg(args, 1));
            const std::size_t width = static_cast<std::size_t>(element_size(type));
            const bool little = width > 1 && little_endian_of(args, 2);
            check_dataview_range(*data, offset, width, name);
            dataview_store(dataview_bytes(*data) + offset, type, value, little);
            return JsValue::make_undefined();
        });
    };

    define_get("getInt8", ElementType::Int8);
    define_get("getUint8", ElementType::Uint8);
    define_get("getInt16", ElementType::Int16);
    define_get("getUint16", ElementType::Uint16);
    define_get("getInt32", ElementType::Int32);
    define_get("getUint32", ElementType::Uint32);
    define_get("getFloat32", ElementType::Float32);
    define_get("getFloat64", ElementType::Float64);
    define_set("setInt8", ElementType::Int8);
    define_set("setUint8", ElementType::Uint8);
    define_set("setInt16", ElementType::Int16);
    define_set("setUint16", ElementType::Uint16);
    define_set("setInt32", ElementType::Int32);
    define_set("setUint32", ElementType::Uint32);
    define_set("setFloat32", ElementType::Float32);
    define_set("setFloat64", ElementType::Float64);

    // Two bytes wide, so the byte-order argument is read here as it is for
    // every other pair, and the sixteen-element table above is not one they
    // belong in: a binary16 is stored through `getUint16`/`setUint16`'s own
    // read and write. The order of the steps is the standard's: a setter
    // converts the value before it checks the bounds, so `valueOf` runs (and
    // can detach) first, and the getter checks the bounds after ToIndex.
    js_define_method(proto, "getFloat16", 1, [](Args args) {
        auto data = require_dataview_slot(JsValue::current_this(), "getFloat16");
        const std::size_t offset = to_index(js_arg(args, 0), "getFloat16");
        const bool little = little_endian_of(args, 1);
        check_dataview_range(*data, offset, 2, "getFloat16");
        const double bits = dataview_load(dataview_bytes(*data) + offset, ElementType::Uint16, little);
        return JsValue::make_number(binary16_value(static_cast<std::uint16_t>(bits)));
    });
    js_define_method(proto, "setFloat16", 2, [](Args args) {
        auto data = require_dataview_slot(JsValue::current_this(), "setFloat16");
        if (data->buffer->immutable) js_throw_type_error("setFloat16: the buffer is immutable");
        const std::size_t offset = to_index(js_arg(args, 0), "setFloat16");
        const double value = js_to_number(js_arg(args, 1));
        const bool little = little_endian_of(args, 2);
        check_dataview_range(*data, offset, 2, "setFloat16");
        dataview_store(dataview_bytes(*data) + offset, ElementType::Uint16,
                       static_cast<double>(binary16_bits(value)), little);
        return JsValue::make_undefined();
    });

    // BigInt DataView values are exact 64-bit integers, not Numbers: going
    // through double would round away low bits above 2^53. ToBigInt also
    // deliberately rejects a Number even though BigInt(number) accepts one.
    auto define_bigint_get = [&](const char* name, bool signed_value) {
        js_define_method(proto, name, 1, [name, signed_value](Args args) {
            auto data = require_dataview_slot(JsValue::current_this(), name);
            const std::size_t offset = to_index(js_arg(args, 0), name);
            const bool little = little_endian_of(args, 1);
            check_dataview_range(*data, offset, 8, name);
            return raw_to_bigint_js(assemble(dataview_bytes(*data) + offset, 8, little), signed_value);
        });
    };
    auto define_bigint_set = [&](const char* name) {
        js_define_method(proto, name, 2, [name](Args args) {
            auto data = require_dataview_slot(JsValue::current_this(), name);
            if (data->buffer->immutable)
                js_throw_type_error(std::string(name) + ": the buffer is immutable");
            const std::size_t offset = to_index(js_arg(args, 0), name);
            const std::uint64_t raw = bigint_to_uint64(to_bigint_element(js_arg(args, 1)));
            const bool little = little_endian_of(args, 2);
            check_dataview_range(*data, offset, 8, name);
            scatter(dataview_bytes(*data) + offset, 8, raw, little);
            return JsValue::make_undefined();
        });
    };
    define_bigint_get("getBigInt64", true);
    define_bigint_get("getBigUint64", false);
    define_bigint_set("setBigInt64");
    define_bigint_set("setBigUint64");

    global.define("DataView", constructor);
}

// ---------------------------------------------------------------------------
// ArrayBuffer
// ---------------------------------------------------------------------------

// ECMA-262 §25.1.3.10 ArrayBufferCopyAndDetach(arrayBuffer, newLength, preserveResizability)
JsValue array_buffer_copy_and_detach(const JsValue& receiver, Args args,
                                     bool preserve_resizability, const char* what,
                                     bool make_immutable = false) {
    auto buffer = array_buffer_of(receiver);
    if (!buffer) js_throw_type_error(std::string(what) + ": receiver is not an ArrayBuffer");
    const bool has_new_length = !args.empty() && !args[0].is_undefined();
    const std::size_t parsed_length = has_new_length ? to_index(args[0], what) : 0;
    if (buffer->detached)
        js_throw_type_error(std::string(what) + ": the buffer is already detached");
    if (buffer->immutable)
        js_throw_type_error(std::string(what) + ": the buffer is immutable");
    if (buffer->external)
        js_throw_type_error(std::string(what) + ": the buffer of a WebAssembly.Memory cannot be detached");
    const std::size_t new_byte_length = has_new_length ? parsed_length : buffer->bytes.size();
    const bool new_resizable = !make_immutable && preserve_resizability && buffer->resizable;
    const std::size_t new_max_byte_length =
        new_resizable ? buffer->max_byte_length : new_byte_length;
    if (new_byte_length > new_max_byte_length)
        js_throw_range_error(std::string(what) + ": newByteLength exceeds maxByteLength");
    if (new_byte_length > kMaxArrayBufferByteLength)
        js_throw_range_error(std::string(what) + ": newByteLength exceeds allocation limit");

    auto next = std::make_shared<ArrayBufferData>();
    next->resizable = new_resizable;
    next->immutable = make_immutable;
    next->max_byte_length = new_max_byte_length;
    const std::size_t copy_len = std::min(new_byte_length, buffer->bytes.size());
    if (new_byte_length == buffer->bytes.size()) {
        next->bytes = std::move(buffer->bytes);
    } else {
        try {
            next->bytes.assign(new_byte_length, 0);
        } catch (const std::bad_alloc&) {
            js_throw_range_error(std::string(what) + ": buffer allocation failed");
        }
        if (copy_len > 0) std::memcpy(next->bytes.data(), buffer->bytes.data(), copy_len);
    }

    buffer->bytes.clear();
    buffer->bytes.shrink_to_fit();
    buffer->detached = true;
    return make_buffer_object(next);
}

void install_array_buffer(JsIntrinsics& intrinsics, JsEnvironment& global) {
    JsObject* proto = Heap::default_heap().allocate_object();
    proto->prototype = intrinsics.object_proto;
    realm().array_buffer_proto = proto;
    JsValue proto_value = JsValue::make_object(proto);

    JsValue constructor = js_make_native("ArrayBuffer", 1, [](Args args) {
        require_new("ArrayBuffer");
        const std::size_t byte_length = to_index(js_arg(args, 0), "ArrayBuffer");
        bool resizable = false;
        std::size_t max_byte_length = byte_length;
        if (args.size() > 1 && args[1].is_object_like()) {
            JsValue max_val = args[1].get_property("maxByteLength");
            if (!max_val.is_undefined()) {
                max_byte_length = to_index(max_val, "ArrayBuffer");
                if (byte_length > max_byte_length)
                    js_throw_range_error("ArrayBuffer: byteLength exceeds maxByteLength");
                resizable = true;
            }
        }
        // §25.1.2.1 AllocateArrayBuffer step 1: OrdinaryCreateFromConstructor runs
        // before CreateByteDataBlock so NewTarget.prototype errors precede RangeError.
        const JsValue* derived =
            JsValue::current_is_construct() ? JsValue::current_derived_this() : nullptr;
        if (byte_length > kMaxArrayBufferByteLength || max_byte_length > kMaxArrayBufferByteLength)
            js_throw_range_error("ArrayBuffer: allocation size exceeds maximum allowed length");
        auto bytes = std::make_shared<ArrayBufferData>();
        try {
            bytes->bytes.assign(byte_length, 0);
        } catch (const std::bad_alloc&) {
            js_throw_range_error("ArrayBuffer: allocation failed");
        }
        bytes->max_byte_length = max_byte_length;
        bytes->resizable = resizable;
        if (derived && derived->object_val) {
            JsObject* cell = derived->object_val.get();
            bytes->owner_object = cell;
            cell->exotic = std::make_shared<ArrayBufferHolder>(bytes);
            return JsValue::make_object(cell);
        }
        JsValue buffer = make_buffer_object(bytes);
        // §25.1.2.1 through §10.1.14: when new.target's `prototype` was read
        // and was not an object, %ArrayBuffer.prototype% comes from
        // new.target's realm — the buffer's own realm otherwise.
        if (JsObject* cell = buffer.object_val) {
            JsObject* default_proto =
                typed_array_realm_for(JsValue::default_proto_realm()).array_buffer_proto;
            if (default_proto) cell->prototype = default_proto;
        }
        return buffer;
    });
    constructor.define_property("prototype", proto_value, 0);
    realm().array_buffer_ctor_cell = constructor.as_prototype();
    // §25.1.4.3 get ArrayBuffer [ @@species ]
    {
        JsValue species_getter =
            js_make_method("get [Symbol.species]", 0, [](Args) { return JsValue::current_this(); });
        constructor.define_accessor(kSymbolSpeciesKey, species_getter,
                                    JsValue::make_undefined(), PropertyMap::Configurable);
    }
    js_define_hidden(proto, "constructor", constructor);
    // §25.1.5.4: { writable: false, enumerable: false, configurable: true }.
    proto_value.define_property("@@\x01toStringTag", JsValue::make_string("ArrayBuffer"),
                                PropertyMap::Configurable);

    define_proto_accessor(proto, "byteLength", [](Args) {
        auto buffer = array_buffer_of(JsValue::current_this());
        if (!buffer)
            js_throw_type_error("get ArrayBuffer.prototype.byteLength: receiver is not an ArrayBuffer");
        return JsValue::make_number(
            buffer->detached ? 0.0 : static_cast<double>(buffer->bytes.size()));
    });
    define_proto_accessor(proto, "maxByteLength", [](Args) {
        auto buffer = array_buffer_of(JsValue::current_this());
        if (!buffer)
            js_throw_type_error("get ArrayBuffer.prototype.maxByteLength: receiver is not an ArrayBuffer");
        return JsValue::make_number(
            buffer->detached ? 0.0 : static_cast<double>(buffer->max_byte_length));
    });
    define_proto_accessor(proto, "resizable", [](Args) {
        auto buffer = array_buffer_of(JsValue::current_this());
        if (!buffer)
            js_throw_type_error("get ArrayBuffer.prototype.resizable: receiver is not an ArrayBuffer");
        return JsValue::make_boolean(buffer->resizable);
    });
    define_proto_accessor(proto, "detached", [](Args) {
        auto buffer = array_buffer_of(JsValue::current_this());
        if (!buffer)
            js_throw_type_error("get ArrayBuffer.prototype.detached: receiver is not an ArrayBuffer");
        return JsValue::make_boolean(buffer->detached);
    });
    define_proto_accessor(proto, "immutable", [](Args) {
        auto buffer = array_buffer_of(JsValue::current_this());
        if (!buffer)
            js_throw_type_error("get ArrayBuffer.prototype.immutable: receiver is not an ArrayBuffer");
        return JsValue::make_boolean(buffer->immutable);
    });

    define_non_ctor_method(proto, "resize", 1, [](Args args) {
        auto buffer = array_buffer_of(JsValue::current_this());
        if (!buffer) js_throw_type_error("ArrayBuffer.prototype.resize: receiver is not an ArrayBuffer");
        if (!buffer->resizable)
            js_throw_type_error("ArrayBuffer.prototype.resize: the buffer is not resizable");
        const std::size_t new_byte_length = to_index(js_arg(args, 0), "ArrayBuffer.prototype.resize");
        if (buffer->detached)
            js_throw_type_error("ArrayBuffer.prototype.resize: the buffer was detached");
        if (buffer->immutable)
            js_throw_type_error("ArrayBuffer.prototype.resize: the buffer is immutable");
        if (new_byte_length > buffer->max_byte_length)
            js_throw_range_error("ArrayBuffer.prototype.resize: newByteLength exceeds maxByteLength");
        if (buffer->external) {
            if (!buffer->external_resize)
                js_throw_type_error("ArrayBuffer.prototype.resize: the external buffer cannot be resized");
            buffer->external_resize(buffer->external_resize_context, new_byte_length);
            return JsValue::make_undefined();
        }
        buffer->bytes.resize(new_byte_length, 0);
        return JsValue::make_undefined();
    });

    define_non_ctor_method(proto, "transfer", 0, [](Args args) {
        return array_buffer_copy_and_detach(JsValue::current_this(), args, true,
                                            "ArrayBuffer.prototype.transfer");
    });

    define_non_ctor_method(proto, "transferToFixedLength", 0, [](Args args) {
        return array_buffer_copy_and_detach(JsValue::current_this(), args, false,
                                            "ArrayBuffer.prototype.transferToFixedLength");
    });

    define_non_ctor_method(proto, "transferToImmutable", 0, [](Args args) {
        return array_buffer_copy_and_detach(JsValue::current_this(), args, false,
                                            "ArrayBuffer.prototype.transferToImmutable", true);
    });

    js_define_method(proto, "slice", 2, [](Args args) {
        const JsValue self = JsValue::current_this();
        auto buffer = array_buffer_of(self);
        if (!buffer) js_throw_type_error("ArrayBuffer.prototype.slice: receiver is not an ArrayBuffer");
        if (buffer->detached) js_throw_type_error("ArrayBuffer.prototype.slice: the buffer was detached");
        std::size_t begin = 0;
        std::size_t end = 0;
        clamp_range(args, 0, buffer->bytes.size(), begin, end);
        const std::size_t new_len = end > begin ? (end - begin) : 0;
        const JsValue default_ctor = JsValue::make_object(realm().array_buffer_ctor_cell);
        const JsValue ctor = species_constructor(self, default_ctor);
        JsValue made = js_construct(ctor, {JsValue::make_number(static_cast<double>(new_len))});
        auto next = array_buffer_of(made);
        if (!next)
            js_throw_type_error("ArrayBuffer.prototype.slice: species constructor did not return an ArrayBuffer");
        if (next->detached)
            js_throw_type_error("ArrayBuffer.prototype.slice: species constructor returned a detached ArrayBuffer");
        if (next->immutable)
            js_throw_type_error("ArrayBuffer.prototype.slice: species constructor returned an immutable ArrayBuffer");
        if (next.get() == buffer.get())
            js_throw_type_error("ArrayBuffer.prototype.slice: species constructor returned this ArrayBuffer");
        if (next->bytes.size() < new_len)
            js_throw_type_error("ArrayBuffer.prototype.slice: species constructor returned an ArrayBuffer that is too small");
        if (buffer->detached)
            js_throw_type_error("ArrayBuffer.prototype.slice: the buffer was detached");
        const std::size_t cur_len = buffer->bytes.size();
        const std::size_t avail = begin < cur_len ? std::min(new_len, cur_len - begin) : 0;
        if (avail > 0) std::memcpy(next->bytes.data(), buffer->bytes.data() + begin, avail);
        return made;
    });

    // The Stage 2.7 immutable-`ArrayBuffer` proposal's `sliceToImmutable`, the
    // sibling of `transferToImmutable` above. Three things part it from `slice`:
    // no species constructor is consulted (so nothing of the receiver's is read
    // but its internal slots and the two range arguments), the answer is an
    // immutable buffer, and the bounds are resolved against the length the
    // receiver had *before* either argument was coerced — while the copy is
    // taken after, from a buffer that may have shrunk or been detached by a
    // `valueOf`, which is what the `currentLen < final` RangeError is for.
    //
    //   5. Let len be O.[[ArrayBufferByteLength]].
    //   6. Let bounds be ? ResolveBounds(len, start, end).
    //   7. Let first be bounds.[[From]].
    //   8. Let final be bounds.[[To]].
    //   9. Let newLen be max(final - first, 0).
    //  12. Let fromBuf be O.[[ArrayBufferData]].
    //  13. Let currentLen be O.[[ArrayBufferByteLength]].
    //  14. If currentLen < final, throw a RangeError exception.
    //  15. Let newBuffer be ? AllocateImmutableArrayBuffer(%ArrayBuffer%, newLen,
    //      fromBuf, first, newLen).
    define_non_ctor_method(proto, "sliceToImmutable", 2, [](Args args) {
        auto buffer = array_buffer_of(JsValue::current_this());
        if (!buffer)
            js_throw_type_error(
                "ArrayBuffer.prototype.sliceToImmutable: receiver is not an ArrayBuffer");
        if (buffer->detached)
            js_throw_type_error("ArrayBuffer.prototype.sliceToImmutable: the buffer was detached");
        const std::size_t len = buffer->bytes.size();
        // ResolveBounds: a relative index counts from `len`, which is the
        // length read above and not the one the coercions left behind.
        auto resolve = [len](const JsValue& argument, std::size_t& out) {
            const double relative = to_integer_or_infinity(js_to_number(argument));
            double index = relative;
            if (std::isinf(index) && index < 0) index = 0;
            else if (index < 0) index += static_cast<double>(len);
            if (index < 0) index = 0;
            if (index > static_cast<double>(len)) index = static_cast<double>(len);
            out = std::isnan(index) ? 0 : static_cast<std::size_t>(index);
        };
        std::size_t first = 0;
        std::size_t final = len;
        resolve(js_arg(args, 0), first);
        // `end` undefined is the whole tail, not ToIntegerOrInfinity(undefined).
        if (args.size() > 1 && !args[1].is_undefined()) resolve(args[1], final);
        const std::size_t new_len = final > first ? final - first : 0;

        if (buffer->detached)
            js_throw_type_error("ArrayBuffer.prototype.sliceToImmutable: the buffer was detached");
        const std::size_t current_len = buffer->bytes.size();
        if (current_len < final)
            js_throw_range_error(
                "ArrayBuffer.prototype.sliceToImmutable: the buffer shrank below the requested end");
        if (new_len > kMaxArrayBufferByteLength)
            js_throw_range_error(
                "ArrayBuffer.prototype.sliceToImmutable: newByteLength exceeds allocation limit");

        auto next = std::make_shared<ArrayBufferData>();
        next->resizable = false;
        next->immutable = true;
        next->max_byte_length = new_len;
        try {
            next->bytes.assign(new_len, 0);
        } catch (const std::bad_alloc&) {
            js_throw_range_error(
                "ArrayBuffer.prototype.sliceToImmutable: buffer allocation failed");
        }
        if (new_len > 0) std::memcpy(next->bytes.data(), buffer->bytes.data() + first, new_len);
        return make_buffer_object(next);
    });

    constructor.define_property("isView", js_make_method("isView", 1, [](Args args) {
        const JsValue& value = js_arg(args, 0);
        return JsValue::make_boolean(view_of(value) != nullptr || dataview_of(value) != nullptr);
    }), PropertyMap::Hidden);

    global.define("ArrayBuffer", constructor);
}

/// §25.3 `SharedArrayBuffer`. The bytes, the views over them and the
/// `byteLength`/`maxByteLength` pair are an ArrayBuffer's; what parts the two is
/// the brand — §25.1's methods and accessors refuse a shared receiver, §25.3's
/// refuse an ordinary one — and `grow`, which may only grow a buffer another
/// agent may be reading, so nothing here shrinks or detaches. The two kinds of
/// object share `ArrayBufferData`, and `shared` on it is what tells them apart.
void install_shared_array_buffer(JsIntrinsics& intrinsics, JsEnvironment& global) {
    JsObject* proto = Heap::default_heap().allocate_object();
    proto->prototype = intrinsics.object_proto;
    realm().shared_array_buffer_proto = proto;
    JsValue proto_value = JsValue::make_object(proto);

    JsValue constructor = js_make_native("SharedArrayBuffer", 1, [](Args args) {
        require_new("SharedArrayBuffer");
        const std::size_t byte_length = to_index(js_arg(args, 0), "SharedArrayBuffer");
        bool growable = false;
        std::size_t max_byte_length = byte_length;
        if (args.size() > 1 && args[1].is_object_like()) {
            JsValue max_val = args[1].get_property("maxByteLength");
            if (!max_val.is_undefined()) {
                max_byte_length = to_index(max_val, "SharedArrayBuffer");
                if (byte_length > max_byte_length)
                    js_throw_range_error("SharedArrayBuffer: byteLength exceeds maxByteLength");
                growable = true;
            }
        }
        const JsValue* derived =
            JsValue::current_is_construct() ? JsValue::current_derived_this() : nullptr;
        if (byte_length > kMaxArrayBufferByteLength || max_byte_length > kMaxArrayBufferByteLength)
            js_throw_range_error("SharedArrayBuffer: allocation size exceeds maximum allowed length");
        auto bytes = std::make_shared<ArrayBufferData>();
        bytes->shared = true;
        try {
            bytes->bytes.assign(byte_length, 0);
        } catch (const std::bad_alloc&) {
            js_throw_range_error("SharedArrayBuffer: allocation failed");
        }
        bytes->max_byte_length = max_byte_length;
        bytes->resizable = growable;
        if (derived && derived->object_val) {
            JsObject* cell = derived->object_val.get();
            bytes->owner_object = cell;
            cell->exotic = std::make_shared<ArrayBufferHolder>(bytes);
            return JsValue::make_object(cell);
        }
        JsValue buffer = make_buffer_object(bytes);
        if (JsObject* cell = buffer.object_val) {
            JsObject* default_proto =
                typed_array_realm_for(JsValue::default_proto_realm()).shared_array_buffer_proto;
            if (default_proto) cell->prototype = default_proto;
        }
        return buffer;
    });
    constructor.define_property("prototype", proto_value, 0);
    realm().shared_array_buffer_ctor_cell = constructor.as_prototype();
    // §25.3.4.4 get SharedArrayBuffer [ @@species ]
    {
        JsValue species_getter =
            js_make_method("get [Symbol.species]", 0, [](Args) { return JsValue::current_this(); });
        constructor.define_accessor(kSymbolSpeciesKey, species_getter,
                                    JsValue::make_undefined(), PropertyMap::Configurable);
    }
    js_define_hidden(proto, "constructor", constructor);
    // §25.3.4.3: { writable: false, enumerable: false, configurable: true }.
    // The key this tag is written under is the engine's, not a spelling of
    // ours: `Symbol.iterator`'s key has carried a byte after the `@@` since
    // Phase 1726 (`@@\x01iterator`), so that no script's string finds the
    // symbol's slot, and Phase 1776 gives the other well-known symbols keys of
    // their own the same way. `%ArrayBuffer.prototype%` — installed just above
    // — puts its tag under whichever key the engine reads, and this prototype
    // follows it, so that the two buffers answer `Object.prototype.toString`
    // alike on either side of that phase.
    const char* tag_key = "@@toStringTag";
    {
        const JsValue array_buffer_proto = global.get("ArrayBuffer").get_property("prototype");
        const JsObject* cell = array_buffer_proto.object_val.get();
        if (cell && cell->properties.find("@@\x01toStringTag") != cell->properties.end())
            tag_key = "@@\x01toStringTag";
    }
    proto_value.define_property(tag_key, JsValue::make_string("SharedArrayBuffer"),
                                PropertyMap::Configurable);

    define_proto_accessor(proto, "byteLength", [](Args) {
        auto buffer = shared_buffer_of(JsValue::current_this());
        if (!buffer)
            js_throw_type_error(
                "get SharedArrayBuffer.prototype.byteLength: receiver is not a SharedArrayBuffer");
        return JsValue::make_number(static_cast<double>(buffer->bytes.size()));
    });
    define_proto_accessor(proto, "maxByteLength", [](Args) {
        auto buffer = shared_buffer_of(JsValue::current_this());
        if (!buffer)
            js_throw_type_error(
                "get SharedArrayBuffer.prototype.maxByteLength: receiver is not a SharedArrayBuffer");
        return JsValue::make_number(static_cast<double>(buffer->max_byte_length));
    });
    define_proto_accessor(proto, "growable", [](Args) {
        auto buffer = shared_buffer_of(JsValue::current_this());
        if (!buffer)
            js_throw_type_error(
                "get SharedArrayBuffer.prototype.growable: receiver is not a SharedArrayBuffer");
        return JsValue::make_boolean(buffer->resizable);
    });

    // §25.3.4.3: only a growable buffer grows, only upwards, and only within
    // the length it was made with. The bytes already there stay where they are,
    // which is the difference between this and `ArrayBuffer.prototype.resize`.
    define_non_ctor_method(proto, "grow", 1, [](Args args) {
        auto buffer = shared_buffer_of(JsValue::current_this());
        if (!buffer)
            js_throw_type_error(
                "SharedArrayBuffer.prototype.grow: receiver is not a SharedArrayBuffer");
        if (!buffer->resizable)
            js_throw_type_error("SharedArrayBuffer.prototype.grow: the buffer is not growable");
        const std::size_t new_length =
            to_index(js_arg(args, 0), "SharedArrayBuffer.prototype.grow");
        if (new_length > buffer->max_byte_length)
            js_throw_range_error(
                "SharedArrayBuffer.prototype.grow: newLength exceeds maxByteLength");
        const std::size_t current = buffer->bytes.size();
        if (new_length < current)
            js_throw_range_error("SharedArrayBuffer.prototype.grow: a shared buffer cannot shrink");
        if (new_length > current) {
            try {
                buffer->bytes.resize(new_length, 0);
            } catch (const std::bad_alloc&) {
                js_throw_range_error("SharedArrayBuffer.prototype.grow: allocation failed");
            }
        }
        return JsValue::make_undefined();
    });

    // §25.3.4.5: `ArrayBuffer.prototype.slice`'s steps with the species asking
    // for a shared buffer and the answer required to be one — a species that
    // hands back an ordinary ArrayBuffer, this same buffer, or a shorter one is
    // a TypeError, not a copy.
    js_define_method(proto, "slice", 2, [](Args args) {
        const JsValue self = JsValue::current_this();
        auto buffer = shared_buffer_of(self);
        if (!buffer)
            js_throw_type_error(
                "SharedArrayBuffer.prototype.slice: receiver is not a SharedArrayBuffer");
        std::size_t begin = 0;
        std::size_t end = 0;
        clamp_range(args, 0, buffer->bytes.size(), begin, end);
        const std::size_t new_len = end > begin ? (end - begin) : 0;
        const JsValue default_ctor = JsValue::make_object(realm().shared_array_buffer_ctor_cell);
        const JsValue ctor = species_constructor(self, default_ctor);
        JsValue made = js_construct(ctor, {JsValue::make_number(static_cast<double>(new_len))});
        auto next = shared_buffer_of(made);
        if (!next)
            js_throw_type_error(
                "SharedArrayBuffer.prototype.slice: species constructor did not return a SharedArrayBuffer");
        if (next.get() == buffer.get())
            js_throw_type_error(
                "SharedArrayBuffer.prototype.slice: species constructor returned this SharedArrayBuffer");
        if (next->bytes.size() < new_len)
            js_throw_type_error(
                "SharedArrayBuffer.prototype.slice: species constructor returned a SharedArrayBuffer that is too small");
        const std::size_t avail =
            begin < buffer->bytes.size() ? std::min(new_len, buffer->bytes.size() - begin) : 0;
        if (avail > 0) std::memcpy(next->bytes.data(), buffer->bytes.data() + begin, avail);
        return made;
    });

    global.define("SharedArrayBuffer", constructor);
}

// ---------------------------------------------------------------------------
// Atomics
// ---------------------------------------------------------------------------
// §25.4 The Atomics object: the shared-memory read-modify-write operations on
// the integer elements of a typed array backed by a SharedArrayBuffer. It is a
// plain object, not a constructor.
//
// The index argument is ToInteger plus a range check against the view's own
// length, not ToIndex: a fractional or non-numeric index truncates or becomes
// 0, and only a negative or too-large one is a RangeError. The arithmetic
// runs in the element's own width -- the integer element types compute in
// 32-bit and store through the element's conversion (so Int8 `add` of 100 +
// 100 stores -56 and returns 100), and the BigInt element types compute on the
// raw 64-bit limbs and return the old value as a BigInt. Every modify operation
// returns the value the cell held before the write.

/// Validates the receiver of an Atomics operation and returns its view. The
/// buffer must be shared and the element type an integer one; a non-typed-array
/// receiver, a detached or out-of-bounds view, a non-shared buffer, or a float
/// element type is a TypeError, matching ValidateAtomicAccess (§25.4.1).
std::shared_ptr<TypedArrayData> validate_atomic_view(const JsValue& value) {
    auto data = view_of(value);
    if (!data)
        js_throw_type_error("Atomics: receiver is not a typed array");
    if (is_out_of_bounds(*data))
        js_throw_type_error("Atomics: the buffer was detached or resized out of bounds");
    if (!data->buffer || !data->buffer->shared)
        js_throw_type_error("Atomics: typed array is not backed by a shared array buffer");
    if (data->type == ElementType::Float32 || data->type == ElementType::Float64)
        js_throw_type_error("Atomics: typed array element type is not an integer");
    return data;
}

/// ToInteger plus a range check against the view's own length. The view's
/// length, not the buffer's, is what bounds the index: a two-element subarray
/// rejects index 2 even though the buffer holds more bytes.
std::size_t atomic_index(const std::shared_ptr<TypedArrayData>& view, const JsValue& value) {
    const double index = js_to_integer(js_to_number(value));
    const double length = static_cast<double>(effective_length(*view));
    if (index < 0 || index >= length)
        js_throw_range_error("Atomics: index is out of range");
    return static_cast<std::size_t>(index);
}

/// The byte address of element `index` of `view`.
uint8_t* atomic_base(const std::shared_ptr<TypedArrayData>& view, std::size_t index) {
    return elements_of(*view) + index * static_cast<std::size_t>(element_size(view->type));
}

/// Read-modify-write: loads the old value, computes the new value with
/// `compute`, stores it, and returns the old value. `compute` is a generic
/// lambda called with the raw old and coerced value -- uint32_t for the integer
/// element types, uint64_t for the BigInt element types, both unsigned so the
/// arithmetic wraps without the signed-overflow the standard's 32-bit
/// arithmetic would otherwise have. The result is handed to `store_element`,
/// whose per-type conversion applies the element's own width.
template <typename Fn>
JsValue atomic_modify(uint8_t* base, ElementType type, const JsValue& value, Fn compute) {
    if (is_bigint_element(type)) {
        std::uint64_t old_raw = load_bigint_raw(base);
        std::uint64_t val_raw = bigint_to_uint64(to_bigint_element(value));
        std::uint64_t new_raw = compute(old_raw, val_raw);
        store_bigint_raw(base, new_raw);
        return raw_to_bigint_js(old_raw, type == ElementType::BigInt64);
    }
    const double old_loaded = load_element(base, type);
    const std::uint32_t old_u32 = static_cast<std::uint32_t>(to_int32(old_loaded));
    const std::uint32_t val_u32 = static_cast<std::uint32_t>(to_int32(js_to_number(value)));
    const std::uint32_t new_u32 = compute(old_u32, val_u32);
    store_element(base, type, static_cast<double>(new_u32));
    return JsValue::make_number(old_loaded);
}

void install_atomics(JsIntrinsics& intrinsics, JsEnvironment& global) {
    (void)intrinsics;  // the object's prototype comes from make_object's realm
    JsValue atomics = JsValue::make_object();
    auto def = [&](const char* name, JsValue fn) {
        atomics.define_property(name, fn, PropertyMap::Hidden);
    };

    def("load", js_make_method("load", 2, [](Args args) {
        auto view = validate_atomic_view(js_arg(args, 0));
        std::size_t index = atomic_index(view, js_arg(args, 1));
        return load_element_value(atomic_base(view, index), view->type);
    }));
    def("store", js_make_method("store", 3, [](Args args) {
        auto view = validate_atomic_view(js_arg(args, 0));
        std::size_t index = atomic_index(view, js_arg(args, 1));
        uint8_t* base = atomic_base(view, index);
        CoercedElement coerced = coerce_element(view->type, js_arg(args, 2));
        store_coerced_element(base, view->type, coerced);
        return JsValue::make_undefined();
    }));
    def("add", js_make_method("add", 3, [](Args args) {
        auto view = validate_atomic_view(js_arg(args, 0));
        std::size_t index = atomic_index(view, js_arg(args, 1));
        return atomic_modify(atomic_base(view, index), view->type, js_arg(args, 2),
                             [](auto a, auto b) { return a + b; });
    }));
    def("sub", js_make_method("sub", 3, [](Args args) {
        auto view = validate_atomic_view(js_arg(args, 0));
        std::size_t index = atomic_index(view, js_arg(args, 1));
        return atomic_modify(atomic_base(view, index), view->type, js_arg(args, 2),
                             [](auto a, auto b) { return a - b; });
    }));
    def("and", js_make_method("and", 3, [](Args args) {
        auto view = validate_atomic_view(js_arg(args, 0));
        std::size_t index = atomic_index(view, js_arg(args, 1));
        return atomic_modify(atomic_base(view, index), view->type, js_arg(args, 2),
                             [](auto a, auto b) { return a & b; });
    }));
    def("or", js_make_method("or", 3, [](Args args) {
        auto view = validate_atomic_view(js_arg(args, 0));
        std::size_t index = atomic_index(view, js_arg(args, 1));
        return atomic_modify(atomic_base(view, index), view->type, js_arg(args, 2),
                             [](auto a, auto b) { return a | b; });
    }));
    def("xor", js_make_method("xor", 3, [](Args args) {
        auto view = validate_atomic_view(js_arg(args, 0));
        std::size_t index = atomic_index(view, js_arg(args, 1));
        return atomic_modify(atomic_base(view, index), view->type, js_arg(args, 2),
                             [](auto a, auto b) { return a ^ b; });
    }));
    def("exchange", js_make_method("exchange", 3, [](Args args) {
        auto view = validate_atomic_view(js_arg(args, 0));
        std::size_t index = atomic_index(view, js_arg(args, 1));
        return atomic_modify(atomic_base(view, index), view->type, js_arg(args, 2),
                             [](auto, auto b) { return b; });
    }));
    def("compareExchange", js_make_method("compareExchange", 4, [](Args args) {
        auto view = validate_atomic_view(js_arg(args, 0));
        std::size_t index = atomic_index(view, js_arg(args, 1));
        uint8_t* base = atomic_base(view, index);
        const JsValue& expected = js_arg(args, 2);
        const JsValue& value = js_arg(args, 3);
        if (is_bigint_element(view->type)) {
            std::uint64_t old_raw = load_bigint_raw(base);
            std::uint64_t expected_raw = bigint_to_uint64(to_bigint_element(expected));
            if (old_raw == expected_raw)
                store_bigint_raw(base, bigint_to_uint64(to_bigint_element(value)));
            return raw_to_bigint_js(old_raw, view->type == ElementType::BigInt64);
        }
        const double old_loaded = load_element(base, view->type);
        if (to_int32(old_loaded) == to_int32(js_to_number(expected)))
            store_element(base, view->type, js_to_number(value));
        return JsValue::make_number(old_loaded);
    }));
    def("isLockFree", js_make_method("isLockFree", 1, [](Args args) {
        const double n = js_to_number(js_arg(args, 0));
        return JsValue::make_boolean(n == 1 || n == 2 || n == 4 || n == 8);
    }));
    def("wait", js_make_method("wait", 4, [](Args args) {
        auto view = validate_atomic_view(js_arg(args, 0));
        std::size_t index = atomic_index(view, js_arg(args, 1));
        uint8_t* base = atomic_base(view, index);
        // Compare the cell with the expected value; a mismatch returns
        // "not-equal" without waiting.
        bool equal;
        if (is_bigint_element(view->type)) {
            std::uint64_t old_raw = load_bigint_raw(base);
            equal = old_raw == bigint_to_uint64(to_bigint_element(js_arg(args, 2)));
        } else {
            equal = to_int32(load_element(base, view->type)) == to_int32(js_to_number(js_arg(args, 2)));
        }
        if (!equal) return JsValue::make_string("not-equal");
        // A real wait blocks until another agent notifies the cell or the
        // timeout expires. This engine keeps no agent/waiter list, so it can
        // only report the timeout rather than block the interpreter.
        return JsValue::make_string("timed-out");
    }));
    def("waitAsync", js_make_method("waitAsync", 4, [](Args args) {
        auto view = validate_atomic_view(js_arg(args, 0));
        std::size_t index = atomic_index(view, js_arg(args, 1));
        uint8_t* base = atomic_base(view, index);
        bool equal;
        if (is_bigint_element(view->type)) {
            std::uint64_t old_raw = load_bigint_raw(base);
            equal = old_raw == bigint_to_uint64(to_bigint_element(js_arg(args, 2)));
        } else {
            equal = to_int32(load_element(base, view->type)) == to_int32(js_to_number(js_arg(args, 2)));
        }
        JsValue result = JsValue::make_object();
        result.define_property("async", JsValue::make_boolean(false), PropertyMap::Default);
        result.define_property("value", JsValue::make_string(equal ? "timed-out" : "not-equal"),
                               PropertyMap::Default);
        return result;
    }));
    def("notify", js_make_method("notify", 3, [](Args args) {
        auto view = validate_atomic_view(js_arg(args, 0));
        atomic_index(view, js_arg(args, 1));
        // No agent is ever registered as a waiter -- wait and waitAsync do not
        // block -- so the count of waiters woken is always zero.
        return JsValue::make_number(0);
    }));

    atomics.define_property("@@\x01toStringTag", JsValue::make_string("Atomics"),
                            PropertyMap::Configurable);
    global.define("Atomics", atomics);
}

// ---------------------------------------------------------------------------
// %TypedArray%.from and %TypedArray%.of
// ---------------------------------------------------------------------------

/// §23.2.4.2 TypedArrayCreateFromConstructor(constructor, « length »), as
/// `from` and `of` call it. The result is whatever the constructor returns; the
/// standard checks only that it is a typed array, in bounds, and at least
/// `length` long.
///
///   1. Let newTypedArray be ? Construct(constructor, « length »).
///   2. Perform ? ValidateTypedArray(newTypedArray).
///   3. If newTypedArray.[[ArrayLength]] < length, throw a TypeError.
///
/// The constructor is the receiver. `Int8Array.from` makes an Int8Array because
/// Int8Array's own [[Construct]] makes one, and `Int32Array.from.call(function
/// () { return target; }, ...)` maps into `target` because that is what the
/// function returns. Nothing about the element type is read from `this` here:
/// the result is made first, and the type is whatever it is.
struct CreatedTypedArray {
    JsValue object;
    std::shared_ptr<TypedArrayData> data;
};

CreatedTypedArray typed_array_create_from_args(const JsValue& constructor,
                                               const std::vector<JsValue>& args_list,
                                               const char* what, bool require_writable,
                                               std::optional<std::size_t> min_length) {
    JsValue made = js_construct(constructor, args_list);
    auto data = view_of(made);
    if (!data)
        js_throw_type_error(std::string(what) + ": the constructor did not make a typed array");
    if (is_out_of_bounds(*data))
        js_throw_type_error(std::string(what) + ": the result was detached or resized out of bounds");
    if (require_writable && data->buffer->immutable)
        js_throw_type_error(std::string(what) + ": the result buffer is immutable");
    if (min_length && effective_length(*data) < *min_length)
        js_throw_type_error(std::string(what) + ": the result is shorter than the elements it must hold");
    return CreatedTypedArray{std::move(made), std::move(data)};
}

CreatedTypedArray typed_array_create_from_constructor(const JsValue& constructor, std::size_t length,
                                                      const char* what) {
    return typed_array_create_from_args(
        constructor, {JsValue::make_number(static_cast<double>(length))}, what,
        /*require_writable=*/true, length);
}

/// §10.4.5.9 TypedArraySetElement on a typed array: the value is converted
/// with ToBigInt or ToNumber whatever the index, and the element is stored only
/// if the index is valid at that moment. A mapper that shrinks the result's
/// buffer therefore drops the store without an error, which is what the
/// standard says.
void typed_array_set_index(TypedArrayData& target, std::size_t index, const JsValue& value) {
    const CoercedElement coerced = coerce_element(target.type, value);
    if (is_out_of_bounds(target) || index >= effective_length(target)) return;
    store_coerced_element(elements_of(target) + index * static_cast<std::size_t>(element_size(target.type)),
                          target.type, coerced);
}

/// §23.2.4.1 TypedArraySpeciesCreate(exemplar, « length »): the constructor is
/// the exemplar's SpeciesConstructor, whose default is the intrinsic of the
/// exemplar's element type; the result is then made as TypedArrayCreate does,
/// with the same three checks as `from`. A subclass with its own @@species, or
/// one whose @@species is a different typed-array constructor, gets its own
/// result here, which is what `map`, `filter` and the rest of the standard say.
CreatedTypedArray typed_array_species_create(const JsValue& exemplar, const TypedArrayData& data,
                                             std::size_t length, const char* what) {
    const JsValue default_ctor = JsValue::make_object(realm().ctor_cells[static_cast<int>(data.type)]);
    const JsValue ctor = species_constructor(exemplar, default_ctor);
    return typed_array_create_from_constructor(ctor, length, what);
}

CreatedTypedArray typed_array_species_create_args(const JsValue& exemplar, const TypedArrayData& data,
                                                  const std::vector<JsValue>& args_list,
                                                  const char* what, bool require_writable) {
    const JsValue default_ctor = JsValue::make_object(realm().ctor_cells[static_cast<int>(data.type)]);
    const JsValue ctor = species_constructor(exemplar, default_ctor);
    return typed_array_create_from_args(ctor, args_list, what, require_writable, std::nullopt);
}

/// §23.2.2.1 %TypedArray%.from(source, mapfn, thisArg).
///
///   1. Let C be the this value.
///   2. If IsConstructor(C) is false, throw a TypeError exception.
///   3. ...mapfn checked for callability...
///   4. Let usingIterator be ? GetMethod(source, @@iterator).
///   5. If usingIterator is not undefined:
///        a. values = IteratorToList(...)   -- every element is read first
///        b. len = the number of values
///        c. targetObj = TypedArrayCreateFromConstructor(C, « len »)
///        d. for each k: mapped = mapfn(values[k], k) if mapping; Set(targetObj, k, mapped)
///   6. Otherwise, array-like: len = LengthOfArrayLike(source),
///      targetObj = TypedArrayCreateFromConstructor(C, « len »), and for each k:
///      kValue = Get(source, k), mapped as above, Set(targetObj, k, mapped).
///
/// The result is made before the first mapping, so a mapper that runs while the
/// elements are being written writes into the object the constructor returned,
/// and sees its buffer as it is at that moment. That order is the whole of
/// `built-ins/TypedArray/from/*-mapper-makes-result-out-of-bounds.js`.
///
/// Reading every element of an iterable before the result is made is the other
/// half: the source's own errors come out before the abstract-class refusal of
/// `%TypedArray%` itself (see the six `*-error.js` cases), and an element's
/// valueOf that shrinks the source cannot shorten the result, which
/// `iterated-array-changed-by-tonumber.js` checks (it asserts `ta[2] === 2`).
/// Node v22.22.3 gets that second case wrong, and the test262 case is the oracle
/// here; do not "fix" this to match Node.
JsValue typed_array_from_impl(Args args) {
    const JsValue constructor = JsValue::current_this();
    if (!js_is_constructor(constructor))
        js_throw_type_error("TypedArray.from called on a value that is not a constructor");

    const JsValue& source = js_arg(args, 0);
    // §23.2.2.1 step 3: `Let arrayLike be ! ToObject(items)`. `from(null)` and
    // `from(undefined)` are a TypeError, and the engine read them as an
    // array-like of length 0 and made an empty view (finding, Phase N).
    if (source.is_nullish())
        js_throw_type_error("TypedArray.from: the argument is null or undefined");
    const bool map = args.size() > 1 && !args[1].is_undefined();
    const JsValue mapper = map ? args[1] : JsValue::make_undefined();
    if (map && !mapper.is_function())
        js_throw_type_error("TypedArray.from: mapfn is not callable");
    const JsValue this_arg = args.size() > 2 ? args[2] : JsValue::make_undefined();

    const auto mapped = [&](const JsValue& element, std::size_t index) {
        if (!map) return element;
        return js_call(mapper, this_arg,
                       {element, JsValue::make_number(static_cast<double>(index))});
    };

    JsValue iterator_method;
    if (js_iterator_method(source, iterator_method)) {
        std::vector<JsValue> values;
        iterate_with_method(source, iterator_method, [&](const JsValue& value) {
            values.push_back(value);
            return true;
        });
        CreatedTypedArray created = typed_array_create_from_constructor(constructor, values.size(),
                                                                        "TypedArray.from");
        for (std::size_t k = 0; k < values.size(); ++k)
            typed_array_set_index(*created.data, k, mapped(values[k], k));
        return created.object;
    }

    const double count_d = to_integer_or_infinity(js_to_number(source.get_property("length")));
    // LengthOfArrayLike is ToLength, which tops out at 2^53 - 1; the constructor
    // then refuses a length it cannot allocate, which is the standard's RangeError.
    const double clamped = std::min(std::max(count_d, 0.0), 9007199254740991.0);
    CreatedTypedArray created = typed_array_create_from_constructor(constructor, static_cast<std::size_t>(clamped),
                                                                    "TypedArray.from");
    const std::size_t count = static_cast<std::size_t>(clamped);
    for (std::size_t k = 0; k < count; ++k) {
        const JsValue element = source.get_property(std::to_string(k));
        typed_array_set_index(*created.data, k, mapped(element, k));
    }
    return created.object;
}

/// §23.2.2.2 %TypedArray%.of(...items): the length is the argument count, the
/// result is made through the receiver, and each argument is then Set into it
/// in order, converted with ToNumber as it goes.
JsValue typed_array_of_impl(Args args) {
    const JsValue constructor = JsValue::current_this();
    if (!js_is_constructor(constructor))
        js_throw_type_error("TypedArray.of called on a value that is not a constructor");
    CreatedTypedArray created = typed_array_create_from_constructor(constructor, args.size(), "TypedArray.of");
    for (std::size_t k = 0; k < args.size(); ++k)
        typed_array_set_index(*created.data, k, args[k]);
    return created.object;
}

// ---------------------------------------------------------------------------
// %TypedArray%
// ---------------------------------------------------------------------------

void install_typed_array_prototype(JsIntrinsics& intrinsics, JsEnvironment& global) {
    JsObject* proto = Heap::default_heap().allocate_object();
    proto->prototype = intrinsics.object_proto;
    realm().typed_array_proto = proto;
    JsValue proto_value = JsValue::make_object(proto);
    (void)global;

    // %TypedArray% is a function no script can construct: `new
    // Object.getPrototypeOf(Uint8Array)` is a TypeError, as it is in a browser.
    JsValue constructor = js_make_native("TypedArray", 0, [](Args) -> JsValue {
        js_throw_type_error("Abstract class TypedArray not directly constructable");
    });
    // `Object.getPrototypeOf(Uint8Array) === TypedArray`: the typed-array
    // constructors are ordinary objects whose prototype is this function. The
    // name `TypedArray` is not a global, so it is installed under an internal
    // key the interpreter's realm knows.
    constructor.set_property("__typedarray_base__", JsValue::make_boolean(true));
    constructor.define_property("prototype", proto_value, 0);
    js_define_hidden(proto, "constructor", constructor);

    // §23.2.2.3 get %TypedArray%[@@species]: "Return the this value." It is
    // the same one-line accessor Array, Map, Set, Promise and RegExp carry, and
    // it belongs on %TypedArray% because that is where SpeciesConstructor
    // looks when it is given the shared constructor itself. Without it a view's
    // `constructor[Symbol.species]` is undefined, so a subclass that names no
    // species and a built-in view both fall out of SpeciesConstructor's first
    // branch and the typed-array methods that make a new view of the receiver's
    // type read `undefined` where `this` should be. Note what it does *not*
    // mean here: being inherited by every concrete constructor is the point —
    // `Int8Array[Symbol.species]` is `Int8Array` through this getter — and the
    // methods that build a result still take the receiver's own prototype, as
    // the comment further down says, because `%TypedArray%.prototype.map` has
    // no species step of its own to make.
    JsValue species_getter =
        js_make_native("get [Symbol.species]", 0, [](Args) { return JsValue::current_this(); });
    // A getter has [[Call]] and not [[Construct]]: without this the species
    // getter could be `new`-ed, and the standard says it cannot.
    species_getter.function_cell()->not_constructor = true;
    constructor.define_accessor(kSymbolSpeciesKey, species_getter,
                                JsValue::make_undefined(), PropertyMap::Configurable);

    // §23.2.2.1 and §23.2.2.2: `from` and `of` are `%TypedArray%`'s own and
    // every concrete constructor inherits them, which is what makes
    // `Int8Array.from === Uint8Array.from` true and `TypedArray.from` exist at
    // all. Their receiver is the constructor, and the receiver's
    // `__typedarray_kind__` is what decides the view — see typed_array_from_impl.
    // `define_property` is the interface that works on a native function with
    // no heap cell yet: the cell is made at the end of this function, and a
    // `js_define_hidden` here would write through a null `object_val`.
    // PropertyMap::Hidden is { writable: true, enumerable: false,
    // configurable: true }, which is §17's shape for a built-in method.
    // `js_make_method`, not `js_make_native`: §10.2.4 gives a built-in method
    // `[[Call]]` and no `[[Construct]]`, so `isConstructor(TypedArray.from)` is
    // false and `new TypedArray.from([])` is the TypeError test262 asks for. A
    // bare native is a constructor by default on this engine.
    constructor.define_property("from",
                                js_make_method("from", 1, typed_array_from_impl),
                                PropertyMap::Hidden);
    constructor.define_property("of", js_make_method("of", 0, typed_array_of_impl),
                                PropertyMap::Hidden);

    // §23.2.3.38 (%TypedArray%.prototype[@@toStringTag], the get accessor):
    // TypedArrayName(this), or undefined for a receiver that is not a view. It
    // is *one* accessor on the shared prototype and not a data property on each
    // constructor's, so a view's brand is its own [[TypedArrayName]] — a
    // subclass included — and the prototype of one constructor is not itself a
    // view and answers nothing. A data property would also be replaceable by a
    // write, where the accessor has no setter: `new Uint8Array(1)[
    // Symbol.toStringTag] = 'x'` is silent in sloppy mode and a TypeError in
    // strict, and the brand does not change.
    {
        // Named as `Function.prototype.toString` spells a symbol key
        // ("[Symbol.toStringTag]", not the engine's "@@\x01toStringTag"), because
        // that name is what a script reads back: the getter's own `name` and
        // the source text are the same string. Iterator.prototype's tag is
        // written the same way.
        JsValue tag_get = js_make_method("get [Symbol.toStringTag]", 0, [](Args) {
            const auto data = view_of(JsValue::current_this());
            if (!data) return JsValue::make_undefined();
            return JsValue::make_string(element_name(data->type));
        });
        auto& entry = proto->properties.entry("@@\x01toStringTag");
        entry.second = std::move(tag_get);
        entry.setter.reset();
        entry.flags = PropertyMap::Configurable | PropertyMap::Accessor;
        proto->has_accessors = true;
    }

    define_proto_accessor(proto, "buffer", [](Args) {
        auto data = view_of(JsValue::current_this());
        if (!data)
            js_throw_type_error("get %TypedArray%.prototype.buffer: receiver is not a typed array");
        return buffer_object_for(data->buffer);
    });
    define_proto_accessor(proto, "byteLength", [](Args) {
        auto data = view_of(JsValue::current_this());
        if (!data)
            js_throw_type_error("get %TypedArray%.prototype.byteLength: receiver is not a typed array");
        return JsValue::make_number(static_cast<double>(effective_byte_length(*data)));
    });
    define_proto_accessor(proto, "byteOffset", [](Args) {
        auto data = view_of(JsValue::current_this());
        if (!data)
            js_throw_type_error("get %TypedArray%.prototype.byteOffset: receiver is not a typed array");
        return JsValue::make_number(static_cast<double>(effective_byte_offset(*data)));
    });
    define_proto_accessor(proto, "length", [](Args) {
        auto data = view_of(JsValue::current_this());
        if (!data)
            js_throw_type_error("get %TypedArray%.prototype.length: receiver is not a typed array");
        return JsValue::make_number(static_cast<double>(effective_length(*data)));
    });

    js_define_method(proto, "set", 1, [](Args args) {
        auto target = view_of(JsValue::current_this());
        if (!target) js_throw_type_error("TypedArray.prototype.set: receiver is not a typed array");
        if (target->buffer->immutable)
            js_throw_type_error("TypedArray.prototype.set: the buffer is immutable");
        const double offset_number = args.size() > 1 ? to_integer_or_infinity(js_to_number(args[1])) : 0;
        if (offset_number < 0)
            js_throw_range_error("TypedArray.prototype.set: the offset must not be negative");
        if (is_out_of_bounds(*target))
            js_throw_type_error("TypedArray.prototype.set: the target buffer was detached or resized out of bounds");
        const std::size_t target_len = effective_length(*target);
        if (std::isinf(offset_number))
            js_throw_range_error("TypedArray.prototype.set: the source is larger than the space left");
        const std::size_t offset = static_cast<std::size_t>(offset_number);
        // §23.2.3.24 step 1: `Let target be the this value`, then step 3 wraps
        // whatever else was passed with ToObject. A string is a perfectly good
        // source -- `new Int8Array([1,2,3,4,5]).set("678", 1)` is
        // [1,6,7,8,5] -- and so is any other primitive, because ToObject of a
        // number or a boolean is an object with no index properties and no
        // `length`, which sets nothing. Throwing "the source is not an object"
        // here was the engine refusing a case the standard allows, and it made
        // `array-arg-primitive-toobject.js` fail for every typed-array type.
        const JsValue source = js_to_object(js_arg(args, 0));
        // Two different algorithms, chosen by whether the source is itself a
        // typed array (§23.2.3.24 steps 6 and 7), and the difference is not
        // bookkeeping -- see the two comments below.
        if (auto other = view_of(source)) {
            // §23.2.1.5 SetTypedArrayFromTypedArray: the source is read into a
            // list *of its own element type* and only then written, because the
            // two views may share a buffer. `a.set(a.subarray(0,3), 2)` on
            // [1,2,3,4,5] is [1,2,1,2,3] -- the first element written is the
            // *old* a[0] -- so a write-as-you-read loop would smear.
            if (is_out_of_bounds(*other))
                js_throw_type_error("TypedArray.prototype.set: the source buffer was detached or resized out of bounds");
            const std::size_t src_len = effective_length(*other);
            if (offset > target_len || src_len > target_len - offset)
                js_throw_range_error("TypedArray.prototype.set: the source is larger than the space left");
            if (is_bigint_element(target->type) != is_bigint_element(other->type))
                js_throw_type_error("TypedArray.prototype.set: cannot mix BigInt and other types");
            const std::size_t live_target_len = effective_length(*target);
            if (is_bigint_element(target->type)) {
                std::vector<uint64_t> values;
                values.reserve(src_len);
                for (std::size_t i = 0; i < src_len; ++i)
                    values.push_back(load_bigint_raw(elements_of_const(*other) + i * element_size(other->type)));
                for (std::size_t i = 0; i < values.size(); ++i) {
                    if (offset + i < live_target_len)
                        store_bigint_raw(elements_of(*target) + (offset + i) * element_size(target->type),
                                         values[i]);
                }
                return JsValue::make_undefined();
            }
            std::vector<double> values;
            values.reserve(src_len);
            for (std::size_t i = 0; i < src_len; ++i)
                values.push_back(load_element(elements_of_const(*other) + i * element_size(other->type),
                                              other->type));
            // No script runs between the length check and here, so the target
            // length is still the one measured above.
            for (std::size_t i = 0; i < values.size(); ++i) {
                if (offset + i < live_target_len)
                    store_element(elements_of(*target) + (offset + i) * element_size(target->type),
                                  target->type, values[i]);
            }
            return JsValue::make_undefined();
        }
        // §23.2.1.6 SetTypedArrayFromArrayLike: read index k, convert it, write
        // index k, then k+1 -- one element at a time, not "collect then write".
        // A getter on the source that throws therefore leaves everything before
        // it written, which `array-arg-return-abrupt-from-src-get-value.js`
        // checks ([42,43,3,4] from a source that throws at index 2), and a
        // getter that reads the target sees the writes so far, which
        // `array-arg-set-values-in-order.js` checks. Buffering the source first
        // fails both.
        //
        // The length is read once, before the loop (§23.2.1.6 step 3), and the
        // range check against the target happens before any read
        // (§23.2.1.6 step 6), so a source that is too long throws without
        // touching the target.
        {
            const double count_d = to_integer_or_infinity(js_to_number(source.get_property("length")));
            const std::size_t count = count_d > 0 ? static_cast<std::size_t>(count_d) : 0;
            if (offset > target_len || count > target_len - offset)
                js_throw_range_error("TypedArray.prototype.set: the source is larger than the space left");
            const std::size_t size = element_size(target->type);
            for (std::size_t i = 0; i < count; ++i) {
                // Step 8a: `Let Pk be ! ToString(k)`; step 8b reads it with
                // Get, which runs the source's getter here and now; step 8c is
                // ToBigInt/ToNumber. A throw from either is the caller's.
                const CoercedElement element =
                    coerce_element(target->type, source.get_property(std::to_string(i)));
                // Step 8d: write immediately. The getter above may have
                // resized the target's buffer, so the live length is read again
                // and a write that no longer fits is dropped.
                const std::size_t live_target_len = effective_length(*target);
                if (offset + i < live_target_len)
                    store_coerced_element(elements_of(*target) + (offset + i) * size, target->type, element);
            }
        }
        return JsValue::make_undefined();
    });

    js_define_method(proto, "subarray", 2, [](Args args) {
        const JsValue self = JsValue::current_this();
        auto data = view_of(self);
        if (!data) js_throw_type_error("TypedArray.prototype.subarray: receiver is not a typed array");
        // §23.2.3.28 steps 3-17: do not throw if initially out of bounds;
        // srcLength is 0 when out-of-bounds and start/end coercion may resize
        // the buffer back in bounds before TypedArraySpeciesCreate runs.
        const std::size_t len = effective_length(*data);
        const bool end_omitted = args.size() <= 1 || args[1].is_undefined();
        std::size_t begin = 0;
        std::size_t end = 0;
        clamp_range(args, 0, len, begin, end);
        const std::size_t begin_byte_offset =
            data->byte_offset + begin * static_cast<std::size_t>(element_size(data->type));
        std::vector<JsValue> args_list;
        args_list.push_back(buffer_object_for(data->buffer));
        args_list.push_back(JsValue::make_number(static_cast<double>(begin_byte_offset)));
        if (!(data->length_tracking && end_omitted)) {
            const std::size_t new_length = end > begin ? (end - begin) : 0;
            args_list.push_back(JsValue::make_number(static_cast<double>(new_length)));
        }
        return typed_array_species_create_args(self, *data, args_list, "TypedArray.prototype.subarray",
                                               /*require_writable=*/false)
            .object;
    });

    js_define_method(proto, "slice", 2, [](Args args) {
        const JsValue self = JsValue::current_this();
        auto data = require_view(self, "TypedArray.prototype.slice");
        const std::size_t len = effective_length(*data);
        std::size_t begin = 0;
        std::size_t end = 0;
        clamp_range(args, 0, len, begin, end);
        const std::size_t count = end > begin ? (end - begin) : 0;
        CreatedTypedArray created =
            typed_array_species_create(self, *data, count, "TypedArray.prototype.slice");
        if (count > 0) {
            if (is_out_of_bounds(*data))
                js_throw_type_error("TypedArray.prototype.slice: the buffer was detached or resized out of bounds");
            const std::size_t live_len = effective_length(*data);
            const std::size_t end_live = std::min(end, live_len);
            const std::size_t actual_copy = end_live > begin ? (end_live - begin) : 0;
            if (actual_copy > 0) {
                if (created.data->type == data->type) {
                    const std::size_t size = static_cast<std::size_t>(element_size(data->type));
                    const std::size_t copy_elems =
                        std::min(actual_copy, effective_length(*created.data));
                    if (copy_elems > 0) {
                        uint8_t* dst = elements_of(*created.data);
                        const uint8_t* src = elements_of_const(*data) + begin * size;
                        const std::size_t copy_bytes = copy_elems * size;
                        if (created.data->buffer.get() == data->buffer.get()) {
                            // §23.2.3.26 step 14.g.ix: forward byte-by-byte copy when sharing buffer.
                            for (std::size_t b = 0; b < copy_bytes; ++b) dst[b] = src[b];
                        } else {
                            std::memcpy(dst, src, copy_bytes);
                        }
                    }
                } else {
                    if (is_bigint_element(created.data->type) != is_bigint_element(data->type))
                        js_throw_type_error("TypedArray.prototype.slice: cannot mix BigInt and other types");
                    const std::size_t src_size = static_cast<std::size_t>(element_size(data->type));
                    for (std::size_t i = 0; i < actual_copy; ++i) {
                        const JsValue val = load_element_value(
                            elements_of_const(*data) + (begin + i) * src_size, data->type);
                        typed_array_set_index(*created.data, i, val);
                    }
                }
            }
        }
        return created.object;
    });

    js_define_method(proto, "fill", 1, [](Args args) {
        auto data = require_view(JsValue::current_this(), "TypedArray.prototype.fill");
        if (data->buffer->immutable)
            js_throw_type_error("TypedArray.prototype.fill: the buffer is immutable");
        const std::size_t len = effective_length(*data);
        const CoercedElement value = coerce_element(data->type, js_arg(args, 0));
        std::size_t begin = 0;
        std::size_t end = 0;
        clamp_range(args, 1, len, begin, end);
        if (is_out_of_bounds(*data))
            js_throw_type_error("TypedArray.prototype.fill: the buffer was detached or resized out of bounds");
        const std::size_t live_end = std::min(end, effective_length(*data));
        for (std::size_t i = begin; i < live_end; ++i)
            store_coerced_element(elements_of(*data) + i * element_size(data->type), data->type, value);
        return JsValue::current_this();
    });

    js_define_method(proto, "copyWithin", 2, [](Args args) {
        auto data = require_view(JsValue::current_this(), "TypedArray.prototype.copyWithin");
        if (data->buffer->immutable)
            js_throw_type_error("TypedArray.prototype.copyWithin: the buffer is immutable");
        // A negative relative index counts from the end and is then clamped:
        // copyWithin(0, -2) copies the last two elements to the front.
        const std::size_t len = effective_length(*data);
        const double length = static_cast<double>(len);
        auto relative = [length](const JsValue& value) {
            double index = to_integer_or_infinity(js_to_number(value));
            if (index < 0) index += length;
            if (index < 0) index = 0;
            if (index > length) index = length;
            return static_cast<std::size_t>(index);
        };
        const std::size_t target_begin = args.empty() ? 0 : relative(args[0]);
        const std::size_t source_begin = args.size() > 1 ? relative(args[1]) : 0;
        const std::size_t source_end =
            args.size() > 2 && !args[2].is_undefined() ? relative(args[2]) : len;
        if (source_end <= source_begin) return JsValue::current_this();
        std::size_t count = std::min(source_end - source_begin, len - target_begin);
        if (count == 0) return JsValue::current_this();
        if (is_out_of_bounds(*data))
            js_throw_type_error("TypedArray.prototype.copyWithin: the buffer was detached or resized out of bounds");
        const std::size_t live_len = effective_length(*data);
        if (target_begin >= live_len || source_begin >= live_len) return JsValue::current_this();
        count = std::min({count, live_len - source_begin, live_len - target_begin});
        const std::size_t size = static_cast<std::size_t>(element_size(data->type));
        std::vector<uint8_t> tmp(count * size);
        std::memcpy(tmp.data(), elements_of_const(*data) + source_begin * size, count * size);
        std::memcpy(elements_of(*data) + target_begin * size, tmp.data(), count * size);
        return JsValue::current_this();
    });

    js_define_method(proto, "indexOf", 1, [](Args args) {
        auto data = require_view(JsValue::current_this(), "TypedArray.prototype.indexOf");
        const std::size_t len = effective_length(*data);
        if (len == 0) return JsValue::make_number(-1);
        const JsValue& wanted_val = js_arg(args, 0);
        const double from = args.size() > 1 ? to_integer_or_infinity(js_to_number(args[1])) : 0;
        const bool want_bigint = is_bigint_element(data->type);
        if (want_bigint ? wanted_val.type != JsType::BigInt : wanted_val.type != JsType::Number)
            return JsValue::make_number(-1);
        std::size_t start = 0;
        if (from >= 0) {
            if (from >= static_cast<double>(len)) return JsValue::make_number(-1);
            start = static_cast<std::size_t>(from);
        } else {
            const double sum = static_cast<double>(len) + from;
            start = sum < 0 ? 0 : static_cast<std::size_t>(sum);
        }
        const std::size_t live_len = std::min(len, effective_length(*data));
        if (want_bigint) {
            for (std::size_t i = start; i < live_len; ++i) {
                const JsValue element =
                    load_element_value(elements_of_const(*data) + i * element_size(data->type), data->type);
                if (bigint_equal(*element.big_int_value(), *wanted_val.big_int_value()))
                    return JsValue::make_number(static_cast<double>(i));
            }
            return JsValue::make_number(-1);
        }
        const double wanted = wanted_val.number_val;
        for (std::size_t i = start; i < live_len; ++i) {
            const double element = load_element(elements_of_const(*data) + i * element_size(data->type), data->type);
            if (element == wanted) return JsValue::make_number(static_cast<double>(i));
        }
        return JsValue::make_number(-1);
    });

    js_define_method(proto, "lastIndexOf", 1, [](Args args) {
        auto data = require_view(JsValue::current_this(), "TypedArray.prototype.lastIndexOf");
        const std::size_t len = effective_length(*data);
        if (len == 0) return JsValue::make_number(-1);
        const JsValue& wanted_val = js_arg(args, 0);
        std::size_t start = len - 1;
        if (args.size() > 1) {
            const double from = to_integer_or_infinity(js_to_number(args[1]));
            if (from < 0) {
                const double sum = static_cast<double>(len) + from;
                if (sum < 0) return JsValue::make_number(-1);
                start = static_cast<std::size_t>(sum);
            } else {
                start = static_cast<std::size_t>(std::min(from, static_cast<double>(len - 1)));
            }
        }
        const bool want_bigint = is_bigint_element(data->type);
        if (want_bigint ? wanted_val.type != JsType::BigInt : wanted_val.type != JsType::Number)
            return JsValue::make_number(-1);
        const std::size_t live_len = effective_length(*data);
        if (live_len == 0) return JsValue::make_number(-1);
        start = std::min(start, live_len - 1);
        if (want_bigint) {
            for (std::size_t i = start + 1; i-- > 0;) {
                const JsValue element =
                    load_element_value(elements_of_const(*data) + i * element_size(data->type), data->type);
                if (bigint_equal(*element.big_int_value(), *wanted_val.big_int_value()))
                    return JsValue::make_number(static_cast<double>(i));
            }
            return JsValue::make_number(-1);
        }
        const double wanted = wanted_val.number_val;
        for (std::size_t i = start + 1; i-- > 0;) {
            const double element = load_element(elements_of_const(*data) + i * element_size(data->type), data->type);
            if (element == wanted) return JsValue::make_number(static_cast<double>(i));
        }
        return JsValue::make_number(-1);
    });

    js_define_method(proto, "includes", 1, [](Args args) {
        auto data = require_view(JsValue::current_this(), "TypedArray.prototype.includes");
        const std::size_t len = effective_length(*data);
        if (len == 0) return JsValue::make_boolean(false);
        const JsValue& wanted = js_arg(args, 0);
        const double from = args.size() > 1 ? to_integer_or_infinity(js_to_number(args[1])) : 0;
        std::size_t start = 0;
        if (from >= 0) {
            if (from >= static_cast<double>(len)) return JsValue::make_boolean(false);
            start = static_cast<std::size_t>(from);
        } else {
            const double sum = static_cast<double>(len) + from;
            start = sum < 0 ? 0 : static_cast<std::size_t>(sum);
        }
        if (wanted.is_undefined()) {
            const std::size_t live_len = effective_length(*data);
            return JsValue::make_boolean(live_len < len);
        }
        const bool want_bigint = is_bigint_element(data->type);
        if (want_bigint ? wanted.type != JsType::BigInt : wanted.type != JsType::Number)
            return JsValue::make_boolean(false);
        const std::size_t live_len = std::min(len, effective_length(*data));
        if (want_bigint) {
            for (std::size_t i = start; i < live_len; ++i) {
                const JsValue element =
                    load_element_value(elements_of_const(*data) + i * element_size(data->type), data->type);
                if (bigint_equal(*element.big_int_value(), *wanted.big_int_value()))
                    return JsValue::make_boolean(true);
            }
            return JsValue::make_boolean(false);
        }
        const double wanted_number = wanted.number_val;
        for (std::size_t i = start; i < live_len; ++i) {
            const double element = load_element(elements_of_const(*data) + i * element_size(data->type), data->type);
            // SameValueZero: NaN is found by includes, where indexOf misses it.
            if (element == wanted_number || (std::isnan(element) && std::isnan(wanted_number)))
                return JsValue::make_boolean(true);
        }
        return JsValue::make_boolean(false);
    });

    // §23.2.3.30: `%TypedArray%.prototype.toString` *is* the function object
    // `Array.prototype.toString` — the same value, not a copy that answers the
    // same text. `Uint8Array.prototype.toString === Array.prototype.toString`
    // is therefore true, as it is in a browser and in Node. Array's asks the
    // receiver for `join` by name, and a typed array inherits `join` from this
    // very prototype, so the text is unchanged (`new Float32Array([NaN])
    // .join()` is still "NaN", because a typed array has no holes).
    {
        JsValue array_proto_value = JsValue::make_object(JsIntrinsics::get().array_proto);
        js_define_hidden(proto, "toString", array_proto_value.get_property("toString"));
        // §23.2.3.29, and *not* the same function as Array's: the receiver
        // must be a typed array, so `call(42)`, `call({length:1,0:5})`, an
        // ArrayBuffer and a DataView are TypeErrors where Array's boxes the
        // primitive and joins it.
        js_define_hidden(proto, "toLocaleString", js_make_method("toLocaleString", 0, [](Args args) {
            auto data = require_view(JsValue::current_this(), "TypedArray.prototype.toLocaleString");
            // [[ArrayLength]], the internal slot, never a `length` property a
            // script may have redefined (test262's
            // get-length-uses-internal-arraylength).
            const JsValue locales = js_arg(args, 0);
            const JsValue options = js_arg(args, 1);
            const std::size_t len = effective_length(*data);
            std::string out;
            for (std::size_t i = 0; i < len; ++i) {
                if (i) out += ",";
                const JsValue element = read_live(*data, i);
                // If a shrinking RAB made this index out of bounds, ECMA-262
                // treats the missing element as undefined -> "".
                if (element.is_nullish()) continue;
                JsValue method = element.get_property("toLocaleString");
                if (!method.is_function()) {
                    js_throw_type_error(
                        "TypedArray.prototype.toLocaleString: the element has no toLocaleString");
                }
                out += js_to_string(method.call_with_this(element, {locales, options}));
            }
            return JsValue::make_string(out);
        }));
    }

    js_define_method(proto, "join", 1, [](Args args) {
        auto data = require_view(JsValue::current_this(), "TypedArray.prototype.join");
        const std::size_t len = effective_length(*data);
        const std::string separator =
            args.empty() || args[0].is_undefined() ? "," : js_to_string(args[0]);
        std::string out;
        for (std::size_t i = 0; i < len; ++i) {
            if (i) out += separator;
            if (i < effective_length(*data)) {
                const JsValue element = load_element_value(
                    elements_of_const(*data) + i * element_size(data->type), data->type);
                out += js_to_string(element);
            }
        }
        return JsValue::make_string(out);
    });

    js_define_method(proto, "reverse", 0, [](Args) {
        auto data = require_view(JsValue::current_this(), "TypedArray.prototype.reverse");
        if (data->buffer->immutable)
            js_throw_type_error("TypedArray.prototype.reverse: the buffer is immutable");
        const std::size_t len = effective_length(*data);
        const std::size_t size = static_cast<std::size_t>(element_size(data->type));
        for (std::size_t i = 0, j = len ? len - 1 : 0; i < j; ++i, --j) {
            std::vector<uint8_t> left(size), right(size);
            std::memcpy(left.data(), elements_of_const(*data) + i * size, size);
            std::memcpy(right.data(), elements_of_const(*data) + j * size, size);
            std::memcpy(elements_of(*data) + i * size, right.data(), size);
            std::memcpy(elements_of(*data) + j * size, left.data(), size);
        }
        return JsValue::current_this();
    });

    // The iterating half of the prototype. Every callback takes
    // `(value, index, typedArray)`, and every one that makes a new view makes
    // it of the receiver's own element type and prototype, so a subclass stays
    // a subclass. §23.2.3's iterating methods have no species step: they take
    // the intrinsic for the element type and set the result's prototype from
    // the receiver, which is what these do — so `map` and `filter` on a
    // subclass already returned the subclass before `[@@species]` existed.
    // (`%TypedArray%` carries `[@@species]` now; see above. Two of these get
    // the result's prototype wrong on a subclass, both older than this comment
    // and neither about species: `slice` drops the subclass, and `toSorted`,
    // `toReversed` and `with` keep it where §23.2.3.30 and its neighbours say
    // to use `%TypedArray%`'s intrinsic — their own rows.)
    auto receiver_proto = [](const std::shared_ptr<TypedArrayData>& data) -> JsObject* {
        JsObject* self = JsValue::current_this().object_val.get();
        if (self && self->prototype) return self->prototype;
        return realm().protos[static_cast<int>(data->type)];
    };
    auto copy_like = [](const TypedArrayData& data, const std::vector<JsValue>& values,
                        JsObject* proto) {
        auto out = std::make_shared<TypedArrayData>();
        const std::size_t size = static_cast<std::size_t>(element_size(data.type));
        out->buffer = make_fixed_buffer(values.size() * size);
        out->type = data.type;
        out->length = values.size();
        for (std::size_t i = 0; i < values.size(); ++i)
            store_element_raw_value(elements_of(*out) + i * size, out->type, values[i]);
        return make_view_object(std::move(out), proto);
    };
    auto collect = [](const TypedArrayData& data) {
        const std::size_t len = effective_length(data);
        std::vector<JsValue> values;
        values.reserve(len);
        for (std::size_t i = 0; i < len; ++i)
            values.push_back(load_element_value(
                elements_of_const(data) + i * element_size(data.type), data.type));
        return values;
    };

    js_define_method(proto, "at", 1, [](Args args) {
        auto data = require_view(JsValue::current_this(), "TypedArray.prototype.at");
        const std::size_t len = effective_length(*data);
        const double relative = to_integer_or_infinity(js_to_number(js_arg(args, 0)));
        const double index = relative < 0 ? relative + static_cast<double>(len) : relative;
        if (index < 0 || index >= static_cast<double>(len))
            return JsValue::make_undefined();
        return read_live(*data, static_cast<std::size_t>(index));
    });

    js_define_method(proto, "map", 1, [](Args args) {
        const JsValue self = JsValue::current_this();
        auto data = require_view(self, "TypedArray.prototype.map");
        const std::size_t len = effective_length(*data);
        const JsValue callback = require_callback(args, "TypedArray.prototype.map");
        // §23.2.3.20: the result is made first, with the length, and each mapped
        // value is Set into it as it is produced -- not collected and copied at
        // the end -- so a mapper that shrinks the result's buffer is seen.
        CreatedTypedArray created = typed_array_species_create(self, *data, len, "TypedArray.prototype.map");
        for (std::size_t i = 0; i < len; ++i) {
            const JsValue current = read_live(*data, i);
            const JsValue mapped = js_call(callback, js_arg(args, 1),
                                           {current, JsValue::make_number(static_cast<double>(i)), self});
            typed_array_set_index(*created.data, i, mapped);
        }
        return created.object;
    });

    js_define_method(proto, "filter", 1, [](Args args) {
        const JsValue self = JsValue::current_this();
        auto data = require_view(self, "TypedArray.prototype.filter");
        const std::size_t len = effective_length(*data);
        const JsValue callback = require_callback(args, "TypedArray.prototype.filter");
        std::vector<JsValue> kept;
        for (std::size_t i = 0; i < len; ++i) {
            const JsValue current = read_live(*data, i);
            const JsValue decision = js_call(callback, js_arg(args, 1),
                                             {current, JsValue::make_number(static_cast<double>(i)), self});
            if (decision.is_truthy()) kept.push_back(current);
        }
        // §23.2.3.11: the result is made after the callbacks, with the count of
        // the kept values, and only then are they Set into it.
        CreatedTypedArray created = typed_array_species_create(self, *data, kept.size(),
                                                               "TypedArray.prototype.filter");
        for (std::size_t i = 0; i < kept.size(); ++i)
            typed_array_set_index(*created.data, i, kept[i]);
        return created.object;
    });

    js_define_method(proto, "forEach", 1, [](Args args) {
        const JsValue self = JsValue::current_this();
        auto data = require_view(self, "TypedArray.prototype.forEach");
        const std::size_t len = effective_length(*data);
        const JsValue callback = require_callback(args, "TypedArray.prototype.forEach");
        for (std::size_t i = 0; i < len; ++i)
            js_call(callback, js_arg(args, 1),
                    {read_live(*data, i), JsValue::make_number(static_cast<double>(i)), self});
        return JsValue::make_undefined();
    });

    js_define_method(proto, "some", 1, [](Args args) {
        const JsValue self = JsValue::current_this();
        auto data = require_view(self, "TypedArray.prototype.some");
        const std::size_t len = effective_length(*data);
        const JsValue callback = require_callback(args, "TypedArray.prototype.some");
        for (std::size_t i = 0; i < len; ++i) {
            if (js_call(callback, js_arg(args, 1),
                        {read_live(*data, i), JsValue::make_number(static_cast<double>(i)), self})
                    .is_truthy())
                return JsValue::make_boolean(true);
        }
        return JsValue::make_boolean(false);
    });

    js_define_method(proto, "every", 1, [](Args args) {
        const JsValue self = JsValue::current_this();
        auto data = require_view(self, "TypedArray.prototype.every");
        const std::size_t len = effective_length(*data);
        const JsValue callback = require_callback(args, "TypedArray.prototype.every");
        for (std::size_t i = 0; i < len; ++i) {
            if (!js_call(callback, js_arg(args, 1),
                         {read_live(*data, i), JsValue::make_number(static_cast<double>(i)), self})
                     .is_truthy())
                return JsValue::make_boolean(false);
        }
        return JsValue::make_boolean(true);
    });

    js_define_method(proto, "find", 1, [](Args args) {
        const JsValue self = JsValue::current_this();
        auto data = require_view(self, "TypedArray.prototype.find");
        const std::size_t len = effective_length(*data);
        const JsValue callback = require_callback(args, "TypedArray.prototype.find");
        for (std::size_t i = 0; i < len; ++i) {
            const JsValue current = read_live(*data, i);
            if (js_call(callback, js_arg(args, 1),
                        {current, JsValue::make_number(static_cast<double>(i)), self})
                    .is_truthy())
                return current;
        }
        return JsValue::make_undefined();
    });

    js_define_method(proto, "findIndex", 1, [](Args args) {
        const JsValue self = JsValue::current_this();
        auto data = require_view(self, "TypedArray.prototype.findIndex");
        const std::size_t len = effective_length(*data);
        const JsValue callback = require_callback(args, "TypedArray.prototype.findIndex");
        for (std::size_t i = 0; i < len; ++i) {
            if (js_call(callback, js_arg(args, 1),
                        {read_live(*data, i), JsValue::make_number(static_cast<double>(i)), self})
                    .is_truthy())
                return JsValue::make_number(static_cast<double>(i));
        }
        return JsValue::make_number(-1);
    });

    // ES2023 §23.2.3.10 and §23.2.3.11. `Array.prototype` has had these two
    // since Phase 213's family, and `%TypedArray%.prototype` did not: every
    // other `Array.prototype` method the language defines for typed arrays is
    // installed here, so `new Uint8Array(3).findLast` answered `undefined`
    // while `[1,2,3].findLast` answered a function. The walk is downwards —
    // `len - 1` to 0 — and reads each element live, as `find` does.
    js_define_method(proto, "findLast", 1, [](Args args) {
        const JsValue self = JsValue::current_this();
        auto data = require_view(self, "TypedArray.prototype.findLast");
        const std::size_t len = effective_length(*data);
        const JsValue callback = require_callback(args, "TypedArray.prototype.findLast");
        for (std::size_t i = len; i > 0; --i) {
            const JsValue current = read_live(*data, i - 1);
            if (js_call(callback, js_arg(args, 1),
                        {current, JsValue::make_number(static_cast<double>(i - 1)), self})
                    .is_truthy())
                return current;
        }
        return JsValue::make_undefined();
    });

    js_define_method(proto, "findLastIndex", 1, [](Args args) {
        const JsValue self = JsValue::current_this();
        auto data = require_view(self, "TypedArray.prototype.findLastIndex");
        const std::size_t len = effective_length(*data);
        const JsValue callback = require_callback(args, "TypedArray.prototype.findLastIndex");
        for (std::size_t i = len; i > 0; --i) {
            if (js_call(callback, js_arg(args, 1),
                        {read_live(*data, i - 1), JsValue::make_number(static_cast<double>(i - 1)), self})
                    .is_truthy())
                return JsValue::make_number(static_cast<double>(i - 1));
        }
        return JsValue::make_number(-1);
    });

    js_define_method(proto, "reduce", 1, [](Args args) {
        const JsValue self = JsValue::current_this();
        auto data = require_view(self, "TypedArray.prototype.reduce");
        const std::size_t len = effective_length(*data);
        const JsValue callback = require_callback(args, "TypedArray.prototype.reduce");
        std::size_t i = 0;
        JsValue accumulator;
        if (args.size() > 1) {
            accumulator = args[1];
        } else {
            if (len == 0)
                js_throw_type_error("TypedArray.prototype.reduce: the array is empty and no initial value was given");
            accumulator = read_live(*data, 0);
            i = 1;
        }
        for (; i < len; ++i)
            accumulator = js_call(callback, JsValue::make_undefined(),
                                  {accumulator, read_live(*data, i),
                                   JsValue::make_number(static_cast<double>(i)), self});
        return accumulator;
    });

    js_define_method(proto, "reduceRight", 1, [](Args args) {
        const JsValue self = JsValue::current_this();
        auto data = require_view(self, "TypedArray.prototype.reduceRight");
        const std::size_t len = effective_length(*data);
        const JsValue callback = require_callback(args, "TypedArray.prototype.reduceRight");
        if (len == 0 && args.size() <= 1)
            js_throw_type_error("TypedArray.prototype.reduceRight: the array is empty and no initial value was given");
        std::size_t i = len;
        JsValue accumulator;
        if (args.size() > 1) {
            accumulator = args[1];
        } else {
            --i;
            accumulator = read_live(*data, i);
        }
        while (i > 0) {
            --i;
            accumulator = js_call(callback, JsValue::make_undefined(),
                                  {accumulator, read_live(*data, i),
                                   JsValue::make_number(static_cast<double>(i)), self});
        }
        return accumulator;
    });

    // The default comparison is numeric, not the string comparison an Array
    // sort falls back to: `Float64Array.of(9, 10).sort()` is 9, 10 where
    // `[9, 10].sort()` is 10, 9. NaN compares greater than every number, and
    // the sort is stable either way.
    auto typed_sort = [](std::vector<JsValue>& values, ElementType type, const JsValue& comparator) {
        if (comparator.is_function()) {
            std::stable_sort(values.begin(), values.end(),
                             [&comparator](const JsValue& left, const JsValue& right) {
                                 return js_to_number(js_call(comparator, JsValue::make_undefined(),
                                                             {left, right})) < 0;
                             });
            return;
        }
        if (is_bigint_element(type)) {
            const bool is_signed = type == ElementType::BigInt64;
            std::stable_sort(values.begin(), values.end(),
                             [is_signed](const JsValue& left, const JsValue& right) {
                                 const uint64_t lraw = bigint_to_uint64(left);
                                 const uint64_t rraw = bigint_to_uint64(right);
                                 if (is_signed) return static_cast<int64_t>(lraw) < static_cast<int64_t>(rraw);
                                 return lraw < rraw;
                             });
            return;
        }
        std::stable_sort(values.begin(), values.end(), [](const JsValue& lv, const JsValue& rv) {
            const double left = lv.number_val;
            const double right = rv.number_val;
            const bool left_nan = std::isnan(left);
            const bool right_nan = std::isnan(right);
            if (left_nan || right_nan) return !left_nan && right_nan;
            if (left == 0.0 && right == 0.0) return std::signbit(left) && !std::signbit(right);
            return left < right;
        });
    };
    auto sorted_copy = [typed_sort, collect, copy_like, receiver_proto](Args args, const char* what) {
        auto data = require_view(JsValue::current_this(), what);
        const JsValue comparator = js_arg(args, 0);
        if (!comparator.is_undefined() && !comparator.is_function())
            js_throw_type_error(std::string(what) + ": the comparator is not callable");
        std::vector<JsValue> values = collect(*data);
        typed_sort(values, data->type, comparator);
        return copy_like(*data, values, receiver_proto(data));
    };

    js_define_method(proto, "sort", 1, [typed_sort, collect](Args args) {
        const JsValue self = JsValue::current_this();
        auto data = require_view(self, "TypedArray.prototype.sort");
        if (data->buffer->immutable)
            js_throw_type_error("TypedArray.prototype.sort: the buffer is immutable");
        const JsValue comparator = js_arg(args, 0);
        if (!comparator.is_undefined() && !comparator.is_function())
            js_throw_type_error("TypedArray.prototype.sort: the comparator is not callable");
        std::vector<JsValue> values = collect(*data);
        typed_sort(values, data->type, comparator);
        const std::size_t size = static_cast<std::size_t>(element_size(data->type));
        const std::size_t write_len = std::min(values.size(), effective_length(*data));
        for (std::size_t i = 0; i < write_len; ++i)
            store_element_raw_value(elements_of(*data) + i * size, data->type, values[i]);
        return self;
    });

    js_define_method(proto, "toSorted", 1, [sorted_copy](Args args) {
        return sorted_copy(args, "TypedArray.prototype.toSorted");
    });

    js_define_method(proto, "toReversed", 0, [collect, copy_like, receiver_proto](Args) {
        auto data = require_view(JsValue::current_this(), "TypedArray.prototype.toReversed");
        std::vector<JsValue> values = collect(*data);
        std::reverse(values.begin(), values.end());
        return copy_like(*data, values, receiver_proto(data));
    });

    js_define_method(proto, "with", 2, [copy_like, receiver_proto](Args args) {
        auto data = require_view(JsValue::current_this(), "TypedArray.prototype.with");
        const std::size_t len = effective_length(*data);
        const double relative = to_integer_or_infinity(js_to_number(js_arg(args, 0)));
        const CoercedElement coerced = coerce_element(data->type, js_arg(args, 1));
        const double index = relative < 0 ? relative + static_cast<double>(len) : relative;
        // §23.2.3.36 step 9: validate IsValidIntegerIndex against the live length after coercions.
        if (is_out_of_bounds(*data) || index < 0 || index >= static_cast<double>(effective_length(*data)))
            js_throw_range_error("TypedArray.prototype.with: the index is out of range");
        std::vector<JsValue> values;
        values.reserve(len);
        const std::size_t live_len = effective_length(*data);
        for (std::size_t i = 0; i < len; ++i) {
            if (i == static_cast<std::size_t>(index)) {
                values.push_back(coerced.js_value);
            } else if (i < live_len) {
                values.push_back(load_element_value(
                    elements_of_const(*data) + i * element_size(data->type), data->type));
            } else if (is_bigint_element(data->type)) {
                values.push_back(to_bigint_element(JsValue::make_undefined()));
            } else {
                values.push_back(JsValue::make_number(std::numeric_limits<double>::quiet_NaN()));
            }
        }
        return copy_like(*data, values, receiver_proto(data));
    });

    js_define_method(proto, "keys", 0, [](Args) {
        JsValue view = JsValue::current_this();
        require_view(view, "TypedArray.prototype.keys");
        return make_iterator(view, 0);
    });
    JsValue values_iterator = js_make_method("values", 0, [](Args) {
        JsValue view = JsValue::current_this();
        require_view(view, "TypedArray.prototype.values");
        return make_iterator(view, 1);
    });
    js_define_hidden(proto, "values", values_iterator);
    js_define_hidden(proto, kIteratorKey, values_iterator);
    js_define_method(proto, "entries", 0, [](Args) {
        JsValue view = JsValue::current_this();
        require_view(view, "TypedArray.prototype.entries");
        return make_iterator(view, 2);
    });


    // as_prototype(), not function_cell(): the cell is what the eleven constructors
    // link to, and only as_prototype() also records the function in it. Without
    // that record `Object.getPrototypeOf(Int8Array)` is a plain object, so
    // `typeof` says "object" and `new` and IsConstructor refuse it.
    realm().typed_array_ctor_cell = constructor.as_prototype();
}

static bool is_ascii_whitespace(char c) {
    return c == '\t' || c == '\n' || c == '\f' || c == '\r' || c == ' ';
}

static const std::string& base64_standard_alphabet() {
    static const std::string s = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    return s;
}

static int base64_char_value(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

static std::string base64_encode_bytes(const uint8_t* data, std::size_t len, bool url, bool omit_padding) {
    std::string alpha = url ? "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_" : base64_standard_alphabet();
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    for (std::size_t i = 0; i < len; i += 3) {
        uint32_t b0 = data[i];
        uint32_t b1 = (i + 1 < len) ? data[i + 1] : 0;
        uint32_t b2 = (i + 2 < len) ? data[i + 2] : 0;
        uint32_t triple = (b0 << 16) | (b1 << 8) | b2;
        out.push_back(alpha[(triple >> 18) & 0x3F]);
        out.push_back(alpha[(triple >> 12) & 0x3F]);
        if (i + 1 < len) out.push_back(alpha[(triple >> 6) & 0x3F]);
        else if (!omit_padding) out.push_back('=');
        if (i + 2 < len) out.push_back(alpha[triple & 0x3F]);
        else if (!omit_padding) out.push_back('=');
    }
    return out;
}

struct FromBase64Result {
    std::vector<uint8_t> bytes;
    std::size_t read{0};
    std::string error;
    bool has_error{false};
};

static std::size_t skip_ascii_whitespace(const std::string& s, std::size_t idx) {
    while (idx < s.size() && is_ascii_whitespace(s[idx])) ++idx;
    return idx;
}

static FromBase64Result decode_base64_chunk(const std::string& chunk, bool throw_on_extra_bits) {
    FromBase64Result r;
    std::size_t chunk_len = chunk.size();
    std::string padded = chunk;
    if (chunk_len == 2) padded += "AA";
    else if (chunk_len == 3) padded += "A";
    int vals[4];
    for (int i = 0; i < 4; ++i) vals[i] = base64_char_value(padded[i]);
    uint32_t triple = (static_cast<uint32_t>(vals[0]) << 18) | (static_cast<uint32_t>(vals[1]) << 12) | (static_cast<uint32_t>(vals[2]) << 6) | static_cast<uint32_t>(vals[3]);
    uint8_t b0 = (triple >> 16) & 0xFF;
    uint8_t b1 = (triple >> 8) & 0xFF;
    uint8_t b2 = triple & 0xFF;
    if (chunk_len == 2) {
        if (throw_on_extra_bits && b1 != 0) { r.has_error = true; r.error = "extra bits"; return r; }
        r.bytes.push_back(b0);
    } else if (chunk_len == 3) {
        if (throw_on_extra_bits && b2 != 0) { r.has_error = true; r.error = "extra bits"; return r; }
        r.bytes.push_back(b0); r.bytes.push_back(b1);
    } else {
        r.bytes.push_back(b0); r.bytes.push_back(b1); r.bytes.push_back(b2);
    }
    return r;
}

static FromBase64Result from_base64_impl(const std::string& input, const std::string& alphabet, const std::string& last_chunk_handling, std::size_t max_length) {
    FromBase64Result res;
    res.read = 0;
    if (max_length == 0) return res;
    std::size_t read = 0;
    std::vector<uint8_t> bytes;
    std::string chunk;
    std::size_t chunk_len = 0;
    std::size_t index = 0;
    std::size_t length = input.size();
    while (true) {
        index = skip_ascii_whitespace(input, index);
        if (index == length) {
            if (chunk_len > 0) {
                if (last_chunk_handling == "stop-before-partial") {
                    return FromBase64Result{bytes, read, "", false};
                } else if (last_chunk_handling == "loose") {
                    if (chunk_len == 1) {
                        return FromBase64Result{bytes, read, "SyntaxError: base64", true};
                    }
                    auto decoded = decode_base64_chunk(chunk, false);
                    if (decoded.has_error) return FromBase64Result{bytes, read, decoded.error, true};
                    bytes.insert(bytes.end(), decoded.bytes.begin(), decoded.bytes.end());
                } else {
                    return FromBase64Result{bytes, read, "SyntaxError: base64", true};
                }
            }
            res.bytes = bytes;
            res.read = length;
            res.has_error = false;
            return res;
        }
        char ch = input[index];
        std::string char_str(1, ch);
        index += 1;
        if (ch == '=') {
            if (chunk_len < 2) {
                return FromBase64Result{bytes, read, "SyntaxError: base64", true};
            }
            index = skip_ascii_whitespace(input, index);
            if (chunk_len == 2) {
                if (index == length) {
                    if (last_chunk_handling == "stop-before-partial") {
                        return FromBase64Result{bytes, read, "", false};
                    }
                    return FromBase64Result{bytes, read, "SyntaxError: base64 padding", true};
                }
                char next_ch = input[index];
                if (next_ch == '=') {
                    index = skip_ascii_whitespace(input, index + 1);
                } else {
                    return FromBase64Result{bytes, read, "SyntaxError: base64", true};
                }
            }
            if (index < length) {
                return FromBase64Result{bytes, read, "SyntaxError: base64", true};
            }
            bool throw_on_extra = (last_chunk_handling == "strict");
            auto decoded = decode_base64_chunk(chunk, throw_on_extra);
            if (decoded.has_error) return FromBase64Result{bytes, read, decoded.error, true};
            bytes.insert(bytes.end(), decoded.bytes.begin(), decoded.bytes.end());
            res.bytes = bytes;
            res.read = length;
            return res;
        }
        if (alphabet == "base64url") {
            if (ch == '+' || ch == '/') {
                return FromBase64Result{bytes, read, "SyntaxError: base64url", true};
            } else if (ch == '-') {
                ch = '+'; char_str[0] = '+';
            } else if (ch == '_') {
                ch = '/'; char_str[0] = '/';
            }
        }
        if (base64_char_value(ch) < 0) {
            return FromBase64Result{bytes, read, "SyntaxError: base64", true};
        }
        std::size_t remaining = (max_length > bytes.size()) ? (max_length - bytes.size()) : 0;
        if ((remaining == 1 && chunk_len == 2) || (remaining == 2 && chunk_len == 3)) {
            return FromBase64Result{bytes, read, "", false};
        }
        chunk += char_str;
        chunk_len = chunk.size();
        if (chunk_len == 4) {
            auto decoded = decode_base64_chunk(chunk, false);
            if (decoded.has_error) return FromBase64Result{bytes, read, decoded.error, true};
            bytes.insert(bytes.end(), decoded.bytes.begin(), decoded.bytes.end());
            chunk.clear(); chunk_len = 0;
            read = index;
            if (bytes.size() == max_length) {
                return FromBase64Result{bytes, read, "", false};
            }
            if (bytes.size() > max_length) {
                bytes.resize(max_length);
                return FromBase64Result{bytes, read, "", false};
            }
        }
    }
}

struct FromHexResult {
    std::vector<uint8_t> bytes;
    std::size_t read{0};
    std::string error;
    bool has_error{false};
};

static FromHexResult from_hex_impl(const std::string& s, std::size_t max_length) {
    FromHexResult res;
    std::size_t length = s.size();
    if (length % 2 != 0) {
        res.has_error = true; res.error = "SyntaxError: hex odd length"; res.read = 0; return res;
    }
    std::size_t read = 0;
    std::vector<uint8_t> bytes;
    auto hex_val = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    while (read < length && bytes.size() < max_length) {
        std::string hexits = s.substr(read, 2);
        int hi = hex_val(hexits[0]);
        int lo = hex_val(hexits[1]);
        if (hi < 0 || lo < 0) {
            res.has_error = true; res.error = "SyntaxError: hex"; res.bytes = bytes; res.read = read; return res;
        }
        read += 2;
        bytes.push_back(static_cast<uint8_t>((hi << 4) | lo));
    }
    res.bytes = bytes; res.read = read; return res;
}

static JsValue get_options_object(const JsValue& options) {
    if (options.is_undefined()) {
        JsObject* obj = Heap::default_heap().allocate_object();
        return JsValue::make_object(obj);
    }
    if (!options.is_object_like()) js_throw_type_error("options is not an object");
    return options;
}

// ---------------------------------------------------------------------------
// Each typed-array constructor

// ---------------------------------------------------------------------------

void install_one(JsEnvironment& global, ElementType type) {
    const int index = static_cast<int>(type);
    JsObject* proto = Heap::default_heap().allocate_object();
    proto->prototype = realm().typed_array_proto;
    realm().protos[index] = proto;
    JsValue proto_value = JsValue::make_object(proto);

    const char* name = element_name(type);
    JsValue constructor = js_make_native(name, 3, [type](Args args) -> JsValue {
        return construct_view(args, type);
    });
    // The chain the standard has: the constructor inherits from %TypedArray%,
    // so `Object.getPrototypeOf(Uint8Array)` is the abstract class. A native
    // function keeps its properties in a table and has no heap cell until
    // function_cell() makes one, which is what a prototype link needs.
    if (realm().typed_array_ctor_cell) {
        if (JsObject* cell = constructor.function_cell())
            cell->prototype = realm().typed_array_ctor_cell;
    }
    realm().ctor_cells[index] = constructor.as_prototype();
    // `__typedarray_kind__` is how a subclass's `new.target` finds its element
    // type: `class L extends Int16Array {}` makes an Int16Array view.
    constructor.define_property("__typedarray_kind__", JsValue::make_number(index), 0);
    constructor.define_property("prototype", proto_value, 0);
    constructor.define_property("BYTES_PER_ELEMENT", JsValue::make_number(element_size(type)), 0);
    js_define_hidden(proto, "constructor", constructor);
    proto_value.define_property("BYTES_PER_ELEMENT", JsValue::make_number(element_size(type)), 0);

    if (type == ElementType::Uint8) {
        js_define_method(proto, "toHex", 0, [](Args) {
            auto data = require_view(JsValue::current_this(), "Uint8Array.prototype.toHex");
            if (data->type != ElementType::Uint8) js_throw_type_error("Uint8Array.prototype.toHex: receiver is not a Uint8Array");
            if (is_out_of_bounds(*data)) js_throw_type_error("Uint8Array.prototype.toHex: the buffer was detached or resized out of bounds");
            std::size_t len = effective_length(*data);
            const uint8_t* bytes = elements_of_const(*data);
            std::string out; out.reserve(len * 2);
            const char* hex = "0123456789abcdef";
            for (std::size_t i = 0; i < len; ++i) { out.push_back(hex[(bytes[i] >> 4) & 0xF]); out.push_back(hex[bytes[i] & 0xF]); }
            return JsValue::make_string(out);
        });
        js_define_method(proto, "toBase64", 0, [](Args args) {
            // ValidateUint8Array here checks the slot and the element type
            // only: the detached check is a later step, after the options
            // are read and validated (§23.2.3.34). require_view would throw
            // it first -- an alphabet getter on a detached receiver must
            // still fire, and an invalid alphabet must report itself, not
            // the detachment (Phase 1666; setFromBase64 keeps require_view,
            // whose early check Chromium 158 agrees with).
            auto data = view_of(JsValue::current_this());
            if (!data) js_throw_type_error("Uint8Array.prototype.toBase64: receiver is not a typed array");
            if (data->type != ElementType::Uint8) js_throw_type_error("Uint8Array.prototype.toBase64: receiver is not a Uint8Array");
            JsValue opts_val = args.size() >= 1 ? args[0] : JsValue::make_undefined();
            JsValue opts = get_options_object(opts_val);
            std::string alphabet = "base64";
            JsValue alpha_v = opts.get_property("alphabet");
            if (!alpha_v.is_undefined()) {
                if (alpha_v.type != JsType::String) js_throw_type_error("toBase64: alphabet must be a string");
                alphabet = js_to_string(alpha_v);
                if (alphabet != "base64" && alphabet != "base64url") js_throw_type_error("toBase64: alphabet must be 'base64' or 'base64url'");
            }
            bool omit_padding = opts.get_property("omitPadding").is_truthy();
            if (is_out_of_bounds(*data)) js_throw_type_error("Uint8Array.prototype.toBase64: the buffer was detached or resized out of bounds");
            std::size_t len = effective_length(*data);
            const uint8_t* bytes = elements_of_const(*data);
            std::string out = base64_encode_bytes(bytes, len, alphabet == "base64url", omit_padding);
            return JsValue::make_string(out);
        });
        js_define_method(proto, "setFromHex", 1, [](Args args) {
            auto data = require_view(JsValue::current_this(), "Uint8Array.prototype.setFromHex");
            if (data->type != ElementType::Uint8) js_throw_type_error("Uint8Array.prototype.setFromHex: receiver is not a Uint8Array");
            if (data->buffer->immutable) js_throw_type_error("Uint8Array.prototype.setFromHex: the buffer is immutable");
            if (js_arg(args, 0).type != JsType::String) js_throw_type_error("Uint8Array.prototype.setFromHex: argument is not a string");
            std::string s = js_to_string(js_arg(args, 0));
            if (is_out_of_bounds(*data)) js_throw_type_error("Uint8Array.prototype.setFromHex: the buffer was detached or resized out of bounds");
            std::size_t byte_len = effective_length(*data);
            auto res = from_hex_impl(s, byte_len);
            if (!res.bytes.empty()) {
                uint8_t* out = elements_of(*data);
                std::memcpy(out, res.bytes.data(), res.bytes.size());
            }
            if (res.has_error) js_throw_error(JsErrorKind::SyntaxError, res.error);
            JsObject* obj = Heap::default_heap().allocate_object();
            JsValue ret = JsValue::make_object(obj);
            ret.define_property("read", JsValue::make_number(static_cast<double>(res.read)), PropertyMap::Default);
            ret.define_property("written", JsValue::make_number(static_cast<double>(res.bytes.size())), PropertyMap::Default);
            return ret;
        });
        js_define_method(proto, "setFromBase64", 1, [](Args args) {
            auto data = require_view(JsValue::current_this(), "Uint8Array.prototype.setFromBase64");
            if (data->type != ElementType::Uint8) js_throw_type_error("Uint8Array.prototype.setFromBase64: receiver is not a Uint8Array");
            if (data->buffer->immutable) js_throw_type_error("Uint8Array.prototype.setFromBase64: the buffer is immutable");
            if (js_arg(args, 0).type != JsType::String) js_throw_type_error("Uint8Array.prototype.setFromBase64: argument is not a string");
            std::string s = js_to_string(js_arg(args, 0));
            JsValue opts_val = args.size() >= 2 ? args[1] : JsValue::make_undefined();
            JsValue opts = get_options_object(opts_val);
            std::string alphabet = "base64";
            JsValue alpha_v = opts.get_property("alphabet");
            if (!alpha_v.is_undefined()) {
                if (alpha_v.type != JsType::String) js_throw_type_error("setFromBase64: alphabet must be a string");
                alphabet = js_to_string(alpha_v);
                if (alphabet != "base64" && alphabet != "base64url") js_throw_type_error("setFromBase64: alphabet must be 'base64' or 'base64url'");
            }
            std::string last_chunk = "loose";
            JsValue lch_v = opts.get_property("lastChunkHandling");
            if (!lch_v.is_undefined()) {
                if (lch_v.type != JsType::String) js_throw_type_error("setFromBase64: lastChunkHandling must be a string");
                last_chunk = js_to_string(lch_v);
                if (last_chunk != "loose" && last_chunk != "strict" && last_chunk != "stop-before-partial") js_throw_type_error("setFromBase64: lastChunkHandling must be 'loose', 'strict' or 'stop-before-partial'");
            }
            if (is_out_of_bounds(*data)) js_throw_type_error("Uint8Array.prototype.setFromBase64: the buffer was detached or resized out of bounds");
            std::size_t byte_len = effective_length(*data);
            auto res = from_base64_impl(s, alphabet, last_chunk, byte_len);
            if (!res.bytes.empty()) {
                uint8_t* out = elements_of(*data);
                std::memcpy(out, res.bytes.data(), res.bytes.size());
            }
            if (res.has_error) js_throw_error(JsErrorKind::SyntaxError, res.error);
            JsObject* obj = Heap::default_heap().allocate_object();
            JsValue ret = JsValue::make_object(obj);
            ret.define_property("read", JsValue::make_number(static_cast<double>(res.read)), PropertyMap::Default);
            ret.define_property("written", JsValue::make_number(static_cast<double>(res.bytes.size())), PropertyMap::Default);
            return ret;
        });
        constructor.define_property("fromHex", js_make_method("fromHex", 1, [](Args args) {
            if (args.empty()) js_throw_type_error("Uint8Array.fromHex: missing argument");
            if (args[0].type != JsType::String) js_throw_type_error("Uint8Array.fromHex: argument is not a string");
            std::string s = js_to_string(args[0]);
            auto res = from_hex_impl(s, SIZE_MAX);
            if (res.has_error) js_throw_error(JsErrorKind::SyntaxError, res.error);
            auto data = std::make_shared<TypedArrayData>();
            data->buffer = make_fixed_buffer(res.bytes.size());
            data->length = res.bytes.size();
            data->type = ElementType::Uint8;
            if (!res.bytes.empty()) std::memcpy(elements_of(*data), res.bytes.data(), res.bytes.size());
            return make_view_object(std::move(data), realm().protos[static_cast<int>(ElementType::Uint8)]);
        }), PropertyMap::Hidden);
        constructor.define_property("fromBase64", js_make_method("fromBase64", 1, [](Args args) {
            if (args.empty()) js_throw_type_error("Uint8Array.fromBase64: missing argument");
            if (args[0].type != JsType::String) js_throw_type_error("Uint8Array.fromBase64: argument is not a string");
            std::string s = js_to_string(args[0]);
            JsValue opts_val = args.size() >= 2 ? args[1] : JsValue::make_undefined();
            JsValue opts = get_options_object(opts_val);
            std::string alphabet = "base64";
            JsValue alpha_v = opts.get_property("alphabet");
            if (!alpha_v.is_undefined()) {
                if (alpha_v.type != JsType::String) js_throw_type_error("fromBase64: alphabet must be a string");
                alphabet = js_to_string(alpha_v);
                if (alphabet != "base64" && alphabet != "base64url") js_throw_type_error("fromBase64: alphabet must be 'base64' or 'base64url'");
            }
            std::string last_chunk = "loose";
            JsValue lch_v = opts.get_property("lastChunkHandling");
            if (!lch_v.is_undefined()) {
                if (lch_v.type != JsType::String) js_throw_type_error("fromBase64: lastChunkHandling must be a string");
                last_chunk = js_to_string(lch_v);
                if (last_chunk != "loose" && last_chunk != "strict" && last_chunk != "stop-before-partial") js_throw_type_error("fromBase64: lastChunkHandling must be 'loose', 'strict' or 'stop-before-partial'");
            }
            auto res = from_base64_impl(s, alphabet, last_chunk, SIZE_MAX);
            if (res.has_error) js_throw_error(JsErrorKind::SyntaxError, res.error);
            auto data = std::make_shared<TypedArrayData>();
            data->buffer = make_fixed_buffer(res.bytes.size());
            data->length = res.bytes.size();
            data->type = ElementType::Uint8;
            if (!res.bytes.empty()) std::memcpy(elements_of(*data), res.bytes.data(), res.bytes.size());
            return make_view_object(std::move(data), realm().protos[static_cast<int>(ElementType::Uint8)]);
        }), PropertyMap::Hidden);
    }

    // `from` and `of` are not this constructor's own. §23.2.2.1 and §23.2.2.2
    // put both on `%TypedArray%`, which every concrete constructor inherits, so
    // `Int8Array.from === Uint8Array.from` and neither is an own property of
    // either one -- Node reports `Int8Array`'s own keys as
    // `length,name,prototype,BYTES_PER_ELEMENT` and nothing else. The two
    // functions below used to be made here, per constructor, and that is why
    // `TypedArray.from` (the abstract class the test262 harness reaches through
    // `Object.getPrototypeOf(Int8Array)`) was `undefined`. They are built once
    // in install_typed_array_prototype, keyed on the three concrete
    // constructors that need a type of their own -- see typed_array_from_impl.

    global.define(name, std::move(constructor));
}

} // namespace

bool is_buffer_source(const JsValue& value) {
    return view_of(value) || dataview_of(value) || buffer_of(value);
}

bool typed_array_iteration_length(const JsValue& value, std::size_t& length) {
    auto view = view_of(value);
    if (!view) return false;
    if (is_out_of_bounds(*view))
        js_throw_type_error("TypedArray iterator: the underlying buffer was detached or resized out of bounds");
    length = effective_length(*view);
    return true;
}

bool typed_array_has_elements(const JsValue& value) {
    auto view = view_of(value);
    if (!view || is_out_of_bounds(*view)) return false;
    // An immutable buffer's elements are already non-writable and non-configurable,
    // so SetIntegrityLevel's redefinition of them is the identical one and changes
    // nothing (Phase 482 freezes such a view on purpose).
    if (view->buffer->immutable) return false;
    return effective_length(*view) > 0;
}

bool view_is_typed_array(const JsValue& value) {
    return value.is_object() && view_of(value) != nullptr;
}

bool typed_array_immutable_index(const JsValue& value, const std::string& key) {
    auto view = view_of(value);
    if (!view || !view->buffer->immutable) return false;
    const auto index = parse_index(key);
    return index && *index < effective_length(*view);
}

bool typed_array_has_immutable_buffer(const JsValue& value) {
    auto view = view_of(value);
    return view && view->buffer->immutable;
}

bool typed_array_bytes(const JsValue& value, std::string& out) {
    out.clear();
    // A view: its live window of the buffer, in bytes, whatever its element type.
    if (auto view = view_of(value)) {
        if (is_out_of_bounds(*view)) return false;
        const auto byte_len = effective_byte_length(*view);
        out.assign(reinterpret_cast<const char*>(elements_of_const(*view)), byte_len);
        return true;
    }
    if (auto dv = dataview_of(value)) {
        if (is_out_of_bounds(*dv)) return false;
        const auto byte_len = effective_byte_length(*dv);
        out.assign(reinterpret_cast<const char*>(dataview_bytes(*dv)), byte_len);
        return true;
    }
    // A buffer: all of it.
    if (auto buffer = buffer_of(value)) {
        if (buffer->detached) return false;
        out.assign(reinterpret_cast<const char*>(buffer->bytes.data()), buffer->bytes.size());
        return true;
    }
    return false;
}

bool typed_array_write(const JsValue& view, const uint8_t* bytes, std::size_t count) {
    auto data = view_of(view);
    if (!data || data->buffer->immutable || is_out_of_bounds(*data)) return false;
    const auto capacity = effective_byte_length(*data);
    if (count > capacity) return false;
    if (count) std::memcpy(elements_of(*data), bytes, count);
    return true;
}

JsValue array_buffer_from_bytes(const std::string& bytes) {
    auto buffer = make_fixed_buffer(bytes.size());
    if (!bytes.empty()) std::memcpy(buffer->bytes.data(), bytes.data(), bytes.size());
    return make_buffer_object(buffer);
}

JsValue array_buffer_from_bytes(const std::string& bytes, bool resizable,
                                std::size_t max_byte_length) {
    if (resizable && max_byte_length < bytes.size())
        js_throw_range_error("ArrayBuffer clone maximum is below its byte length");
    auto buffer = make_fixed_buffer(bytes.size());
    if (resizable) {
        buffer->max_byte_length = max_byte_length;
        buffer->resizable = true;
    }
    if (!bytes.empty()) std::memcpy(buffer->bytes.data(), bytes.data(), bytes.size());
    return make_buffer_object(buffer);
}

JsValue typed_array_from_bytes(const std::string& bytes) {
    auto data = std::make_shared<TypedArrayData>();
    data->buffer = make_fixed_buffer(bytes.size());
    data->length = bytes.size();
    data->type = ElementType::Uint8;
    if (!bytes.empty()) std::memcpy(data->buffer->bytes.data(), bytes.data(), bytes.size());
    return make_view_object(std::move(data), realm().protos[static_cast<int>(ElementType::Uint8)]);
}

// ---------------------------------------------------------------------------
// What a structured clone needs
// ---------------------------------------------------------------------------
// The bytes, the element type and the window are all private to this file, so
// the clone asks here rather than reaching into the exotics. Nothing about the
// objects themselves changes: these read, and the two makers make new objects
// of the same shape a constructor would.

bool buffer_view_info(const JsValue& value, BufferViewInfo& out) {
    out = BufferViewInfo{};
    if (auto view = view_of(value)) {
        if (is_out_of_bounds(*view)) return false;
        out.kind = 2;
        out.element_type = static_cast<int>(view->type);
        out.byte_offset = effective_byte_offset(*view);
        out.byte_length = effective_byte_length(*view);
        out.length_tracking = view->length_tracking;
        out.resizable = view->buffer->resizable;
        out.max_byte_length = view->buffer->max_byte_length;
        out.buffer = buffer_object_for(view->buffer);
        return true;
    }
    if (auto dv = dataview_of(value)) {
        if (is_out_of_bounds(*dv)) return false;
        out.kind = 3;
        out.byte_offset = dv->byte_offset;
        out.byte_length = effective_byte_length(*dv);
        out.length_tracking = dv->length_tracking;
        out.resizable = dv->buffer->resizable;
        out.max_byte_length = dv->buffer->max_byte_length;
        out.buffer = buffer_object_for(dv->buffer);
        return true;
    }
    if (auto buffer = buffer_of(value)) {
        if (buffer->detached) return false;
        out.kind = 1;
        out.byte_length = buffer->bytes.size();
        out.resizable = buffer->resizable;
        out.max_byte_length = buffer->max_byte_length;
        return true;
    }
    return false;
}

const char* js_typed_array_name(const JsValue& value) {
    // The [[TypedArrayName]] §20.1.3.6 step 16 answers a view's brand with —
    // the same string §23.2.3.38's accessor gives — or null for anything that
    // is not a view at all. One table, `element_name`, so the brand and the
    // accessor cannot drift apart.
    const auto view = view_of(value);
    return view ? element_name(view->type) : nullptr;
}

JsValue typed_array_view_over(int element_type, const JsValue& buffer,
                              std::size_t byte_offset, std::size_t byte_length,
                              bool length_tracking) {
    if (element_type < 0 || element_type >= kElementTypeCount)
        js_throw_type_error("TypedArray: invalid element type");
    auto target = buffer_of(buffer);
    if (!target) js_throw_type_error("TypedArray: the buffer is not an ArrayBuffer");
    auto data = std::make_shared<TypedArrayData>();
    data->buffer = target;
    data->type = static_cast<ElementType>(element_type);
    data->byte_offset = byte_offset;
    data->length_tracking = length_tracking;
    const std::size_t size = static_cast<std::size_t>(element_size(data->type));
    data->length = length_tracking ? 0 : (size ? byte_length / size : 0);
    return make_view_object(std::move(data), realm().protos[element_type]);
}

JsValue data_view_over(const JsValue& buffer, std::size_t byte_offset, std::size_t byte_length,
                       bool length_tracking) {
    auto target = buffer_of(buffer);
    if (!target) js_throw_type_error("DataView: the buffer is not an ArrayBuffer");
    auto data = std::make_shared<DataViewData>();
    data->buffer = target;
    data->byte_offset = byte_offset;
    data->byte_length = byte_length;
    data->length_tracking = length_tracking;
    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = realm().dataview_proto;
    cell->exotic = std::make_shared<DataViewHolder>(data);
    return JsValue::make_object(cell);
}

JsObject* typed_array_prototype_for(int element_type) {
    if (element_type < 0 || element_type >= kElementTypeCount) return realm().typed_array_proto;
    return realm().protos[element_type];
}

bool array_buffer_is_transferable(const JsValue& value) {
    const auto buffer = buffer_of(value);
    return buffer && !buffer->detached && !buffer->immutable && !buffer->external;
}

bool value_is_array_buffer(const JsValue& value) {
    return static_cast<bool>(buffer_of(value));
}

bool array_buffer_transfer_into(const JsValue& source, const JsValue& target) {
    const auto from = buffer_of(source);
    const auto to = buffer_of(target);
    if (!from || !to || from == to || from->detached || from->immutable || from->external) return false;
    to->bytes = std::move(from->bytes);
    to->max_byte_length = from->max_byte_length;
    to->resizable = from->resizable;
    to->immutable = false;
    to->detached = false;
    from->bytes.clear();
    from->detached = true;
    return true;
}

bool array_buffer_transfer(const JsValue& value, JsValue& out) {
    auto buffer = buffer_of(value);
    if (!buffer || buffer->detached || buffer->immutable || buffer->external) return false;
    auto next = std::make_shared<ArrayBufferData>();
    next->bytes = std::move(buffer->bytes);
    next->max_byte_length = next->bytes.size();
    buffer->bytes.clear();
    buffer->bytes.shrink_to_fit();
    buffer->detached = true;
    out = make_buffer_object(next);
    return true;
}

JsValue array_buffer_over_external(std::shared_ptr<std::vector<std::uint8_t>>& bytes, bool resizable,
                                   std::size_t max_byte_length, ExternalBufferResize resize,
                                   void* resize_context, JsObject* external_owner) {
    auto data = std::make_shared<ArrayBufferData>();
    data->bytes = std::move(*bytes);
    data->resizable = resizable;
    data->max_byte_length = resizable ? max_byte_length : data->bytes.size();
    if (resizable && data->max_byte_length < data->bytes.size())
        js_throw_range_error("ArrayBuffer: maximum is below its byte length");
    data->external = true;
    data->external_resize = resize;
    data->external_resize_context = resize_context;
    data->external_owner = external_owner;
    bytes = std::shared_ptr<std::vector<std::uint8_t>>(data, &data->bytes);
    return make_buffer_object(data);
}

void array_buffer_release_external(const JsValue& buffer, std::shared_ptr<std::vector<std::uint8_t>>& bytes) {
    const auto data = buffer_of(buffer);
    if (!data || !data->external) return;
    bytes = std::make_shared<std::vector<std::uint8_t>>(std::move(data->bytes));
    data->bytes.clear();
    data->max_byte_length = 0;
    data->external_resize = nullptr;
    data->external_resize_context = nullptr;
    data->external_owner = nullptr;
    data->detached = true;
}

bool array_buffer_is_resizable(const JsValue& value) {
    const auto data = buffer_of(value);
    return data && data->resizable;
}

JsValue bigint_from_raw64(std::uint64_t raw, bool is_signed) { return raw_to_bigint_js(raw, is_signed); }
std::uint64_t bigint_to_raw64(const JsValue& value) { return bigint_to_uint64(to_bigint_element(value)); }

void install_typed_array_builtins(JsEnvironment& global) {
    JsIntrinsics& intrinsics = JsIntrinsics::get();
    install_array_buffer(intrinsics, global);
    install_shared_array_buffer(intrinsics, global);
    install_atomics(intrinsics, global);
    install_data_view(intrinsics, global);
    install_typed_array_prototype(intrinsics, global);
    install_one(global, ElementType::Int8);
    install_one(global, ElementType::Uint8);
    install_one(global, ElementType::Uint8Clamped);
    install_one(global, ElementType::Int16);
    install_one(global, ElementType::Uint16);
    install_one(global, ElementType::Int32);
    install_one(global, ElementType::Uint32);
    install_one(global, ElementType::Float32);
    install_one(global, ElementType::Float64);
    install_one(global, ElementType::BigInt64);
    install_one(global, ElementType::BigUint64);
}

} // namespace litebird
