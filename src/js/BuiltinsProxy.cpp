// Phase 1323: a proxy object answers for the internal methods of the target
// it was given, through the handler's traps (ECMA-262 §26.2). A proxy holds no
// properties of its own: every read, write, `in`, delete, key list, descriptor
// and definition is either forwarded to the target as it stands or run through
// the handler's trap of the same name, with the invariants the language checks
// against the target so a trap cannot claim what is not there to claim.
//
// `Proxy.revocable` returns the same kind of proxy with a `revoke` function
// that turns every internal method of it into a TypeError, whatever the
// handler says, from then on.
//
// The object that comes back is a cell with a ProxyExotic carrying the state,
// so the internal-method sites the engine already routes through
// `JsObject::exotic` reach the traps without a new dispatch of their own, and
// the collector traces the target and the handler through the exotic. A target
// that is callable makes a callable proxy: the value is a native function whose
// entry point runs the apply trap (with the call's `this`, which
// CallContextScope keeps) and whose cell carries the same exotic, so `typeof`
// says "function" and `Object.prototype.toString` says "[object Function]"
// while the property machinery stays trapped. The entry point reaches its
// state through a weak reference — a strong one to the proxy itself would make
// every proxy keep itself alive — and the cell is made with the proxy, so
// `js_value_is_proxy` never depends on whether a property was touched.
//
// Every message below was read off Node.js (V8 22.22.3), the two spaces V8
// puts after the property name in two of the `defineProperty` sentences
// included.

#include "litebird/js/JsOps.hpp"
#include "litebird/js/JsBuiltins.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/DomBindings.hpp"

#include <algorithm>
#include <optional>

namespace litebird {

using dom::Args;

namespace {

// ---------------------------------------------------------------------------
// Wording helpers, all measured against Node v22.22.3
// ---------------------------------------------------------------------------

/// How a value is spelled inside a proxy's sentences: an object as `#<Object>`
/// (V8's NoSideEffectsToString rule, the one `describe_for_refusal` follows),
/// a symbol as `Symbol(k)`, the rest as their text — a number as `5`, `null`,
/// `undefined`.
std::string show(const JsValue& value) {
    if (value.is_object_like()) return value.describe_for_refusal();
    return value.to_string();
}

/// A key as the messages spell it: a symbol key back to `Symbol(k)`, the rest
/// as they stand.
std::string show_key(const std::string& key) {
    JsValue symbol;
    if (js_symbol_from_key(key, symbol)) return symbol.to_string();
    return key;
}

/// The key a trap result element stands for: a string as it is, a symbol as
/// the engine's key for it, and nothing else — V8 refuses an element that is
/// neither ("5 is not a valid property name").
std::string key_of_trap_element(const JsValue& element) {
    if (element.type == JsType::String) return std::string(element.string_val.str());
    if (element.is_symbol()) return js_to_property_key(element);
    js_throw_type_error(show(element) + " is not a valid property name");
}

/// How V8 names the target's extensibility inside the `isExtensible` sentence.
const char* yes_no(bool it) { return it ? "true" : "false"; }

// ---------------------------------------------------------------------------
// The trap call
// ---------------------------------------------------------------------------

/// What running a trap gave, when there was a trap to run. `Absent` is the
/// handler having none (or `undefined`/`null` in its place): the method
/// forwards to the target's own internal method then, no questions asked.
enum class TrapOutcome { Absent, Ran };

/// The handler's trap for `name`, or absent. A revoked proxy refuses here,
/// before anything else is asked of it, with the sentence for its trap's name.
TrapOutcome run_trap(const std::shared_ptr<ProxyData>& state, const char* name,
                     std::vector<JsValue> args, JsValue& result) {
    if (state->revoked) {
        js_throw_type_error(std::string("Cannot perform '") + name +
                            "' on a proxy that has been revoked");
    }
    JsValue method = state->handler.get_property(name);
    if (!method.is_function()) {
        if (method.is_nullish()) return TrapOutcome::Absent;
        js_throw_type_error("'" + show(method) + "' returned for property '" + name +
                            "' of object '#<Object>' is not a function");
    }
    result = method.call_with_this(state->handler, args);
    return TrapOutcome::Ran;
}

/// The target's own property, through [[GetOwnProperty]] — which for a proxy
/// target is its own trap, and for an array or a function target is the
/// descriptor the engine's own accounts give.
JsValue target_descriptor(const std::shared_ptr<ProxyData>& state, const std::string& key) {
    return js_target_descriptor(state->target, key);
}

/// The descriptor's two halves, the way the ordinary code tells an accessor
/// descriptor from a data one: by the fields that are there, not by a kind
/// the object carries.
bool descriptor_is_accessor(const JsValue& descriptor) {
    return !descriptor.is_undefined() &&
           (descriptor.has_own_property("get") || descriptor.has_own_property("set"));
}

/// The cell that holds the target's bits (a function's among them): the one
/// the forwards ask.
JsObject* cell_of(const JsValue& value) {
    return value.is_function() ? value.function_cell() : value.property_cell(true);
}

/// Whether the target can grow. A proxy target is asked through its own
/// [[IsExtensible]]; anything else carries the bit on its cell.
bool target_extensible(const std::shared_ptr<ProxyData>& state) {
    if (js_value_is_proxy(state->target)) return js_proxy_is_extensible(state->target);
    const JsObject* cell = cell_of(state->target);
    return cell && cell->extensible;
}

/// The target's actual [[Prototype]], the same question the invariants compare
/// the trap's answer against.
JsValue target_prototype_value(const std::shared_ptr<ProxyData>& state) {
    if (js_value_is_proxy(state->target)) {
        if (JsObject* proto = js_proxy_prototype_object(state->target)) {
            return JsValue::make_object(proto);
        }
        return JsValue::make_null();
    }
    if (JsObject* proto = state->target.prototype_object()) return JsValue::make_object(proto);
    return JsValue::make_null();
}

/// §13.3.10's ownKeys checks turned around: whether `key` is one the trap's
/// answer must report, and the sentence for the ones it left out. A
/// non-configurable own property is reported whatever the target's
/// extensibility; a non-extensible target owns exactly its list.
bool own_keys_must_include(const std::shared_ptr<ProxyData>& state, const std::string& key) {
    const JsValue target_desc = target_descriptor(state, key);
    if (!target_desc.is_undefined() && !target_desc.get_property("configurable").is_truthy()) {
        return true;
    }
    return !target_extensible(state);
}

// ---------------------------------------------------------------------------
// The exotic that carries the state and the hooks
// ---------------------------------------------------------------------------

/// The one `ProxyData` of a proxy lives here, on the cell the proxy value
/// stands for, and `trace` reports the target and the handler so a proxy only
/// its handler reaches still keeps its target alive.
class ProxyExotic : public JsExotic {
public:
    explicit ProxyExotic(std::shared_ptr<ProxyData> state) : state(std::move(state)) {}

