// ES2025 Iterator constructor, Iterator.from, %IteratorPrototype% helpers,
// %WrapForValidIteratorPrototype%, and %IteratorHelperPrototype% (ECMA-262 §27.1),
// plus the joint-iteration statics Iterator.concat, Iterator.zip and
// Iterator.zipKeyed.

#include "litebird/js/JsBuiltins.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/Promise.hpp"
#include <cmath>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace litebird {

namespace {

using Args = const std::vector<JsValue>&;

JsValue self() { return JsValue::current_this(); }

// ---------------------------------------------------------------------------
// Per-cell internal slot registration
// ---------------------------------------------------------------------------
// Wrapper and helper instances are ObjectClass::Plain so they never collide with
// built-in IteratorState (ObjectClass::Iterator in BuiltinsArray.cpp) or other
// Plain objects that carry `internal` payloads (such as JSON.rawJSON). Registering
// the payload pointer in a typed table lets every method validate the exact
// internal slot without altering HeapObject layout.

struct IteratorSlotRegistry {
    enum class Kind : uint8_t { Wrap, Helper };
    std::mutex mutex;
    std::unordered_map<const void*, Kind> map;
};

IteratorSlotRegistry& slot_registry() {
    // Intentionally leaked like Heap::default_heap() so destructors running at
    // process teardown never touch an already-destroyed registry.
    static auto* registry = new IteratorSlotRegistry();
    return *registry;
}

struct RegisteredSlot {
    explicit RegisteredSlot(IteratorSlotRegistry::Kind kind) {
        auto& reg = slot_registry();
        std::lock_guard<std::mutex> lock(reg.mutex);
        reg.map.emplace(this, kind);
    }
    virtual ~RegisteredSlot() {
        auto& reg = slot_registry();
        std::lock_guard<std::mutex> lock(reg.mutex);
        reg.map.erase(this);
    }
    RegisteredSlot(const RegisteredSlot&) = delete;
    RegisteredSlot& operator=(const RegisteredSlot&) = delete;
};

struct IteratorRecord {
    JsValue iterator;
    JsValue next_method;
};

struct WrapIteratorData : RegisteredSlot {
    IteratorRecord iterated;
    explicit WrapIteratorData(IteratorRecord rec)
        : RegisteredSlot(IteratorSlotRegistry::Kind::Wrap), iterated(std::move(rec)) {}
};

struct IteratorHelperData : RegisteredSlot {
    enum class State : uint8_t { SuspendedStart, SuspendedYield, Executing, Completed };
    enum class Kind : uint8_t { Map, Filter, Take, Drop, FlatMap, Concat, Zip, ZipKeyed, Chunks, Windows };
    enum class ZipMode : uint8_t { Shortest, Longest, Strict };

    State state{State::SuspendedStart};
    Kind kind{Kind::Map};
    IteratorRecord outer;
    IteratorRecord inner;
    bool inner_active{false};
    JsValue callback;
    double counter{0.0};
    double remaining{0.0};
    // Concat: the ([Symbol.iterator] method, iterable) pairs checked at call
    // time, opened lazily one per round; the live one rides in `inner`.
    struct ConcatSource {
        JsValue iterable;
        JsValue method;
    };
    std::vector<ConcatSource> sources;
    size_t source_index{0};
    // Zip/ZipKeyed: the inner iterators opened eagerly at call time, the
    // per-index exhaustion flags (longest skips an exhausted inner and pads
    // its slot instead of stepping it again), the result keys (zipKeyed
    // only) and the longest-mode padding values, one per inner.
    std::vector<IteratorRecord> joints;
    std::vector<char> exhausted;
    std::vector<std::string> joint_keys;
    std::vector<JsValue> paddings;
    ZipMode zip_mode{ZipMode::Shortest};
    // Chunks/Windows: the validated group size (an integral 1..2^32-1), the
    // windows undersized mode, and the in-progress group. The buffer refills
    // from empty after every yielded chunk; a window yield copies it because
    // the buffer keeps sliding underneath.
    double group_size{0.0};
    bool allow_partial{false};
    std::vector<JsValue> chunk_buffer;

    explicit IteratorHelperData(Kind k)
        : RegisteredSlot(IteratorSlotRegistry::Kind::Helper), kind(k) {}