    /// The proxy value this cell is the object of. A cell of a function
    /// `make_object` answers with the function; the same for every hook, so
    /// the receiver a trap sees is the proxy itself, never the cell.
    static JsValue proxy_of(JsObject* self) {
        if (const JsValue* function = self->function_value()) return *function;
        return JsValue::make_object(self);
    }

    void trace(Heap& heap) override {
        heap.mark_value(state->target);
        heap.mark_value(state->handler);
    }

    /// Nothing delegates past a proxy: the cell has no prototype and no own
    /// properties, and every name is the traps' to answer. This is also what
    /// routes an assignment onto the receiver's `set` hook instead of a walk.
    bool blocks_prototype(JsObject*, const std::string&) override { return true; }

    /// [[Get]] (§13.3.5) with the receiver the read carries — the proxy for a
    /// direct read, the reading object when the proxy is a prototype. Always
    /// answered: a trap that returns undefined has answered undefined, and a
    /// read that forwards nowhere finds nothing.
    bool get(JsObject* self, const std::string& name, JsValue& out) override {
        out = js_proxy_get_with_receiver(proxy_of(self), name, proxy_of(self));
        return true;
    }

    /// [[Set]] (§13.3.8). The refusal is the caller's to word: a strict
    /// assignment throws the trap's own sentence, which `set_refusal_text`
    /// builds from the same state this hook reads.
    SetResult set(JsObject* self, const std::string& name, const JsValue& value) override {
        return js_proxy_set(proxy_of(self), name, value, proxy_of(self)) ? SetResult::Handled
                                                                        : SetResult::Refused;
    }

    /// [[HasProperty]] (§13.4.9).
    bool has(JsObject* self, const std::string& name) override {
        return js_proxy_has(proxy_of(self), name);
    }

    /// [[Delete]] (§13.3.6).
    bool remove(JsObject* self, const std::string& name, bool& result) override {
        result = js_proxy_delete(proxy_of(self), name);
        return true;
    }

    /// [[OwnPropertyKeys]] (§13.3.10) — every key, strings and the symbols
    /// among them, in the order the trap (or the target) gives.
    void own_keys(JsObject* self, std::vector<std::string>& out) override {
        for (auto& key : js_proxy_own_keys(proxy_of(self))) out.push_back(std::move(key));
    }

    /// The enumerable string keys, descriptor by descriptor, which is what the
    /// `keys` half of the hook contract answers for (`Object.keys`, `for...in`
    /// and `JSON.stringify` ask the enumerable ones only).
    void keys(JsObject* self, std::vector<std::string>& out) override {
        JsValue proxy = proxy_of(self);
        for (const std::string& key : js_proxy_own_keys(proxy)) {
            JsValue symbol;
            if (js_symbol_from_key(key, symbol)) continue;   // a symbol is no string key
            const JsValue descriptor = js_target_descriptor(proxy, key);
            if (descriptor.is_undefined()) continue;
            const JsValue enumerable = descriptor.get_property("enumerable");
            if (enumerable.type == JsType::Boolean && enumerable.bool_val) out.push_back(key);
        }
    }

    /// [[DefineOwnProperty]] (§13.3.7) — the backstop for the paths that reach
    /// the hook directly (a data property created on a proxy receiver). The
    /// Object path words a falsish verdict itself, so the hook reports rather
    /// than throws; the invariants throw from the algorithm either way.
    bool define_own_property(JsObject* self, const std::string& name,
                             bool wants_accessor, bool has_writable, bool writable,
                             bool has_enumerable, bool enumerable,
                             bool has_configurable, bool configurable,
                             bool has_value, const JsValue& value, bool& result) override {
        // The flattened hook carries no accessor fields, and no receiver-write
        // path creates one; what it asks for is rebuilt as a descriptor and
        // dispatched like any other.
        JsValue descriptor = JsValue::make_object();
        if (wants_accessor) {
            descriptor.set_property("get", JsValue::make_undefined());
            descriptor.set_property("set", JsValue::make_undefined());
        } else if (has_value) {
            descriptor.set_property("value", value);
        }
        if (has_writable) descriptor.set_property("writable", JsValue::make_boolean(writable));
        if (has_enumerable) descriptor.set_property("enumerable", JsValue::make_boolean(enumerable));
        if (has_configurable) {
            descriptor.set_property("configurable", JsValue::make_boolean(configurable));
        }
        result = js_proxy_define_descriptor(proxy_of(self), name, descriptor, /*should_throw=*/false);
        return true;
    }