    void clear() {
        outer = {};
        inner = {};
        inner_active = false;
        callback = JsValue::make_undefined();
        sources.clear();
        source_index = 0;
        joints.clear();
        exhausted.clear();
        joint_keys.clear();
        paddings.clear();
        group_size = 0.0;
        allow_partial = false;
        chunk_buffer.clear();
    }
};

bool is_joint_kind(IteratorHelperData::Kind kind) {
    using Kind = IteratorHelperData::Kind;
    return kind == Kind::Concat || kind == Kind::Zip || kind == Kind::ZipKeyed;
}

struct IteratorRealmData {
    JsValue iterator_ctor;
    JsValue wrap_proto;
    JsValue helper_proto;
};

std::shared_ptr<IteratorRealmData> realm_iterator_data() {
    JsObject* ip = JsIntrinsics::get().iterator_proto;
    if (!ip || !ip->internal) return nullptr;
    return std::static_pointer_cast<IteratorRealmData>(ip->internal);
}

template <typename SlotType, IteratorSlotRegistry::Kind ExpectedKind>
std::shared_ptr<SlotType> require_slot(const JsValue& value, const char* method_name) {
    if (value.type != JsType::Object || !value.object_val ||
        value.object_val->klass != ObjectClass::Plain || !value.object_val->internal) {
        js_throw_type_error(std::string(method_name) + " called on incompatible receiver");
    }
    const void* ptr = value.object_val->internal.get();
    {
        auto& reg = slot_registry();
        std::lock_guard<std::mutex> lock(reg.mutex);
        auto it = reg.map.find(ptr);
        if (it == reg.map.end() || it->second != ExpectedKind) {
            js_throw_type_error(std::string(method_name) + " called on incompatible receiver");
        }
    }
    return std::static_pointer_cast<SlotType>(value.object_val->internal);
}

// ---------------------------------------------------------------------------
// ECMA-262 §7.4 abstract operations
// ---------------------------------------------------------------------------

JsValue create_iter_result(const JsValue& value, bool done) {
    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = JsIntrinsics::get().object_proto;
    auto& v = cell->properties.entry("value");
    v.second = value;
    v.flags = PropertyMap::Default;
    auto& d = cell->properties.entry("done");
    d.second = JsValue::make_boolean(done);
    d.flags = PropertyMap::Default;
    return JsValue::make_object(cell);
}

void require_object(const JsValue& value, const char* method_name) {
    if (!value.is_object_like()) {
        js_throw_type_error(std::string(method_name) + " called on non-object");
    }
}

IteratorRecord get_iterator_direct(const JsValue& obj) {
    // §7.4.3 GetIteratorDirect: reads `next` once; callability is checked on step.
    return IteratorRecord{obj, obj.get_property("next")};
}

bool iterator_step_value(const IteratorRecord& rec, JsValue& out_value) {
    // §7.4.7 IteratorStepValue: failures here do NOT close `rec.iterator`.
    if (!rec.next_method.is_function()) {
        js_throw_type_error("Iterator 'next' is not a function");
    }
    JsValue result = rec.next_method.call_with_this(rec.iterator, {});
    if (!result.is_object_like()) {
        js_throw_type_error("Iterator result is not an object");
    }
    if (result.get_property("done").is_truthy()) {
        return false;
    }
    out_value = result.get_property("value");
    return true;
}

void iterator_close_normal(const JsValue& iterator) {
    if (!iterator.is_object_like()) return;
    JsValue ret = iterator.get_property("return");
    if (ret.is_nullish()) return;
    if (!ret.is_function()) {
        js_throw_type_error("Iterator 'return' is not a function");
    }
    JsValue inner = ret.call_with_this(iterator, {});
    if (!inner.is_object_like()) {
        js_throw_type_error("Iterator result is not an object");
    }
}

void iterator_close_abrupt(const JsValue& iterator) {
    // §7.4.11 step 5: when returning an existing throw completion, any error
    // from GetMethod("return") / Call(return) / non-object result is ignored
    // and the original abrupt throw completion wins.
    if (!iterator.is_object_like()) return;
    try {
        JsValue ret = iterator.get_property("return");
        if (ret.is_nullish() || !ret.is_function()) return;
        ret.call_with_this(iterator, {});
    } catch (const std::exception& ex) {
        if (js_is_internal_unwind(ex)) throw;
    }
}

IteratorRecord get_iterator_flattenable(const JsValue& obj, bool reject_primitives) {
    // §7.4.4 GetIteratorFlattenable ( obj, primitiveHandling )
    if (!obj.is_object_like()) {
        if (reject_primitives || obj.type != JsType::String) {
            js_throw_type_error(js_describe_thrown(obj) + " is not an object");
        }
    }
    JsValue method;
    bool has_method = js_iterator_method(obj, method);
    JsValue iterator;
    if (!has_method) {
        if (!obj.is_object_like()) {
            js_throw_type_error(js_describe_thrown(obj) + " is not iterable");
        }
        iterator = obj;
    } else {
        iterator = method.call_with_this(obj, {});
    }
    if (!iterator.is_object_like()) {
        js_throw_type_error("Iterator is not an object");
    }
    return get_iterator_direct(iterator);
}

/// Close the joint-iteration inners in reverse index order with a throw
/// completion pending: every return method still runs, and whatever they
/// throw is swallowed so the original abrupt wins (§7.4.11 step 5). Skips
/// exhausted inners and, when non-negative, the index whose own step threw.
void close_joints_throw(const std::vector<IteratorRecord>& joints,
                        const std::vector<char>& exhausted, int skip = -1) {
    for (size_t k = joints.size(); k-- > 0;) {
        if (static_cast<int>(k) == skip) continue;
        if (k < exhausted.size() && exhausted[k]) continue;
        iterator_close_abrupt(joints[k].iterator);
    }
}

/// Close the joint-iteration inners in reverse index order with no pending
/// completion: the first close that throws becomes the pending one, the rest
/// still run with it pending, and it is rethrown after the last close.
void close_joints_normal_first_wins(const std::vector<IteratorRecord>& joints,
                                    const std::vector<char>& exhausted, int skip = -1) {
    std::exception_ptr pending;
    for (size_t k = joints.size(); k-- > 0;) {
        if (static_cast<int>(k) == skip) continue;
        if (k < exhausted.size() && exhausted[k]) continue;
        try {
            iterator_close_normal(joints[k].iterator);
        } catch (const std::exception& ex) {
            if (js_is_internal_unwind(ex)) throw;
            if (!pending) pending = std::current_exception();
        }
    }
    if (pending) std::rethrow_exception(pending);
}

/// Canonical array index: "0", "17", but not "01", "-1" or "1.5". Local
/// because JsValue.cpp's `parse_array_index` is file-scoped.
bool joint_is_array_index(const std::string& name) {
    if (name.empty() || name.size() > 10) return false;
    if (name[0] == '0' && name.size() > 1) return false;
    uint64_t value = 0;
    for (char c : name) {
        if (c < '0' || c > '9') return false;
        value = value * 10 + static_cast<uint64_t>(c - '0');
    }
    return value < 4294967295u;
}

/// Whether `key` names an enumerable own property of `object` right now. The
/// zipKeyed key list is a snapshot, but enumerability is re-examined per key
/// at visit time: a getter that flips another key's attributes mid-iteration
/// is honored, and a deleted key is skipped without being read.
bool joint_key_enumerable_now(const JsValue& object, const std::string& key) {
    if (JsObject* cell = object.property_cell()) {
        auto it = cell->properties.find(key);
        if (it != cell->properties.end()) {
            return (it->flags & PropertyMap::Enumerable) != 0;
        }
        if (cell->exotic) {
            bool enumerable = false;
            bool writable = false;
            if (cell->exotic->computed_property(cell, key, enumerable, writable)) {
                return enumerable;
            }
        }
        // Dense array elements are enumerable data properties; "length" and
        // anything else without a table entry is not visited.
        if (object.is_array()) {
            return joint_is_array_index(key) && object.has_own_property(key);
        }
        return object.has_own_property(key);
    }
    return object.has_own_property(key);
}

/// The zipKeyed key snapshot: every own string key, enumerable or not, in
/// [[OwnPropertyKeys]] order (indices ascending, then creation order),
/// followed by the symbol keys in creation order. `own_keys` hides symbols,
/// so they are appended from the property table like `assign_keys` does.
std::vector<std::string> zipkeyed_key_snapshot(const JsValue& object) {
    std::vector<std::string> keys = object.own_keys(/*include_non_enumerable=*/true);
    if (JsObject* cell = object.property_cell()) {
        for (const auto& entry : cell->properties) {
            JsValue symbol;
            if (js_symbol_from_key(entry.first, symbol)) keys.push_back(entry.first);
        }
    }
    return keys;
}

struct ZipOptions {
    IteratorHelperData::ZipMode mode{IteratorHelperData::ZipMode::Shortest};
    JsValue padding;
    bool has_padding{false};
};

/// Reads the zip/zipKeyed options bag: `mode` must be undefined or exactly
/// one of the three strings (no coercion — even String objects are rejected),
/// and `padding` is only read when the mode is longest.
ZipOptions read_zip_options(const JsValue& options, const char* method_name) {
    using ZipMode = IteratorHelperData::ZipMode;
    ZipOptions out;
    if (options.is_undefined()) return out;
    if (!options.is_object_like()) {
        js_throw_type_error(std::string(method_name) + ": options is not an object");
    }
    const JsValue mode_value = options.get_property("mode");
    if (!mode_value.is_undefined()) {
        ZipMode mode = ZipMode::Shortest;
        bool valid = mode_value.type == JsType::String;
        if (valid) {
            const std::string& text = mode_value.string_val.str();
            if (text == "shortest") mode = ZipMode::Shortest;
            else if (text == "longest") mode = ZipMode::Longest;
            else if (text == "strict") mode = ZipMode::Strict;
            else valid = false;
        }
        if (!valid) {
            js_throw_type_error(std::string(method_name) + ": mode must be \"shortest\", \"longest\" or \"strict\"");
        }
        out.mode = mode;
    }
    if (out.mode == ZipMode::Longest) {
        out.padding = options.get_property("padding");
        out.has_padding = !out.padding.is_undefined();
        if (out.has_padding && !out.padding.is_object_like()) {
            js_throw_type_error(std::string(method_name) + ": padding is not an object");
        }
    }
    return out;
}

double validate_limit_or_close(const JsValue& underlying, const JsValue& limit_val) {
    double num_limit = 0.0;
    try {
        num_limit = js_to_number(limit_val);
    } catch (const std::exception& ex) {
        if (js_is_internal_unwind(ex)) throw;
        iterator_close_abrupt(underlying);
        throw;
    }
    if (std::isnan(num_limit)) {
        iterator_close_abrupt(underlying);
        js_throw_range_error("Iterator limit must not be NaN");
    }
    double int_limit = js_to_integer(num_limit);
    if (int_limit == 0.0) int_limit = 0.0;
    if (int_limit < 0.0) {
        iterator_close_abrupt(underlying);
        js_throw_range_error("Iterator limit must not be negative");
    }
    // The cap is read off the untruncated number, with Infinity exempt:
    // 2^53 - 0.5 truncates to MAX_SAFE_INTEGER but Chromium 158 still
    // refuses it, while take(Infinity) yields everything.
    if (std::isfinite(num_limit) && num_limit > 9007199254740991.0) {
        iterator_close_abrupt(underlying);
        js_throw_range_error("Iterator limit must not exceed MAX_SAFE_INTEGER");
    }
    return int_limit;
}

JsValue validate_callable_or_close(const JsValue& underlying, const JsValue& fn, const char* msg) {
    if (!fn.is_function()) {
        iterator_close_abrupt(underlying);
        js_throw_type_error(msg);
    }
    return fn;
}

/// The chunks/windows size: an integral Number in 1..2^32-1 with no coercion
/// (even `valueOf`/`toString` objects are rejected without a call), else the
/// underlying iterator is closed and the TypeError/RangeError throws.
double validate_group_size_or_close(const JsValue& underlying, const JsValue& size_val,
                                    const char* method_name) {
    if (size_val.type != JsType::Number || !std::isfinite(size_val.number_val) ||
        std::trunc(size_val.number_val) != size_val.number_val) {
        iterator_close_abrupt(underlying);
        js_throw_type_error(std::string(method_name) + ": size is not an integral number");
    }
    double size = size_val.number_val;
    if (!(size >= 1.0 && size <= 4294967295.0)) {
        iterator_close_abrupt(underlying);
        js_throw_range_error(std::string(method_name) + ": size is out of range");
    }
    return size;
}

bool ordinary_has_iterator_instance(const JsValue& value, JsObject* iterator_proto) {
    if (!value.is_object_like() || !iterator_proto) return false;
    JsObject* cell = value.is_function() ? value.function_cell() : value.object_val.get();
    if (!cell) return false;
    constexpr int kMaxChain = 1024;
    int depth = 0;
    for (JsObject* p = cell->prototype; p && depth < kMaxChain; p = p->prototype, ++depth) {
        if (p == iterator_proto) return true;
    }
    return false;
}

// §7.3.35 SetterThatIgnoresPrototypeProperties ( this, home, p, v )
JsValue setter_ignoring_prototype_properties(const JsValue& receiver, JsObject* home,
                                             const std::string& key, const std::string& label,
                                             const JsValue& value) {
    if (!receiver.is_object_like()) {
        js_throw_type_error("Cannot set property '" + label + "' on non-object");
    }
    if (receiver.object_val && receiver.object_val == home) {
        js_throw_type_error("Cannot assign to read only property '" + label + "' of Iterator.prototype");
    }
    if (JsObject* cell = receiver.property_cell(true)) {
        if (cell->exotic) {
            if (!receiver.has_own_property(key)) {
                JsValue copy = receiver;
                copy.define_property(key, value, PropertyMap::Default);
                return JsValue::make_undefined();
            }
            JsValue copy = receiver;
            if (!copy.set_property(key, value)) {
                js_throw_type_error("Cannot assign to property '" + label + "'");
            }
            return JsValue::make_undefined();
        }
        auto it = cell->properties.find(key);
        if (it == cell->properties.end()) {
            if (!cell->extensible || cell->frozen) {
                js_throw_type_error("Cannot add property " + label + ", object is not extensible");
            }
            auto& entry = cell->properties.entry(key);
            entry.second = value;
            entry.flags = PropertyMap::Default;
            return JsValue::make_undefined();
        }
        if (it->flags & PropertyMap::Accessor) {
            if (!it->setter || !it->setter->is_function()) {
                js_throw_type_error("Cannot set property " + label + " which has only a getter");
            }
            it->setter->call_with_this(receiver, {value});
            return JsValue::make_undefined();
        }
        if (cell->frozen || !(it->flags & PropertyMap::Writable)) {
            js_throw_type_error("Cannot assign to read only property '" + label + "'");
        }
        it->second = value;
        return JsValue::make_undefined();
    }
    JsValue copy = receiver;
    if (!copy.set_property(key, value)) {
        js_throw_type_error("Cannot assign to property '" + label + "'");
    }
    return JsValue::make_undefined();
}

JsValue make_helper_object(std::shared_ptr<IteratorHelperData> data) {
    auto realm_data = realm_iterator_data();
    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = (realm_data && realm_data->helper_proto.is_object())
                          ? realm_data->helper_proto.object_val.get()
                          : JsIntrinsics::get().iterator_proto;
    cell->klass = ObjectClass::Plain;
    cell->internal = data;
    std::weak_ptr<IteratorHelperData> weak = data;
    cell->trace_extra = [weak](Heap& heap) {
        if (auto d = weak.lock()) {
            if (!heap.first_visit(d.get())) return;
            heap.mark_value(d->outer.iterator);
            heap.mark_value(d->outer.next_method);
            heap.mark_value(d->inner.iterator);
            heap.mark_value(d->inner.next_method);
            heap.mark_value(d->callback);
            for (const auto& source : d->sources) {
                heap.mark_value(source.iterable);
                heap.mark_value(source.method);
            }
            for (const auto& joint : d->joints) {
                heap.mark_value(joint.iterator);
                heap.mark_value(joint.next_method);
            }
            for (const auto& padding : d->paddings) {
                heap.mark_value(padding);
            }
            for (const auto& buffered : d->chunk_buffer) {
                heap.mark_value(buffered);
            }
        }
    };
    return JsValue::make_object(cell);
}

void helper_close_all_normal(IteratorHelperData& data) {
    if (data.kind == IteratorHelperData::Kind::FlatMap && data.inner_active) {
        data.inner_active = false;
        JsValue inner_iter = std::move(data.inner.iterator);
        JsValue outer_iter = std::move(data.outer.iterator);
        data.clear();
        try {
            iterator_close_normal(inner_iter);
        } catch (const std::exception& ex) {
            if (js_is_internal_unwind(ex)) throw;
            iterator_close_abrupt(outer_iter);
            throw;
        }
        iterator_close_normal(outer_iter);
        return;
    }
    if (data.kind == IteratorHelperData::Kind::Concat) {
        // Only the live inner is closed: a return() before the first next()
        // or after exhaustion forwards to nothing.
        if (!data.inner_active) {
            data.clear();
            return;
        }
        data.inner_active = false;
        JsValue inner_iter = std::move(data.inner.iterator);
        data.clear();
        iterator_close_normal(inner_iter);
        return;
    }
    if (data.kind == IteratorHelperData::Kind::Zip ||
        data.kind == IteratorHelperData::Kind::ZipKeyed) {
        std::vector<IteratorRecord> joints = std::move(data.joints);
        std::vector<char> exhausted = std::move(data.exhausted);
        data.clear();
        close_joints_normal_first_wins(joints, exhausted);
        return;
    }
    JsValue outer_iter = std::move(data.outer.iterator);
    data.clear();
    iterator_close_normal(outer_iter);
}

JsValue run_helper_next(IteratorHelperData& data) {
    using Kind = IteratorHelperData::Kind;
    using State = IteratorHelperData::State;
    using ZipMode = IteratorHelperData::ZipMode;

    auto finish = [&]() -> JsValue {
        data.clear();
        data.state = State::Completed;
        return create_iter_result(JsValue::make_undefined(), true);
    };

    switch (data.kind) {
        case Kind::Map: {
            JsValue value;
            if (!iterator_step_value(data.outer, value)) {
                return finish();
            }
            JsValue mapped;
            try {
                mapped = data.callback.call_with_this(
                    JsValue::make_undefined(), {value, JsValue::make_number(data.counter++)});
            } catch (const std::exception& ex) {
                if (js_is_internal_unwind(ex)) throw;
                iterator_close_abrupt(data.outer.iterator);
                throw;
            }
            data.state = State::SuspendedYield;
            return create_iter_result(mapped, false);
        }

        case Kind::Filter: {
            while (true) {
                JsValue value;
                if (!iterator_step_value(data.outer, value)) {
                    return finish();
                }
                bool selected = false;
                try {
                    selected = data.callback.call_with_this(
                                       JsValue::make_undefined(),
                                       {value, JsValue::make_number(data.counter++)})
                                   .is_truthy();
                } catch (const std::exception& ex) {
                    if (js_is_internal_unwind(ex)) throw;
                    iterator_close_abrupt(data.outer.iterator);
                    throw;
                }
                if (selected) {
                    data.state = State::SuspendedYield;
                    return create_iter_result(value, false);
                }
            }
        }

        case Kind::Take: {
            if (data.remaining == 0.0) {
                JsValue outer_iter = std::move(data.outer.iterator);
                data.clear();
                data.state = State::Completed;
                iterator_close_normal(outer_iter);
                return create_iter_result(JsValue::make_undefined(), true);
            }
            if (std::isfinite(data.remaining)) {
                data.remaining -= 1.0;
            }
            JsValue value;
            if (!iterator_step_value(data.outer, value)) {
                return finish();
            }
            data.state = State::SuspendedYield;
            return create_iter_result(value, false);
        }

        case Kind::Drop: {
            while (data.remaining > 0.0) {
                if (std::isfinite(data.remaining)) {
                    data.remaining -= 1.0;
                }
                JsValue discarded;
                if (!iterator_step_value(data.outer, discarded)) {
                    return finish();
                }
            }
            JsValue value;
            if (!iterator_step_value(data.outer, value)) {
                return finish();
            }
            data.state = State::SuspendedYield;
            return create_iter_result(value, false);
        }

        case Kind::FlatMap: {
            while (true) {
                if (!data.inner_active) {
                    JsValue value;
                    if (!iterator_step_value(data.outer, value)) {
                        return finish();
                    }
                    try {
                        JsValue mapped = data.callback.call_with_this(
                            JsValue::make_undefined(), {value, JsValue::make_number(data.counter++)});
                        data.inner = get_iterator_flattenable(mapped, /*reject_primitives=*/true);
                        data.inner_active = true;
                    } catch (const std::exception& ex) {
                        if (js_is_internal_unwind(ex)) throw;
                        iterator_close_abrupt(data.outer.iterator);
                        throw;
                    }
                }
                JsValue inner_value;
                bool stepped = false;
                try {
                    stepped = iterator_step_value(data.inner, inner_value);
                } catch (const std::exception& ex) {
                    if (js_is_internal_unwind(ex)) throw;
                    // Abrupt completion from stepping inner closes only the
                    // outer iterator, never the inner iterator itself.
                    data.inner_active = false;
                    data.inner = {};
                    iterator_close_abrupt(data.outer.iterator);
                    throw;
                }
                if (!stepped) {
                    data.inner_active = false;
                    data.inner = {};
                    continue;
                }
                data.state = State::SuspendedYield;
                return create_iter_result(inner_value, false);
            }
        }

        case Kind::Chunks: {
            // Every yielded chunk drains the buffer, so a SuspendedYield
            // always resumes with an empty one: the next step either starts
            // a fresh chunk or finishes. A step abrupt propagates unclosed;
            // the caller marks the helper completed.
            const size_t size = static_cast<size_t>(data.group_size);
            while (true) {
                JsValue value;
                if (!iterator_step_value(data.outer, value)) {
                    if (data.chunk_buffer.empty()) {
                        return finish();
                    }
                    std::vector<JsValue> out = std::move(data.chunk_buffer);
                    data.chunk_buffer.clear();
                    data.state = State::SuspendedYield;
                    return create_iter_result(JsValue::make_array(out), false);
                }
                data.chunk_buffer.push_back(std::move(value));
                if (data.chunk_buffer.size() >= size) {
                    std::vector<JsValue> out = std::move(data.chunk_buffer);
                    data.chunk_buffer.clear();
                    data.state = State::SuspendedYield;
                    return create_iter_result(JsValue::make_array(out), false);
                }
            }
        }

        case Kind::Windows: {
            // The buffer holds the last `size` values and keeps sliding
            // under the yielded copies; while it fills, the loop steps on.
            // A done step yields the undersized remainder only when it is
            // non-empty and smaller than the window (allow-partial).
            const size_t size = static_cast<size_t>(data.group_size);
            while (true) {
                JsValue value;
                if (!iterator_step_value(data.outer, value)) {
                    if (data.allow_partial && !data.chunk_buffer.empty() &&
                        data.chunk_buffer.size() < size) {
                        std::vector<JsValue> out = std::move(data.chunk_buffer);
                        data.chunk_buffer.clear();
                        data.state = State::SuspendedYield;
                        return create_iter_result(JsValue::make_array(out), false);
                    }
                    return finish();
                }
                if (data.chunk_buffer.size() == size) {
                    data.chunk_buffer.erase(data.chunk_buffer.begin());
                }
                data.chunk_buffer.push_back(std::move(value));
                if (data.chunk_buffer.size() == size) {
                    data.state = State::SuspendedYield;
                    return create_iter_result(JsValue::make_array(data.chunk_buffer), false);
                }
            }
        }

        case Kind::Concat: {
            // Sources open lazily: an abrupt from opening or stepping
            // propagates as is and is never closed here; the caller marks
            // the helper completed. A done inner is simply left behind.
            while (true) {
                if (!data.inner_active) {
                    if (data.source_index >= data.sources.size()) {
                        return finish();
                    }
                    const auto& source = data.sources[data.source_index];
                    JsValue iterator = source.method.call_with_this(source.iterable, {});
                    if (!iterator.is_object_like()) {
                        js_throw_type_error("Iterator is not an object");
                    }
                    data.inner = get_iterator_direct(iterator);
                    data.inner_active = true;
                    data.source_index += 1;
                }
                JsValue value;
                if (!iterator_step_value(data.inner, value)) {
                    data.inner_active = false;
                    data.inner = {};
                    continue;
                }
                data.state = State::SuspendedYield;
                return create_iter_result(value, false);
            }
        }

        case Kind::Zip:
        case Kind::ZipKeyed: {
            const char* zip_method =
                data.kind == Kind::ZipKeyed ? "Iterator.zipKeyed" : "Iterator.zip";
            const size_t count = data.joints.size();
            std::vector<JsValue> values(count);
            bool any_active = false;
            bool seen_done = false;
            for (size_t i = 0; i < count; ++i) {
                if (i < data.exhausted.size() && data.exhausted[i]) {
                    if (data.zip_mode == ZipMode::Longest && i < data.paddings.size()) {
                        values[i] = data.paddings[i];
                    }
                    continue;
                }
                JsValue value;
                bool stepped = false;
                try {
                    stepped = iterator_step_value(data.joints[i], value);
                } catch (const std::exception& ex) {
                    if (js_is_internal_unwind(ex)) throw;
                    // The throwing inner is not closed; every other
                    // non-exhausted inner is, in reverse index order.
                    close_joints_throw(data.joints, data.exhausted, static_cast<int>(i));
                    throw;
                }
                if (!stepped) {
                    if (i < data.exhausted.size()) data.exhausted[i] = 1;
                    if (data.zip_mode == ZipMode::Shortest) {
                        close_joints_normal_first_wins(data.joints, data.exhausted);
                        return finish();
                    }
                    seen_done = true;
                    if (data.zip_mode == ZipMode::Strict && any_active) {
                        close_joints_throw(data.joints, data.exhausted);
                        js_throw_type_error(std::string(zip_method) + ": iterables have different lengths");
                    }
                    if (data.zip_mode == ZipMode::Longest && i < data.paddings.size()) {
                        values[i] = data.paddings[i];
                    } else {
                        values[i] = JsValue::make_undefined();
                    }
                    continue;
                }
                if (data.zip_mode == ZipMode::Strict && seen_done) {
                    close_joints_throw(data.joints, data.exhausted);
                    js_throw_type_error(std::string(zip_method) + ": iterables have different lengths");
                }
                any_active = true;
                values[i] = std::move(value);
            }
            if (!any_active) {
                return finish();
            }
            data.state = State::SuspendedYield;
            if (data.kind == Kind::ZipKeyed) {
                JsObject* cell = Heap::default_heap().allocate_object();
                cell->prototype = nullptr;
                JsValue result = JsValue::make_object(cell);
                for (size_t i = 0; i < count; ++i) {
                    const std::string& key =
                        i < data.joint_keys.size() ? data.joint_keys[i] : std::string();
                    result.define_property(key, values[i], PropertyMap::Default);
                }
                return create_iter_result(result, false);
            }
            return create_iter_result(JsValue::make_array(std::move(values)), false);
        }
    }
    return finish();
}

} // namespace

void install_iterator_builtins(JsIntrinsics& realm) {
    JsObject* ip = realm.iterator_proto;

    // %IteratorPrototype%[@@iterator] ( ) (§27.1.2.1): name must be "[Symbol.iterator]".
    // Keep the legacy "Symbol.iterator" string alias pointing to the same function
    // so both key lookups share one identity.
    JsValue self_iter_fn = js_make_method("[Symbol.iterator]", 0, [](Args) { return self(); });
    js_define_hidden(ip, kIteratorKey, self_iter_fn);
    js_define_hidden(ip, "Symbol.iterator", self_iter_fn);

    // %IteratorPrototype%[@@dispose] ( ): explicit resource management —
    // RequireObjectCoercible(this), then GetMethod("return") and a call
    // with no arguments, answering undefined. The result of `return` is
    // not checked: Chromium 158 answers undefined for a primitive result
    // where IteratorClose would throw.
    JsValue dispose_fn = js_make_method("[Symbol.dispose]", 0, [](Args) {
        JsValue obj = self();
        if (obj.is_nullish()) {
            js_throw_type_error("Iterator.prototype[Symbol.dispose] called on null or undefined");
        }
        JsValue ret = obj.get_property("return");
        if (ret.is_nullish()) {
            return JsValue::make_undefined();
        }
        if (!ret.is_function()) {
            js_throw_type_error("Iterator 'return' is not a function");
        }
        ret.call_with_this(obj, {});
        return JsValue::make_undefined();
    });
    js_define_hidden(ip, "@@dispose", dispose_fn);

    // %AsyncIteratorPrototype%[@@asyncDispose] ( ): the async twin. Every
    // abrupt completion — the `return` getter, a missing or non-callable
    // `return`, the call itself, a rejected result — rejects the returned
    // promise with the original reason instead of throwing (the standard's
    // IfAbruptRejectPromise steps); with no `return` it fulfils undefined,
    // and otherwise the call happens synchronously inside the method and
    // its result is awaited with the value discarded, as @@dispose
    // discards it synchronously. Chromium 158 answers every case here the
    // same way (Phase 1592).
    JsValue async_dispose_fn = js_make_method("[Symbol.asyncDispose]", 0, [](Args) {
        JsValue obj = self();
        JsValue result;
        bool have_result = false;
        JsValue thrown;
        const bool proceeded = js_capture_throw([&] {
            JsValue receiver = js_to_object(obj);
            JsValue ret = receiver.get_property("return");
            if (!ret.is_nullish()) {
                if (!ret.is_function()) {
                    js_throw_type_error("Iterator 'return' is not a function");
                }
                result = ret.call_with_this(receiver, {});
                have_result = true;
            }
        }, thrown);
        if (!proceeded) return Promise::make_rejected(thrown);
        if (!have_result) return Promise::make_resolved(JsValue::make_undefined());
        const JsValue* promise_ctor = JsIntrinsics::get().find_global("Promise");
        JsValue adopted = promise_ctor
                              ? Promise::resolve_from(*promise_ctor, result)
                              : Promise::make_resolved(result);
        JsValue discard = js_make_native("", 1, [](Args) { return JsValue::make_undefined(); });
        discard.function_cell()->not_constructor = true;
        JsValue then_method = adopted.get_property("then");
        return then_method.call_with_this(adopted, {discard});
    });
    if (JsObject* aip = realm.async_iterator_proto) {
        js_define_hidden(aip, "@@asyncDispose", async_dispose_fn);
    }

    // ---- Iterator constructor (§27.1.1.1) ---------------------------------
    JsValue iterator_ctor = js_make_native("Iterator", 0, [](Args) {
        if (JsValue::current_requires_new() || !JsValue::current_new_target()) {
            js_throw_type_error("Abstract class Iterator cannot be directly constructed");
        }
        if (const JsValue* derived = JsValue::current_derived_this()) {
            if (derived->is_object()) return *derived;
        }
        JsObject* cell = Heap::default_heap().allocate_object();
        // %Iterator.prototype% of the realm §10.1.14 asks: the newTarget's
        // when its own `prototype` was not an object to use.
        cell->prototype = JsValue::default_proto_realm()->iterator_proto;
        return JsValue::make_object(cell);
    });
    iterator_ctor.define_property("prototype", js_object_value(ip), 0);

    // ---- %WrapForValidIteratorPrototype% (§27.1.2.1.1) --------------------
    JsObject* wrap_proto = Heap::default_heap().allocate_object();
    wrap_proto->prototype = ip;
    js_define_method(wrap_proto, "next", 0, [](Args) {
        auto data = require_slot<WrapIteratorData, IteratorSlotRegistry::Kind::Wrap>(
            self(), "%WrapForValidIteratorPrototype%.next");
        return js_call(data->iterated.next_method, data->iterated.iterator, {});
    });
    js_define_method(wrap_proto, "return", 0, [](Args) {
        auto data = require_slot<WrapIteratorData, IteratorSlotRegistry::Kind::Wrap>(
            self(), "%WrapForValidIteratorPrototype%.return");
        JsValue ret = data->iterated.iterator.get_property("return");
        if (ret.is_nullish()) {
            return create_iter_result(JsValue::make_undefined(), true);
        }
        if (!ret.is_function()) {
            js_throw_type_error("Iterator 'return' is not a function");
        }
        return ret.call_with_this(data->iterated.iterator, {});
    });

    // ---- %IteratorHelperPrototype% (§27.1.3.1) ----------------------------
    JsObject* helper_proto = Heap::default_heap().allocate_object();
    helper_proto->prototype = ip;
    {
        auto& tag_entry = helper_proto->properties.entry("@@toStringTag");
        tag_entry.second = JsValue::make_string("Iterator Helper");
        tag_entry.flags = PropertyMap::Configurable;
    }
    js_define_method(helper_proto, "next", 0, [](Args) {
        auto data = require_slot<IteratorHelperData, IteratorSlotRegistry::Kind::Helper>(
            self(), "%IteratorHelperPrototype%.next");
        if (data->state == IteratorHelperData::State::Executing) {
            js_throw_type_error("Iterator helper is already executing");
        }
        if (data->state == IteratorHelperData::State::Completed) {
            return create_iter_result(JsValue::make_undefined(), true);
        }
        data->state = IteratorHelperData::State::Executing;
        try {
            return run_helper_next(*data);
        } catch (...) {
            data->clear();
            data->state = IteratorHelperData::State::Completed;
            throw;
        }
    });
    js_define_method(helper_proto, "return", 0, [](Args) {
        auto data = require_slot<IteratorHelperData, IteratorSlotRegistry::Kind::Helper>(
            self(), "%IteratorHelperPrototype%.return");
        if (data->state == IteratorHelperData::State::Executing) {
            js_throw_type_error("Iterator helper is already executing");
        }
        if (data->state == IteratorHelperData::State::Completed) {
            return create_iter_result(JsValue::make_undefined(), true);
        }
        if (is_joint_kind(data->kind) && data->state == IteratorHelperData::State::SuspendedStart) {
            // A return() before the first next() completes the helper and
            // then closes: a reentrant next()/return() from the close sees
            // Completed and answers done instead of throwing.
            data->state = IteratorHelperData::State::Completed;
            try {
                helper_close_all_normal(*data);
            } catch (...) {
                data->clear();
                throw;
            }
            return create_iter_result(JsValue::make_undefined(), true);
        }
        data->state = IteratorHelperData::State::Executing;
        try {
            helper_close_all_normal(*data);
        } catch (...) {
            data->clear();
            data->state = IteratorHelperData::State::Completed;
            throw;
        }
        data->state = IteratorHelperData::State::Completed;
        return create_iter_result(JsValue::make_undefined(), true);
    });

    // Store per-realm iterator intrinsics on ip (already traced by JsIntrinsics).
    auto realm_data = std::make_shared<IteratorRealmData>();
    realm_data->iterator_ctor = iterator_ctor;
    realm_data->wrap_proto = JsValue::make_object(wrap_proto);
    realm_data->helper_proto = JsValue::make_object(helper_proto);
    ip->internal = realm_data;
    std::weak_ptr<IteratorRealmData> weak_realm = realm_data;
    ip->trace_extra = [weak_realm](Heap& heap) {
        if (auto s = weak_realm.lock()) {
            if (!heap.first_visit(s.get())) return;
            heap.mark_value(s->iterator_ctor);
            heap.mark_value(s->wrap_proto);
            heap.mark_value(s->helper_proto);
        }
    };

    // ---- Iterator.concat ( ...iterables ) (joint iteration) ---------------
    js_define_method(iterator_ctor, "concat", 0, [](Args args) {
        auto data = std::make_shared<IteratorHelperData>(IteratorHelperData::Kind::Concat);
        // Every argument is checked in order — an object with a callable
        // @@iterator method, read once — but no method is called until the
        // first next() opens that source.
        for (const JsValue& arg : args) {
            if (!arg.is_object_like()) {
                js_throw_type_error("Iterator.concat: iterable is not an object");
            }
            JsValue method;
            if (!js_iterator_method(arg, method)) {
                js_throw_type_error("Iterator.concat: iterable is not iterable");
            }
            data->sources.push_back({arg, method});
        }
        return make_helper_object(std::move(data));
    });

    // ---- Iterator.zip ( iterables, options ) (joint iteration) ------------
    js_define_method(iterator_ctor, "zip", 1, [](Args args) {
        const JsValue& iterables = js_arg(args, 0);
        if (!iterables.is_object_like()) {
            js_throw_type_error("Iterator.zip: iterables is not an object");
        }
        ZipOptions options = read_zip_options(js_arg(args, 1), "Iterator.zip");
        JsValue outer_method;
        if (!js_iterator_method(iterables, outer_method)) {
            js_throw_type_error("Iterator.zip: iterables is not iterable");
        }
        JsValue outer_object = outer_method.call_with_this(iterables, {});
        if (!outer_object.is_object_like()) {
            js_throw_type_error("Iterator is not an object");
        }
        IteratorRecord outer = get_iterator_direct(outer_object);
        // The outer iterator is consumed eagerly: each element is flattened
        // the moment it is read. An abrupt from the outer step itself closes
        // the inners opened so far but not the outer; anything after a
        // successful step closes the inners and then the outer.
        std::vector<IteratorRecord> joints;
        while (true) {
            JsValue element;
            try {
                if (!iterator_step_value(outer, element)) break;
            } catch (const std::exception& ex) {
                if (js_is_internal_unwind(ex)) throw;
                close_joints_throw(joints, std::vector<char>(joints.size(), 0));
                throw;
            }
            try {
                joints.push_back(get_iterator_flattenable(element, /*reject_primitives=*/true));
            } catch (const std::exception& ex) {
                if (js_is_internal_unwind(ex)) throw;
                close_joints_throw(joints, std::vector<char>(joints.size(), 0));
                iterator_close_abrupt(outer.iterator);
                throw;
            }
        }
        std::vector<JsValue> paddings;
        if (options.mode == IteratorHelperData::ZipMode::Longest && options.has_padding) {
            IteratorRecord pad;
            try {
                JsValue pad_method;
                if (!js_iterator_method(options.padding, pad_method)) {
                    js_throw_type_error("Iterator.zip: padding is not iterable");
                }
                JsValue pad_object = pad_method.call_with_this(options.padding, {});
                if (!pad_object.is_object_like()) {
                    js_throw_type_error("Iterator is not an object");
                }
                pad = get_iterator_direct(pad_object);
            } catch (const std::exception& ex) {
                if (js_is_internal_unwind(ex)) throw;
                close_joints_throw(joints, std::vector<char>(joints.size(), 0));
                throw;
            }
            // One pull per inner; an exhausted padding leaves the rest
            // undefined, a longer one is closed once every slot is filled.
            bool padding_done = false;
            for (size_t i = 0; i < joints.size(); ++i) {
                JsValue value;
                bool stepped = false;
                try {
                    stepped = iterator_step_value(pad, value);
                } catch (const std::exception& ex) {
                    if (js_is_internal_unwind(ex)) throw;
                    close_joints_throw(joints, std::vector<char>(joints.size(), 0));
                    throw;
                }
                if (!stepped) {
                    padding_done = true;
                    break;
                }
                paddings.push_back(std::move(value));
            }
            if (!padding_done) {
                try {
                    iterator_close_normal(pad.iterator);
                } catch (const std::exception& ex) {
                    if (js_is_internal_unwind(ex)) throw;
                    close_joints_throw(joints, std::vector<char>(joints.size(), 0));
                    throw;
                }
            }
            while (paddings.size() < joints.size()) {
                paddings.push_back(JsValue::make_undefined());
            }
        } else {
            paddings.assign(joints.size(), JsValue::make_undefined());
        }
        auto data = std::make_shared<IteratorHelperData>(IteratorHelperData::Kind::Zip);
        data->joints = std::move(joints);
        data->exhausted.assign(data->joints.size(), 0);
        data->paddings = std::move(paddings);
        data->zip_mode = options.mode;
        return make_helper_object(std::move(data));
    });

    // ---- Iterator.zipKeyed ( iterables, options ) (joint iteration) --------
    js_define_method(iterator_ctor, "zipKeyed", 1, [](Args args) {
        const JsValue& iterables = js_arg(args, 0);
        if (!iterables.is_object_like()) {
            js_throw_type_error("Iterator.zipKeyed: iterables is not an object");
        }
        ZipOptions options = read_zip_options(js_arg(args, 1), "Iterator.zipKeyed");
        // The key list is a snapshot, but each key's enumerability is
        // re-examined at visit time and its value read fresh; undefined
        // values are skipped without opening anything.
        std::vector<IteratorRecord> joints;
        std::vector<std::string> keys;
        for (const std::string& key : zipkeyed_key_snapshot(iterables)) {
            // Step 12's IfAbruptCloseIterators covers the descriptor read
            // too: an abrupt [[GetOwnProperty]] (a Proxy trap that throws)
            // closes the iterators opened so far, in reverse order, before
            // the error travels on — like the value read and the opening
            // below already do.
            bool enumerable_now = false;
            try {
                enumerable_now = joint_key_enumerable_now(iterables, key);
            } catch (const std::exception& ex) {
                if (js_is_internal_unwind(ex)) throw;
                close_joints_throw(joints, std::vector<char>(joints.size(), 0));
                throw;
            }
            if (!enumerable_now) continue;
            JsValue element;
            try {
                element = iterables.get_property(key);
            } catch (const std::exception& ex) {
                if (js_is_internal_unwind(ex)) throw;
                close_joints_throw(joints, std::vector<char>(joints.size(), 0));
                throw;
            }
            if (element.is_undefined()) continue;
            try {
                joints.push_back(get_iterator_flattenable(element, /*reject_primitives=*/true));
            } catch (const std::exception& ex) {
                if (js_is_internal_unwind(ex)) throw;
                close_joints_throw(joints, std::vector<char>(joints.size(), 0));
                throw;
            }
            keys.push_back(key);
        }
        std::vector<JsValue> paddings(joints.size(), JsValue::make_undefined());
        if (options.mode == IteratorHelperData::ZipMode::Longest && options.has_padding) {
            // One [[Get]] per opened key, in key order; a key whose value
            // was undefined is skipped here too.
            for (size_t i = 0; i < joints.size(); ++i) {
                try {
                    paddings[i] = options.padding.get_property(keys[i]);
                } catch (const std::exception& ex) {
                    if (js_is_internal_unwind(ex)) throw;
                    close_joints_throw(joints, std::vector<char>(joints.size(), 0));
                    throw;
                }
            }
        }
        auto data = std::make_shared<IteratorHelperData>(IteratorHelperData::Kind::ZipKeyed);
        data->joints = std::move(joints);
        data->exhausted.assign(data->joints.size(), 0);
        data->joint_keys = std::move(keys);
        data->paddings = std::move(paddings);
        data->zip_mode = options.mode;
        return make_helper_object(std::move(data));
    });

    // ---- Iterator.from ( O ) (§27.1.2.1) ----------------------------------
    js_define_method(iterator_ctor, "from", 1, [](Args args) {
        const JsValue& obj = js_arg(args, 0);
        IteratorRecord rec = get_iterator_flattenable(obj, /*reject_primitives=*/false);
        JsObject* iter_proto = JsIntrinsics::get().iterator_proto;
        if (ordinary_has_iterator_instance(rec.iterator, iter_proto)) {
            return rec.iterator;
        }
        auto rd = realm_iterator_data();
        auto data = std::make_shared<WrapIteratorData>(std::move(rec));
        JsObject* cell = Heap::default_heap().allocate_object();
        cell->prototype = (rd && rd->wrap_proto.is_object())
                              ? rd->wrap_proto.object_val.get()
                              : iter_proto;
        cell->klass = ObjectClass::Plain;
        cell->internal = data;
        std::weak_ptr<WrapIteratorData> weak = data;
        cell->trace_extra = [weak](Heap& heap) {
            if (auto d = weak.lock()) {
                if (!heap.first_visit(d.get())) return;
                heap.mark_value(d->iterated.iterator);
                heap.mark_value(d->iterated.next_method);
            }
        };
        return JsValue::make_object(cell);
    });

    // ---- Iterator.prototype.constructor & [Symbol.toStringTag] ------------
    {
        JsValue ctor_get = js_make_method("get constructor", 0, [](Args) {
            auto rd = realm_iterator_data();
            return rd ? rd->iterator_ctor : JsValue::make_undefined();
        });
        JsValue ctor_set = js_make_method("set constructor", 1, [](Args args) {
            return setter_ignoring_prototype_properties(
                self(), JsIntrinsics::get().iterator_proto, "constructor", "constructor", js_arg(args, 0));
        });
        js_object_value(ip).define_accessor("constructor", ctor_get, ctor_set, PropertyMap::Configurable);
    }
    {
        JsValue tag_get = js_make_method("get [Symbol.toStringTag]", 0, [](Args) {
            return JsValue::make_string("Iterator");
        });
        JsValue tag_set = js_make_method("set [Symbol.toStringTag]", 1, [](Args args) {
            return setter_ignoring_prototype_properties(
                self(), JsIntrinsics::get().iterator_proto, "@@toStringTag", "Symbol.toStringTag", js_arg(args, 0));
        });
        js_object_value(ip).define_accessor("@@toStringTag", tag_get, tag_set, PropertyMap::Configurable);
    }

    // ---- Lazy Iterator.prototype helpers ----------------------------------
    js_define_method(ip, "map", 1, [](Args args) {
        JsValue obj = self();
        require_object(obj, "Iterator.prototype.map");
        JsValue mapper = validate_callable_or_close(obj, js_arg(args, 0), "Iterator.prototype.map: mapper is not a function");
        IteratorRecord iterated = get_iterator_direct(obj);
        auto data = std::make_shared<IteratorHelperData>(IteratorHelperData::Kind::Map);
        data->outer = std::move(iterated);
        data->callback = std::move(mapper);
        return make_helper_object(std::move(data));
    });

    js_define_method(ip, "filter", 1, [](Args args) {
        JsValue obj = self();
        require_object(obj, "Iterator.prototype.filter");
        JsValue predicate = validate_callable_or_close(obj, js_arg(args, 0), "Iterator.prototype.filter: predicate is not a function");
        IteratorRecord iterated = get_iterator_direct(obj);
        auto data = std::make_shared<IteratorHelperData>(IteratorHelperData::Kind::Filter);
        data->outer = std::move(iterated);
        data->callback = std::move(predicate);
        return make_helper_object(std::move(data));
    });

    js_define_method(ip, "take", 1, [](Args args) {
        JsValue obj = self();
        require_object(obj, "Iterator.prototype.take");
        double int_limit = validate_limit_or_close(obj, js_arg(args, 0));
        IteratorRecord iterated = get_iterator_direct(obj);
        auto data = std::make_shared<IteratorHelperData>(IteratorHelperData::Kind::Take);
        data->outer = std::move(iterated);
        data->remaining = int_limit;
        return make_helper_object(std::move(data));
    });

    js_define_method(ip, "drop", 1, [](Args args) {
        JsValue obj = self();
        require_object(obj, "Iterator.prototype.drop");
        double int_limit = validate_limit_or_close(obj, js_arg(args, 0));
        IteratorRecord iterated = get_iterator_direct(obj);
        auto data = std::make_shared<IteratorHelperData>(IteratorHelperData::Kind::Drop);
        data->outer = std::move(iterated);
        data->remaining = int_limit;
        return make_helper_object(std::move(data));
    });

    js_define_method(ip, "chunks", 1, [](Args args) {
        JsValue obj = self();
        require_object(obj, "Iterator.prototype.chunks");
        double size = validate_group_size_or_close(obj, js_arg(args, 0), "Iterator.prototype.chunks");
        IteratorRecord iterated = get_iterator_direct(obj);
        auto data = std::make_shared<IteratorHelperData>(IteratorHelperData::Kind::Chunks);
        data->outer = std::move(iterated);
        data->group_size = size;
        return make_helper_object(std::move(data));
    });

    js_define_method(ip, "windows", 1, [](Args args) {
        JsValue obj = self();
        require_object(obj, "Iterator.prototype.windows");
        double size = validate_group_size_or_close(obj, js_arg(args, 0), "Iterator.prototype.windows");
        bool allow_partial = false;
        const JsValue& undersized = js_arg(args, 1);
        if (!undersized.is_undefined()) {
            bool valid = undersized.type == JsType::String;
            if (valid) {
                const std::string& text = undersized.string_val.str();
                if (text == "allow-partial") allow_partial = true;
                else if (text != "only-full") valid = false;
            }
            if (!valid) {
                iterator_close_abrupt(obj);
                js_throw_type_error(
                    "Iterator.prototype.windows: undersized must be \"only-full\" or \"allow-partial\"");
            }
        }
        IteratorRecord iterated = get_iterator_direct(obj);
        auto data = std::make_shared<IteratorHelperData>(IteratorHelperData::Kind::Windows);
        data->outer = std::move(iterated);
        data->group_size = size;
        data->allow_partial = allow_partial;
        return make_helper_object(std::move(data));
    });

    js_define_method(ip, "flatMap", 1, [](Args args) {
        JsValue obj = self();
        require_object(obj, "Iterator.prototype.flatMap");
        JsValue mapper = validate_callable_or_close(obj, js_arg(args, 0), "Iterator.prototype.flatMap: mapper is not a function");
        IteratorRecord iterated = get_iterator_direct(obj);
        auto data = std::make_shared<IteratorHelperData>(IteratorHelperData::Kind::FlatMap);
        data->outer = std::move(iterated);
        data->callback = std::move(mapper);
        return make_helper_object(std::move(data));
    });

    // ---- Eager Iterator.prototype consumers -------------------------------
    js_define_method(ip, "toArray", 0, [](Args) {
        JsValue obj = self();
        require_object(obj, "Iterator.prototype.toArray");
        IteratorRecord iterated = get_iterator_direct(obj);
        std::vector<JsValue> items;
        JsValue value;
        while (iterator_step_value(iterated, value)) {
            items.push_back(std::move(value));
        }
        return JsValue::make_array(std::move(items));
    });

    js_define_method(ip, "forEach", 1, [](Args args) {
        JsValue obj = self();
        require_object(obj, "Iterator.prototype.forEach");
        JsValue fn = validate_callable_or_close(obj, js_arg(args, 0), "Iterator.prototype.forEach: callback is not a function");
        IteratorRecord iterated = get_iterator_direct(obj);
        double counter = 0.0;
        JsValue value;
        while (iterator_step_value(iterated, value)) {
            try {
                fn.call_with_this(JsValue::make_undefined(), {value, JsValue::make_number(counter++)});
            } catch (const std::exception& ex) {
                if (js_is_internal_unwind(ex)) throw;
                iterator_close_abrupt(iterated.iterator);
                throw;
            }
        }
        return JsValue::make_undefined();
    });

    js_define_method(ip, "some", 1, [](Args args) {
        JsValue obj = self();
        require_object(obj, "Iterator.prototype.some");
        JsValue predicate = validate_callable_or_close(obj, js_arg(args, 0), "Iterator.prototype.some: predicate is not a function");
        IteratorRecord iterated = get_iterator_direct(obj);
        double counter = 0.0;
        JsValue value;
        while (iterator_step_value(iterated, value)) {
            bool result = false;
            try {
                result = predicate.call_with_this(JsValue::make_undefined(),
                                                  {value, JsValue::make_number(counter++)})
                             .is_truthy();
            } catch (const std::exception& ex) {
                if (js_is_internal_unwind(ex)) throw;
                iterator_close_abrupt(iterated.iterator);
                throw;
            }
            if (result) {
                iterator_close_normal(iterated.iterator);
                return JsValue::make_boolean(true);
            }
        }
        return JsValue::make_boolean(false);
    });

    js_define_method(ip, "every", 1, [](Args args) {
        JsValue obj = self();
        require_object(obj, "Iterator.prototype.every");
        JsValue predicate = validate_callable_or_close(obj, js_arg(args, 0), "Iterator.prototype.every: predicate is not a function");
        IteratorRecord iterated = get_iterator_direct(obj);
        double counter = 0.0;
        JsValue value;
        while (iterator_step_value(iterated, value)) {
            bool result = false;
            try {
                result = predicate.call_with_this(JsValue::make_undefined(),
                                                  {value, JsValue::make_number(counter++)})
                             .is_truthy();
            } catch (const std::exception& ex) {
                if (js_is_internal_unwind(ex)) throw;
                iterator_close_abrupt(iterated.iterator);
                throw;
            }
            if (!result) {
                iterator_close_normal(iterated.iterator);
                return JsValue::make_boolean(false);
            }
        }
        return JsValue::make_boolean(true);
    });

    js_define_method(ip, "find", 1, [](Args args) {
        JsValue obj = self();
        require_object(obj, "Iterator.prototype.find");
        JsValue predicate = validate_callable_or_close(obj, js_arg(args, 0), "Iterator.prototype.find: predicate is not a function");
        IteratorRecord iterated = get_iterator_direct(obj);
        double counter = 0.0;
        JsValue value;
        while (iterator_step_value(iterated, value)) {
            bool result = false;
            try {
                result = predicate.call_with_this(JsValue::make_undefined(),
                                                  {value, JsValue::make_number(counter++)})
                             .is_truthy();
            } catch (const std::exception& ex) {
                if (js_is_internal_unwind(ex)) throw;
                iterator_close_abrupt(iterated.iterator);
                throw;
            }
            if (result) {
                iterator_close_normal(iterated.iterator);
                return value;
            }
        }
        return JsValue::make_undefined();
    });

    js_define_method(ip, "reduce", 1, [](Args args) {
        JsValue obj = self();
        require_object(obj, "Iterator.prototype.reduce");
        JsValue reducer = validate_callable_or_close(obj, js_arg(args, 0), "Iterator.prototype.reduce: reducer is not a function");
        IteratorRecord iterated = get_iterator_direct(obj);
        JsValue accumulator;
        double counter = 0.0;
        if (args.size() < 2) {
            if (!iterator_step_value(iterated, accumulator)) {
                js_throw_type_error("Reduce of empty iterator with no initial value");
            }
            counter = 1.0;
        } else {
            accumulator = args[1];
        }
        JsValue value;
        while (iterator_step_value(iterated, value)) {
            try {
                accumulator = reducer.call_with_this(
                    JsValue::make_undefined(), {accumulator, value, JsValue::make_number(counter++)});
            } catch (const std::exception& ex) {
                if (js_is_internal_unwind(ex)) throw;
                iterator_close_abrupt(iterated.iterator);
                throw;
            }
        }
        return accumulator;
    });

    js_define_method(ip, "includes", 1, [](Args args) {
        JsValue obj = self();
        require_object(obj, "Iterator.prototype.includes");

        JsValue search_element = js_arg(args, 0);
        JsValue skipped_arg = js_arg(args, 1);

        double to_skip = 0.0;
        if (!skipped_arg.is_undefined()) {
            if (skipped_arg.type != JsType::Number) {
                iterator_close_abrupt(obj);
                js_throw_type_error("Iterator.prototype.includes: skippedElements must be a number");
            }
            double d = skipped_arg.number_val;
            if (std::isnan(d) || (std::isfinite(d) && std::trunc(d) != d)) {
                iterator_close_abrupt(obj);
                js_throw_type_error("Iterator.prototype.includes: skippedElements must be an integer or Infinity");
            }
            if (d < 0.0) {
                iterator_close_abrupt(obj);
                js_throw_range_error("Iterator.prototype.includes: skippedElements must not be negative");
            }
            constexpr double kMaxSafeInt = 9007199254740991.0; // 2^53 - 1
            if (std::isfinite(d) && d > kMaxSafeInt) {
                iterator_close_abrupt(obj);
                js_throw_range_error("Iterator.prototype.includes: skippedElements exceeds MAX_SAFE_INTEGER");
            }
            to_skip = d;
        }

        double skipped = 0.0;
        IteratorRecord iterated = get_iterator_direct(obj);
        JsValue value;
        while (iterator_step_value(iterated, value)) {
            if (skipped < to_skip) {
                skipped += 1.0;
            } else if (js_same_value_zero(search_element, value)) {
                iterator_close_normal(iterated.iterator);
                return JsValue::make_boolean(true);
            }
        }
        return JsValue::make_boolean(false);
    });

    js_define_method(ip, "join", 1, [](Args args) {
        JsValue obj = self();
        require_object(obj, "Iterator.prototype.join");

        JsString separator;
        JsValue sep_arg = js_arg(args, 0);
        if (sep_arg.is_undefined()) {
            separator = JsString(",");
        } else {
            try {
                separator = js_to_js_string(sep_arg);
            } catch (const std::exception& ex) {
                if (js_is_internal_unwind(ex)) throw;
                iterator_close_abrupt(obj);
                throw;
            }
        }

        IteratorRecord iterated = get_iterator_direct(obj);
        JsString result;
        bool first = true;
        JsValue value;
        while (iterator_step_value(iterated, value)) {
            if (first) {
                first = false;
            } else {
                try {
                    result = JsString::concat(result, separator);
                } catch (const std::exception& ex) {
                    if (js_is_internal_unwind(ex)) throw;
                    iterator_close_abrupt(iterated.iterator);
                    throw;
                }
            }
            if (!value.is_nullish()) {
                try {
                    result = JsString::concat(result, js_to_js_string(value));
                } catch (const std::exception& ex) {
                    if (js_is_internal_unwind(ex)) throw;
                    iterator_close_abrupt(iterated.iterator);
                    throw;
                }
            }
        }
        return JsValue::make_string(result);
    });

    realm.add_global("Iterator", iterator_ctor);
}

} // namespace litebird