    std::shared_ptr<ProxyData> state;
};

/// ToCompletePropertyDescriptor on a trap's descriptor result: the fields that
/// are there stay, the ones an accessor or a data descriptor leaves out fill
/// with `undefined` and `false` (V8 fills them the same way).
JsValue complete_descriptor(const JsValue& raw) {
    JsValue descriptor = JsValue::make_object();
    if (descriptor_is_accessor(raw)) {
        descriptor.set_property("get", raw.has_own_property("get")
                                           ? raw.get_property("get") : JsValue::make_undefined());
        descriptor.set_property("set", raw.has_own_property("set")
                                           ? raw.get_property("set") : JsValue::make_undefined());
    } else {
        descriptor.set_property("value", raw.has_own_property("value")
                                             ? raw.get_property("value") : JsValue::make_undefined());
        descriptor.set_property("writable", JsValue::make_boolean(
            raw.has_own_property("writable") && raw.get_property("writable").is_truthy()));
    }
    descriptor.set_property("enumerable", JsValue::make_boolean(
        raw.has_own_property("enumerable") && raw.get_property("enumerable").is_truthy()));
    descriptor.set_property("configurable", JsValue::make_boolean(
        raw.has_own_property("configurable") && raw.get_property("configurable").is_truthy()));
    return descriptor;
}

} // namespace

// ---------------------------------------------------------------------------
// The internal methods, in the order the spec numbers them
// ---------------------------------------------------------------------------

/// §13.3.5 [[Get]]: the get trap, or `target.[[Get]](P, receiver)` when there
/// is none — `receiver` rides through the forward, which is what puts `this`
/// of a forwarded getter on the proxy rather than the target, and on the
/// reading object when the proxy is somewhere up a chain.
JsValue js_proxy_get_with_receiver(const JsValue& proxy, const std::string& key,
                                   const JsValue& receiver) {
    const std::shared_ptr<ProxyData>& state = js_proxy_data_of(proxy);
    JsValue trap_key;
    if (!js_symbol_from_key(key, trap_key)) trap_key = JsValue::make_string(key);
    JsValue trap_result;
    if (run_trap(state, "get", {state->target, trap_key, receiver}, trap_result) == TrapOutcome::Absent) {
        JsObject* target_cell = cell_of(state->target);
        if (!target_cell) return JsValue::make_undefined();
        return js_get_from_chain(target_cell, key, receiver);
    }
    const JsValue target_desc = target_descriptor(state, key);
    if (!target_desc.is_undefined()) {
        if (!descriptor_is_accessor(target_desc) &&
            !target_desc.get_property("configurable").is_truthy() &&
            !target_desc.get_property("writable").is_truthy() &&
            !js_same_value(trap_result, target_desc.get_property("value"))) {
            js_throw_type_error("'get' on proxy: property '" + show_key(key) +
                                "' is a read-only and non-configurable data property on the proxy "
                                "target but the proxy did not return its actual value (expected '" +
                                show(target_desc.get_property("value")) + "' but got '" +
                                show(trap_result) + "')");
        }
        if (descriptor_is_accessor(target_desc) &&
            !target_desc.get_property("configurable").is_truthy() &&
            target_desc.get_property("get").is_undefined() && !trap_result.is_undefined()) {
            js_throw_type_error("'get' on proxy: property '" + show_key(key) +
                                "' is a non-configurable accessor property on the proxy target and "
                                "does not have a getter function, but the trap did not return "
                                "'undefined' (got '" + show(trap_result) + "')");
        }
    }
    return trap_result;
}

/// §13.3.8 [[Set]]: the set trap, or `target.[[Set]](P, V, receiver)`. A trap
/// that says yes where the target holds a non-configurable, non-writable data
/// property with a different value throws; one that says yes over a
/// non-configurable accessor without a getter is read as the refusal it is.
bool js_proxy_set(const JsValue& proxy, const std::string& key, const JsValue& value,
                  const JsValue& receiver) {
    const std::shared_ptr<ProxyData>& state = js_proxy_data_of(proxy);
    JsValue trap_key;
    if (!js_symbol_from_key(key, trap_key)) trap_key = JsValue::make_string(key);
    JsValue trap_result;
    if (run_trap(state, "set", {state->target, trap_key, value, receiver}, trap_result) ==
        TrapOutcome::Absent) {
        // The target's own [[Set]] with the receiver the call carries: the
        // OrdinarySet steps — the receiver's own descriptor is consulted
        // before anything defines on it, so a proxy receiver's gopd trap runs
        // ahead of its defineProperty trap.
        return js_ordinary_set_with_receiver(state->target, key, value, receiver);
    }
    if (!trap_result.is_truthy()) return false;
    const JsValue target_desc = target_descriptor(state, key);
    if (target_desc.is_undefined()) return true;
    if (descriptor_is_accessor(target_desc)) {
        // The invariant is about the setter: a trap that claims a write onto a
        // non-configurable accessor without one is claiming what cannot
        // happen, and V8 words the claim as the nonsense it is. With a setter
        // there the claim is the setter's own business.
        if (!target_desc.get_property("configurable").is_truthy() &&
            target_desc.get_property("set").is_undefined()) {
            js_throw_type_error("'set' on proxy: trap returned truish for property '" + show_key(key) +
                                "' which exists in the proxy target as a non-configurable and "
                                "non-writable accessor property without a setter");
        }
        return true;
    }
    if (!target_desc.get_property("configurable").is_truthy() &&
        !target_desc.get_property("writable").is_truthy() &&
        !js_same_value(value, target_desc.get_property("value"))) {
        js_throw_type_error("'set' on proxy: trap returned truish for property '" + show_key(key) +
                            "' which exists in the proxy target as a non-configurable and "
                            "non-writable data property with a different value");
    }
    return true;
}

/// §13.4.9 [[HasProperty]]: the has trap, or `target.[[HasProperty]](P)`.
bool js_proxy_has(const JsValue& proxy, const std::string& key) {
    const std::shared_ptr<ProxyData>& state = js_proxy_data_of(proxy);
    JsValue trap_key;
    if (!js_symbol_from_key(key, trap_key)) trap_key = JsValue::make_string(key);
    JsValue trap_result;
    if (run_trap(state, "has", {state->target, trap_key}, trap_result) == TrapOutcome::Absent) {
        return state->target.has_property(key);
    }
    if (!trap_result.is_truthy()) {
        const JsValue target_desc = target_descriptor(state, key);
        if (!target_desc.is_undefined()) {
            if (!target_desc.get_property("configurable").is_truthy()) {
                js_throw_type_error("'has' on proxy: trap returned falsish for property '" +
                                    show_key(key) +
                                    "' which exists in the proxy target as non-configurable");
            }
            if (!target_extensible(state)) {
                js_throw_type_error("'has' on proxy: trap returned falsish for property '" +
                                    show_key(key) + "' but the proxy target is not extensible");
            }
        }
        return false;
    }
    return true;
}

/// §13.3.6 [[Delete]]: the deleteProperty trap, or `target.[[Delete]](P)`.
bool js_proxy_delete(const JsValue& proxy, const std::string& key) {
    const std::shared_ptr<ProxyData>& state = js_proxy_data_of(proxy);
    JsValue trap_key;
    if (!js_symbol_from_key(key, trap_key)) trap_key = JsValue::make_string(key);
    JsValue trap_result;
    if (run_trap(state, "deleteProperty", {state->target, trap_key}, trap_result) ==
        TrapOutcome::Absent) {
        return state->target.delete_property(key);
    }
    if (!trap_result.is_truthy()) return false;
    const JsValue target_desc = target_descriptor(state, key);
    if (!target_desc.is_undefined() && !target_desc.get_property("configurable").is_truthy()) {
        js_throw_type_error("'deleteProperty' on proxy: trap returned truish for property '" +
                            show_key(key) + "' which is non-configurable in the proxy target");
    }
    // Step 10.4.c: no property may appear on a non-extensible target, so a
    // delete that claims one there claims what cannot be — configurable or
    // not, the claim is refused.
    if (!target_desc.is_undefined() && !target_extensible(state)) {
        js_throw_type_error("'deleteProperty' on proxy: trap returned truish for property '" +
                            show_key(key) + "' but the proxy target is non-extensible");
    }
    return true;
}

/// §13.3.10 [[OwnPropertyKeys]]: the ownKeys trap, or the target's own list.
/// The order the trap gives is the order that comes back; the checks are the
/// duplicates, the non-configurable keys that must be reported, and the exact
/// list a non-extensible target owns.
std::vector<std::string> js_proxy_own_keys(const JsValue& proxy) {
    const std::shared_ptr<ProxyData>& state = js_proxy_data_of(proxy);
    std::vector<std::string> keys;
    bool from_trap = false;
    JsValue trap_result;
    if (run_trap(state, "ownKeys", {state->target}, trap_result) == TrapOutcome::Ran) {
        // CreateListFromArrayLike: `length` and the indices, read one at a
        // time — the trap's array is an ordinary array-like here.
        if (!trap_result.is_object_like()) {
            js_throw_type_error("CreateListFromArrayLike called on non-object");
        }
        const double length = js_to_number(trap_result.get_property("length"));
        for (double i = 0; i < length; ++i) {
            keys.push_back(key_of_trap_element(trap_result.get_property(std::to_string(
                static_cast<long long>(i)))));
        }
        from_trap = true;
    } else {
        // The target's [[OwnPropertyKeys]]: another proxy asks its ownKeys
        // trap again; an ordinary target gives its own order — indices, then
        // the other strings, then the symbols.
        keys = js_value_is_proxy(state->target)
                   ? js_proxy_own_keys(state->target)
                   : js_own_keys_for_forward(state->target, false);
    }
    for (size_t i = 0; i < keys.size(); ++i) {
        for (size_t j = i + 1; j < keys.size(); ++j) {
            if (keys[i] == keys[j]) {
                js_throw_type_error("'ownKeys' on proxy: trap returned duplicate entries");
            }
        }
    }
    const std::vector<std::string> target_keys = js_value_is_proxy(state->target)
                                                     ? js_proxy_own_keys(state->target)
                                                     : js_own_keys_for_forward(state->target, false);
    for (const std::string& key : target_keys) {
        if (own_keys_must_include(state, key) &&
            std::find(keys.begin(), keys.end(), key) == keys.end()) {
            js_throw_type_error("'ownKeys' on proxy: trap result did not include '" + show_key(key) + "'");
        }
    }
    if (from_trap && !target_extensible(state)) {
        for (const std::string& key : keys) {
            if (std::find(target_keys.begin(), target_keys.end(), key) == target_keys.end()) {
                js_throw_type_error("'ownKeys' on proxy: trap returned extra keys but proxy "
                                    "target is non-extensible");
            }
        }
    }
    return keys;
}

/// §13.3.12 [[GetOwnProperty]]: the getOwnPropertyDescriptor trap, or the
/// target's own descriptor.
JsValue js_proxy_get_own_property_descriptor(const JsValue& proxy, const std::string& key) {
    const std::shared_ptr<ProxyData>& state = js_proxy_data_of(proxy);
    JsValue trap_key;
    if (!js_symbol_from_key(key, trap_key)) trap_key = JsValue::make_string(key);
    JsValue trap_result;
    if (run_trap(state, "getOwnPropertyDescriptor", {state->target, trap_key}, trap_result) ==
        TrapOutcome::Absent) {
        return target_descriptor(state, key);
    }
    const JsValue target_desc = target_descriptor(state, key);
    if (trap_result.is_undefined()) {
        if (!target_desc.is_undefined()) {
            if (!target_desc.get_property("configurable").is_truthy()) {
                js_throw_type_error("'getOwnPropertyDescriptor' on proxy: trap returned undefined "
                                    "for property '" + show_key(key) +
                                    "' which is non-configurable in the proxy target");
            }
            if (!target_extensible(state)) {
                js_throw_type_error("'getOwnPropertyDescriptor' on proxy: trap returned undefined "
                                    "for property '" + show_key(key) +
                                    "' which exists in the non-extensible proxy target");
            }
        }
        return JsValue::make_undefined();
    }
    if (!trap_result.is_object_like()) {
        js_throw_type_error("'getOwnPropertyDescriptor' on proxy: trap returned neither object "
                            "nor undefined for property '" + show_key(key) + "'");
    }
    const JsValue descriptor = complete_descriptor(trap_result);
    const bool descriptor_configurable = descriptor.get_property("configurable").is_truthy();
    const bool descriptor_accessor = descriptor_is_accessor(descriptor);
    if (target_desc.is_undefined()) {
        // A non-extensible target owns exactly the properties it owns, so a
        // descriptor for a place it does not have cannot be the report; and
        // without a target property to match, a non-configurable report is
        // refused on its own (V8 words the two differently).
        if (!target_extensible(state)) {
            js_throw_type_error("'getOwnPropertyDescriptor' on proxy: trap returned descriptor "
                                "for property '" + show_key(key) +
                                "' that is incompatible with the existing property in the proxy target");
        }
        if (!descriptor_configurable) {
            js_throw_type_error("'getOwnPropertyDescriptor' on proxy: trap reported non-configurability "
                                "for property '" + show_key(key) +
                                "' which is either non-existent or configurable in the proxy target");
        }
        return descriptor;
    }
    const bool target_configurable = target_desc.get_property("configurable").is_truthy();
    const bool target_accessor = descriptor_is_accessor(target_desc);
    const bool target_writable = target_desc.get_property("writable").is_truthy();
    // The data rules, in the order V8 words them: a claim of configurability
    // over a non-configurable target, a claim of writability over a
    // non-writable one, a different value, and the non-configurable report
    // where the target's property is configurable are each a TypeError; the
    // nc-plus-non-writable report over a writable target has its own sentence.
    const bool incompatible = [&] {
        if (descriptor_configurable && !target_configurable) return true;
        if (descriptor_accessor != target_accessor) return true;
        if (descriptor_accessor) {
            if (!descriptor_configurable) {
                if (!descriptor.get_property("get").is_undefined() !=
                    !target_desc.get_property("get").is_undefined()) return true;
                if (!descriptor.get_property("set").is_undefined() !=
                    !target_desc.get_property("set").is_undefined()) return true;
            }
            return false;
        }
        if (!descriptor_configurable && !target_configurable) {
            if (descriptor.has_own_property("writable") && !target_writable &&
                descriptor.get_property("writable").is_truthy()) return true;
            if (descriptor.has_own_property("value") && !target_writable &&
                !js_same_value(descriptor.get_property("value"), target_desc.get_property("value"))) {
                return true;
            }
            return false;
        }
        return false;
    }();
    if (incompatible) {
        js_throw_type_error("'getOwnPropertyDescriptor' on proxy: trap returned descriptor "
                            "for property '" + show_key(key) +
                            "' that is incompatible with the existing property in the proxy target");
    }
    if (!descriptor_configurable && !descriptor_accessor && target_configurable) {
        js_throw_type_error("'getOwnPropertyDescriptor' on proxy: trap reported non-configurability "
                            "for property '" + show_key(key) +
                            "' which is either non-existent or configurable in the proxy target");
    }
    if (!descriptor_accessor && !descriptor_configurable && !target_configurable &&
        descriptor.has_own_property("writable") && !descriptor.get_property("writable").is_truthy() &&
        target_writable) {
        js_throw_type_error("'getOwnPropertyDescriptor' on proxy: trap reported non-configurable "
                            "and writable for property '" + show_key(key) +
                            "' which is non-configurable, non-writable in the proxy target");
    }
    return descriptor;
}

/// §13.3.7 [[DefineOwnProperty]] from the descriptor object the definition
/// paths carry. A falsish verdict is reported, and `should_throw` is what
/// words it; the invariants against the target throw whichever way the caller
/// asked.
bool js_proxy_define_descriptor(JsValue proxy, const std::string& key,
                                const JsValue& descriptor, bool should_throw) {
    const std::shared_ptr<ProxyData>& state = js_proxy_data_of(proxy);
    const bool wants_accessor = descriptor_is_accessor(descriptor);
    const bool has_value = descriptor.has_own_property("value");
    const bool has_writable = descriptor.has_own_property("writable");
    const bool has_enumerable = descriptor.has_own_property("enumerable");
    const bool has_configurable = descriptor.has_own_property("configurable");
    JsValue trap_key;
    if (!js_symbol_from_key(key, trap_key)) trap_key = JsValue::make_string(key);
    JsValue trap_result;
    if (run_trap(state, "defineProperty", {state->target, trap_key, descriptor}, trap_result) ==
        TrapOutcome::Absent) {
        // The target's own [[DefineOwnProperty]]: another proxy asks its
        // defineProperty trap in turn.
        if (js_value_is_proxy(state->target)) {
            return js_proxy_define_descriptor(state->target, key, descriptor, should_throw);
        }
        return define_from_descriptor(state->target, key, descriptor, should_throw);
    }
    if (!trap_result.is_truthy()) {
        if (should_throw) {
            js_throw_type_error("'defineProperty' on proxy: trap returned falsish for property '" +
                                show_key(key) + "'");
        }
        return false;
    }
    const JsValue target_desc = target_descriptor(state, key);
    // "settingConfigFalse": the descriptor asks for the non-configurable bit,
    // whatever else it carries — the shape whose mismatch with the target is
    // the language's own TypeError.
    const bool setting_config_false = has_configurable &&
                                      !descriptor.get_property("configurable").is_truthy();
    const bool descriptor_asks_writable = has_writable && descriptor.get_property("writable").is_truthy();
    if (target_desc.is_undefined()) {
        // Step 19: a non-extensible target cannot take the property at all,
        // whatever the descriptor asks; a non-configurable ask over a target
        // that does not have the property cannot be honoured either.
        if (!target_extensible(state)) {
            js_throw_type_error("'defineProperty' on proxy: trap returned truish for adding "
                                "property '" + show_key(key) +
                                "'  to the non-extensible proxy target");
        }
        if (setting_config_false) {
            js_throw_type_error("'defineProperty' on proxy: trap returned truish for defining "
                                "non-configurable property '" + show_key(key) +
                                "' which is either non-existent or configurable in the proxy target");
        }
        return true;
    }
    if (!target_desc.get_property("configurable").is_truthy()) {
        const bool target_accessor = descriptor_is_accessor(target_desc);
        const bool target_writable = target_desc.get_property("writable").is_truthy();
        // A generic descriptor — neither accessor nor data fields, the
        // { configurable: false } SetIntegrityLevel sends an accessor — is
        // compatible with either kind: it asks only for the generic fields.
        const bool wants_generic = !wants_accessor && !has_value && !has_writable;
        if (!wants_generic && wants_accessor != target_accessor) {
            js_throw_type_error("'defineProperty' on proxy: trap returned truish for adding "
                                "property '" + show_key(key) +
                                "'  that is incompatible with the existing property in the proxy target");
        }
        if (descriptor.get_property("configurable").is_truthy()) {
            js_throw_type_error("'defineProperty' on proxy: trap returned truish for adding "
                                "property '" + show_key(key) +
                                "'  that is incompatible with the existing property in the proxy target");
        }
        if (!wants_accessor) {
            if (descriptor_asks_writable && !target_writable) {
                js_throw_type_error("'defineProperty' on proxy: trap returned truish for adding "
                                    "property '" + show_key(key) +
                                    "'  that is incompatible with the existing property in the proxy target");
            }
            // The target's property is writable and non-configurable: it may
            // keep its value and stay writable, but a descriptor that takes
            // the writability away claims a shape the target cannot hold.
            if (has_writable && !descriptor.get_property("writable").is_truthy() && target_writable) {
                js_throw_type_error("'defineProperty' on proxy: trap returned truish for defining "
                                    "non-configurable property '" + show_key(key) +
                                    "' which cannot be non-writable, unless there exists a "
                                    "corresponding non-configurable, non-writable own property of "
                                    "the target object.");
            }
            if (has_value && !target_writable &&
                !js_same_value(descriptor.get_property("value"), target_desc.get_property("value"))) {
                js_throw_type_error("'defineProperty' on proxy: trap returned truish for adding "
                                    "property '" + show_key(key) +
                                    "'  that is incompatible with the existing property in the proxy target");
            }
        }
    }
    if (setting_config_false && target_desc.get_property("configurable").is_truthy()) {
        js_throw_type_error("'defineProperty' on proxy: trap returned truish for defining "
                            "non-configurable property '" + show_key(key) +
                            "' which is either non-existent or configurable in the proxy target");
    }
    return true;
}

/// §13.3.11 [[GetPrototypeOf]]: the getPrototypeOf trap, or the target's own.
JsObject* js_proxy_prototype_object(const JsValue& proxy) {
    const std::shared_ptr<ProxyData>& state = js_proxy_data_of(proxy);
    JsValue trap_result;
    if (run_trap(state, "getPrototypeOf", {state->target}, trap_result) == TrapOutcome::Absent) {
        const JsValue actual = target_prototype_value(state);
        return actual.type == JsType::Null ? nullptr : actual.as_prototype();
    }
    if (!trap_result.is_object_like() && trap_result.type != JsType::Null) {
        js_throw_type_error("'getPrototypeOf' on proxy: trap returned neither object nor null");
    }
    if (!target_extensible(state)) {
        const JsValue actual = target_prototype_value(state);
        const bool same = trap_result.type == JsType::Null ? actual.type == JsType::Null
                                                : (actual.type != JsType::Null &&
                                                   js_same_value(trap_result, actual));
        if (!same) {
            js_throw_type_error("'getPrototypeOf' on proxy: proxy target is non-extensible but "
                                "the trap did not return its actual prototype");
        }
    }
    return trap_result.type == JsType::Null ? nullptr : trap_result.as_prototype();
}

/// §13.3.13 [[SetPrototypeOf]]: the setPrototypeOf trap, or the target's own
/// (which `js_set_prototype` is). False is reported; the invariant against a
/// non-extensible target throws from here.
bool js_proxy_set_prototype(const JsValue& proxy, JsObject* proto) {
    const std::shared_ptr<ProxyData>& state = js_proxy_data_of(proxy);
    const JsValue trap_arg = proto ? JsValue::make_object(proto) : JsValue::make_null();
    JsValue trap_result;
    if (run_trap(state, "setPrototypeOf", {state->target, trap_arg}, trap_result) ==
        TrapOutcome::Absent) {
        JsObject* target_cell = cell_of(state->target);
        if (!target_cell) return false;
        return js_set_prototype(target_cell, proto);
    }
    if (!trap_result.is_truthy()) return false;
    if (!target_extensible(state)) {
        const JsValue actual = target_prototype_value(state);
        const bool same = proto ? (actual.type != JsType::Null &&
                                   js_same_value(JsValue::make_object(proto), actual))
                                : actual.type == JsType::Null;
        if (!same) {
            js_throw_type_error("'setPrototypeOf' on proxy: trap returned truish for setting a "
                                "new prototype on the non-extensible proxy target");
        }
    }
    return true;
}

/// §13.3.14 [[IsExtensible]]: the isExtensible trap, or the target's bit.
bool js_proxy_is_extensible(const JsValue& proxy) {
    const std::shared_ptr<ProxyData>& state = js_proxy_data_of(proxy);
    JsValue trap_result;
    if (run_trap(state, "isExtensible", {state->target}, trap_result) == TrapOutcome::Absent) {
        return target_extensible(state);
    }
    const bool verdict = trap_result.is_truthy();
    const bool actual = target_extensible(state);
    if (verdict != actual) {
        js_throw_type_error("'isExtensible' on proxy: trap result does not reflect extensibility "
                            "of proxy target (which is '" + std::string(yes_no(actual)) + "')");
    }
    return verdict;
}

/// §13.3.15 [[PreventExtensions]]: the preventExtensions trap, or the target's
/// own. A trap that says yes while the target stays extensible throws — the
/// target's own refusal is the language's reason, and the sentence says so.
bool js_proxy_prevent_extensions(const JsValue& proxy) {
    const std::shared_ptr<ProxyData>& state = js_proxy_data_of(proxy);
    JsValue trap_result;
    if (run_trap(state, "preventExtensions", {state->target}, trap_result) == TrapOutcome::Absent) {
        // The target's own [[PreventExtensions]]: another proxy asks its traps
        // again; an ordinary cell takes the bit.
        if (js_value_is_proxy(state->target)) return js_proxy_prevent_extensions(state->target);
        if (JsObject* target_cell = cell_of(state->target)) target_cell->extensible = false;
        return true;
    }
    if (!trap_result.is_truthy()) return false;
    // §13.3.13 steps 9-10: the claim is matched against the target *after* the
    // trap ran — a trap may make the target non-extensible itself (by calling
    // Object.preventExtensions on it, say) and then claim honestly.
    if (target_extensible(state)) {
        js_throw_type_error("'preventExtensions' on proxy: trap returned truish but the proxy "
                            "target is extensible");
    }
    if (!js_value_is_proxy(state->target)) {
        if (JsObject* target_cell = cell_of(state->target)) target_cell->extensible = false;
    }
    return true;
}

/// §13.3.16 [[Call]] and §13.3.17 [[Construct]], from the callable proxy's
/// entry point and `js_construct`: the apply trap with the call's `this`, the
/// construct trap with the call's new.target, or the target's own answer when
/// there is none.
JsValue js_proxy_apply(const JsValue& proxy, const JsValue& this_val, const std::vector<JsValue>& args) {
    const std::shared_ptr<ProxyData>& state = js_proxy_data_of(proxy);
    JsValue argument_list = JsValue::make_array(args);
    // §10.5.16 step 5 builds the trap's argument list with
    // CreateArrayFromList (§7.3.18) in the realm that is running — the
    // caller's, before the trap is called in its own — but this entry is
    // a native function, so Phase 1530's call scope has already made the
    // proxy's own realm current and make_array stamped that realm's
    // %Array.prototype%. Chromium 158 answers the caller's realm for a
    // cross-realm proxy called from either side (probed); js_caller_realm
    // is that realm. The construct trap needs no stamp: its entry runs
    // before the switch. (Phase 1647.)
    if (JsIntrinsics* caller = js_caller_realm()) {
        if (caller->array_proto && argument_list.object_val)
            argument_list.object_val->prototype = caller->array_proto;
    }
    JsValue trap_result;
    if (run_trap(state, "apply", {state->target, this_val, argument_list}, trap_result) ==
        TrapOutcome::Absent) {
        return state->target.call_with_this(this_val, args);
    }
    return trap_result;
}

JsValue js_proxy_construct(const JsValue& proxy, const std::vector<JsValue>& args,
                           const JsValue* new_target) {
    const std::shared_ptr<ProxyData>& state = js_proxy_data_of(proxy);
    JsValue argument_list = JsValue::make_array(args);
    JsValue new_target_value = new_target ? *new_target : proxy;
    JsValue trap_result;
    if (run_trap(state, "construct", {state->target, argument_list, new_target_value},
                 trap_result) == TrapOutcome::Absent) {
        // §13.3.7.6's fall-through constructs the target with the **proxy** as
        // new.target: the implicit one is F itself, never the target. The
        // instance therefore takes `prototype` through the proxy's get trap,
        // and a default prototype asked of a revoked F throws from
        // GetFunctionRealm (§7.3.36 step 4.a) — test262's base-ctor-revoked
        // pair. A named new.target passes through as it was.
        const JsValue& effective = new_target ? *new_target : proxy;
        return js_construct(state->target, args, &effective);
    }
    if (!trap_result.is_object_like()) {
        js_throw_type_error("'construct' on proxy: trap returned non-object ('" +
                            show(trap_result) + "')");
    }
    return trap_result;
}

// ---------------------------------------------------------------------------
// Making one, finding one, and the built-ins
// ---------------------------------------------------------------------------

JsValue js_make_proxy(const JsValue& target, const JsValue& handler) {
    auto state = std::make_shared<ProxyData>();
    state->target = target;
    state->handler = handler;
    auto exotic = std::make_shared<ProxyExotic>(state);

    if (target.is_function()) {
        // A callable proxy is a function value: the apply and construct traps
        // answer through the entry point below, with the call's `this` and
        // new.target from the call context, and the same exotic carries the
        // property traps on the cell the value gets up front. The entry point
        // holds the state by a weak reference: a strong one, or a captured
        // proxy, would be the root that keeps every proxy alive (a capture is
        // invisible to the collector; see finding 792's rule in JsOps.cpp).
        std::weak_ptr<ProxyData> weak_state = state;
        JsValue proxy = JsValue::make_native_function([weak_state](Args args) {
            const std::shared_ptr<ProxyData> held = weak_state.lock();
            if (!held) return JsValue::make_undefined();
            const JsValue proxy_value = ProxyExotic::proxy_of(held->owner_cell);
            // The call's `this` is a copy: the reference the context hands out
            // is the context's own slot, and the forward below hands it to
            // another call_with_this, whose scope would assign the slot from
            // itself and lose the value on the way.
            const JsValue this_val = JsValue::current_this();
            if (JsValue::current_is_construct()) {
                return js_proxy_construct(proxy_value, args, JsValue::current_new_target());
            }
            return js_proxy_apply(proxy_value, this_val, args);
        });
        // The constructor-ness of a proxy is the target's, and it is asked of
        // the payload mark first: a target that `new` refuses makes a proxy
        // that `new` refuses too.
        if (!js_is_constructor(target)) proxy.mark_not_constructor();
        JsObject* cell = proxy.function_cell();
        // The cell keeps a copy of the function, the way a prototype link's
        // cell does: `proxy_of` then answers with the proxy itself, and the
        // pairing is the one the collector already takes apart (the payload
        // holds the cell, the cell holds the function).
        cell->set_function_value(proxy);
        state->owner_cell = cell;
        cell->exotic = exotic;
        cell->klass = ObjectClass::Function;
        cell->not_constructor = !js_is_constructor(target);
        // §10.5.14 ProxyCreate leaves the proxy's own [[Prototype]] null: what
        // the language inherits comes through the traps or the forwards, and
        // a null link is what keeps the `__proto__` synthesis out of the way
        // of the get trap.
        cell->prototype = nullptr;
        return proxy;
    }

    JsValue proxy = JsValue::make_object();
    proxy.object_val->prototype = nullptr;
    proxy.object_val->exotic = exotic;
    state->owner_cell = proxy.object_val.get();
    return proxy;
}

bool js_value_is_proxy(const JsValue& value) {
    if (!value.is_object_like()) return false;
    return js_proxy_data_of(value) != nullptr;
}

const std::shared_ptr<ProxyData>& js_proxy_data_of(const JsValue& value) {
    static const std::shared_ptr<ProxyData> none;
    if (!value.is_object_like()) return none;
    // Asked without a create: the question must not give a function a cell it
    // did not have (a proxy always has one, made with the proxy, so the probe
    // finds every proxy there is).
    return js_cell_proxy_data(value.property_cell());
}

const std::shared_ptr<ProxyData>& js_cell_proxy_data(JsObject* cell) {
    static const std::shared_ptr<ProxyData> none;
    if (!cell || !cell->exotic) return none;
    const ProxyExotic* proxy = dynamic_cast<const ProxyExotic*>(cell->exotic.get());
    return proxy ? proxy->state : none;
}

bool js_cell_is_proxy(JsObject* cell) { return js_cell_proxy_data(cell) != nullptr; }

JsValue js_proxy_value_of_cell(JsObject* cell) { return ProxyExotic::proxy_of(cell); }

/// §25.2.2.1 Array.isArray through a proxy: the target answers, and a target
/// that is itself a proxy is unwrapped again, however deep the wrapping goes.
/// A revoked proxy at any depth refuses, as IsArray does.
bool js_is_proxy_target_array(const std::shared_ptr<ProxyData>& state) {
    if (!state) return false;
    if (state->revoked) {
        js_throw_type_error("Cannot perform 'IsArray' on a proxy that has been revoked");
    }
    if (js_value_is_proxy(state->target)) {
        return js_is_proxy_target_array(js_proxy_data_of(state->target));
    }
    return state->target.is_array() && state->target.object_val->klass != ObjectClass::Arguments;
}

/// §7.2.2 IsArray, for the built-ins that ask it of a script value: a proxy
/// unwraps to its target (each level's revoked handler is the `null` the
/// standard reads and refuses — V8 words it `Cannot perform 'IsArray' on a
/// proxy that has been revoked`), and only a genuine array counts (an
/// arguments object keeps array storage but is not an array to this question).
bool js_is_array_argument(const JsValue& value) {
    if (js_value_is_proxy(value)) {
        const std::shared_ptr<ProxyData>& state = js_proxy_data_of(value);
        if (!state || state->revoked) {
            js_throw_type_error("Cannot perform 'IsArray' on a proxy that has been revoked");
        }
        return js_is_array_argument(state->target);
    }
    return value.is_array() && value.object_val && value.object_val->klass != ObjectClass::Arguments;
}

/// [[Get]] reached from a chain walk, where the exotic hook's one-argument
/// form would lose the receiver: the reading object, not the proxy, is what a
/// trap sees when the proxy is somewhere up its chain.
JsValue js_proxy_get_through_cell(JsObject* cell, const std::string& key, const JsValue& receiver) {
    return js_proxy_get_with_receiver(ProxyExotic::proxy_of(cell), key, receiver);
}

/// [[Set]] reached from a chain walk for the same reason: an assignment whose
/// receiver is below a proxy in the chain still runs the trap with that
/// receiver (`Object.setPrototypeOf(o, proxy); o.x = 1` runs the set trap with
/// `o`).
bool js_proxy_set_through_cell(JsObject* cell, const std::string& key, const JsValue& value,
                               const JsValue& receiver) {
    return js_proxy_set(ProxyExotic::proxy_of(cell), key, value, receiver);
}

bool js_proxy_has_working_trap(const JsValue& proxy, const char* trap_name) {
    const std::shared_ptr<ProxyData>& state = js_proxy_data_of(proxy);
    if (!state || state->revoked) return false;
    return state->handler.get_property(trap_name).is_function();
}

std::string js_proxy_trap_refusal_text(const JsValue& proxy, const char* trap_name,
                                       const std::string& shown_key) {
    (void)proxy;
    return std::string("'") + trap_name + "' on proxy: trap returned falsish for property '" +
           shown_key + "'";
}

/// ECMA-262 §26.2.2.1 Proxy(target, handler) — a constructor, and only that.
/// `Proxy.revocable` shares the argument checks.
JsValue make_proxy_from_args(Args args) {
    const JsValue& target = js_arg(args, 0);
    const JsValue& handler = js_arg(args, 1);
    if (!target.is_object_like() || !handler.is_object_like()) {
        js_throw_type_error("Cannot create proxy with a non-object as target or handler");
    }
    return js_make_proxy(target, handler);
}

void install_proxy_builtins(JsIntrinsics& realm) {
    JsValue proxy_ctor = js_make_native("Proxy", 2, [](Args args) {
        if (!JsValue::current_is_construct()) {
            js_throw_type_error("Constructor Proxy requires 'new'");
        }
        return make_proxy_from_args(args);
    });

    // §26.2.3.1 revocable: the same proxy, with a revoke that closes it. The
    // function reads the state out of the proxy it was made beside, which its
    // captured values root, so it keeps working however the values it closed
    // are held afterwards.
    js_define_method(proxy_ctor, "revocable", 2, [](Args args) {
        JsValue proxy = make_proxy_from_args(args);
        // The revocation function is a built-in: anonymous, with the built-in
        // `name`/`length` shape `js_make_native` gives, and no [[Construct]]
        // — `new revoke()` is a TypeError the mark below supplies.
        JsValue revoke = js_make_native("", 0, [](Args) {
            const std::vector<JsValue>& kept = JsValue::current_captured();
            const std::shared_ptr<ProxyData>& closed = js_proxy_data_of(kept[0]);
            closed->revoked = true;
            return JsValue::make_undefined();
        });
        revoke.mark_not_constructor();
        revoke.set_payload_captured({proxy});
        JsValue result = JsValue::make_object();
        result.set_property("proxy", proxy);
        result.set_property("revoke", revoke);
        return result;
    });

    realm.add_global("Proxy", proxy_ctor);
}

} // namespace litebird
