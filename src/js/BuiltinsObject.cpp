// Object, Function.prototype, Boolean, Symbol, Reflect, the Error family and a
// few global functions.

#include "litebird/js/JsBuiltins.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/Promise.hpp"
#include "litebird/js/DomBindings.hpp"
#include "litebird/js/JsInterpreter.hpp"
#include "litebird/js/TypedArray.hpp"
#include "litebird/js/Worker.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

namespace litebird {

namespace {


using Args = const std::vector<JsValue>&;

/// `this` for the running native. Copied, because any nested call replaces
/// the thread's call context.
JsValue self() { return JsValue::current_this(); }

JsValue require_object(const JsValue& value, const char* where) {
    if (!value.is_object_like()) js_throw_type_error(std::string(where) + " called on non-object");
    return value;
}

// `type_error_prototype` is the installing realm's %TypeError.prototype%
// when the caller is a realm's own built-in (Function.prototype.apply): the
// refusal is that realm's TypeError, whatever realm is current when it runs.
// Null keeps the current realm's, which is what the other callers (Reflect)
// have always thrown.
std::vector<JsValue> array_like_to_vector(const JsValue& value, JsObject* type_error_prototype = nullptr) {
    if (value.is_nullish()) return {};
    if (value.is_array() &&
        (!value.object_val ||
         (!value.object_val->exotic && value.object_val->klass != ObjectClass::Arguments))) {
        // CreateListFromArrayLike reads every place, holes included, as undefined.
        return value.array_snapshot();
    }
    if (!value.is_object_like()) {
        if (type_error_prototype) {
            js_throw_type_error("CreateListFromArrayLike called on non-object", type_error_prototype);
        }
        js_throw_type_error("CreateListFromArrayLike called on non-object");
    }
    std::vector<JsValue> out;
    double length = js_to_integer(js_to_number(value.get_property("length")));
    for (double i = 0; i < length; ++i) out.push_back(value.get_property(js_number_to_string(i)));
    return out;
}

JsValue make_string_array(const std::vector<std::string>& items) {
    std::vector<JsValue> values;
    values.reserve(items.size());
    for (const auto& item : items) values.push_back(JsValue::make_string(item));
    return JsValue::make_array(values);
}

bool parse_index(const std::string& key, size_t& out) {
    if (key.empty() || key.size() > 10 || (key[0] == '0' && key.size() > 1)) return false;
    size_t value = 0;
    for (char c : key) {
        if (c < '0' || c > '9') return false;
        value = value * 10 + static_cast<size_t>(c - '0');
    }
    out = value;
    return true;
}

bool parse_array_index(const std::string& name, size_t& out) {
    if (name.empty() || name.size() > 10) return false;
    if (name[0] == '0' && name.size() > 1) return false;
    size_t value = 0;
    for (char c : name) {
        if (c < '0' || c > '9') return false;
        value = value * 10 + static_cast<size_t>(c - '0');
    }
    if (value >= 4294967295u) return false;
    out = value;
    return true;
}

/// `object.own_keys()` with the cross-origin Window/Location rule applied:
/// when the object is a cross-origin WindowProxy or Location (HTML §7.2.3),
/// only its exposed keys are reported, in the spec's order — the indices,
/// then (for reflection that asks for the non-enumerable keys too) the
/// table names, the names of the child frames and "then". Same-origin or
/// anything else, the ordinary answer.
std::vector<std::string> reflected_own_keys(const JsValue& object, bool include_non_enumerable) {
    std::vector<std::string> keys;
    if (litebird::dom::cross_origin_own_keys(object, include_non_enumerable, keys)) return keys;
    // A proxy's own keys are its ownKeys trap's (or its target's), string keys
    // only here — the symbol-keyed ones belong to getOwnPropertySymbols, and
    // the engine's internal spellings of symbols are not property names. The
    // enumerable-only ask filters by the descriptors the gopd question gives,
    // and a key with no descriptor is skipped, as §7.3.23 has it.
    if (js_value_is_proxy(object)) {
        std::vector<std::string> names;
        for (const std::string& key : js_proxy_own_keys(object)) {
            JsValue symbol;
            if (js_symbol_from_key(key, symbol)) continue;
            if (!include_non_enumerable) {
                const JsValue descriptor = js_proxy_get_own_property_descriptor(object, key);
                if (descriptor.is_undefined() || !descriptor.get_property("enumerable").is_truthy()) continue;
            }
            names.push_back(key);
        }
        return names;
    }
    return object.own_keys(include_non_enumerable);
}

/// §20.1.2.10 `EnumerableOwnProperties(O, kind)`: the own *enumerable*
/// properties, descriptor by descriptor, **as each key is reached**.
///
/// This is deliberately not `reflected_own_keys(object, false)` followed by a
/// read of each key, which is what `Object.values`/`Object.entries` did. §7.3.24
/// runs `[[GetOwnProperty]]` on each key of the `[[OwnPropertyKeys]]` list one
/// at a time, and reading one of them can run a getter that changes the rest of
/// the list — delete a later key, make it non-enumerable, or shrink an array out
/// from under it. The list is a snapshot; the *answers* are not.
///
/// So a getter on `b` that does `delete this.c` must leave `c` out of
/// `Object.entries({a, get b, c})`, and one that makes `c` non-enumerable must
/// leave it out too, while a getter that makes `c` non-configurable but still
/// enumerable must leave it in (the spec tests the descriptor and then reads).
/// A key whose descriptor is gone is skipped rather than read as `undefined`,
/// which is where `[["c", null]]` came from.
///
/// The pair is the key and its value. Symbol keys are not part of the pair list
/// (§7.3.24 answers string keys only, which is why `Object.values({[s]: 2})` is
/// `[]`).
JsValue descriptor_for(const JsValue& object, const std::string& key);
std::vector<std::pair<std::string, JsValue>> enumerable_own_properties(const JsValue& object) {
    std::vector<std::pair<std::string, JsValue>> pairs;
    for (const auto& key : reflected_own_keys(object, true)) {
        // A symbol key can be in `own_keys` for a caller that asked for every
        // key; `EnumerableOwnProperties` reports strings only.
        JsValue symbol;
        if (js_symbol_from_key(key, symbol)) continue;
        // The descriptor, now, not when the list was taken.
        const JsValue descriptor = descriptor_for(object, key);
        if (descriptor.is_undefined()) continue;
        const JsValue enumerable = descriptor.get_property("enumerable");
        if (enumerable.type != JsType::Boolean || !enumerable.bool_val) continue;
        pairs.emplace_back(key, object.get_property(key));
    }
    return pairs;
}

/// The table that holds `value`'s own named properties, if it has one.
PropertyMap* own_table(const JsValue& value, bool create) {
    if (JsObject* cell = value.property_cell(create)) return &cell->properties;
    return value.loose_properties(create);
}

/// The own keys `[[OwnPropertyKeys]]` reports for `object`: the string keys in
/// `own_keys`' order (indices ascending, then creation order), and after every
/// one of them the symbols, in the order they were made.
///
/// `own_keys` answers with strings only — the same answer a property table
/// gives `Object.keys`, `for...in` and JSON — because most callers either
/// cannot see a symbol key or are the very thing that must not. The ones that
/// copy every key (`Object.assign`, spread, `Object.getOwnPropertyDescriptors`)
/// have to add the symbols themselves; this is that list.
std::vector<std::string> assign_keys(const JsValue& object, bool enumerable_only = true) {
    // A cross-origin Window or Location reports exactly its exposed keys and
    // no symbol key of its own table: the same guard `js_own_property_keys`
    // makes, here so every caller of this list inherits it.
    {
        std::vector<std::string> exposed;
        if (litebird::dom::cross_origin_own_keys(object, !enumerable_only, exposed)) return exposed;
    }
    // A proxy's keys are its [[OwnPropertyKeys]] list, in the order the
    // ownKeys trap (or the target) gave them — symbols interleaved with
    // strings exactly as listed, never gathered after the strings. The
    // enumerable-only ask consults the descriptor of each key in that
    // order, as §7.3.24 and §20.1.2.3 do key by key.
    if (js_value_is_proxy(object)) {
        std::vector<std::string> keys = js_proxy_own_keys(object);
        if (!enumerable_only) return keys;
        std::vector<std::string> enumerable_keys;
        for (const std::string& key : keys) {
            const JsValue descriptor = descriptor_for(object, key);
            if (descriptor.is_undefined()) continue;
            const JsValue enumerable = descriptor.get_property("enumerable");
            if (enumerable.type == JsType::Boolean && enumerable.bool_val) enumerable_keys.push_back(key);
        }
        return enumerable_keys;
    }
    std::vector<std::string> keys = reflected_own_keys(object, !enumerable_only);
    // The symbols come from `own_table`, the table `js_own_property_keys` and
    // `Object.getOwnPropertySymbols` take theirs from — not from
    // `property_cell` alone: a native function keeps its few properties in the
    // table beside its payload until a cell is made for it, and `own_table`
    // reads whichever of the two holds them. Before, the walk saw no symbol
    // key at all on such a function, so `Symbol.species` was missing from
    // `Reflect.ownKeys(Promise)`, `Array`, `RegExp`, `Map` and `Set`, a symbol
    // written on a native function was missing from this list and from
    // `Object.getOwnPropertyDescriptors`, and `Object.assign` copied none.
    // The table is walked rather than counted first: the count a symbol key
    // would have to be compared against is not `keys.size()`, because an
    // array's indices are elements and not table entries.
    if (PropertyMap* table = own_table(object, /*create=*/false)) {
        for (const auto& entry : *table) {
            // `Object.assign` copies only the enumerable symbols; the
            // `[[OwnPropertyKeys]]` a caller like `Reflect.ownKeys` asks for
            // reports every one of them.
            if (enumerable_only && !(entry.flags & PropertyMap::Enumerable)) continue;
            JsValue symbol;
            if (!js_symbol_from_key(entry.first, symbol)) continue;
            keys.push_back(entry.first);
        }
    }
    return keys;
}

/// True when `value` is a typed-array view (never a DataView) whose backing
/// buffer is resizable. Such a view's [[PreventExtensions]] refuses — at any
/// length, in bounds or out of it, detached or not — so the integrity-level
/// calls fail before extensibility changes (Chromium 158, measured; pinned
/// test262 `freeze/typedarray-backed-by-resizable-buffer.js`).
///
/// `buffer_view_info` reads the native viewed buffer and answers for every
/// in-bounds view. A detached or out-of-bounds view has no native info, but
/// it is still a view (`js_typed_array_name` names it), and its buffer's
/// `resizable` accessor still reports the buffer's own bit; an own `buffer`
/// property shadowing the accessor is not asked, because it is not the
/// viewed buffer.
bool typed_array_backed_by_resizable_buffer(const JsValue& value) {
    BufferViewInfo info;
    if (buffer_view_info(value, info)) return info.kind == 2 && info.resizable;
    if (!js_typed_array_name(value)) return false;
    if (!descriptor_for(value, "buffer").is_undefined()) return false;
    const JsValue buffer = value.get_property("buffer");
    if (!value_is_array_buffer(buffer)) return false;
    const JsValue resizable = buffer.get_property("resizable");
    return resizable.type == JsType::Boolean && resizable.bool_val;
}

JsValue descriptor_for(const JsValue& object, const std::string& key) {
    // A proxy's own descriptor is its getOwnPropertyDescriptor trap (or its
    // target's): nothing of the accounts below is asked of it, because it
    // holds no properties of its own for them to describe.
    if (js_value_is_proxy(object)) {
        return js_proxy_get_own_property_descriptor(object, key);
    }
    {
        // A cross-origin WindowProxy or Location describes exactly its
        // exposed keys, each configurable, and nothing else (HTML §7.2.3.5,
        // §7.2.4.5). Indices are enumerable; everything else is not.
        //
        // The shape depends on the entry: an attribute of the table is an
        // accessor descriptor whose get is a native calling-sequence function
        // that reads the property (the spec's crossOriginGet), and whose set
        // exists only when the entry has NeedsSetter (location, href);
        // a method entry is a data descriptor whose value is the
        // child's own function (the engine has no caller-realm anonymous
        // built-in to put there, the properties are otherwise as specified).
        // `then` and the indices are data descriptors.
        std::vector<std::string> exposed;
        if (litebird::dom::cross_origin_own_keys(object, /*include_non_enumerable=*/true, exposed)) {
            struct CrossOriginEntry { const char* key; bool needs_get; bool needs_set; };
            static const CrossOriginEntry kWindow[] = {
                {"window", true, false}, {"self", true, false}, {"location", true, true},
                {"close", false, false}, {"closed", true, false}, {"focus", false, false},
                {"blur", false, false}, {"frames", true, false}, {"length", true, false},
                {"top", true, false}, {"opener", true, false}, {"parent", true, false},
                {"postMessage", false, false},
            };
            static const CrossOriginEntry kLocation[] = {
                {"href", false, true}, {"replace", false, false},
            };
            const bool is_location =
                std::find(exposed.begin(), exposed.end(), "replace") != exposed.end() &&
                std::find(exposed.begin(), exposed.end(), "postMessage") == exposed.end();
            const CrossOriginEntry* table = is_location ? kLocation : kWindow;
            const size_t table_size = is_location ? sizeof(kLocation) / sizeof(kLocation[0])
                                                     : sizeof(kWindow) / sizeof(kWindow[0]);

            auto data_wrap = [&](const JsValue& value, bool enumerable) {
                JsValue d = JsValue::make_object();
                d.set_property("value", value);
                d.set_property("writable", JsValue::make_boolean(false));
                d.set_property("enumerable", JsValue::make_boolean(enumerable));
                d.set_property("configurable", JsValue::make_boolean(true));
                return d;
            };
            const bool listed =
                std::find(exposed.begin(), exposed.end(), key) != exposed.end();
            if (!listed) return JsValue::make_undefined();
            if (key == "then") return data_wrap(JsValue::make_undefined(), false);
            size_t index = 0;
            if (parse_index(key, index)) return data_wrap(object.get_property(key), true);
            for (size_t i = 0; i < table_size; ++i) {
                const CrossOriginEntry& entry = table[i];
                if (key != entry.key) continue;
                if (!entry.needs_get && !entry.needs_set) {
                    return data_wrap(object.get_property(key), false);
                }
                JsValue d = JsValue::make_object();
                JsValue get = entry.needs_get
                    ? js_make_native(("get " + key).c_str(), 0,
                                     [object, key](Args) { return object.get_property(key); })
                    : JsValue::make_undefined();
                const std::string property = key;
                JsValue set = entry.needs_set
                    ? js_make_native(("set " + key).c_str(), 1,
                                     [target = object, property](Args args) mutable -> JsValue {
                                         target.set_property(
                                             property,
                                             args.empty() ? JsValue::make_undefined() : args[0]);
                                         return JsValue::make_undefined();
                                     })
                    : JsValue::make_undefined();
                d.set_property("get", get);
                d.set_property("set", set);
                d.set_property("enumerable", JsValue::make_boolean(false));
                d.set_property("configurable", JsValue::make_boolean(true));
                return d;
            }
            return JsValue::make_undefined();
        }
    }
    // The `prototype` of a constructor function is made on first use, and
    // describing it is a use.
    if (object.type == JsType::Function && key == "prototype") (void)object.get_property(key);
    JsObject* cell = object.property_cell();
    const bool frozen = cell && cell->frozen;
    const bool sealed = cell && (cell->sealed || cell->frozen);

    auto data = [&](const JsValue& value, bool writable, bool enumerable, bool configurable) {
        JsValue d = JsValue::make_object();
        d.set_property("value", value);
        d.set_property("writable", JsValue::make_boolean(writable && !frozen));
        d.set_property("enumerable", JsValue::make_boolean(enumerable));
        d.set_property("configurable", JsValue::make_boolean(configurable && !sealed));
        return d;
    };

    size_t index = 0;
    if (object.type == JsType::String) {
        if (key == "length") return data(object.get_property("length"), false, false, false);
        if (parse_index(key, index) && index < object.string_val.length()) {
            return data(object.get_property(key), false, true, false);
        }
        return JsValue::make_undefined();
    }
    // String wrapper objects have the same own, read-only character
    // properties as the primitive's ToObject result. They are exotic rather
    // than entries in the ordinary property map, so ask the wrapped string
    // before that map just as the array path asks its elements first.
    if (cell && cell->klass == ObjectClass::String) {
        const JsValue* wrapped = js_wrapped_primitive(object);
        if (wrapped && wrapped->type == JsType::String &&
            parse_index(key, index) && index < wrapped->string_val.length()) {
            return data(object.get_property(key), false, true, false);
        }
    }
    if (cell && cell->is_array) {
        // An arguments object's own `length` is an ordinary data property, the
        // entry's value as it was written (§10.4.4.1), and a deleted one is
        // no own property at all, so the count is not described for it.
        const bool arguments_length = cell->klass == ObjectClass::Arguments;
        if (key == "length" && (!arguments_length || cell->properties.find("length") != cell->properties.end())) {
            // The count, with the attributes the descriptor gave it: a
            // `{ writable: false }` definition is in the map, and the map is
            // what has the answer (finding 253).
            // The entry's *value* is the count when the array has one: a
            // length that names places nothing was written to holds no
            // elements (Phase 288), so the elements are not the count.
            auto length_entry = cell->properties.find("length");
            if (length_entry != cell->properties.end()) {
                return data(arguments_length ? length_entry->second
                                             : JsValue::make_number(js_to_number(length_entry->second)),
                            (length_entry->flags & PropertyMap::Writable) != 0,
                            (length_entry->flags & PropertyMap::Enumerable) != 0,
                            (length_entry->flags & PropertyMap::Configurable) != 0);
            }
            return data(JsValue::make_number(static_cast<double>(cell->array_elements.size())), true, false, false);
        }
        if (parse_index(key, index)) {
            if (index < cell->array_elements.size() && !object.is_array_hole(index)) {
                JsValue described = cell->array_elements[index];
                if (cell->exotic) (void)cell->exotic->host_value(cell, key, described);
                return data(described, true, true, true);
            }
            // A hole has no descriptor unless `Object.defineProperty` made
            // one in the property map. Very sparse elements live in that map
            // too, beyond the dense vector, and must still be described as
            // own properties when [[Set]] checks a receiver.
            if (cell->properties.find(key) == cell->properties.end()) return JsValue::make_undefined();
        }
    }
    PropertyMap* table = own_table(object, false);
    if (table) {
        auto it = table->find(key);
        if (it != table->end()) {
            if (it->flags & PropertyMap::Accessor) {
                JsValue d = JsValue::make_object();
                d.set_property("get", it->second.is_function() ? it->second : JsValue::make_undefined());
                d.set_property("set", it->setter ? *it->setter : JsValue::make_undefined());
                d.set_property("enumerable", JsValue::make_boolean(it->flags & PropertyMap::Enumerable));
                d.set_property("configurable", JsValue::make_boolean((it->flags & PropertyMap::Configurable) && !sealed));
                return d;
            }
            // The entry a defined arguments place keeps holds a placeholder,
            // not the value: the value is the parameter's (see `Kept` in
            // MappedArguments::defining).
            JsValue described = it->second;
            if (cell && cell->exotic) (void)cell->exotic->host_value(cell, key, described);
            return data(described, it->flags & PropertyMap::Writable, it->flags & PropertyMap::Enumerable,
                        it->flags & PropertyMap::Configurable);
        }
    }
    if (object.is_function() && object.function_data() && (key == "name" || key == "length")) {
        return data(object.get_property(key), false, false, true);
    }
    // The global object owns the global declarations: §9.1.1.4 makes them
    // non-configurable data properties of it. They live in the global
    // environment rather than in the object's property table -- the object
    // finds them through its `lookup_fallback` -- so the descriptor is
    // derived from the binding, or `Object.getOwnPropertyDescriptor(this,
    // "Object")` would answer `undefined` for a name that
    // `hasOwnProperty(this, "Object")` reports as present. It is asked
    // before the exotic below, which claims these names through
    // `exotic->has` and then describes none of them, and would otherwise
    // answer `undefined` on the way out.
    //
    // Only a *variable* declaration is one of these. What `let`, `const` and
    // `class` declare is not a property of the global object at all, which is
    // what `is_lexical` marks (`Object.getOwnPropertyDescriptor(this, "x")`
    // is undefined after `let x`), and a non-writable global such as
    // `undefined` is the one kind the standard does make non-configurable.
    if (object.is_object_like() && object.object_val) {
        dom::Realm& realm = dom::realm_of(JsIntrinsics::get());
        if (object.object_val == realm.window.object_val) {
            if (auto scope = realm.global_scope.lock()) {
                const JsEnvironment::Binding* binding = scope->find_own(key);
                if (binding && !binding->is_lexical) {
                    // `configurable` used to be `!is_readonly`, which was
                    // right for `undefined`/`NaN`/`Infinity` and wrong for
                    // every function: §18's table says of RangeError and Math
                    // exactly what it says of Array — "configurable: true" —
                    // and it is a script's own `var` that §9.1.1.4 makes
                    // non-configurable, the opposite of what this interpreter
                    // had marked. The two attributes are separate questions,
                    // so they get separate answers (Phase 425).
                    return data(binding->value, !binding->is_readonly, !binding->is_builtin,
                                scope->is_configurable_binding(*binding));
                }
            }
        }
    }

    // A property the object computes instead of storing: the indices and
    // names of a list, of a NamedNodeMap or of an HTMLCollection. The value
    // is what reading it gives, and it is configurable as every such
    // property is.
    if (cell && cell->exotic && cell->exotic->has(cell, key)) {
        bool enumerable = true;
        bool writable = false;
        if (cell->exotic->computed_property(cell, key, enumerable, writable)) {
            const bool configurable = !typed_array_immutable_index(object, key);
            return data(object.get_property(key), writable, enumerable, configurable);
        }
        return JsValue::make_undefined();
    }
    return JsValue::make_undefined();
}

/// ECMA-262 §7.3.15 TestIntegrityLevel, which `Object.isFrozen` (§20.1.2.13)
/// and `Object.isSealed` (§20.1.2.15) are defined by. The answer is not a bit
/// the engine keeps: it is `[[IsExtensible]]` false **and** every own property
/// asked, one at a time. An object nobody froze but nobody can extend either,
/// with no properties or with non-writable non-configurable ones, is sealed and
/// frozen exactly as much as one that was passed to `freeze()`.
///
/// The two levels differ in one clause: at the frozen level a writable **data**
/// property fails it, an accessor does not (an accessor has no write of its
/// own to prevent), and a non-configurable property fails both.
bool test_integrity_level(const JsValue& object, bool frozen) {
    // `[[IsExtensible]]`, asked the same way `Object.isExtensible` asks it: an
    // object with no cell of its own has nothing to prevent. A proxy is asked
    // through its isExtensible trap, which throws when it disagrees with its
    // target.
    const bool extensible = [&] {
        if (js_value_is_proxy(object)) return js_proxy_is_extensible(object);
        const JsObject* cell = object.property_cell();
        return !cell || cell->extensible;
    }();
    if (object.is_object_like() && !extensible) {
        // Every own key, symbols included and in [[OwnPropertyKeys]] order:
        // `assign_keys(object, false)` is that list (a proxy's trap order
        // included), where `reflected_own_keys` answers strings only.
        for (const std::string& key : assign_keys(object, false)) {
            // `descriptor_for` is the same account `getOwnPropertyDescriptor`
            // gives, so a property this cannot describe is not one the level
            // can fail on.
            const JsValue descriptor = descriptor_for(object, key);
            if (descriptor.is_undefined()) continue;
            if (frozen) {
                const JsValue writable = descriptor.get_property("writable");
                // An accessor has no `writable` at all, which reads as
                // undefined and is not a failure.
                if (writable.type == JsType::Boolean && writable.bool_val) return false;
            }
            const JsValue configurable = descriptor.get_property("configurable");
            if (configurable.type == JsType::Boolean && configurable.bool_val) return false;
        }
        return true;
    }
    return false;
}


/// One field of a descriptor after ToPropertyDescriptor has read it.
struct PropertyDescriptorField {
    bool present{false};
    JsValue value;
};

struct PropertyDescriptorRecord {
    PropertyDescriptorField enumerable;
    PropertyDescriptorField configurable;
    PropertyDescriptorField value;
    PropertyDescriptorField writable;
    PropertyDescriptorField get;
    PropertyDescriptorField set;

    bool wants_accessor() const { return get.present || set.present; }
    bool wants_data() const { return value.present || writable.present; }
};

/// ECMA-262 §7.3.2 ToPropertyDescriptor. The record holds the values after
/// every user-observable read and conversion has happened, so a caller can
/// finish converting a whole descriptor list before changing its target.
PropertyDescriptorRecord to_property_descriptor(const JsValue& descriptor) {
    if (!descriptor.is_object_like()) js_throw_type_error("Property description must be an object");

    auto read = [&](const char* name) {
        PropertyDescriptorField field;
        field.present = descriptor.has_property(name);
        if (field.present) field.value = descriptor.get_property(name);
        return field;
    };
    auto read_boolean = [&](const char* name) {
        PropertyDescriptorField field = read(name);
        if (field.present) field.value = JsValue::make_boolean(field.value.is_truthy());
        return field;
    };

    PropertyDescriptorRecord result;
    // ToPropertyDescriptor's order is observable: HasProperty and Get can
    // each run script, and the three Boolean fields are converted as read.
    result.enumerable = read_boolean("enumerable");
    result.configurable = read_boolean("configurable");
    result.value = read("value");
    result.writable = read_boolean("writable");
    result.get = read("get");
    result.set = read("set");

    if (result.wants_accessor() && result.wants_data()) {
        js_throw_type_error("Invalid property descriptor. Cannot both specify accessors and a value or writable attribute");
    }
    if (result.get.present && !result.get.value.is_undefined() && !result.get.value.is_function()) {
        js_throw_type_error("Getter must be a function");
    }
    if (result.set.present && !result.set.value.is_undefined() && !result.set.value.is_function()) {
        js_throw_type_error("Setter must be a function");
    }
    return result;
}

void ensure_definition_target_is_same_origin(const JsValue& object) {
    // A cross-origin WindowProxy or Location refuses every definition with a
    // SecurityError (HTML §7.2.3.6, §7.2.4.6). CrossOriginOwnPropertyKeys
    // reporting the object as cross-origin is what tells us which case this
    // is; same-origin ones fall through to the ordinary path.
    std::vector<std::string> exposed;
    if (litebird::dom::cross_origin_own_keys(object, /*include_non_enumerable=*/true, exposed)) {
        litebird::dom::throw_dom(litebird::dom::current_realm(), "SecurityError",
                                 "Blocked a frame from defining a property on a cross-origin Window.");
    }
}

/// Array [[DefineOwnProperty]] for indices, separate from [[Set]] and from
/// Arguments' host mapping. Validate the complete current descriptor before
/// changing dense storage, holes, map entries or length (Phase 629).
bool define_array_index_descriptor(JsValue object, const std::string& key, size_t index,
                                   const PropertyDescriptorRecord& desc, bool should_throw) {
    JsObject* cell = object.object_val.get();
    auto refuse = [&](const std::string& message) {
        if (should_throw) js_throw_type_error(message);
        return false;
    };
    size_t old_length = cell->array_elements.size();
    bool length_writable = !cell->frozen;
    if (auto entry = cell->properties.find("length"); entry != cell->properties.end()) {
        old_length = std::max(old_length, static_cast<size_t>(js_to_number(entry->second)));
        if (!(entry->flags & PropertyMap::Writable)) length_writable = false;
    }
    if (index >= old_length && !length_writable) {
        // V8's word for it, measured on Node v22.22.3: an index at or past a
        // read-only `length` is a *new* element that cannot be added, so the
        // sentence is the non-extensible one and it names the index —
        // "Cannot define property 5, object is not extensible". The old text,
        // "Cannot define property past a read only length", was invented here
        // and said no engine's words (finding 1094). An index *inside* the
        // length is still definable, which is why this asks `>=`.
        return refuse("Cannot define property " + key + ", object is not extensible");
    }

    // Reads prefer a dense element to the map; sparse entries need not be
    // covered by the dense vector at all. Never Get the property here: that
    // could invoke an own or inherited getter instead of inspecting it.
    const bool dense = index < cell->array_elements.size() && !object.is_array_hole(index);
    const auto mapped = cell->properties.find(key);
    const bool exists = dense || mapped != cell->properties.end();
    PropertyMap::Entry current;
    if (dense) {
        current.second = cell->array_elements[index];
        current.flags = PropertyMap::Default;
    } else if (exists) {
        current = *mapped;
    }
    if (cell->sealed || cell->frozen) current.flags &= ~PropertyMap::Configurable;
    if (cell->frozen) current.flags &= ~PropertyMap::Writable;
    const bool accessor = exists && (current.flags & PropertyMap::Accessor);
    if (!exists && !cell->extensible) {
        return refuse("Cannot define property " + key + ", object is not extensible");
    }
    if (exists && !(current.flags & PropertyMap::Configurable)) {
        bool allowed = !(desc.configurable.present && desc.configurable.value.is_truthy());
        if (desc.enumerable.present && desc.enumerable.value.is_truthy() !=
                static_cast<bool>(current.flags & PropertyMap::Enumerable)) allowed = false;
        if (accessor) {
            if (desc.wants_data()) allowed = false;
            if (desc.get.present && !js_same_value(desc.get.value, current.second)) allowed = false;
            const JsValue setter = current.setter ? *current.setter : JsValue::make_undefined();
            if (desc.set.present && !js_same_value(desc.set.value, setter)) allowed = false;
        } else {
            if (desc.wants_accessor()) allowed = false;
            if (!(current.flags & PropertyMap::Writable)) {
                if (desc.writable.present && desc.writable.value.is_truthy()) allowed = false;
                if (desc.value.present && !js_same_value(desc.value.value, current.second)) allowed = false;
            }
        }
        if (!allowed) return refuse("Cannot redefine property: " + key);
        // A readonly SameValue request is a true no-op. In particular, do
        // not replace a NaN with another NaN carrying different payload bits.
        if (!accessor && !(current.flags & PropertyMap::Writable) && desc.value.present) return true;
    }
    if (exists && !desc.enumerable.present && !desc.configurable.present &&
        !desc.wants_accessor() && !desc.wants_data()) return true;

    const bool next_accessor = desc.wants_accessor() || (accessor && !desc.wants_data());
    uint8_t flags = exists ? static_cast<uint8_t>(current.flags &
        (PropertyMap::Enumerable | PropertyMap::Configurable)) : 0;
    auto apply = [&](const PropertyDescriptorField& field, uint8_t bit) {
        if (!field.present) return;
        if (field.value.is_truthy()) flags |= bit;
        else flags &= ~bit;
    };
    apply(desc.enumerable, PropertyMap::Enumerable);
    apply(desc.configurable, PropertyMap::Configurable);
    JsValue stored, setter;
    if (next_accessor) {
        flags |= PropertyMap::Accessor;
        stored = desc.get.present ? desc.get.value : accessor ? current.second : JsValue::make_undefined();
        setter = desc.set.present ? desc.set.value
               : accessor && current.setter ? *current.setter : JsValue::make_undefined();
    } else {
        if (exists && !accessor && (current.flags & PropertyMap::Writable)) flags |= PropertyMap::Writable;
        apply(desc.writable, PropertyMap::Writable);
        stored = desc.value.present ? desc.value.value
               : exists && !accessor ? current.second : JsValue::make_undefined();
    }
    if (flags == PropertyMap::Default) {
        // The normalized descriptor is exactly CreateDataProperty. Reuse
        // Array methods' dense/sparse storage path, never the setter path.
        if (!js_create_array_data_property(object, index, stored)) {
            return refuse("Cannot redefine property: " + key);
        }
    } else {
        // Explicit attributes and accessors belong in the map. Nearby map
        // properties must cover a dense hole: the existing assignment path
        // consults their attributes/setters there. Never materialize a huge
        // gap merely to define a sparse property.
        const size_t previous = cell->array_elements.size();
        if (index >= previous && index <= previous + (1u << 16)) {
            cell->array_elements.resize(index + 1, JsValue::make_undefined());
            for (size_t at = previous; at <= index; ++at) cell->set_array_hole_bit(at);
        }
        auto& entry = cell->properties.entry(key);
        entry.second = stored;
        entry.flags = flags;
        entry.setter = next_accessor && setter.is_function() ? std::make_shared<JsValue>(setter) : nullptr;
        if (dense) {
            object.set_array_hole(index);
            cell->array_elements[index] = JsValue::make_undefined();
        }
        cell->has_accessors = true;
    }
    // Length changes only after the definition succeeded. Preserve its
    // existing attributes, and do not truncate a sparse logical length.
    if (index >= old_length) {
        auto& length = cell->properties.entry("length");
        length.second = JsValue::make_number(static_cast<double>(index + 1));
        length.flags = PropertyMap::Writable;
    }
    return true;
}

bool define_parsed_descriptor(JsValue object, const std::string& key,
                              const PropertyDescriptorRecord& parsed, bool should_throw = true) {
    using Field = PropertyDescriptorField;
    const Field& enumerable = parsed.enumerable;
    const Field& configurable = parsed.configurable;
    const Field& value = parsed.value;
    const Field& writable = parsed.writable;
    const Field& get = parsed.get;
    const Field& set = parsed.set;
    const bool wants_accessor = parsed.wants_accessor();
    const bool wants_data = parsed.wants_data();



    // The `prototype` of a constructor function is there before anybody has
    // read it, though it is only made on first use: make it now, or this
    // would define a second, empty one in its place.
    if (object.type == JsType::Function && key == "prototype") (void)object.get_property(key);
    JsObject* cell = object.property_cell(true);
    auto refuse = [&](const std::string& message) {
        if (should_throw) js_throw_type_error(message);
        return false;
    };
    if (cell && cell->exotic) {
        bool exotic_result = false;
        if (cell->exotic->define_own_property(
                cell, key, wants_accessor, writable.present, writable.value.is_truthy(),
                enumerable.present, enumerable.value.is_truthy(),
                configurable.present, configurable.value.is_truthy(),
                value.present, value.value, exotic_result)) {
            if (!exotic_result) return refuse("Cannot define property: " + key);
            return true;
        }
    }

    size_t own_index = 0;
    if (cell && cell->is_array && cell->klass != ObjectClass::Arguments && parse_array_index(key, own_index)) {
        return define_array_index_descriptor(object, key, own_index, parsed, should_throw);
    }

    // An arguments object's `length` is an ordinary property (§10.4.4.1): a
    // definition of it is the ordinary one, which keeps the attributes it
    // does not name.
    const bool array_length = cell && cell->is_array && cell->klass != ObjectClass::Arguments && key == "length";
    bool has_requested_length = false;
    size_t requested_length = 0;

    // A String object's characters and its `length` are non-configurable,
    // non-writable virtual properties (`descriptor_for` describes them): a
    // definition is refused unless it names exactly what is already there,
    // and the characters cannot become accessors.
    if (cell && cell->klass == ObjectClass::String) {
        const JsValue* wrapped = js_wrapped_primitive(object);
        size_t char_at = 0;
        const bool is_char = wrapped && wrapped->type == JsType::String &&
                             parse_index(key, char_at) && char_at < wrapped->string_val.length();
        if (is_char || key == "length") {
            const JsValue current = object.get_property(key);
            bool allowed = !wants_accessor;
            if (configurable.present && configurable.value.is_truthy()) allowed = false;
            if (writable.present && writable.value.is_truthy()) allowed = false;
            if (enumerable.present && enumerable.value.is_truthy() != is_char) allowed = false;
            if (value.present && !js_same_value(value.value, current)) allowed = false;
            if (!allowed) return refuse("Cannot redefine property: " + key);
            return true;
        }
    }

    // Array elements are stored densely; attributes on them are not tracked.
    // An *accessor* already defined on the index is a different matter: it
    // lives in the property map, and this shortcut would leave it there and
    // write the element beside it, so redefining it as a data property would
    // be lost (`Array.prototype[0]` gets this: a setter-only accessor, then a
    // value — `[, ][0]` read `undefined`). Only take the shortcut when the
    // map has no accessor on the key.
    //
    // The same holds for a data property that was written over such an
    // accessor: it is in the map too, with attributes, and a new descriptor
    // for it is checked against them below rather than written through.
    //
    // What the map has under an index is the index's property only where the
    // place is a hole (JsValue::define_accessor makes it one). Under an
    // element or past the end it is not looked at.
    size_t index = 0;
    const bool array_index = cell && cell->is_array && parse_array_index(key, index);
    const bool in_range = array_index && index < cell->array_elements.size();
    const bool element_there = in_range && !object.is_array_hole(index);
    const bool mapped_hole = in_range && !element_there && cell->properties.find(key) != cell->properties.end();
    // The shortcut only holds while the attributes asked for are the ones a
    // stored element has anyway: writable, enumerable and configurable, and
    // for `length` not configurable. A descriptor that wants any of them
    // *off* cannot be stored in the dense representation at all — it has no
    // attribute bits — so the write goes to the property map, which is where
    // `Object.defineProperty(a, "0", { writable: false })` has to end up or
    // `push` on an array whose `length` was frozen goes on growing it
    // (finding 253). A place that is already there becomes a hole in the
    // elements so that the map's entry is what a read finds, the way
    // JsValue::define_accessor leaves it; one that is not there grows the
    // elements to cover it, for the same reason.
    // Whether the descriptor asks for the \"plain\" attributes an array's
    // dense element carries (writable/enumerable/configurable all true).
    // A missing field means \"keep the existing\" for an existing element
    // (true), but \"default to false\" for a new property (§7.3.7 step 3) —
    // `Object.defineProperty(arr,'0',{value:1})` must become non-writable.
    // `length` itself is non-configurable/false enumerable, so its plain
    // check is different: missing there means \"do not change\".
    auto plain_for_index = [&](bool exists) {
        bool w_plain = writable.present ? writable.value.is_truthy() : exists;
        bool e_plain = enumerable.present ? enumerable.value.is_truthy() : exists;
        bool c_plain = configurable.present ? configurable.value.is_truthy() : exists;
        return w_plain && e_plain && c_plain;
    };
    auto plain_for_length = [&]() {
        bool w_plain = !writable.present || writable.value.is_truthy();
        bool e_plain = !enumerable.present || !enumerable.value.is_truthy();
        bool c_plain = !configurable.present || !configurable.value.is_truthy();
        return w_plain && e_plain && c_plain;
    };
    // Provisional plain: will be refined after we know if the index exists.
    // For length the answer is just plain_for_length(); for an array index
    // it depends on whether the place already exists as dense element or in
    // the map.
    // A host object answers for its own places, and this shortcut writes the
    // elements and never asks: an arguments place that is still mapped is its
    // parameter's binding, and a descriptor on it has to go through the
    // mapping. The question is the pure one — `owns_place` has no
    // consequences, while applying a descriptor can unmap the place, and it
    // was being applied twice: once here as a question and once below.
    // ArraySetLength (§10.4.2.4). ToUint32(value) must equal a fresh
    // ToNumber(value), or a RangeError precedes the current attribute check
    // (findings 253 and 587).
    if (array_length && value.present) {
        // ArraySetLength deliberately converts the original value twice:
        // ToUint32 first, then a separate ToNumber (observable for objects).
        const uint32_t uint_length = js_to_uint32(js_to_number(value.value));
        const double asked = js_to_number(value.value);
        if (asked != static_cast<double>(uint_length)) {
            js_throw_range_error("Invalid array length");
        }
        // The length descriptor is non-configurable and non-enumerable.
        // Refuse invalid attributes before deleting any index; the required
        // length conversions above still happen first.
        if ((configurable.present && configurable.value.is_truthy()) ||
            (enumerable.present && enumerable.value.is_truthy())) {
            return refuse("Cannot redefine property: length");
        }
        // §10.4.2.4 step 3.b, which this path did not have (Phase 428): a
        // `length` that is not writable refuses every *new* value. It is not
        // the same question as "nothing can be deleted": `Object.freeze` makes
        // the length read-only, and `Object.seal` leaves it writable while
        // making every existing place non-configurable, so a sealed array may
        // grow or shrink across holes. What says "read-only" is the entry a
        // `{ writable: false }` definition wrote, or the cell `freeze` marked —
        // `seal` marks the cell but not the entry.
        bool length_writable = !cell->frozen;
        if (const auto entry = cell->properties.find("length"); entry != cell->properties.end()) {
            if (!(entry->flags & PropertyMap::Writable)) length_writable = false;
        }
        size_t length_now = cell->array_elements.size();
        if (const auto entry = cell->properties.find("length"); entry != cell->properties.end()) {
            length_now = std::max(length_now, static_cast<size_t>(js_to_number(entry->second)));
        }
        // Asking again for the value the array already has is not a new value:
        // step 3 says "if SameValue(Desc.[[Value]], oldLenDesc.[[Value]]) is
        // true, return true", which is what
        // `Object.defineProperty(frozen, "length", { value: frozen.length })` is.
        if (!length_writable && asked != static_cast<double>(length_now)) {
            return refuse("Cannot redefine property: length");
        }
        has_requested_length = true;
        requested_length = static_cast<size_t>(asked);
        // Steps 4.a-c, which the assignment path already had and this one did
        // not: shortening an array *deletes* every place at or above the new
        // length, and a place that is not configurable cannot be deleted — the
        // deletion stops there after removing the configurable places above it;
        // the length ends up just past that index, and the whole request is
        // refused with a TypeError. This is the step that answers the
        // `defineProperties` family: `Object.defineProperties(arr, { length:
        // { value: 1 } })` over a non-configurable `arr[1]`.
        //
        // The removal happens before the attribute checks below, so it is done
        // here rather than beside them: those checks refuse the descriptor and
        // return false, while this step has already had its effect on the
        // array, as §10.4.2.4 step 4 has it.
        const size_t asked_length = static_cast<size_t>(asked);
        // What the array holds now: the dense places, and any index that a
        // descriptor moved into the property map (a place that is a hole is
        // the map's only where `define_accessor` or a non-plain attribute put
        // it there).
        size_t previous = cell->array_elements.size();
        if (const auto entry = cell->properties.find("length"); entry != cell->properties.end()) {
            previous = std::max(previous, static_cast<size_t>(js_to_number(entry->second)));
        }
        bool refused = false;
        if (asked_length < previous) {
            // §10.4.2.4 step 4.c for the places that are *elements*. `seal`
            // and `freeze` mark the cell and never write an attribute onto a
            // dense place, so a sealed array's elements are not configurable
            // even though the map says nothing about them. Deletion stops at
            // the last existing index; holes above it do not stop a shrink.
            // Mapped properties are sealed too, even if their stored flags
            // still say configurable.
            if (cell->sealed) {
                const size_t keep = js_sealed_array_shrink_limit(*cell, asked_length, previous);
                if (keep > asked_length) {
                    // Deletion ran downward through the absent tail before it
                    // met the last own property. On failure the length is
                    // just after that property, and writable:false still takes
                    // effect if the caller requested it.
                    if (keep < cell->array_elements.size())
                        cell->array_elements.resize(keep, JsValue::make_undefined());
                    if (cell->array_holes) cell->array_holes->clear_from(keep);
                    bool final_writable = true;
                    if (writable.present) final_writable = writable.value.is_truthy();
                    else if (auto e = cell->properties.find("length"); e != cell->properties.end())
                        final_writable = (e->flags & PropertyMap::Writable) != 0;
                    object.define_property("length", JsValue::make_number(static_cast<double>(keep)),
                                           final_writable ? PropertyMap::Writable : 0);
                    return refuse("Cannot delete property of an array");
                }
            }
            // A place in the map at or above the new length: configurable ones
            // are deleted, and the first non-configurable one stops the sweep
            // and refuses the request.
            std::vector<std::string> lost;
            for (const auto& entry : cell->properties) {
                size_t at = 0;
                if (!parse_array_index(entry.first, at) || at < asked_length || at >= previous) continue;
                if (entry.flags & PropertyMap::Configurable) {
                    lost.push_back(entry.first);
                    continue;
                }
                refused = true;
            }
            if (refused) {
                // §10.4.2.4 step 4.c.iii: the length ends up just after the
                // last place that could not be deleted. Also delete the
                // configurable places that were before the failure.
                size_t keep = asked_length;
                for (const auto& entry : cell->properties) {
                    size_t at = 0;
                    if (!parse_array_index(entry.first, at) || at < asked_length) continue;
                    if (entry.flags & PropertyMap::Configurable) continue;
                    keep = std::max(keep, at + 1);
                }
                // Writable comes from the descriptor if present, else the
                // old length's writability (which is what the later
                // array_length block would have kept).
                bool final_writable = true;
                if (writable.present) final_writable = writable.value.is_truthy();
                else {
                    bool lw = !cell->frozen;
                    if (auto e = cell->properties.find("length"); e != cell->properties.end()) lw = (e->flags & PropertyMap::Writable) != 0;
                    final_writable = lw;
                }
                uint8_t flags = final_writable ? PropertyMap::Writable : 0;
                // Delete configurable map entries that are at or above keep
                // (those that were successfully deleted before the failure).
                for (const auto& k : lost) {
                    size_t at = 0;
                    if (parse_array_index(k, at) && at >= keep) cell->properties.erase(k);
                    else if (parse_array_index(k, at) && at < keep) {
                        // Configurable entry that is kept (below keep) was
                        // already in lost but should stay; it was only lost
                        // because asked_length < at, but keep > at.
                        // Actually lost only contains entries with at >= asked_length,
                        // so those with at < keep are kept.
                    }
                }
                // Actually remove all configurable entries that are >= keep
                // (simpler: re-collect)
                std::vector<std::string> to_delete;
                for (const auto& entry : cell->properties) {
                    size_t at = 0;
                    if (!parse_array_index(entry.first, at) || at < keep || at >= previous) continue;
                    if (entry.flags & PropertyMap::Configurable) to_delete.push_back(entry.first);
                }
                for (auto &k : to_delete) cell->properties.erase(k);
                // Shrink dense elements to keep (deleting configurable dense
                // places). Holes for deleted indices are cleared.
                if (keep < cell->array_elements.size()) {
                    cell->array_elements.resize(keep, JsValue::make_undefined());
                    if (cell->array_holes) {
                        cell->array_holes->clear_from(keep);
                    }
                } else if (cell->array_holes) {
                    cell->array_holes->clear_from(keep);
                }
                object.define_property(
                    "length", JsValue::make_number(static_cast<double>(keep)), flags);
                return refuse("Cannot delete property of an array");
            }
            for (const auto& entry : lost) cell->properties.erase(entry);
            // The dense places past the new end are gone, and so are their
            // hole bits; the map's own entries went above.
            if (asked_length < cell->array_elements.size()) {
                cell->array_elements.resize(asked_length, JsValue::make_undefined());
            }
            if (cell->array_holes) cell->array_holes->clear_from(asked_length);
        }
    }
    // `length` is an own, non-configurable data property even when no map
    // entry is needed to represent it. Do not let the dense-array shortcut
    // bypass ValidateAndApplyPropertyDescriptor: its writable bit can only
    // move true -> false, and its enumerable/configurable bits are fixed false.
    // ArraySetLength above runs first when a value was supplied, so its
    // specified partial effects on a failed shrink are preserved.
    if (array_length) {
        if (wants_accessor) return refuse("Cannot redefine property: length");
        if (configurable.present && configurable.value.is_truthy()) {
            return refuse("Cannot redefine property: length");
        }
        if (enumerable.present && enumerable.value.is_truthy()) {
            return refuse("Cannot redefine property: length");
        }

        auto length_entry = cell->properties.find("length");
        bool length_writable = !cell->frozen;
        if (length_entry != cell->properties.end() &&
            !(length_entry->flags & PropertyMap::Writable)) {
            length_writable = false;
        }
        if (writable.present && writable.value.is_truthy() && !length_writable) {
            return refuse("Cannot redefine property: length");
        }

        size_t current_length = cell->array_elements.size();
        if (length_entry != cell->properties.end()) {
            current_length = std::max(current_length,
                                      static_cast<size_t>(js_to_number(length_entry->second)));
        }
        const size_t final_length = has_requested_length ? requested_length : current_length;
        uint8_t flags = length_entry == cell->properties.end()
                      ? static_cast<uint8_t>(cell->frozen ? 0 : PropertyMap::Writable)
                      : length_entry->flags;
        flags = static_cast<uint8_t>(flags & ~(PropertyMap::Enumerable |
                                                PropertyMap::Configurable |
                                                PropertyMap::Accessor));
        if (writable.present) {
            if (writable.value.is_truthy()) flags = static_cast<uint8_t>(flags | PropertyMap::Writable);
            else flags = static_cast<uint8_t>(flags & ~PropertyMap::Writable);
        }

        // When an ordinary writable length again equals the dense element
        // count, the count itself is the value; discard the redundant entry.
        // A non-writable entry must stay, including when its value is the
        // current element count, because that is where [[Writable]] lives.
        if (final_length == cell->array_elements.size() &&
            (flags & PropertyMap::Writable) && !cell->frozen) {
            if (length_entry != cell->properties.end()) cell->properties.erase("length");
            return true;
        }
        if (length_entry == cell->properties.end()) {
            if (final_length == cell->array_elements.size() && !writable.present) return true;
            (void)cell->properties.entry("length");
            length_entry = cell->properties.find("length");
        }
        length_entry->second = JsValue::make_number(static_cast<double>(final_length));
        length_entry->flags = flags;
        return true;
    }

    // §10.4.2.4 step 4.a through an index: a definition at or past the length
    // is a write to that length, and a read-only length refuses it. Step 4.a
    // is "if index >= oldLen and oldLenDesc.[[Writable]] is false, return
    // false", so the place never exists and the length never moves.
    if (cell && cell->is_array && array_index) {
        size_t length_now = cell->array_elements.size();
        bool length_writable = !cell->frozen;
        if (const auto entry = cell->properties.find("length"); entry != cell->properties.end()) {
            length_now = std::max(length_now, static_cast<size_t>(js_to_number(entry->second)));
            if (!(entry->flags & PropertyMap::Writable)) length_writable = false;
        }
        if (index >= length_now && !length_writable) {
            // The same sentence as the other road into this rule, and V8's
            // (Node v22.22.3, finding 1094): the new element cannot be
            // added, and the index is named.
            js_throw_type_error("Cannot define property " + key + ", object is not extensible");
        }
    }
    const bool host_keeps = cell && cell->exotic && array_index && cell->exotic->owns_place(cell, key);
    // Decide if the descriptor is plain for this specific place: new array
    // indices need explicit true, existing ones treat missing as keep.
    bool plain_attributes = false;
    if (key == "length") plain_attributes = plain_for_length();
    else if (array_index) {
        bool index_exists = element_there || (cell && cell->properties.find(key) != cell->properties.end());
        plain_attributes = plain_for_index(index_exists);
    } else {
        plain_attributes = plain_for_index(false);
    }
    if (cell && cell->is_array && !host_keeps && !wants_accessor && (array_index || key == "length") &&
        !mapped_hole && plain_attributes && (!array_index || cell->extensible || element_there)) {
        if (value.present) object.set_property(key, value.value);
        return true;
    }
    // What the place holds now: an element keeps its value and its three
    // attributes when a descriptor is written over it, so they are read
    // before the place is made a hole below. For a mapped arguments place the
    // live value lives in the parameter binding rather than `array_elements`.
    JsValue element_value = element_there ? object.array_element(index) : JsValue::make_undefined();
    if (element_there && cell && cell->exotic) {
        (void)cell->exotic->host_value(cell, key, element_value);
    }
    // Validate sealed/frozen dense elements before converting the slot into a
    // hole below so a refused define does not erase the element, and allow
    // legal redefines on sealed (still writable) or frozen (SameValue) places.
    if (element_there && (cell->sealed || cell->frozen)) {
        bool allowed = !wants_accessor;
        if (configurable.present && configurable.value.is_truthy()) allowed = false;
        if (enumerable.present && !enumerable.value.is_truthy()) allowed = false;
        if (cell->frozen) {
            if (writable.present && writable.value.is_truthy()) allowed = false;
            if (value.present && !js_same_value(value.value, element_value)) allowed = false;
        }
        if (!allowed) return refuse("Cannot redefine property: " + key);
    }
    // An index whose attributes are not the plain ones, and `length` when its
    // writability was asked about: the place stays a hole (or, for `length`,
    // stays the count) and the attributes live in the property map, which is
    // where a read asks first once `has_accessors` says the map has
    // something the elements do not (finding 253).
    if (cell && cell->is_array && !wants_accessor && array_index && !mapped_hole && !plain_attributes) {
        // A place the elements already cover becomes a hole so that the map's
        // entry is what a read finds; one past the end has to be *covered*
        // first, because an index the elements do not reach is not a place the
        // map can answer for — the read never asks. Both halves are needed:
        // with only the first, `Object.defineProperty(Array.prototype, '0',
        // { writable: false })` left the value in the elements and the
        // attributes in the map, so `hasOwnProperty` said `false` while `[0]`
        // read `'p'` (finding 269).
        if (in_range && element_there) {
            object.set_array_hole(index);
        } else if (cell->extensible) {
            // A place past the end is one the array does not have yet, and
            // defining an accessor on it materialises it: the descriptor goes
            // in the map below, and the place it sits on has to exist for
            // `index in arr` to say so. For very sparse indices (more than
            // kMaxDenseGap past the end) the dense vector is not grown; the
            // length is tracked via the property map entry created below.
            const size_t previous = cell->array_elements.size();
            constexpr size_t kMaxDenseGapLocal = 1u << 16;
            if (index > previous + kMaxDenseGapLocal) {
                for (size_t i = previous; i < previous + kMaxDenseGapLocal && i < index; ++i) cell->set_array_hole_bit(i);
                // Length for sparse place goes to the map; defining it below
                // will create the entry, but we must ensure the length entry
                // will be at least index+1. The array `length` update is handled
                // via the length property write that defineProperty triggers
                // through ArraySetLength (already handled above for length, but
                // for index we need to remember length separately when past the
                // elements). The `define_property` for the index will create
                // the map entry, and the dense vector stays small.
                // Record length if no length entry exists or it is smaller.
                auto len_entry = cell->properties.find("length");
                size_t length_now = cell->array_elements.size();
                if (len_entry != cell->properties.end()) length_now = std::max(length_now, static_cast<size_t>(js_to_number(len_entry->second)));
                if (index + 1 > length_now) {
                    if (len_entry == cell->properties.end()) {
                        auto &le = cell->properties.entry("length");
                        le.second = JsValue::make_number(static_cast<double>(index + 1));
                        le.flags = PropertyMap::Writable;
                    } else {
                        len_entry->second = JsValue::make_number(static_cast<double>(index + 1));
                    }
                }
            } else {
                cell->array_elements.resize(index + 1, JsValue::make_undefined());
                for (size_t i = previous; i <= index; ++i) cell->set_array_hole_bit(i);
                // Length must grow to index+1 when defining a new index past
                // the old length (ArraySetLength step 4.e.ii). The dense size
                // is now the length, but an existing length entry with an old
                // value (e.g. after `arr.length = 3`) would still read as old.
                if (auto len_entry2 = cell->properties.find("length"); len_entry2 != cell->properties.end()) {
                    size_t len_val = static_cast<size_t>(js_to_number(len_entry2->second));
                    if (index + 1 > len_val) len_entry2->second = JsValue::make_number(static_cast<double>(index + 1));
                }
            }
        }
        cell->has_accessors = true;
    }
    // An accessor asked for on an index that is an element. The element is a
    // property that exists, though the map does not have it: writable,
    // enumerable and configurable, unless the array is sealed or frozen. So
    // it may become an accessor on an array that takes no new properties,
    // and it keeps being enumerable, as a data property that is turned into
    // an accessor keeps the two attributes they share.

    PropertyMap* table = own_table(object, true);
    if (!table) js_throw_type_error("Object.defineProperty called on non-object");
    auto existing = table->find(key);
    const bool exists = existing != table->end() && (!array_index || mapped_hole);
    if (!exists && !element_there && cell && !cell->extensible) {
        return refuse("Cannot define property " + key + ", object is not extensible");
    }
    if (exists) {
        // What a property that cannot be configured still allows (the
        // standard's ValidateAndApplyPropertyDescriptor): a descriptor that
        // changes nothing, a new value while it is writable, and writable
        // going from true to false. Compiled classes rely on the last one:
        // `Object.defineProperty(Constructor, "prototype", { writable: false })`.
        // A sealed or frozen object makes every property of it such a one.
        const bool is_accessor = existing->flags & PropertyMap::Accessor;
        const bool can_configure = (existing->flags & PropertyMap::Configurable) && !(cell && (cell->sealed || cell->frozen));
        const bool can_write = !is_accessor && (existing->flags & PropertyMap::Writable) && !(cell && cell->frozen);
        if (!can_configure) {
            bool allowed = true;
            if (configurable.present && configurable.value.is_truthy()) allowed = false;
            if (enumerable.present && enumerable.value.is_truthy() != static_cast<bool>(existing->flags & PropertyMap::Enumerable)) {
                allowed = false;
            }
            if (is_accessor) {
                const JsValue current_get = existing->second.is_function() ? existing->second : JsValue::make_undefined();
                const JsValue current_set = existing->setter && existing->setter->is_function() ? *existing->setter
                                                                                                 : JsValue::make_undefined();
                if (wants_data) allowed = false;
                if (get.present && !js_same_value(get.value, current_get)) allowed = false;
                if (set.present && !js_same_value(set.value, current_set)) allowed = false;
            } else {
                if (wants_accessor) allowed = false;
                if (!can_write) {
                    if (writable.present && writable.value.is_truthy()) allowed = false;
                    JsValue current_value = existing->second;
                    if (cell && cell->exotic) (void)cell->exotic->host_value(cell, key, current_value);
                    if (value.present && !js_same_value(value.value, current_value)) allowed = false;
                }
            }
            if (!allowed) return refuse("Cannot redefine property: " + key);
        }
    }

    uint8_t flags = exists ? existing->flags
                  : element_there ? static_cast<uint8_t>(
                        PropertyMap::Enumerable |
                        (cell->frozen ? 0 : PropertyMap::Writable) |
                        ((cell->sealed || cell->frozen) ? 0 : PropertyMap::Configurable))
                  : 0;
    auto apply = [&](const Field& field, uint8_t bit) {
        if (!field.present) return;
        if (field.value.is_truthy()) flags = static_cast<uint8_t>(flags | bit);
        else flags = static_cast<uint8_t>(flags & ~bit);
    };
    apply(enumerable, PropertyMap::Enumerable);
    apply(configurable, PropertyMap::Configurable);

    if (wants_accessor) {
        JsValue getter = get.present ? get.value : JsValue::make_undefined();
        JsValue setter = set.present ? set.value : JsValue::make_undefined();
        if (exists && (existing->flags & PropertyMap::Accessor)) {
            if (!get.present) getter = existing->second;
            if (!set.present && existing->setter) setter = *existing->setter;
        }
        object.define_accessor(key, getter, setter, flags);
        return true;
    }

    // A descriptor with nothing but `enumerable` or `configurable` leaves an
    // accessor an accessor.
    if (exists && (existing->flags & PropertyMap::Accessor) && !wants_data) {
        existing->flags = static_cast<uint8_t>((flags | PropertyMap::Accessor) & ~PropertyMap::Writable);
        return true;
    }

    apply(writable, PropertyMap::Writable);
    JsValue new_value = JsValue::make_undefined();
    if (value.present) {
        new_value = value.value;
    } else if (exists && !(existing->flags & PropertyMap::Accessor)) {
        // For a mapped arguments entry, `existing->second` is a placeholder
        // (`undefined`); read the parameter binding before writing or unmapping
        // (§10.4.4.2 step 4.a.ii).
        new_value = existing->second;
        if (cell && cell->exotic) (void)cell->exotic->host_value(cell, key, new_value);
    } else if (element_there) {
        new_value = element_value;
    }
    object.define_property(key, new_value, flags);
    return true;
}

/// Ordinary [[Set]] with a receiver distinct from the target. The tree-walker
/// setter is deliberately not reused for ordinary data descriptors: it stores
/// on the target, while §10.1.9's OrdinarySetWithOwnDescriptor writes an
/// existing data property on the receiver or calls CreateDataProperty there.
/// Custom host [[Set]] implementations that have no property descriptor keep
/// their established path; ordinary descriptors, including inherited ones,
/// use the receiver-aware steps below.
bool ordinary_set_with_receiver(const JsValue& target, const std::string& key,
                                const JsValue& value, const JsValue& receiver) {
    // Ordinary [[Set]] first looks for the target's own descriptor, then
    // delegates through its prototype chain. Do that before invoking any
    // computed-property setter: a writable typed-array index, for example,
    // describes an own data property, and with a distinct receiver it belongs
    // on that receiver rather than in the typed array's backing store.
    JsObject* receiver_cell = receiver.is_object_like() ? receiver.property_cell() : nullptr;
    JsValue holder = target;
    JsValue descriptor = JsValue::make_undefined();
    bool found_exotic_slot = false;
    for (int depth = 0; depth < kMaxPrototypeChain; ++depth) {
        if (JsObject* hcell = holder.property_cell()) {
            if (hcell->exotic && hcell->exotic->blocks_prototype(hcell, key)) {
                if (hcell == receiver_cell) {
                    switch (hcell->exotic->set(hcell, key, value)) {
                        case JsExotic::SetResult::Handled: return true;
                        case JsExotic::SetResult::Refused: return false;
                        case JsExotic::SetResult::NotHandled: break;
                    }
                } else {
                    // A proxy found in the chain runs its set trap with the
                    // receiver the call carries (the receiver is who
                    // [[Set]] hands on), and its answer is the answer here.
                    if (js_cell_is_proxy(hcell)) {
                        return js_proxy_set_through_cell(hcell, key, value, receiver);
                    }
                    if (!hcell->exotic->has(hcell, key)) return true;
                    bool enumerable = true, writable = true;
                    if (hcell->exotic->computed_property(hcell, key, enumerable, writable) && !writable) {
                        return false;
                    }
                    found_exotic_slot = true;
                    break;
                }
            }
        }
        descriptor = descriptor_for(holder, key);
        if (!descriptor.is_undefined()) break;
        JsObject* prototype = holder.prototype_object();
        if (!prototype) break;
        holder = JsValue::make_object(prototype);
    }

    if (!descriptor.is_undefined()) {
        const bool accessor = descriptor.has_own_property("get") || descriptor.has_own_property("set");
        if (accessor) {
            const JsValue setter = descriptor.get_property("set");
            if (!setter.is_function()) return false;
            setter.call_with_this(receiver, {value});
            return true;
        }
        // A data descriptor on the target (or its prototype) must be writable
        // before the receiver is inspected, even when the receiver already has
        // a property with this key.
        if (!descriptor.get_property("writable").is_truthy()) return false;
    }

    // If no ordinary descriptor answered, retain the host object's special
    // [[Set]] behavior (e.g. a Storage key). A NotHandled result falls through
    // to ordinary CreateDataProperty.
    if (descriptor.is_undefined() && !found_exotic_slot) {
        if (JsObject* cell = target.property_cell()) {
            if (cell->exotic) {
                switch (cell->exotic->set(cell, key, value)) {
                    case JsExotic::SetResult::Handled: return true;
                    case JsExotic::SetResult::Refused: return false;
                    case JsExotic::SetResult::NotHandled: break;
                }
            }
            if (cell->assign_hook && (*cell->assign_hook)(key, value)) return true;
        }
    }

    // No descriptor anywhere in the target's prototype chain behaves like a
    // default writable data descriptor. Its creation is checked against the
    // receiver's extensibility, not the target's.
    if (!receiver.is_object_like()) return false;

    JsValue receiver_object = receiver;
    // §10.1.9 step 4.b: the receiver's own descriptor decides where the write
    // lands, and it is asked *before* the receiver's exotic [[DefineOwnProperty]]
    // takes it — a proxy receiver's getOwnPropertyDescriptor trap must run
    // ahead of its defineProperty trap, in that order, per assignment.
    const JsValue receiver_descriptor = descriptor_for(receiver_object, key);
    if (!receiver_descriptor.is_undefined()) {
        if (receiver_descriptor.has_own_property("get") ||
            receiver_descriptor.has_own_property("set") ||
            !receiver_descriptor.get_property("writable").is_truthy()) {
            return false;
        }
        // This is a value-only [[DefineOwnProperty]] on a known writable own
        // data property. An exotic receiver's own define takes it; a plain
        // one writes its own slot and keeps its existing attributes.
        if (JsObject* rcell = receiver_object.property_cell()) {
            if (rcell->exotic) {
                bool exotic_result = false;
                if (rcell->exotic->define_own_property(
                        rcell, key, false, false, false, false, false, false, false,
                        true, value, exotic_result)) {
                    return exotic_result;
                }
            }
        }
        return receiver_object.set_property(key, value);
    }
    if (JsObject* rcell = receiver_object.property_cell()) {
        if (rcell->exotic) {
            bool exotic_result = false;
            // CreateDataProperty is a definition of the full data descriptor:
            // the flattened hook must say so, or the trap's rebuilt descriptor
            // would drop the writable, enumerable and configurable bits.
            if (rcell->exotic->define_own_property(
                    rcell, key, false,
                    true, true,
                    true, true,
                    true, true,
                    true, value, exotic_result)) {
                return exotic_result;
            }
        }
    }
    return receiver_object.create_data_property(key, value);
}

std::string object_tag(const JsValue& value) {
    // §20.1.3.6 Object.prototype.toString is Type(O) first and @@toStringTag
    // second, for *every* receiver — the only two that answer before the
    // lookup are null and undefined, which have no property to ask.
    //
    // This used to answer a primitive's own type before asking anything, so a
    // tag on the prototype a primitive inherits from was never reached:
    // `Boolean.prototype[Symbol.toStringTag] = 'x'` left
    // `toString.call(true)` saying "[object Boolean]". The same for Number and
    // String. A Symbol's tag is on `Symbol.prototype`, which is why deleting it
    // has to change what `toString.call(Symbol())` answers — the tag is the
    // whole of the Symbol brand, and there is no case for it below.
    //
    // A function is the same question: an async function and a generator
    // function carry their tag on their own prototype and answer
    // "AsyncFunction" and "GeneratorFunction", a plain one has none and falls
    // through to "Function".
    switch (value.type) {
        case JsType::Undefined: return "Undefined";
        case JsType::Null: return "Null";
        default: break;
    }
    // §20.1.3.6 step 4: IsArray(O) is asked before the @@toStringTag lookup,
    // and a proxy's answer is its target's (a revoked proxy throws here). The
    // order is observable: a get trap that revokes the proxy while answering
    // the tag still leaves an array proxy branded "Array", because the array
    // answer was already taken (test262 proxy-revoked-during-get-call).
    const bool is_array = [&] {
        if (js_value_is_proxy(value)) {
            const std::shared_ptr<ProxyData>& state = js_proxy_data_of(value);
            // V8 words a proxy revoked before the call with this builtin's
            // own name; a revoked target deeper down is IsArray's refusal.
            if (state->revoked) {
                js_throw_type_error("Cannot perform 'Object.prototype.toString' on a proxy that has been revoked");
            }
            return js_is_proxy_target_array(state);
        }
        return value.is_array() && value.object_val &&
               value.object_val->klass != ObjectClass::Arguments;
    }();
    {
        JsValue tag = value.get_property("@@\x01toStringTag");
        if (tag.type == JsType::String) return tag.string_val.str();
    }
    if (is_array) return "Array";
    // Only now, when nothing along the chain named a tag. The primitive
    // brands follow, and a native function that carries no tag answers
    // "Function", as it did before.
    switch (value.type) {
        case JsType::Boolean: return "Boolean";
        case JsType::Number: return "Number";
        case JsType::String: return "String";
        // No "BigInt" here: a BigInt has no builtinTag in §20.1.3.6 — its
        // brand is only BigInt.prototype's @@toStringTag, so a deleted or
        // non-string tag (86, null, a String object…) leaves both the
        // primitive and its wrapper "[object Object]" (test262
        // symbol-tag-non-str-bigint, Chromium 158 measured).
        // No "Symbol" here: §20.5.1.2 puts the brand on Symbol.prototype as
        // its @@toStringTag, so a Symbol whose tag has been deleted is an
        // Object, as it is in Node v22.22.3.
        case JsType::Function:
        case JsType::NativeFunction: return "Function";
        default: break;
    }
    if (JsObject* cell = value.object_val) {
        switch (cell->klass) {
            case ObjectClass::Array: return "Array";
            case ObjectClass::Error: return "Error";
            case ObjectClass::DOMException: return "DOMException";
            case ObjectClass::Date: return "Date";
            case ObjectClass::RegExp: return "RegExp";
            case ObjectClass::Arguments: return "Arguments";
            // The collection and Promise brands are *only* their @@toStringTag
            // (§24.1.3.6, §24.2.3.5, §25.6.5.4), not a class §20.1.3.6 knows:
            // with `delete Map.prototype[Symbol.toStringTag]` a Map is
            // "[object Object]", in Node v22.22.3 and here alike. A generator
            // is the same, its tag being on %GeneratorPrototype%.
            case ObjectClass::String: return "String";
            case ObjectClass::Number: return "Number";
            case ObjectClass::Boolean: return "Boolean";
            default: break;
        }
        if (cell->is_array) return "Array";
    }
    // A typed array's name is its @@toStringTag, the accessor on
    // %TypedArray%.prototype (§23.2.3.38), and nothing else. §20.1.3.6's
    // builtinTag for a view is "Object": a view is not on the list of
    // objects with an internal slot that names a builtinTag. So with the
    // accessor deleted, a view answers "[object Object]", which is what
    // Node v22.22.3 answers (measured in Phase 711). The engine used to ask
    // the slot here as a fallback and kept naming the view, which is wrong.
    return "Object";
}

// ---------------------------------------------------------------------------
// structuredClone
// ---------------------------------------------------------------------------
//
// The HTML structured-clone algorithm, for the types this engine has. A clone
// keeps the type of what it copies — a Map comes back a Map with its entries,
// a RegExp a RegExp with its pattern and flags — and keeps the shape of the
// graph: two references to one object are one object afterwards, and a cycle
// is a cycle.
//
// What is here and what is not is the standard's split. Functions, host
// objects, symbols, WeakMap and WeakSet are all refused with a DataCloneError
// (§2.7.7's "StructuredSerializeInternal", steps 6 and 19-21) — a Symbol most
// of all, in its own step before any object is looked at, even though it is a
// primitive: it has no representation at all. That step used to be read as a
// TypeError here, which was a misreading of the standard and not a choice
// about this engine: Node v22.22.3 answers a `DataCloneError` DOMException,
// `e.code` 25, for a symbol exactly as it does for a function.

struct CloneState {
    std::unordered_map<const void*, JsValue> seen;
    /// Reserved destination buffers. Graph edges may point at these before
    /// their storage is filled, after serialization has succeeded.
    std::unordered_map<const void*, JsValue> transferred;
    std::vector<JsValue> transfer_sources;
    /// A MessagePort the transfer list named: the endpoint moves to the
    /// clone the walk builds over the same state, exactly as a message
    /// packet's reader re-homes it (Phase 824). A listed port the value
    /// never mentions still transfers — its slot's `clone` stays empty and
    /// the detach step only neuters it, which is what Node v22.22.3 does.
    struct PortSlot {
        JsValue original;
        std::shared_ptr<MessagePortState> state;
        JsValue clone;
    };
    std::vector<PortSlot> ports;
};

// The exception the standard names: a DOMException called DataCloneError, so
// `e.name` is that rather than a message that begins with it.
[[noreturn]] void throw_data_clone(const char* what) {
    dom::throw_dom(dom::current_realm(), "DataCloneError",
                   std::string(what) + " could not be cloned.");
}

// The transfer-list refusals answer in Node v22.22.3's own words and carry no
// "could not be cloned." suffix: they name the list, not the value (finding 670).
[[noreturn]] void throw_data_clone_plain(const char* what) {
    dom::throw_dom(dom::current_realm(), "DataCloneError", what);
}

// The words for a class of object `structuredClone` refuses, so its refusal
// names the value the way `postMessage`'s does rather than saying "a host or
// exotic object" for all of them (finding 813).
const char* clone_kind_name(ObjectClass klass) {
    switch (klass) {
        case ObjectClass::Date: return "Date";
        case ObjectClass::RegExp: return "RegExp";
        case ObjectClass::Map: return "Map";
        case ObjectClass::Set: return "Set";
        case ObjectClass::WeakMap: return "WeakMap";
        case ObjectClass::WeakSet: return "WeakSet";
        case ObjectClass::Error: return "Error";
        case ObjectClass::DOMException: return "DOMException";
        case ObjectClass::Promise: return "Promise";
        case ObjectClass::Generator: return "Generator";
        case ObjectClass::Iterator: return "iterator";
        default: return "host or exotic object";
    }
}

/// EnumerableOwnProperties(array, key), without reading values. Array own
/// string properties include author names that the general enumeration path
/// hides as slot-like ("%x", "__x__", ...); clone must not drop those names.
/// Only actual symbol keys are excluded. Dense slots and sparse/map indices
/// share one numeric ordering, followed by named keys in insertion order.
std::vector<std::string> clone_array_keys(const JsValue& array) {
    const JsObject* cell = array.object_val.get();
    std::vector<std::pair<size_t, std::string>> indices;
    std::vector<std::string> named;
    for (size_t i = 0; i < cell->array_elements.size(); ++i) {
        if (!array.is_array_hole(i)) indices.emplace_back(i, std::to_string(i));
    }
    for (const auto& entry : cell->properties) {
        if (!(entry.flags & PropertyMap::Enumerable)) continue;
        JsValue symbol;
        if (js_symbol_from_key(entry.first, symbol)) continue;
        size_t index = 0;
        if (parse_array_index(entry.first, index)) {
            // A dense element is the current own descriptor in preference
            // to any stale map entry; do not emit that index twice.
            if (index < cell->array_elements.size() && !array.is_array_hole(index)) continue;
            indices.emplace_back(index, entry.first);
        } else {
            named.push_back(entry.first);
        }
    }
    std::sort(indices.begin(), indices.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<std::string> keys;
    keys.reserve(indices.size() + named.size());
    for (auto& [index, key] : indices) { (void)index; keys.push_back(std::move(key)); }
    for (auto& key : named) keys.push_back(std::move(key));
    return keys;
}

JsValue structured_clone(const JsValue& value, CloneState& state);

JsValue structured_clone(const JsValue& value, CloneState& state) {
    js_check_stack();
    // Step 6, before step 19 looks for [[Call]]: a symbol is refused on its
    // own, and the message names it the way Node's does (`Symbol(x)` when it
    // has a description, `Symbol()` when it does not).
    if (value.type == JsType::Symbol) {
        throw_data_clone(value.to_string().c_str());
    }
    if (!value.is_object_like()) return value;
    if (value.is_function()) {
        // V8's clone refusal names the function's source description, not a
        // generic kind. JsValue::to_string() preserves the parser's source
        // range for script functions without changing Function#toString.
        const std::string description = value.to_string();
        throw_data_clone(description.empty() ? "a function" : description.c_str());
    }
    if (value.dom_node_value()) throw_data_clone("a host object");
    auto it = state.seen.find(value.identity());
    if (it != state.seen.end()) return it->second;

    // A `WebAssembly.Module` is `[Serializable]` (js-api §5.1), and it is the
    // one host object with a clone: the compiled code is shared, so the clone
    // is a second script object over the same module and runs it as the
    // original does. Everything else that is host stays refused below.
    // (Phase 1658.)
    {
        JsValue module_clone;
        if (js_wasm_module_clone(value, module_clone)) {
            state.seen.emplace(value.identity(), module_clone);
            return module_clone;
        }
    }

    JsObject* cell = value.object_val;

    // Transfer-list buffers are reserved, not read or detached here. Every
    // reference, including a view's native backing buffer, shares the same
    // destination; its storage is filled only after serialization succeeds.
    if (const auto moved = state.transferred.find(value.identity()); moved != state.transferred.end()) {
        return moved->second;
    }

    // --- the keyed collections -------------------------------------------
    {
        bool entries = false;
        if (is_keyed_collection(value, entries)) {
            // An empty collection first, registered before its entries are
            // cloned, so a map that holds itself clones like anything else.
            // The entries are added to that same object: an identity the
            // graph already points at must not be swapped afterwards.
            JsValue copy = make_collection_copy(entries, {});
            state.seen.emplace(value.identity(), copy);
            std::vector<std::pair<JsValue, JsValue>> items;
            collection_entries(value, entries, items);
            for (const auto& [key, item] : items)
                add_collection_copy_entry(copy, structured_clone(key, state),
                                          structured_clone(item, state));
            return copy;
        }
    }

    // --- a regular expression --------------------------------------------
    if (cell->klass == ObjectClass::RegExp) {
        std::string source, flags;
        if (!js_regexp_source_and_flags(value, source, flags)) throw_data_clone("a RegExp");
        JsValue copy = js_regexp_create(source, flags);
        state.seen.emplace(value.identity(), copy);
        return copy;
    }

    // --- the byte-carrying types ------------------------------------------
    BufferViewInfo info;
    if (buffer_view_info(value, info)) {
        std::string bytes;
        if (!typed_array_bytes(value, bytes)) throw_data_clone("a detached ArrayBuffer");
        if (info.kind == 1) {
            // A shared buffer keeps its brand across the crossing: the clone
            // is a `SharedArrayBuffer`, not an ordinary `ArrayBuffer` (HTML
            // §2.7.7's "SharedArrayBuffer" in the serialized value).
            JsValue copy = info.shared
                ? shared_array_buffer_from_bytes(bytes, info.resizable,
                                                 info.max_byte_length)
                : array_buffer_from_bytes(bytes, info.resizable, info.max_byte_length);
            state.seen.emplace(value.identity(), copy);
            return copy;
        }
        // A view is cloned with the buffer it is a window on: `clone.buffer` is
        // the same object the source's `buffer` cloned to, which the seen map
        // is what remembers. So the view is built over the clone of the
        // buffer, at the same offset and with the same length.
        JsValue cloned_buffer = structured_clone(info.buffer, state);
        JsValue copy = (info.kind == 2)
            ? typed_array_view_over(info.element_type, cloned_buffer, info.byte_offset,
                                    info.byte_length, info.length_tracking)
            : data_view_over(cloned_buffer, info.byte_offset, info.byte_length, info.length_tracking);
        state.seen.emplace(value.identity(), copy);
        return copy;
    }

    // --- arrays ------------------------------------------------------------
    if (cell->is_array && cell->klass != ObjectClass::Arguments) {
        // Capture the logical length before any getter runs. A sparse length
        // names holes, not dense storage to allocate or values to serialize.
        size_t length = cell->array_elements.size();
        if (auto entry = cell->properties.find("length"); entry != cell->properties.end()) {
            length = std::max(length, static_cast<size_t>(js_to_number(entry->second)));
        }
        JsValue copy = JsValue::make_array();
        auto& copy_length = copy.object_val->properties.entry("length");
        copy_length.second = JsValue::make_number(static_cast<double>(length));
        copy_length.flags = PropertyMap::Writable;
        state.seen.emplace(value.identity(), copy);
        // Keys/enumerability are snapshotted, but ownership and the value are
        // read at each key's turn. A deleted own key never reads a prototype.
        const auto keys = clone_array_keys(value);
        for (const auto& key : keys) {
            if (!value.has_own_property(key)) continue;
            JsValue item = structured_clone(value.get_property(key), state);
            // Deserialization creates ordinary own data attributes: never
            // call a destination prototype setter or an author reflection API.
            if (!js_create_data_property(copy, key, item)) throw_data_clone("an array property");
        }
        return copy;
    }

    // --- a MessagePort: only the one the transfer list named ---------------
    // The endpoint does not copy — the walk builds the destination object
    // over the same state, and the detach step (after everything that can
    // fail) moves the state onto it. A port the list never named is refused
    // in the message vocabulary, which is Node's sentence at this sink too.
    if (cell->exotic) {
        if (auto port = std::dynamic_pointer_cast<MessagePortState>(cell->exotic)) {
            for (auto& slot : state.ports) {
                if (slot.state.get() != port.get()) continue;
                if (!slot.clone.is_object()) {
                    dom::Realm& realm = dom::current_realm();
                    slot.clone = realm.make("MessagePort", slot.state);
                    state.seen.emplace(value.identity(), slot.clone);
                }
                return slot.clone;
            }
            throw_data_clone_plain(
                "Object that needs transfer was found in message but not listed in transferList");
        }
    }

    // --- ordinary objects, Date, Error -------------------------------------
    JsValue copy = JsValue::make_object();
    state.seen.emplace(value.identity(), copy);
    if (cell->klass == ObjectClass::Date || cell->klass == ObjectClass::Error || cell->klass == ObjectClass::DOMException) {
        copy.object_val->prototype = cell->prototype;
        copy.object_val->klass = cell->klass;
        copy.object_val->internal = cell->internal;
    } else if (cell->klass != ObjectClass::Plain || cell->exotic || cell->internal) {
        // A Promise, a generator, an iterator, a WeakMap, a host object with
        // computed properties: no clone of them is defined, and a plain object
        // that answered one of their methods would be worse than a refusal.
        // The refusal names the value, as Node's does -- `#<WeakMap>` for a
        // weak container, `A Promise` for anything else with no words of its
        // own (finding 813, and it is the same sentence `postMessage` uses).
        // Node prints the inspection form for the objects that have one --
        // `#<WeakMap>`, `#<Promise>` -- and "A Promise" only where the words
        // are the plain kind's.
        switch (cell->klass) {
            case ObjectClass::WeakMap: throw_data_clone("#<WeakMap>");
            case ObjectClass::WeakSet: throw_data_clone("#<WeakSet>");
            case ObjectClass::WeakRef: throw_data_clone("#<WeakRef>");
            case ObjectClass::FinalizationRegistry: throw_data_clone("#<FinalizationRegistry>");
            case ObjectClass::Promise: throw_data_clone("#<Promise>");
            default: break;
        }
        throw_data_clone(("A " + std::string(clone_kind_name(cell->klass))).c_str());
    }
    for (const auto& key : reflected_own_keys(value, cell->klass == ObjectClass::Error || cell->klass == ObjectClass::DOMException)) {
        copy.set_property(key, structured_clone(value.get_property(key), state));
    }
    return copy;
}

// Web IDL converts the whole sequence before StructuredSerializeWithTransfer
// checks kind, liveness and duplicates, all of it before the value is read.
// Reserve identities without capturing bytes: getters in the value graph may
// still mutate or resize these buffers.
void reserve_transfer_buffers(const JsValue& list, CloneState& state) {
    if (list.is_undefined()) return;
    // Web IDL sequence<object> conversion, in Node v22.22.3's words: a value
    // that is not an object at all never reaches the kind checks below, and a
    // transfer that is not iterable answers the one sequence sentence.
    if (!list.is_object_like()) {
        js_throw_type_error(
            "Failed to execute 'structuredClone': transfer in Options can not be converted to sequence.");
    }
    // Web IDL sequence<object> does not IteratorClose on conversion failure;
    // js_iterate's visitor-throw close semantics are for ECMAScript consumers.
    JsValue method;
    if (!js_iterator_method(list, method)) {
        js_throw_type_error(
            "Failed to execute 'structuredClone': transfer in Options can not be converted to sequence.");
    }
    JsValue iterator = js_call(method, list, {});
    if (!iterator.is_object_like()) {
        js_throw_type_error(
            "Failed to execute 'structuredClone': transfer in Options can not be converted to sequence.");
    }
    JsValue next = iterator.get_property("next");
    while (true) {
        JsValue step = js_call(next, iterator, {});
        if (!step.is_object_like()) js_throw_type_error("transfer iterator result is not an object");
        if (step.get_property("done").is_truthy()) break;
        JsValue item = step.get_property("value");
        if (!item.is_object_like()) js_throw_type_error("Value is not an object");
        state.transfer_sources.push_back(item);
    }
    // Node v22.22.3 answers each entry kind first, liveness second and
    // duplicate third — per item, in list order — and all of it before any
    // getter in the graph runs. A MessagePort is a kind of its own now: the
    // endpoint is reserved like a buffer's bytes, to move at the detach.
    for (const JsValue& item : state.transfer_sources) {
        std::shared_ptr<MessagePortState> port;
        if (item.is_object_like() && item.object_val && item.object_val->exotic) {
            port = std::dynamic_pointer_cast<MessagePortState>(item.object_val->exotic);
        }
        if (!port) {
            // A `SharedArrayBuffer` is not a transferable: the list holds
            // `ArrayBuffer`s, and Node v22.22.3 refuses a shared one as an
            // invalid value, the same as anything else that is not a buffer.
            if (!value_is_array_buffer(item) || array_buffer_is_shared(item)) {
                throw_data_clone_plain("Found invalid value in transferList.");
            }
            if (!array_buffer_is_transferable(item)) {
                throw_data_clone_plain("Cannot transfer object of unsupported type.");
            }
            if (state.transferred.contains(item.identity())) {
                throw_data_clone_plain("Transfer list contains duplicate ArrayBuffer");
            }
            state.transferred.emplace(item.identity(), array_buffer_from_bytes({}));
            continue;
        }
        // The stale object of a moved endpoint, or a closed one: detached,
        // in the message path's words (Phase 824 probed them the same way).
        if (port->closed || !port->object.is_object() ||
            port->object.identity() != item.identity()) {
            throw_data_clone_plain("MessagePort in transfer list is already detached");
        }
        for (const auto& slot : state.ports) {
            if (slot.state.get() == port.get()) {
                throw_data_clone_plain("Transfer list contains duplicate MessagePort");
            }
        }
        state.ports.push_back(CloneState::PortSlot{item, port, JsValue()});
    }
}

void detach_transfer_buffers(CloneState& state) {
    // The list validated and the clone is whole, so nothing here can fail on a
    // live source, and a call that failed has left every source attached (Node
    // keeps them attached). A getter in the graph may have detached its own
    // source mid-clone; Node answers that a no-op and nothing else, so it is
    // skipped rather than refused.
    for (const auto& source : state.transfer_sources) {
        if (!array_buffer_is_transferable(source)) continue;
        if (!array_buffer_transfer_into(source, state.transferred.at(source.identity()))) {
            throw_data_clone_plain("Cannot transfer object of unsupported type.");
        }
    }
    // The ports move the same way, at the same moment: the state is moved
    // onto the clone the walk built — the far end keeps its peer on that
    // same state, so it follows the endpoint — and the stale original object
    // stops answering (identity check, Phase 824). A listed port the value
    // never mentioned has no clone: it is neutered alone and the channel
    // through its far end loses it, which is what Node answers.
    for (auto& slot : state.ports) {
        std::lock_guard<std::mutex> lock(slot.state->pending_mutex);
        if (slot.clone.is_object()) {
            dom::Realm& realm = dom::current_realm();
            slot.state->realm_id = realm.id;
            slot.state->agent_loop = &EventLoop::default_loop();
            slot.state->post_to_agent = post_to_current_agent();
            slot.state->object = slot.clone;
        } else {
            slot.state->object = JsValue();
        }
    }
}

// ---- Explicit Resource Management: SuppressedError, DisposableStack and
// ---- AsyncDisposableStack. The `using` and `await using` statements stand
// ---- on these built-ins (a parser slice of their own, Phase 1623's
// ---- remainder); what lands here is the part page script can already call:
// ---- a stack of (resource, hint, method) triples whose methods run
// ---- backwards, every failure chained into the next with a SuppressedError
// ---- (§3.2 of the proposal; §27's resource-management algorithms in the
// ---- 2025 edition).

struct DisposableResource {
    JsValue value;    // [[Resource]]: the receiver the method is called on (undefined for `defer` and `adopt`)
    JsValue method;   // [[DisposeMethod]]: undefined when the value asked for none
    bool async_hint{false};
    // An `adopt` entry's closure (§27.1.2 step 5): the callback and the
    // value it is called with, receiver undefined. No method is looked up
    // on the value — the closure is the method.
    bool is_adopt{false};
    JsValue adopt_value;
    JsValue adopt_callback;
};

struct DisposableStackData {
    enum class State { Pending, Disposing, Disposed };
    State state{State::Pending};
    bool is_async{false};
    std::vector<DisposableResource> resources;
    JsValue owner;    // the stack object itself, rooting the async continuation
    // The AsyncDisposeCapability, while an async disposal is running.
    JsValue promise;
    JsValue resolve;
    JsValue reject;
};

[[noreturn]] void throw_bad_stack_receiver(const JsValue& receiver, const char* name) {
    js_throw_type_error(std::string("Method ") + name + " called on incompatible receiver " +
                        js_describe_thrown(receiver));
}

std::shared_ptr<DisposableStackData> disposable_stack_data_of(const JsValue& receiver,
                                                              ObjectClass klass,
                                                              const char* name) {
    if (!receiver.object_val || receiver.object_val->klass != klass || !receiver.object_val->internal)
        throw_bad_stack_receiver(receiver, name);
    return std::static_pointer_cast<DisposableStackData>(receiver.object_val->internal);
}

/// GetDisposeMethod(value, key) with the key already chosen by the hint:
/// the property's function, or false (with `method` undefined) when the
/// property is nullish. Anything else that is not callable is a TypeError.
bool get_dispose_method(const JsValue& value, const char* key, JsValue& method) {
    JsValue found = value.get_property(key);
    if (found.is_nullish()) {
        method = JsValue::make_undefined();
        return false;
    }
    if (!found.is_function())
        js_throw_type_error("Dispose method is not a function");
    method = found;
    return true;
}

/// AddDisposableResource through CreateDisposableResource: a given method
/// (`defer`'s callback, `adopt`'s closure already applied by the caller)
/// stands as-is; a nullish value records no entry on the sync hint and a
/// method-less entry on the async one; anything else must be an object
/// with a dispose method — a missing one is a TypeError here, at
/// registration, not a silent no-op at disposal. The already-disposed
/// refusal is the callers' (adopt/use/defer/move each name it, as a
/// ReferenceError, before anything else here is asked).
void add_disposable_resource(DisposableStackData& data, const JsValue& value, bool async_hint,
                             const JsValue* given_method = nullptr) {
    DisposableResource resource;
    resource.value = value;
    resource.async_hint = async_hint;
    if (given_method) {
        resource.method = *given_method;
    } else if (value.is_nullish()) {
        if (!async_hint) return;   // sync hint: no resource is added at all
        resource.method = JsValue::make_undefined();
    } else {
        if (!value.is_object_like())
            js_throw_type_error("DisposableStack: value is not an object");
        JsValue method;
        bool found = async_hint ? get_dispose_method(value, "@@\x01asyncDispose", method)
                                : get_dispose_method(value, "@@\x01dispose", method);
        if (!found && async_hint) found = get_dispose_method(value, "@@\x01dispose", method);
        if (!found)
            js_throw_type_error("DisposableStack: value has no dispose method");
        resource.method = method;
    }
    data.resources.push_back(std::move(resource));
}

/// The disposed refusal adopt/use/defer/move share: §27 names it a
/// ReferenceError, not the TypeError the brand check throws.
[[noreturn]] void throw_stack_disposed(bool is_async) {
    js_throw_error(JsErrorKind::ReferenceError,
                   is_async ? "AsyncDisposableStack is already disposed"
                            : "DisposableStack is already disposed");
}

/// GetPrototypeFromConstructor's fallback (§10.1.13): the intrinsic named
/// `global_name` of the realm `default_proto_realm` answers — newTarget's
/// own when it has one — read off that realm's constructor, whose
/// `prototype` property no script can rewrite. `captured` (the installing
/// realm's intrinsic) is only the answer when the lookup finds nothing.
JsObject* stack_intrinsic_proto(const char* global_name, JsObject* captured) {
    if (const JsValue* ctor = JsValue::default_proto_realm()->find_global(global_name)) {
        JsValue prototype = ctor->get_property("prototype");
        if (prototype.is_object_like()) return prototype.object_val.get();
    }
    return captured;
}

/// The instance machinery handed the constructor (a derived `this`) or a
/// fresh object under the constructor's intrinsic prototype — with
/// newTarget's own `prototype` winning when it is an object, and the
/// newTarget-realm intrinsic when it is not: OrdinaryCreateFromConstructor
/// (§10.1.13), read as AggregateError below reads it.
JsValue make_stack_object(ObjectClass klass, JsObject* fallback_proto) {
    JsValue made;
    if (const JsValue* derived = JsValue::current_derived_this()) made = *derived;
    if (!made.object_val) {
        JsObject* cell = Heap::default_heap().allocate_object();
        cell->klass = klass;
        cell->prototype = fallback_proto;
        if (const JsValue* target = JsValue::current_new_target()) {
            if (target->is_object_like()) {
                JsValue prototype = target->get_property("prototype");
                if (prototype.is_object_like()) {
                    cell->prototype = prototype.object_val.get();
                } else {
                    cell->prototype = stack_intrinsic_proto(
                        klass == ObjectClass::AsyncDisposableStack ? "AsyncDisposableStack"
                                                                    : "DisposableStack",
                        fallback_proto);
                }
            }
        }
        made = JsValue::make_object(cell);
    }
    made.object_val->klass = klass;
    return made;
}

void require_new_disposable(const char* name) {
    if (JsValue::current_requires_new())
        js_throw_type_error(std::string("Constructor ") + name + " requires 'new'");
}

/// Everything the stack holds, rooted: the resources and their methods must
/// outlive the disposal that will call them, however the script drops its
/// references meanwhile.
void root_disposable_stack(const JsValue& made, const std::shared_ptr<DisposableStackData>& data) {
    std::weak_ptr<DisposableStackData> weak = data;
    made.object_val->trace_extra = [weak](Heap& heap) {
        auto live = weak.lock();
        if (!live) return;
        heap.mark_value(live->owner);
        for (const DisposableResource& resource : live->resources) {
            heap.mark_value(resource.value);
            heap.mark_value(resource.method);
            heap.mark_value(resource.adopt_value);
            heap.mark_value(resource.adopt_callback);
        }
        if (!live->promise.is_undefined()) {
            heap.mark_value(live->promise);
            heap.mark_value(live->resolve);
            heap.mark_value(live->reject);
        }
    };
}

/// One SuppressedError under `proto` (§20.5.8): `message` only when the
/// argument was not undefined, then `error`, then `suppressed`, each a
/// non-enumerable data property, on an [[ErrorData]] object like the other
/// error types' — `Error.isError` answers true for it and the inherited
/// `stack` accessor reads it.
JsValue make_suppressed_error(const JsValue& error, const JsValue& suppressed,
                              const JsValue& message, JsObject* proto) {
    JsObject* cell = Heap::default_heap().allocate_object();
    cell->klass = ObjectClass::Error;
    cell->prototype = proto;
    JsValue made = JsValue::make_object(cell);
    if (!message.is_undefined()) {
        made.define_property("message", JsValue::make_string(js_to_string(message)),
                             PropertyMap::Hidden);
    }
    made.define_property("error", error, PropertyMap::Hidden);
    made.define_property("suppressed", suppressed, PropertyMap::Hidden);
    return made;
}

/// The failure chain of both disposals: the first failure stands as-is,
/// each later one becomes the `error` of a SuppressedError whose
/// `suppressed` is everything before it — so the last failure to happen is
/// the outermost object, its `error` the first, its innermost
/// `suppressed` the last.
void accumulate_disposal_failure(JsValue& accumulated, bool& have_accumulated, JsValue failure,
                                 JsObject* suppressed_proto) {
    if (!have_accumulated) {
        accumulated = std::move(failure);
        have_accumulated = true;
    } else {
        accumulated = make_suppressed_error(std::move(failure), accumulated,
                                            JsValue::make_undefined(), suppressed_proto);
    }
}

/// DisposeResources for the synchronous stack: every method runs, in
/// reverse order, whatever the earlier ones threw; the failures chain (see
/// above) and the whole is thrown at the end, the state already disposed
/// whatever it threw.
void dispose_resources_sync(DisposableStackData& data, JsObject* suppressed_proto) {
    data.state = DisposableStackData::State::Disposing;
    JsValue accumulated;
    bool have_accumulated = false;
    while (!data.resources.empty()) {
        DisposableResource resource = std::move(data.resources.back());
        data.resources.pop_back();
        if (resource.method.is_undefined() && !resource.is_adopt) continue;
        JsValue thrown;
        const bool proceeded = js_capture_throw(
            [&] {
                if (resource.is_adopt)
                    resource.adopt_callback.call_with_this(JsValue::make_undefined(),
                                                           {resource.adopt_value});
                else
                    resource.method.call_with_this(resource.value, {});
            },
            thrown);
        if (!proceeded)
            accumulate_disposal_failure(accumulated, have_accumulated, std::move(thrown),
                                        suppressed_proto);
    }
    data.state = DisposableStackData::State::Disposed;
    if (have_accumulated) js_throw(accumulated);
}

void async_dispose_step(const std::shared_ptr<DisposableStackData>& data, JsObject* suppressed_proto,
                        JsValue accumulated, bool have_accumulated, bool needs_await,
                        bool has_awaited);

/// The end of AsyncDisposeResources: the state is disposed before the
/// capability settles, with the accumulated failure or with undefined.
void finish_async_dispose(const std::shared_ptr<DisposableStackData>& data, JsValue accumulated,
                          bool have_accumulated) {
    data->state = DisposableStackData::State::Disposed;
    JsValue resolve = data->resolve;
    JsValue reject = data->reject;
    data->promise = JsValue::make_undefined();
    data->resolve = JsValue::make_undefined();
    data->reject = JsValue::make_undefined();
    if (have_accumulated)
        reject.call_with_this(JsValue::make_undefined(), {accumulated});
    else
        resolve.call_with_this(JsValue::make_undefined(), {JsValue::make_undefined()});
}

/// AsyncDisposeResources: the same backlog as the synchronous disposal, but
/// each method's answer is awaited before the next runs; a synchronous
/// throw joins the chain at once, in this same turn, as a rejected answer
/// would join it when it settles. A nullish entry (from `use(null)` on an
/// async stack) runs no method and awaits nothing — but if nothing at all
/// was awaited, the standard performs one Await(undefined) at the end
/// (needsAwait/hasAwaited), an observable extra turn of the job queue.
void async_dispose_step(const std::shared_ptr<DisposableStackData>& data, JsObject* suppressed_proto,
                        JsValue accumulated, bool have_accumulated, bool needs_await,
                        bool has_awaited) {
    while (!data->resources.empty()) {
        DisposableResource resource = std::move(data->resources.back());
        data->resources.pop_back();
        if (resource.method.is_undefined() && !resource.is_adopt) {
            needs_await = true;
            continue;
        }
        JsValue result;
        JsValue thrown;
        const bool proceeded = js_capture_throw(
            [&] {
                result = resource.is_adopt
                             ? resource.adopt_callback.call_with_this(
                                   JsValue::make_undefined(), {resource.adopt_value})
                             : resource.method.call_with_this(resource.value, {});
            },
            thrown);
        if (!proceeded) {
            accumulate_disposal_failure(accumulated, have_accumulated, std::move(thrown),
                                        suppressed_proto);
            continue;
        }
        const JsValue* promise_ctor = JsIntrinsics::get().find_global("Promise");
        JsValue adopted = promise_ctor ? Promise::resolve_from(*promise_ctor, result)
                                       : Promise::make_resolved(result);
        std::shared_ptr<PromiseData> settled = Promise::state_of(adopted);
        if (!settled) continue;   // a promise the engine did not make: its adoption carries the outcome
        JsValue owner = data->owner;
        Promise::subscribe(settled,
                           [data, suppressed_proto, accumulated, have_accumulated](
                               bool rejected, const JsValue& value) mutable {
                               JsValue next_accumulated = accumulated;
                               bool next_have = have_accumulated;
                               if (rejected)
                                   accumulate_disposal_failure(next_accumulated, next_have, value,
                                                               suppressed_proto);
                               async_dispose_step(data, suppressed_proto, next_accumulated, next_have,
                                                  false, true);
                           },
                           js_roots({owner, adopted, accumulated}));
        return;
    }
    if (needs_await && !has_awaited) {
        JsValue tick = Promise::make_resolved(JsValue::make_undefined());
        std::shared_ptr<PromiseData> settled = Promise::state_of(tick);
        JsValue owner = data->owner;
        Promise::subscribe(settled,
                           [data, accumulated, have_accumulated](bool, const JsValue&) mutable {
                               finish_async_dispose(data, std::move(accumulated), have_accumulated);
                           },
                           js_roots({owner, tick, accumulated}));
        return;
    }
    finish_async_dispose(data, std::move(accumulated), have_accumulated);
}

/// SuppressedError, both stacks and their prototypes, installed at the end
/// of `install_error_builtins` so the error constructor is already there
/// for the `Object.getPrototypeOf(SuppressedError) === Error` link.
void install_resource_management_builtins(JsIntrinsics& realm, const JsValue& error_ctor) {
    // ---- SuppressedError (§20.5.8) -----------------------------------------
    JsObject* suppressed_proto = Heap::default_heap().allocate_object();
    suppressed_proto->prototype = realm.error_protos[0];
    JsValue suppressed_ctor = js_make_native("SuppressedError", 3, [suppressed_proto](Args args) {
        // OrdinaryCreateFromConstructor first (step 2): newTarget's
        // `prototype` when it is an object, the intrinsic otherwise — a
        // throwing getter there beats a throwing message, as the steps order.
        JsObject* proto = suppressed_proto;
        if (const JsValue* target = JsValue::current_new_target()) {
            if (target->is_object_like()) {
                JsValue prototype = target->get_property("prototype");
                if (prototype.is_object_like())
                    proto = prototype.object_val.get();
                else
                    proto = stack_intrinsic_proto("SuppressedError", suppressed_proto);
            }
        }
        return make_suppressed_error(js_arg(args, 0), js_arg(args, 1), js_arg(args, 2), proto);
    });
    suppressed_ctor.define_property("prototype", js_object_value(suppressed_proto), 0);
    js_define_hidden(suppressed_proto, "constructor", suppressed_ctor);
    js_define_hidden(suppressed_proto, "name", JsValue::make_string("SuppressedError"));
    js_define_hidden(suppressed_proto, "message", JsValue::make_string(""));
    js_set_prototype(suppressed_ctor.function_cell(), error_ctor.as_prototype());
    realm.add_global("SuppressedError", suppressed_ctor);

    // ---- DisposableStack and AsyncDisposableStack ---------------------------
    const auto install_stack = [&](const char* name, ObjectClass klass, const char* dispose_key,
                                   const char* dispose_symbol_name) {
        const bool is_async = klass == ObjectClass::AsyncDisposableStack;
        const std::string display = std::string(name) + ".prototype";
        JsObject* proto = Heap::default_heap().allocate_object();
        proto->prototype = realm.error_protos[0]->prototype;

        JsValue ctor = js_make_native(name, 0, [klass, proto, name](Args) {
            require_new_disposable(name);
            JsValue made = make_stack_object(klass, proto);
            auto data = std::make_shared<DisposableStackData>();
            data->is_async = klass == ObjectClass::AsyncDisposableStack;
            data->owner = made;
            made.object_val->internal = data;
            root_disposable_stack(made, data);
            return made;
        });
        ctor.define_property("prototype", js_object_value(proto), 0);
        js_define_hidden(proto, "constructor", ctor);

        const auto brand = [klass, display](const char* method) {
            return disposable_stack_data_of(self(), klass, (display + "." + method).c_str());
        };

        js_define_method(proto, "adopt", 2, [brand, is_async](Args args) {
            auto data = brand("adopt");
            if (data->state == DisposableStackData::State::Disposed)
                throw_stack_disposed(is_async);
            const JsValue on_dispose = js_arg(args, 1);
            if (!on_dispose.is_function())
                js_throw_type_error("DisposableStack.adopt: onDispose is not callable");
            const JsValue value = js_arg(args, 0);
            DisposableResource resource;
            resource.value = JsValue::make_undefined();
            resource.async_hint = is_async;
            resource.is_adopt = true;
            resource.adopt_value = value;
            resource.adopt_callback = on_dispose;
            data->resources.push_back(std::move(resource));
            return value;
        });

        js_define_method(proto, "defer", 1, [brand, is_async](Args args) {
            auto data = brand("defer");
            if (data->state == DisposableStackData::State::Disposed)
                throw_stack_disposed(is_async);
            const JsValue on_dispose = js_arg(args, 0);
            if (!on_dispose.is_function())
                js_throw_type_error("DisposableStack.defer: onDispose is not callable");
            add_disposable_resource(*data, JsValue::make_undefined(), is_async, &on_dispose);
            return JsValue::make_undefined();
        });

        js_define_method(proto, "use", 1, [brand, is_async](Args args) {
            auto data = brand("use");
            if (data->state == DisposableStackData::State::Disposed)
                throw_stack_disposed(is_async);
            const JsValue value = js_arg(args, 0);
            add_disposable_resource(*data, value, is_async);
            return value;
        });

        js_define_method(proto, "move", 0, [klass, proto, brand, is_async](Args) {
            auto data = brand("move");
            if (data->state == DisposableStackData::State::Disposed)
                throw_stack_disposed(is_async);
            JsObject* cell = Heap::default_heap().allocate_object();
            cell->klass = klass;
            cell->prototype = proto;
            JsValue fresh = JsValue::make_object(cell);
            auto fresh_data = std::make_shared<DisposableStackData>();
            fresh_data->is_async = data->is_async;
            fresh_data->owner = fresh;
            fresh_data->resources = std::move(data->resources);
            data->resources.clear();
            fresh.object_val->internal = fresh_data;
            root_disposable_stack(fresh, fresh_data);
            data->state = DisposableStackData::State::Disposed;
            return fresh;
        });

        // The getter js_define_getter would name "disposed"; the standard
        // names every accessor function "get <property>".
        {
            auto getter = [brand](Args) {
                auto data = brand("disposed");
                return JsValue::make_boolean(data->state == DisposableStackData::State::Disposed);
            };
            JsValue getter_fn = js_make_method("get disposed", 0, getter);
            auto& entry = proto->properties.entry("disposed");
            entry.second = std::move(getter_fn);
            entry.setter.reset();
            entry.flags = PropertyMap::Configurable | PropertyMap::Accessor;
            proto->has_accessors = true;
        }

        if (!is_async) {
            // One function object under both names (§27.1: the initial
            // value of @@dispose is the initial value of dispose).
            JsValue dispose_fn = js_make_method("dispose", 0, [suppressed_proto](Args) {
                auto data = disposable_stack_data_of(self(), ObjectClass::DisposableStack,
                                                     "DisposableStack.prototype.dispose");
                if (data->state == DisposableStackData::State::Disposed)
                    return JsValue::make_undefined();
                if (data->state == DisposableStackData::State::Disposing)
                    js_throw_type_error("DisposableStack is already disposing");
                dispose_resources_sync(*data, suppressed_proto);
                return JsValue::make_undefined();
            });
            js_define_hidden(proto, "dispose", dispose_fn);
            js_define_hidden(proto, dispose_key, dispose_fn);
        } else {
            JsValue dispose_async_fn = js_make_method("disposeAsync", 0, [suppressed_proto](Args) {
                // An async method: the brand refusal rejects the promise it
                // returns rather than throwing (§27.2 step 2-3), and the
                // state is disposed before the first resource runs (step 5),
                // so a second call answers a fresh resolved promise.
                std::shared_ptr<DisposableStackData> data;
                JsValue thrown;
                const bool proceeded = js_capture_throw(
                    [&] {
                        data = disposable_stack_data_of(
                            self(), ObjectClass::AsyncDisposableStack,
                            "AsyncDisposableStack.prototype.disposeAsync");
                    },
                    thrown);
                if (!proceeded) return Promise::make_rejected(thrown);
                if (data->state == DisposableStackData::State::Disposed)
                    return Promise::make_resolved(JsValue::make_undefined());
                data->state = DisposableStackData::State::Disposed;
                const JsValue* promise_ctor = JsIntrinsics::get().find_global("Promise");
                PromiseCapability capability = Promise::new_capability(*promise_ctor);
                data->promise = capability.promise;
                data->resolve = capability.resolve;
                data->reject = capability.reject;
                async_dispose_step(data, suppressed_proto, JsValue::make_undefined(), false, false,
                                   false);
                return capability.promise;
            });
            js_define_hidden(proto, "disposeAsync", dispose_async_fn);
            js_define_hidden(proto, dispose_key, dispose_async_fn);
        }

        auto& tag = proto->properties.entry("@@\x01toStringTag");
        tag.second = JsValue::make_string(name);
        tag.flags = PropertyMap::Configurable;

        realm.add_global(name, ctor);
    };

    install_stack("DisposableStack", ObjectClass::DisposableStack, "@@\x01dispose", "[Symbol.dispose]");
    install_stack("AsyncDisposableStack", ObjectClass::AsyncDisposableStack, "@@\x01asyncDispose",
                  "[Symbol.asyncDispose]");
}

const char* kErrorNames[7] = {"Error", "TypeError", "RangeError", "SyntaxError",
                              "ReferenceError", "EvalError", "URIError"};

} // namespace

/// The descriptor answer and key list the Proxy trap algorithms ask the target
/// through (BuiltinsProxy.cpp): the file-local answers above, under external
/// names because the anonymous namespace keeps those in.
JsValue js_target_descriptor(const JsValue& object, const std::string& key) {
    return descriptor_for(object, key);
}

std::vector<std::string> js_own_keys_for_forward(const JsValue& object, bool enumerable_only) {
    return assign_keys(object, enumerable_only);
}

/// Ordinary [[Set]] with a receiver, for the Proxy set forward: the receiver
/// steps (the gopd consult before the define) are this function's, and the
/// tree-walk in JsValue.cpp does not ask them.
bool js_ordinary_set_with_receiver(const JsValue& target, const std::string& key,
                                   const JsValue& value, const JsValue& receiver) {
    return ordinary_set_with_receiver(target, key, value, receiver);
}

// ---------------------------------------------------------------------------
// The two own-property questions a built-in in another file asks
// ---------------------------------------------------------------------------

std::vector<std::string> js_own_property_keys(const JsValue& object) {
    std::vector<std::string> keys;
    if (dom::cross_origin_own_keys(object, /*include_non_enumerable=*/true, keys)) return keys;
    // `assign_keys(object, false)` is the full list: the string keys in
    // `own_keys` order, then the symbols of the object's own table, or a
    // proxy's [[OwnPropertyKeys]] in the trap's order with its symbols
    // among them.
    return assign_keys(object, /*enumerable_only=*/false);
}

bool js_own_property_is_enumerable(const JsValue& object, const std::string& key) {
    // `descriptor_for` is the account `Object.getOwnPropertyDescriptor` gives,
    // so every kind of object this engine has — array, string wrapper,
    // arguments, typed array, host collection — is described as it is there.
    const JsValue descriptor = descriptor_for(object, key);
    if (descriptor.is_undefined()) return false;
    const JsValue enumerable = descriptor.get_property("enumerable");
    return enumerable.type == JsType::Boolean && enumerable.bool_val;
}

// ---------------------------------------------------------------------------
// Object, Function.prototype, Boolean, Symbol, Reflect
// ---------------------------------------------------------------------------

bool define_from_descriptor(JsValue object, const std::string& key, const JsValue& descriptor,
                            bool should_throw = true) {
    ensure_definition_target_is_same_origin(object);
    // A proxy answers for its own definitions: the defineProperty trap (or the
    // target's, worded as it words itself) with the invariants against the
    // target. The ordinary path below would check the engine's own integrity
    // bits, which no proxy cell carries.
    if (js_value_is_proxy(object)) {
        return js_proxy_define_descriptor(object, key, descriptor, should_throw);
    }
    PropertyDescriptorRecord parsed = to_property_descriptor(descriptor);
    return define_parsed_descriptor(object, key, parsed, should_throw);
}

bool js_create_data_property(JsValue object, const std::string& key, const JsValue& value) {
    ensure_definition_target_is_same_origin(object);
    size_t index = 0;
    if (object.is_array() && object.object_val->klass != ObjectClass::Arguments && parse_array_index(key, index)) {
        // Reuse Array methods' own-index definition path, not the legacy
        // descriptor shortcut that implements plain indices through Set.
        return js_create_array_data_property(object, index, value);
    }
    // This is an internal descriptor record, not a JavaScript descriptor
    // object whose missing fields could read author-defined getters.
    PropertyDescriptorRecord parsed;
    parsed.value = {true, value};
    parsed.writable = parsed.enumerable = parsed.configurable = {true, JsValue::make_boolean(true)};
    return define_parsed_descriptor(object, key, parsed, /*should_throw=*/false);
}

void js_create_data_property_or_throw(JsValue object, const std::string& key, const JsValue& value) {
    ensure_definition_target_is_same_origin(object);
    size_t index = 0;
    if (object.is_array() && object.object_val->klass != ObjectClass::Arguments && parse_array_index(key, index)) {
        if (!js_create_array_data_property(object, index, value)) {
            js_throw_type_error("Cannot create property '" + key + "'");
        }
        return;
    }
    // Throw on: the refusal speaks in its own words. A proxy answers through
    // define_from_descriptor with the flag carried — the falsish sentence is
    // the trap's own (`'defineProperty' on proxy: trap returned falsish for
    // property '0'`, measured against Node v22.22.3) — so the descriptor is
    // built in the shape the proxy path reads, before the ordinary record.
    if (js_value_is_proxy(object)) {
        JsValue descriptor = JsValue::make_object();
        descriptor.define_property("value", value, PropertyMap::Default);
        descriptor.define_property("writable", JsValue::make_boolean(true), PropertyMap::Default);
        descriptor.define_property("enumerable", JsValue::make_boolean(true), PropertyMap::Default);
        descriptor.define_property("configurable", JsValue::make_boolean(true), PropertyMap::Default);
        (void)define_from_descriptor(object, key, descriptor, /*should_throw=*/true);
        return;
    }
    // This is an internal descriptor record, not a JavaScript descriptor
    // object whose missing fields could read author-defined getters.
    PropertyDescriptorRecord parsed;
    parsed.value = {true, value};
    parsed.writable = parsed.enumerable = parsed.configurable = {true, JsValue::make_boolean(true)};
    define_parsed_descriptor(object, key, parsed, /*should_throw=*/true);
}

void install_object_builtins(JsIntrinsics& realm) {
    // ---- Object.prototype -------------------------------------------------
    JsObject* op = realm.object_proto;

    // `__proto__` is Annex B.2.2.1: an accessor on `Object.prototype` whose
    // getter answers the receiver's [[Prototype]] and whose setter changes it.
    //
    // It used to be nowhere. `JsValue::get_property` synthesised the name for
    // every object before consulting a property table, and the assignment path
    // did the same (`JsValue.cpp`, `sets_prototype`), so `({}).__proto__` and
    // `o.__proto__ = p` worked while every reflection API said the property did
    // not exist: no descriptor, `hasOwnProperty` false, `in` false, and
    // `Object.getOwnPropertyNames(Object.prototype)` without it. Twenty test262
    // cases read it through one of those, and `propertyHelper.js` reads the
    // descriptor first, so the failure named neither the property nor the
    // defect.
    //
    // The pair below spells out the same two behaviours the synthesis had, so
    // that with the property installed nothing about the *behaviour* changes:
    // only that the property can now be found, described, shadowed and
    // replaced, which is what having a property means. The synthesis stays in
    // `JsValue` as the answer for a receiver that has no such own accessor --
    // an object whose prototype is not `Object.prototype` still reaches it
    // through the chain, which is where the standard puts it.
    JsValue proto_getter = js_make_native("get __proto__", 0, [](Args) {
        const JsValue receiver = self();
        // Annex B.2.2.1.1 step 1: `RequireObjectCoercible(this value)`.
        if (receiver.is_undefined() || receiver.type == JsType::Null) {
            js_throw_type_error("Object.prototype.__proto__ getter called on null or undefined");
        }
        if (receiver.is_object_like() || receiver.is_function()) {
            JsObject* proto = receiver.prototype_object();
            return proto ? JsValue::make_object(proto) : JsValue::make_null();
        }
        return JsValue::make_undefined();
    });
    JsValue proto_setter = js_make_native("set __proto__", 1, [](Args args) {
        const JsValue receiver = self();
        const JsValue value = js_arg(args, 0);
        // Annex B.2.2.1.2 step 1: `RequireObjectCoercible(this value)`. A plain
        // `return` here would answer undefined where the standard throws, and
        // `set.call(undefined)` is a case test262 asks about by name.
        if (receiver.is_undefined() || receiver.type == JsType::Null) {
            js_throw_type_error("Object.prototype.__proto__ setter called on null or undefined");
        }
        // Step 3: anything but an object or null is ignored, and the prototype
        // does not move.
        if (!receiver.is_object_like() && !receiver.is_function()) return JsValue::make_undefined();
        if (!value.is_object_like() && value.type != JsType::Null) return JsValue::make_undefined();
        // js_set_prototype is the one place the engine changes [[Prototype]],
        // and it is what the synthesis in `JsValue::set_property` calls. Going
        // through it rather than assigning the property keeps this from
        // re-entering the setter it is the body of.
        JsObject* cell = receiver.property_cell(true);
        if (!cell) cell = receiver.function_cell();
        if (!cell) return JsValue::make_undefined();
        JsObject* target = value.type == JsType::Null ? nullptr : value.as_prototype();
        if (!js_set_prototype(cell, target)) {
            js_throw_error(JsErrorKind::TypeError,
                           cell->extensible ? "Cyclic __proto__ value" : "Object is not extensible");
        }
        return JsValue::make_undefined();
    });
    // A getter and a setter have [[Call]] and not [[Construct]].
    proto_getter.function_cell()->not_constructor = true;
    proto_setter.function_cell()->not_constructor = true;
    JsValue::make_object(op).define_accessor("__proto__", proto_getter, proto_setter,
                                             PropertyMap::Configurable);

    // Annex B.3.3's legacy accessor methods use ordinary property descriptors.
    // Keep the setter when a getter is added to an existing accessor (and
    // vice versa) by routing the update through the same validation path as
    // Object.defineProperty.
    auto define_legacy_accessor = [](Args args, bool is_getter) {
        JsValue object = js_to_object(self());
        const JsValue accessor = js_arg(args, 1);
        if (!accessor.is_function()) {
            js_throw_type_error(is_getter ? "Getter must be a function" : "Setter must be a function");
        }
        const std::string key = js_to_property_key(js_arg(args, 0));
        JsValue descriptor = JsValue::make_object();
        descriptor.set_property(is_getter ? "get" : "set", accessor);
        descriptor.set_property("enumerable", JsValue::make_boolean(true));
        descriptor.set_property("configurable", JsValue::make_boolean(true));
        define_from_descriptor(object, key, descriptor);
        return JsValue::make_undefined();
    };
    auto lookup_legacy_accessor = [](Args args, bool is_getter) {
        JsValue current = js_to_object(self());
        const std::string key = js_to_property_key(js_arg(args, 0));
        for (int depth = 0; current.is_object_like() && depth < kMaxPrototypeChain; ++depth) {
            const JsValue descriptor = descriptor_for(current, key);
            if (!descriptor.is_undefined()) {
                return descriptor.get_property(is_getter ? "get" : "set");
            }
            // HTML's cross-origin Window/Location exotic objects report a
            // null prototype; do not walk the engine's internal prototype
            // past the keys their cross-origin descriptor exposed.
            std::vector<std::string> exposed;
            if (litebird::dom::cross_origin_own_keys(current, true, exposed)) break;
            JsObject* prototype = current.prototype_object();
            if (!prototype) break;
            current = JsValue::make_object(prototype);
        }
        return JsValue::make_undefined();
    };

    js_define_method(op, "__defineGetter__", 2, [define_legacy_accessor](Args args) {
        return define_legacy_accessor(args, true);
    });
    js_define_method(op, "__defineSetter__", 2, [define_legacy_accessor](Args args) {
        return define_legacy_accessor(args, false);
    });
    js_define_method(op, "__lookupGetter__", 1, [lookup_legacy_accessor](Args args) {
        return lookup_legacy_accessor(args, true);
    });
    js_define_method(op, "__lookupSetter__", 1, [lookup_legacy_accessor](Args args) {
        return lookup_legacy_accessor(args, false);
    });

    // §20.1.3.2, §20.1.3.4, §20.1.3.3 and §20.1.3.1 all begin with
    // "let O be ? ToObject(this value)", and `ToObject` of `null` or `undefined`
    // is a TypeError. Without this the four answered a confident `false` for
    // them instead — `Object.prototype.hasOwnProperty.call(null, "foo")` said
    // `null` is an object that has no such property, which is a claim about the
    // receiver and not a refusal of one. `Object.prototype.toLocaleString`
    // below, and `Object.keys(null)` and `Reflect.has(null, …)`, already
    // refused; only these four did not (finding 445).
    //
    // `toString` is deliberately *not* here: §20.1.3.6 uses `ThisObject`, which
    // answers `[object Null]` and `[object Undefined]` for those two receivers,
    // which is what this engine already does.
    //
    // The receiver is wrapped rather than replaced. `hasOwnProperty.call("ab", 1)`
    // is `true` because a String object owns its characters, and
    // `valueOf.call(1)` is a Number object and not the primitive `1`.
    auto as_object = [](const char* method) -> JsValue {
        JsValue me = self();
        if (me.is_nullish()) {
            js_throw_type_error(std::string("Object.prototype.") + method +
                                " called on null or undefined");
        }
        return js_to_object(me);
    };
    js_define_method(op, "hasOwnProperty", 1, [as_object](Args args) {
        std::string key = js_to_property_key(js_arg(args, 0));
        JsValue target = as_object("hasOwnProperty");
        return JsValue::make_boolean(target.has_own_property(key));
    });
    js_define_method(op, "isPrototypeOf", 1, [as_object](Args args) {
        const JsValue& candidate = js_arg(args, 0);
        if (!candidate.is_object_like()) return JsValue::make_boolean(false);
        JsValue me = as_object("isPrototypeOf");
        // `Base.isPrototypeOf(Derived)`: a function is in a chain as its cell.
        const JsObject* mine = me.property_cell();
        if (!mine) return JsValue::make_boolean(false);
        int guard = 0;
        for (JsObject* obj = candidate.prototype_object(); obj && guard < kMaxPrototypeChain; obj = obj->prototype, ++guard) {
            if (obj == mine) return JsValue::make_boolean(true);
        }
        return JsValue::make_boolean(false);
    });
    js_define_method(op, "propertyIsEnumerable", 1, [as_object](Args args) {
        JsValue me = as_object("propertyIsEnumerable");
        std::string key = js_to_property_key(js_arg(args, 0));
        JsValue d = descriptor_for(me, key);
        return JsValue::make_boolean(d.is_object_like() && d.get_property("enumerable").is_truthy());
    });
    js_define_method(op, "toString", 0, [](Args) {
        return JsValue::make_string("[object " + object_tag(self()) + "]");
    });
    // §20.1.3.5: `Invoke(this, "toString")` — the method is looked up on the
    // receiver and called, so a `toString` an element's own prototype has is
    // the one asked, and `Boolean.prototype.toString = function () { return
    // typeof this; }` is visible through it. This was `js_to_string(self())`,
    // which for every object is "[object Object]" and asks nothing: test262's
    // `Array.prototype.toLocaleString/primitive_this_value` reached the
    // element's `toLocaleString` here and got that text (finding 196).
    js_define_method(op, "toLocaleString", 0, [](Args) {
        JsValue me = self();
        if (me.is_nullish()) {
            js_throw_type_error("Object.prototype.toLocaleString called on null or undefined");
        }
        JsValue to_string = me.get_property("toString");
        if (!to_string.is_function()) {
            js_throw_type_error("Object.prototype.toLocaleString: toString is not a function");
        }
        return to_string.call_with_this(me, {});
    });
    // §20.1.3.7: "return ? ToObject(this value)". The wrapper is the answer, not
    // the primitive that went in: `valueOf.call(1)` is a Number object whose
    // `typeof` is `"object"`, and only a `null` or `undefined` receiver throws.
    js_define_method(op, "valueOf", 0, [as_object](Args) {
        return as_object("valueOf");
    });

    // ---- Object -----------------------------------------------------------
    JsValue object_ctor = js_make_native("Object", 1, [](Args args) {
        // §20.1.1.1 step 1: `If NewTarget is neither undefined nor the active
        // function, return ? OrdinaryCreateFromConstructor(NewTarget,
        // "%ObjectPrototype%").` The argument is then not looked at at all, so
        // `class O extends Object {}; new O({a: 1}).a` is `undefined` — a
        // subclass's constructor is the active function, NewTarget is the
        // subclass, and `Object` is not being asked for a wrapper. A plain
        // `Object({})` and `new Object({})` keep NewTarget === this function
        // and do look at it, which is what step 2 does.
        //
        // `current_new_target()` is null in both of those, because it answers
        // only when `new` named a function other than the native; the
        // `current_is_construct()` half separates `Object(x)` called as a
        // function (no object is being made, step 2 answers `x` itself) from
        // `new Object(x)` (an object is being made and takes `x`'s own
        // properties).
        if (const JsValue* target = JsValue::current_new_target()) {
            (void)target;   // the prototype was already fixed by the caller
            // §10.1.14's default until then: %Object.prototype% of the realm
            // the newTarget names, not the current realm's.
            JsValue made = JsValue::make_object();
            made.object_val->prototype = JsValue::default_proto_realm()->object_proto;
            return made;
        }
        if (JsValue::current_is_construct()) {
            // OrdinaryCreateFromConstructor with this constructor as NewTarget:
            // the prototype is already the caller's, so the object is the one
            // `new` made, empty, and the argument is not looked at.
            if (const JsValue* made = JsValue::current_derived_this()) return *made;
        }
        const JsValue& value = js_arg(args, 0);
        if (value.is_nullish()) return JsValue::make_object();
        return js_to_object(value);     // Object("a") is a String object
    });
    object_ctor.define_property("prototype", js_object_value(op), 0);
    js_define_hidden(op, "constructor", object_ctor);

    js_define_method(object_ctor, "keys", 1, [](Args args) {
        if (js_arg(args, 0).is_nullish()) js_throw_type_error("Cannot convert undefined or null to object");
        return make_string_array(reflected_own_keys(js_arg(args, 0), false));
    });
    js_define_method(object_ctor, "values", 1, [](Args args) {
        const JsValue& object = js_arg(args, 0);
        if (object.is_nullish()) js_throw_type_error("Cannot convert undefined or null to object");
        std::vector<JsValue> values;
        for (const auto& item : enumerable_own_properties(object)) values.push_back(item.second);
        return JsValue::make_array(values);
    });
    js_define_method(object_ctor, "entries", 1, [](Args args) {
        const JsValue& object = js_arg(args, 0);
        if (object.is_nullish()) js_throw_type_error("Cannot convert undefined or null to object");
        std::vector<JsValue> entries;
        for (const auto& item : enumerable_own_properties(object)) {
            entries.push_back(JsValue::make_array({JsValue::make_string(item.first), item.second}));
        }
        return JsValue::make_array(entries);
    });
    js_define_method(object_ctor, "getOwnPropertyNames", 1, [](Args args) {
        if (js_arg(args, 0).is_nullish()) js_throw_type_error("Cannot convert undefined or null to object");
        return make_string_array(reflected_own_keys(js_arg(args, 0), true));
    });
    js_define_method(object_ctor, "getOwnPropertySymbols", 1, [](Args args) {
        if (js_arg(args, 0).is_nullish()) js_throw_type_error("Cannot convert undefined or null to object");
        std::vector<JsValue> symbols;
        // A proxy's symbols come from its ownKeys trap, in the order the trap
        // gives — the property table below is one no proxy cell keeps.
        if (js_value_is_proxy(js_arg(args, 0))) {
            for (const std::string& key : js_proxy_own_keys(js_arg(args, 0))) {
                JsValue symbol;
                if (js_symbol_from_key(key, symbol)) symbols.push_back(symbol);
            }
            return JsValue::make_array(symbols);
        }
        if (PropertyMap* table = own_table(js_arg(args, 0), false)) {
            for (const auto& entry : *table) {
                JsValue symbol;
                if (js_symbol_from_key(entry.first, symbol)) symbols.push_back(symbol);
            }
        }
        return JsValue::make_array(symbols);
    });
    /// §20.1.2.1 `Object.assign`. Four things the signature makes look optional
    /// are not: the target is boxed with `ToObject` (so `Object.assign(12, "ab")`
    /// returns a Number object carrying `0` and `1`, and hands back the *box*,
    /// never the primitive); each copy is a strict `Set` — `[[Set]]`'s `false`
    /// throws a `TypeError` instead of dropping the value; the keys of a source
    /// are the *own* keys `[[OwnPropertyKeys]]` gives, so the symbols come too
    /// (after every string key in creation order on an ordinary source, in
    /// the trap's own order on a proxy); and a source whose own key
    /// has gone missing between the key list and the read (`Proxy`) skips it
    /// rather than copying `undefined`.
    js_define_method(object_ctor, "assign", 2, [](Args args) {
        JsValue target = js_to_object(js_arg(args, 0));
        for (size_t i = 1; i < args.size(); ++i) {
            const JsValue& source = args[i];
            if (source.is_nullish()) continue;
            // `from` is the boxed source: a string source is read through its
            // characters, which only a String object answers for.
            JsValue from = js_to_object(source);
            // §20.1.2.1 steps 4.b.ii–iii: the key list is [[OwnPropertyKeys]]
            // (symbols in it, a proxy's in its trap's order), and each key's
            // descriptor is consulted as the key is reached — once. A key
            // whose descriptor has gone by then is not copied, and neither
            // is a non-enumerable one; pre-filtering the list would ask a
            // proxy's traps twice and read yesterday's enumerability.
            for (const auto& key : assign_keys(from, false)) {
                const JsValue descriptor = descriptor_for(from, key);
                if (descriptor.is_undefined()) continue;
                const JsValue enumerable = descriptor.get_property("enumerable");
                if (!(enumerable.type == JsType::Boolean && enumerable.bool_val)) continue;
                JsValue value = from.get_property(key);
                // `Set(target, key, value, true)`: no silent failures. The
                // sentence says which of [[Set]]'s five refusals it was, read
                // off the target's chain the way Node reads it (finding 1073);
                // a symbol key is spelled as the language spells it.
                if (!target.set_property(key, value)) {
                    js_throw_type_error(target.set_refusal_text(key, key));
                }
            }
        }
        return target;
    });
    /// A cross-origin WindowProxy or Location refuses [[PreventExtensions]]
    /// (HTML §7.2.3.4, §7.2.4.4); the Object methods report that as a
    /// TypeError, as ordinary non-configurable failures do.
    auto refuse_frozen_exotic = [&](const JsValue& object) {
        std::vector<std::string> exposed;
        if (litebird::dom::cross_origin_own_keys(object, true, exposed))
            js_throw_type_error("Cannot change the integrity level of a cross-origin Window or Location.");
    };
    js_define_method(object_ctor, "freeze", 1, [&](Args args) {
        const JsValue& object = js_arg(args, 0);
        // A proxy's integrity level is its traps' work, §7.3.15
        // SetIntegrityLevel: preventExtensions through its trap, then, for
        // each own key (symbols included, in [[OwnPropertyKeys]] order), the
        // descriptor is consulted — an accessor takes only
        // { configurable: false }, a data property also writable: false —
        // through its defineProperty trap. The engine's own integrity bits
        // are nothing of the proxy's to set (the cell holds none of the
        // properties the level is made of).
        if (js_value_is_proxy(object)) {
            if (!js_proxy_prevent_extensions(object)) {
                js_throw_type_error("'preventExtensions' on proxy: trap returned falsish");
            }
            for (const std::string& key : js_proxy_own_keys(object)) {
                const JsValue current = descriptor_for(object, key);
                if (current.is_undefined()) continue;
                JsValue level = JsValue::make_object();
                const bool accessor = current.has_own_property("get") ||
                                      current.has_own_property("set");
                if (!accessor) level.set_property("writable", JsValue::make_boolean(false));
                level.set_property("configurable", JsValue::make_boolean(false));
                define_from_descriptor(object, key, level);
            }
            return object;
        }
        refuse_frozen_exotic(object);
        // A typed array on a resizable buffer is refused before anything
        // changes: its [[PreventExtensions]] fails at any length, so the
        // object stays extensible (pinned test262
        // typedarray-backed-by-resizable-buffer; Chromium 158 measured —
        // this supersedes Phase 852's Node v22.22.3 reading, which froze a
        // zero-length resizable view).
        if (typed_array_backed_by_resizable_buffer(object)) {
            js_throw_type_error("Cannot freeze");
        }
        // Phase 852: a typed array with elements cannot be frozen: SetIntegrityLevel
        // makes each index non-writable, and a typed array refuses that. A
        // zero-length, detached or out-of-bounds one has no index to refuse. The
        // object is made non-extensible first, as SetIntegrityLevel does, so a
        // refused freeze leaves it non-extensible (Node v22.22.3 measured).
        if (typed_array_has_elements(object)) {
            if (JsObject* cell = object.property_cell(object.is_function())) cell->extensible = false;
            js_throw_type_error("Cannot freeze array buffer views with elements");
        }
        if (JsObject* cell = object.property_cell(object.is_function())) {
            // §7.3.15 SetIntegrityLevel(O, frozen) applies { writable: false,
            // configurable: false } to each own data property. For a mapped
            // arguments object that snapshots the live parameter value and
            // unmaps the index so later writes to the parameter stay isolated.
            if (cell->exotic && cell->is_array) {
                JsValue target = object;
                for (size_t i = 0; i < cell->array_elements.size(); ++i) {
                    const std::string key = std::to_string(i);
                    if (!cell->exotic->owns_place(cell, key)) continue;
                    JsValue current = cell->array_elements[i];
                    (void)cell->exotic->host_value(cell, key, current);
                    uint8_t flags = PropertyMap::Enumerable;
                    if (auto it = cell->properties.find(key); it != cell->properties.end()) {
                        flags = static_cast<uint8_t>(it->flags & PropertyMap::Enumerable);
                    }
                    target.define_property(key, current, flags);
                }
            }
            cell->frozen = true;
            cell->sealed = true;
            cell->extensible = false;
        }
        return object;
    });
    js_define_method(object_ctor, "isFrozen", 1, [](Args args) {
        const JsValue& object = js_arg(args, 0);
        if (!object.is_object_like()) return JsValue::make_boolean(true);
        return JsValue::make_boolean(test_integrity_level(object, /*frozen=*/true));
    });
    js_define_method(object_ctor, "seal", 1, [&](Args args) {
        const JsValue& object = js_arg(args, 0);
        // A proxy's integrity level is its traps' work, as freeze's comment
        // has it: preventExtensions through its trap, then { configurable:
        // false } on each own key through its defineProperty trap — the
        // levels are made of the descriptors, and the descriptors live on the
        // target, reached through the proxy's own questions.
        if (js_value_is_proxy(object)) {
            if (!js_proxy_prevent_extensions(object)) {
                js_throw_type_error("'preventExtensions' on proxy: trap returned falsish");
            }
            for (const std::string& key : js_proxy_own_keys(object)) {
                JsValue level = JsValue::make_object();
                level.set_property("configurable", JsValue::make_boolean(false));
                define_from_descriptor(object, key, level);
            }
            return object;
        }
        refuse_frozen_exotic(object);
        // As freeze: a resizable-backed typed array refuses
        // [[PreventExtensions]] itself, before the cell's bits change.
        if (typed_array_backed_by_resizable_buffer(object)) {
            js_throw_type_error("Cannot seal");
        }
        JsObject* cell = object.property_cell(object.is_function());
        // A typed array with elements cannot be sealed either: sealing asks
        // each index for { configurable: false }, and an index refuses that
        // definition here as it does through Object.defineProperty. The
        // object is made non-extensible first, as SetIntegrityLevel does, so
        // a refused seal leaves it non-extensible (Chromium 158 measured;
        // Phase 852's Node v22.22.3 reading of seal is superseded).
        {
            BufferViewInfo info;
            if (buffer_view_info(object, info) && info.kind == 2 && info.byte_length > 0) {
                if (cell) cell->extensible = false;
                js_throw_type_error("Cannot seal array buffer views with elements");
            }
        }
        if (cell) {
            cell->sealed = true;
            cell->extensible = false;
        }
        return object;
    });
    js_define_method(object_ctor, "isSealed", 1, [](Args args) {
        const JsValue& object = js_arg(args, 0);
        if (!object.is_object_like()) return JsValue::make_boolean(true);
        return JsValue::make_boolean(test_integrity_level(object, /*frozen=*/false));
    });
    js_define_method(object_ctor, "preventExtensions", 1, [&](Args args) {
        const JsValue& object = js_arg(args, 0);
        // A proxy's extensibility is its preventExtensions trap's answer; the
        // engine's bit is nothing of the proxy's to set. A falsish trap throws
        // here, where Reflect.preventExtensions reports it.
        if (js_value_is_proxy(object)) {
            if (!js_proxy_prevent_extensions(object)) {
                js_throw_type_error("'preventExtensions' on proxy: trap returned falsish");
            }
            return object;
        }
        refuse_frozen_exotic(object);
        // A resizable-backed typed array's [[PreventExtensions]] refuses:
        // the Object call throws, Reflect.preventExtensions reports false,
        // and extensibility is unchanged either way.
        if (typed_array_backed_by_resizable_buffer(object)) {
            js_throw_type_error("Cannot prevent extensions");
        }
        if (JsObject* cell = object.property_cell(object.is_function())) cell->extensible = false;
        return object;
    });
    js_define_method(object_ctor, "isExtensible", 1, [](Args args) {
        const JsValue& object = js_arg(args, 0);
        if (!object.is_object_like()) return JsValue::make_boolean(false);
        // A proxy's answer is its isExtensible trap's (an invariant against
        // the target throws from the dispatch).
        if (js_value_is_proxy(object)) {
            return JsValue::make_boolean(js_proxy_is_extensible(object));
        }
        JsObject* cell = object.property_cell();
        return JsValue::make_boolean(!cell || cell->extensible);
    });
    js_define_method(object_ctor, "getPrototypeOf", 1, [](Args args) {
        const JsValue& object = js_arg(args, 0);
        if (object.is_nullish()) js_throw_type_error("Cannot convert undefined or null to object");
        {
            // A cross-origin WindowProxy or Location has no prototype (HTML
            // §7.2.3.1, §7.2.4.1).
            std::vector<std::string> exposed;
            if (litebird::dom::cross_origin_own_keys(object, true, exposed)) return JsValue::make_null();
        }
        const auto& intrinsics = JsIntrinsics::get();
        JsObject* proto = nullptr;
        switch (object.type) {
            case JsType::String: proto = intrinsics.string_proto; break;
            case JsType::Number: proto = intrinsics.number_proto; break;
            case JsType::Boolean: proto = intrinsics.boolean_proto; break;
            case JsType::Symbol: proto = intrinsics.symbol_proto; break;
            case JsType::BigInt: proto = intrinsics.bigint_proto; break;
            default: proto = object.prototype_object(); break;
        }
        return proto ? JsValue::make_object(proto) : JsValue::make_null();
    });
    js_define_method(object_ctor, "setPrototypeOf", 2, [](Args args) {
        JsValue object = js_arg(args, 0);
        const JsValue& proto = js_arg(args, 1);
        if (object.type == JsType::Undefined || object.type == JsType::Null) {
            js_throw_type_error("Object.setPrototypeOf called on null or undefined");
        }
        {
            // A cross-origin WindowProxy or Location has an immutable
            // prototype (HTML §7.2.3.2, §7.2.4.2): it is never changed here.
            std::vector<std::string> exposed;
            if (litebird::dom::cross_origin_own_keys(object, true, exposed)) {
                if (proto.type != JsType::Null && !proto.is_object_like()) {
                    js_throw_type_error("Object prototype may only be an Object or null");
                }
                js_throw_type_error("Cannot set the prototype of a cross-origin Window or Location.");
            }
        }
        if (!proto.is_object_like() && proto.type != JsType::Null) {
            js_throw_type_error("Object prototype may only be an Object or null");
        }
        // A function of either kind gets a cell here: that is where its
        // prototype is kept once it is not Function.prototype.
        if (JsObject* cell = object.is_function() ? object.function_cell() : object.property_cell()) {
            JsObject* target = proto.type == JsType::Null ? nullptr : proto.as_prototype();
            if (!js_set_prototype(cell, target)) {
                // A proxy's refusal is its setPrototypeOf trap's; V8 words it
                // with a bare `undefined` where the property name would be.
                js_throw_type_error(js_cell_is_proxy(cell)
                    ? std::string("'setPrototypeOf' on proxy: trap returned falsish for property 'undefined'")
                    : (cell->extensible ? "Cyclic __proto__ value" : "Object is not extensible"));
            }
        }
        return object;
    });
    js_define_method(object_ctor, "create", 2, [](Args args) {
        const JsValue& proto = js_arg(args, 0);
        if (!proto.is_object_like() && proto.type != JsType::Null) {
            js_throw_type_error("Object prototype may only be an Object or null");
        }
        JsValue object = JsValue::make_object();
        object.object_val->prototype = proto.type == JsType::Null ? nullptr : proto.as_prototype();
        const JsValue& props = js_arg(args, 1);
        if (!props.is_undefined()) {
            JsValue propsObj = js_to_object(props);
            // ObjectDefineProperties (§20.1.2.3, shared with defineProperties
            // below): the enumerable own keys, symbols included.
            auto keys = assign_keys(propsObj, true);
            std::vector<std::pair<std::string, PropertyDescriptorRecord>> descs;
            descs.reserve(keys.size());
            for (const auto& key : keys) descs.emplace_back(key, to_property_descriptor(propsObj.get_property(key)));
            for (auto& pr : descs) define_parsed_descriptor(object, pr.first, pr.second);
        }
        return object;
    });
    js_define_method(object_ctor, "defineProperty", 3, [](Args args) {
        JsValue object = require_object(js_arg(args, 0), "Object.defineProperty");
        define_from_descriptor(object, js_to_property_key(js_arg(args, 1)), js_arg(args, 2));
        return object;
    });
    js_define_method(object_ctor, "defineProperties", 2, [](Args args) {
        JsValue object = require_object(js_arg(args, 0), "Object.defineProperties");
        const JsValue& props = js_arg(args, 1);
        if (props.is_nullish()) js_throw_type_error("Cannot convert undefined or null to object");
        // §20.1.2.3 ObjectDefineProperties: the enumerable own keys of the
        // properties object, symbols included — a proxy source's in its
        // [[OwnPropertyKeys]] order, each descriptor consulted as reached
        // (`assign_keys` with enumerable_only), then the descriptor object
        // read and converted before anything is defined.
        auto keys = assign_keys(props, true);
        std::vector<std::pair<std::string, PropertyDescriptorRecord>> descs;
        descs.reserve(keys.size());
        for (const auto& key : keys) descs.emplace_back(key, to_property_descriptor(props.get_property(key)));
        // A proxy destination answers through its defineProperty trap with
        // the descriptor object FromPropertyDescriptor would build — the
        // parsed record whole, get/set values included. The flattened
        // exotic hook define_parsed_descriptor rebuilds from has no place
        // for an accessor's functions, so it would hand the trap undefined
        // getters and lose the definition.
        auto descriptor_object = [](const PropertyDescriptorRecord& parsed) {
            JsValue descriptor = JsValue::make_object();
            if (parsed.wants_accessor()) {
                if (parsed.get.present) descriptor.set_property("get", parsed.get.value);
                if (parsed.set.present) descriptor.set_property("set", parsed.set.value);
            } else {
                if (parsed.value.present) descriptor.set_property("value", parsed.value.value);
                if (parsed.writable.present) descriptor.set_property("writable", parsed.writable.value);
            }
            if (parsed.enumerable.present) descriptor.set_property("enumerable", parsed.enumerable.value);
            if (parsed.configurable.present) descriptor.set_property("configurable", parsed.configurable.value);
            return descriptor;
        };
        for (auto& pr : descs) {
            if (js_value_is_proxy(object)) {
                define_from_descriptor(object, pr.first, descriptor_object(pr.second));
            } else {
                define_parsed_descriptor(object, pr.first, pr.second);
            }
        }
        return object;
    });
    js_define_method(object_ctor, "getOwnPropertyDescriptor", 2, [](Args args) {
        if (js_arg(args, 0).is_nullish()) js_throw_type_error("Cannot convert undefined or null to object");
        return descriptor_for(js_arg(args, 0), js_to_property_key(js_arg(args, 1)));
    });
    js_define_method(object_ctor, "getOwnPropertyDescriptors", 1, [](Args args) {
        const JsValue& object = js_arg(args, 0);
        if (object.is_nullish()) js_throw_type_error("Cannot convert undefined or null to object");
        JsValue result = JsValue::make_object();
        // §20.1.2.9 walks `[[OwnPropertyKeys]]`, so a symbol key gets a
        // symbol-keyed descriptor entry: the same list `Reflect.ownKeys`
        // reports (a proxy's in its trap's order), and every key rather than
        // the enumerable ones `Object.assign` copies. A key whose descriptor
        // comes back undefined — a proxy that lists a key its
        // getOwnPropertyDescriptor trap will not describe — is left out of
        // the result, not stored as an undefined-valued entry.
        for (const auto& key : assign_keys(object, false)) {
            JsValue descriptor = descriptor_for(object, key);
            if (descriptor.is_undefined()) continue;
            // `assign_keys` answers the internal key a symbol is stored under;
            // `js_to_property_key` is what turns a symbol back into it, so the
            // descriptor lands under the symbol rather than under its text.
            JsValue symbol;
            const std::string& property_key =
                js_symbol_from_key(key, symbol) ? js_to_property_key(symbol) : key;
            result.set_property(property_key, descriptor);
        }
        return result;
    });
    js_define_method(object_ctor, "fromEntries", 1, [](Args args) {
        // §24.1.1.2 is AddEntriesFromIterable (§7.3.14) over a
        // CreateDataPropertyOnObject adder, and that is two rules the engine
        // used to break here. The entry is read in the order the standard
        // names — `Get(entry, "0")`, then `ToPropertyKey`, then
        // `Get(entry, "1")` — which a single call could not keep, because a
        // C++ argument list is evaluated from the right; and the pair lands
        // through `CreateDataProperty` (`js_create_data_property`), not
        // `[[Set]]`: a setter a script put on `Object.prototype` is neither
        // run nor consulted, where `set_property` walked the chain and ran it.
        JsValue result = JsValue::make_object();
        js_iterate(js_arg(args, 0), [&](const JsValue& entry) {
            if (!entry.is_object_like()) js_throw_type_error("Iterator value is not an entry object");
            const JsValue key = entry.get_property("0");
            const JsValue value = entry.get_property("1");
            // `adder` receives the *value* of "0"; `ToPropertyKey` runs inside
            // `CreateDataPropertyOnObject`, after "1" has been read. That is
            // the order §7.3.14 names and the one test262's
            // `evaluation-order.js` compares: get "0", get "1", then the
            // conversion, whose own effects therefore happen last.
            (void)js_create_data_property(result, js_to_property_key(key), value);
            return true;
        });
        return result;
    });
    js_define_method(object_ctor, "is", 2, [](Args args) {
        return JsValue::make_boolean(js_same_value(js_arg(args, 0), js_arg(args, 1)));
    });
    js_define_method(object_ctor, "hasOwn", 2, [](Args args) {
        const JsValue& O = js_arg(args, 0);
        if (O.is_nullish()) js_throw_type_error("Cannot convert undefined or null to object");
        (void)js_to_object(O);
        return JsValue::make_boolean(O.has_own_property(js_to_property_key(js_arg(args, 1))));
    });
    js_define_method(object_ctor, "groupBy", 2, [](Args args) {
        const JsValue& callback = js_arg(args, 1);
        if (!callback.is_function()) js_throw_type_error("callback is not a function");
        JsValue result = JsValue::make_object();
        result.object_val->prototype = nullptr;
        double index = 0;
        js_iterate(js_arg(args, 0), [&](const JsValue& item) {
            std::string key = js_to_property_key(js_call(callback, JsValue(), {item, JsValue::make_number(index++)}));
            JsValue bucket = result.get_property(key);
            if (!bucket.is_array()) {
                bucket = JsValue::make_array();
                result.set_property(key, bucket);
            }
            bucket.object_val->array_elements.push_back(item);
            return true;
        });
        return result;
    });
    realm.add_global("Object", object_ctor);

    // ---- Function.prototype -----------------------------------------------
    JsObject* fp = realm.function_proto;
    fp->klass = ObjectClass::Function;

    // The refusals below are this realm's TypeErrors: `otherRealm`'s
    // Function.prototype.apply, called from here, owes its caller its own
    // realm's error (test262's cross-realm apply tests), and the current
    // realm at call time is the caller's, not apply's. Captured at install,
    // as the Error.prototype.stack setter captures its home.
    JsObject* type_error_proto = realm.error_protos[static_cast<int>(JsErrorKind::TypeError)];
    js_define_method(fp, "call", 1, [type_error_proto](Args args) {
        JsValue fn = self();
        if (!fn.is_function()) js_throw_type_error("Function.prototype.call called on a non-function", type_error_proto);
        std::vector<JsValue> rest(args.size() > 1 ? args.begin() + 1 : args.end(), args.end());
        return fn.call_with_this(js_arg(args, 0), rest);
    });
    js_define_method(fp, "apply", 2, [type_error_proto](Args args) {
        JsValue fn = self();
        if (!fn.is_function()) js_throw_type_error("Function.prototype.apply called on a non-function", type_error_proto);
        return fn.call_with_this(js_arg(args, 0), array_like_to_vector(js_arg(args, 1), type_error_proto));
    });
    js_define_method(fp, "bind", 1, [](Args args) {
        JsValue target = self();
        if (!target.is_function()) js_throw_type_error("Bind must be called on a function");
        JsValue bound_this = js_arg(args, 0);
        std::vector<JsValue> bound_args(args.size() > 1 ? args.begin() + 1 : args.end(), args.end());
        // What the entry point needs is kept where the collector can see it
        // (see JsValue::Extra::captured). A std::function's captures are not
        // traced: a target that lived only inside one made every copy of this
        // bound function look like the payload's one owner, the payload became
        // a root, and the target -- with its closure, and the variables the
        // closure holds -- was never collected.
        //
        // The captures are the target, the bound `this`, then the arguments
        // already bound, in that order.
        JsValue bound = JsValue::make_native_function([](Args call_args) {
            const std::vector<JsValue>& kept = JsValue::current_captured();
            if (kept.size() < 2) return JsValue::make_undefined();
            std::vector<JsValue> all(kept.begin() + 2, kept.end());
            all.insert(all.end(), call_args.begin(), call_args.end());
            // `new boundFn()` constructs the target and ignores the bound
            // `this`. Inside, new.target is the target, or whatever function
            // Reflect.construct or a subclass's super() named instead.
            if (JsValue::current_is_construct()) {
                return js_construct(kept[0], all, JsValue::current_new_target());
            }
            return kept[0].call_with_this(kept[1], all);
        });
        std::vector<JsValue> captures;
        captures.reserve(2 + bound_args.size());
        captures.push_back(target);
        captures.push_back(bound_this);
        captures.insert(captures.end(), bound_args.begin(), bound_args.end());
        bound.set_payload_captured(std::move(captures));
        bound.set_forwards_construct();
        // `instanceof` has no `prototype` to walk to on a bound function: the
        // language asks the target, and this is where the target is kept.
        bound.set_bound_target(target);
        // §9.4.1.3 BoundFunctionCreate: steps 5-8 for length, 12-15 for name.
        // Only an *own* length counts, and only a number length survives;
        // everything else is 0. ToInteger truncates 3.66 to 3 (not 3.66).
        double L = 0.0;
        if (target.has_own_property("length")) {
            JsValue targetLen = target.get_property("length");
            if (targetLen.type == JsType::Number) {
                double n = targetLen.number_val;
                if (std::isnan(n) || n == 0.0) L = 0.0;
                else if (std::isinf(n)) L = n > 0 ? std::numeric_limits<double>::infinity() : 0.0;
                else {
                    double i = js_to_integer(n);
                    double argCount = static_cast<double>(bound_args.size());
                    L = std::max(0.0, i - argCount);
                }
            } else {
                L = 0.0;
            }
        } else {
            L = 0.0;
        }
        // Name: non-string becomes "" before "bound " is prepended.
        JsValue targetNameVal = target.get_property("name");
        std::string targetName = targetNameVal.type == JsType::String ? targetNameVal.string_val.str() : std::string();
        bound.define_property("name", JsValue::make_string("bound " + targetName),
                              PropertyMap::Configurable);
        bound.define_property("length", JsValue::make_number(L), PropertyMap::Configurable);
        // A bound function has the prototype of its target: a bound class
        // still finds the static members of the class's parent.
        JsObject* target_proto = target.prototype_object();
        if (target_proto != JsIntrinsics::get().function_proto) bound.function_cell()->prototype = target_proto;
        return bound;
    });
    js_define_method(fp, "toString", 0, [](Args) {
        JsValue fn = self();
        if (!fn.is_function()) js_throw_type_error("Function.prototype.toString requires that 'this' be a Function");
        return JsValue::make_string(fn.to_string());
    });
    // `Function.prototype[Symbol.hasInstance]`: the walk `instanceof` makes,
    // as a method a script can call and a class can inherit. It is what every
    // function answers with, so the operator recognizes it by identity and
    // does not go through the property at all for the ordinary case. The
    // language makes it non-writable and non-configurable: a script cannot
    // take it away from every function at once.
    JsValue has_instance = js_make_native("[Symbol.hasInstance]", 1, [](Args args) {
        const JsValue& fn = JsValue::current_this();
        if (!fn.is_function()) return JsValue::make_boolean(false);
        return JsValue::make_boolean(js_ordinary_has_instance(fn, js_arg(args, 0)));
    });
    js_object_value(fp).define_property("@@\x01hasInstance", has_instance, 0);
    realm.function_has_instance_method = has_instance;

    // ---- Boolean ----------------------------------------------------------
    JsValue boolean_ctor = js_make_native("Boolean", 1, [](Args args) {
        JsValue flag = JsValue::make_boolean(js_arg(args, 0).is_truthy());
        // `new Boolean(false)` is an object, and so truthy; `Boolean(0)` converts.
        // The wrapper's prototype is §10.1.14's question (the newTarget's
        // realm), not the current realm's.
        return JsValue::current_is_construct() ? js_to_object(flag, JsValue::default_proto_realm())
                                               : flag;
    });
    boolean_ctor.define_property("prototype", js_object_value(realm.boolean_proto), 0);
    js_define_hidden(realm.boolean_proto, "constructor", boolean_ctor);
    // The boolean `this` stands for: itself, or the one inside a Boolean object.
    auto this_boolean = [](const char* method) {
        const JsValue& me = JsValue::current_this();
        if (me.type == JsType::Boolean) return me.bool_val;
        if (const JsValue* inner = js_wrapped_primitive(me); inner && inner->type == JsType::Boolean) {
            return inner->bool_val;
        }
        js_throw_type_error(std::string("Boolean.prototype.") + method + " requires that 'this' be a Boolean");
    };
    js_define_method(realm.boolean_proto, "toString", 0, [this_boolean](Args) {
        return JsValue::make_string(this_boolean("toString") ? "true" : "false");
    });
    js_define_method(realm.boolean_proto, "valueOf", 0, [this_boolean](Args) {
        return JsValue::make_boolean(this_boolean("valueOf"));
    });
    realm.add_global("Boolean", boolean_ctor);

    // ---- Symbol -----------------------------------------------------------
    JsValue symbol_ctor = js_make_native("Symbol", 0, [](Args args) {
        if (JsValue::current_is_construct()) js_throw_type_error("Symbol is not a constructor");
        // §20.4.1.1: with no argument — or an `undefined` one — the symbol has
        // *no* description, and `Symbol.prototype.description` answers
        // `undefined` for it. `Symbol("")` is the other thing entirely: a
        // symbol whose description is the empty string, and `.description`
        // answers `""`. Both print as `Symbol()`, so the difference cannot live
        // in the description string; the property table marks the absence with
        // a flag of its own, and the getter below asks for it.
        const JsValue argument = js_arg(args, 0);
        JsValue symbol = js_new_symbol(argument.is_undefined() ? std::string() : js_to_string(argument));
        if (argument.is_undefined()) symbol.mark_symbol_without_description();
        return symbol;
    });
    symbol_ctor.define_property("prototype", js_object_value(realm.symbol_proto), 0);
    js_define_hidden(realm.symbol_proto, "constructor", symbol_ctor);
    for (const auto& [name, key] : {std::pair<const char*, const char*>{"iterator", kIteratorKey},
                                    {"asyncIterator", kAsyncIteratorKey},
                                    {"hasInstance", "@@\x01hasInstance"},
                                    {"toPrimitive", "@@\x01toPrimitive"},
                                    {"toStringTag", "@@\x01toStringTag"},
                                    {"unscopables", "@@\x01unscopables"},
                                    // ES2026 explicit resource management: the
                                    // names a `using` declaration looks a
                                    // disposer up by. `using` is not parsed
                                    // here, so nothing reads them yet, but they
                                    // are well-known symbols with fixed
                                    // attributes either way (§6.1.5.1): not
                                    // writable, not enumerable, not
                                    // configurable. `0` is exactly those three
                                    // (Writable, Enumerable and Configurable are
                                    // the whole of PropertyMap's flags), so the
                                    // property cannot afterwards be replaced or
                                    // deleted, as the standard requires.
                                    {"dispose", "@@\x01dispose"},
                                    {"asyncDispose", "@@\x01asyncDispose"}}) {
        symbol_ctor.define_property(name, js_symbol_for_key(key, std::string("Symbol.") + name), 0);
    }
    js_define_method(symbol_ctor, "for", 1, [](Args args) {
        std::string key = js_to_string(js_arg(args, 0));
        return js_symbol_for_key("@@for:" + key, key);
    });
    js_define_method(symbol_ctor, "keyFor", 1, [](Args args) {
        const JsValue& symbol = js_arg(args, 0);
        if (symbol.type != JsType::Symbol) js_throw_type_error("Symbol.keyFor requires a symbol");
        const std::string_view key = symbol.string_val.view();
        if (key.substr(0, 6) == "@@for:") return JsValue::make_string(key.substr(6));
        return JsValue::make_undefined();
    });
    // The symbol `this` stands for: itself, or the one inside a Symbol object.
    auto this_symbol = []() -> JsValue {
        const JsValue& me = JsValue::current_this();
        if (me.type == JsType::Symbol) return me;
        if (const JsValue* inner = js_wrapped_primitive(me); inner && inner->type == JsType::Symbol) return *inner;
        js_throw_type_error("Symbol.prototype method called on a value that is not a symbol");
    };
    js_define_method(realm.symbol_proto, "toString", 0, [this_symbol](Args) {
        return JsValue::make_string(this_symbol().to_string());
    });
    js_define_method(realm.symbol_proto, "valueOf", 0, [this_symbol](Args) { return this_symbol(); });
    js_define_getter(realm.symbol_proto, "description", [this_symbol](Args) {
        // §20.4.3.2: `undefined` when the symbol was made with no description,
        // `""` when it was made with the empty string.
        return this_symbol().symbol_description();
    });
    {
        // §20.4.3.4 Symbol.prototype[Symbol.toPrimitive]: returns the
        // wrapped Symbol, whether `this` is a primitive Symbol or a Symbol
        // object, else throws TypeError with the specified message.
        auto& entry = realm.symbol_proto->properties.entry("@@\x01toPrimitive");
        entry.second = js_make_method("[Symbol.toPrimitive]", 1, [](Args) -> JsValue {
            const JsValue& me = JsValue::current_this();
            if (me.type == JsType::Symbol) return me;
            if (const JsValue* inner = js_wrapped_primitive(me); inner && inner->type == JsType::Symbol) return *inner;
            js_throw_type_error("Symbol.prototype [ @@toPrimitive ] requires that 'this' be a Symbol");
        });
        entry.flags = PropertyMap::Configurable; // non-writable, non-enumerable, configurable
    }
    realm.add_global("Symbol", symbol_ctor);

    // ---- Reflect ----------------------------------------------------------
    JsValue reflect = JsValue::make_object();
    js_define_method(reflect, "ownKeys", 1, [](Args args) {
        // §28.1.11 is [[OwnPropertyKeys]], which includes the symbols; the array
        // it answers with holds the symbols themselves, not their descriptions.
        // `assign_keys` is the list that knows the order (every string key, then
        // the symbols in creation order) and `reflected_own_keys` is the one that
        // knows the cross-origin Window/Location rule, so this takes the
        // cross-origin answer first and falls back to the copy list.
        JsValue object = require_object(js_arg(args, 0), "Reflect.ownKeys");
        std::vector<std::string> keys;
        if (js_value_is_proxy(object)) {
            // §28.1.11 through a proxy: the ownKeys trap's list (or the
            // target's [[OwnPropertyKeys]] — its traps asked again), symbols
            // in the order the list gave them.
            keys = js_proxy_own_keys(object);
        } else if (!litebird::dom::cross_origin_own_keys(object, true, keys)) {
            keys = assign_keys(object, false);
        }
        std::vector<JsValue> values;
        values.reserve(keys.size());
        for (const std::string& key : keys) {
            // A symbol key's internal text resolves back to the symbol itself.
            JsValue symbol;
            if (js_symbol_from_key(key, symbol)) values.push_back(symbol);
            else values.push_back(JsValue::make_string(key));
        }
        return JsValue::make_array(values);
    });
    js_define_method(reflect, "has", 2, [](Args args) {
        return JsValue::make_boolean(require_object(js_arg(args, 0), "Reflect.has")
                                         .has_property(js_to_property_key(js_arg(args, 1))));
    });
    js_define_method(reflect, "get", 2, [](Args args) {
        // §28.1.6 is `target.[[Get]](key, receiver)`, with step 1's default:
        // when no third argument was given the receiver is the target itself.
        // `js_get_from_chain` is the lookup `super.name` uses — the one that
        // runs a getter with a receiver that need not be the object it found —
        // and it is what makes `Reflect.get({get x(){return this.y;}}, "x", {y: 9})`
        // answer 9 rather than what `this` would be without one.
        JsValue target = require_object(js_arg(args, 0), "Reflect.get");
        const std::string key = js_to_property_key(js_arg(args, 1));
        const JsValue& receiver = js_arg(args, 2).is_undefined() ? target : js_arg(args, 2);
        JsObject* cell = target.is_function() ? target.function_cell() : target.property_cell();
        if (cell == nullptr) return JsValue::make_undefined();
        return js_get_from_chain(cell, key, receiver);
    });
    js_define_method(reflect, "set", 3, [](Args args) {
        // §28.1.13 is `target.[[Set]](key, value, receiver)`, and it answers
        // the `Set` result rather than throwing — that is the whole difference
        // from an assignment in strict code, and it is why this used to answer
        // `true` for a frozen target when the standard says `false`.
        //
        // The plain path is taken when no receiver was supplied or the
        // receiver is the target: `set_property` already implements the
        // ordinary assignment rules, including accessors and exotic targets.
        // A supplied receiver (even explicit `undefined`) goes through the
        // receiver-aware OrdinarySetWithOwnDescriptor path.
        JsValue target = require_object(js_arg(args, 0), "Reflect.set");
        const std::string key = js_to_property_key(js_arg(args, 1));
        const bool receiver_was_supplied = args.size() > 3;
        const JsValue& receiver = receiver_was_supplied ? js_arg(args, 3) : target;
        if (!receiver_was_supplied || receiver.identity() == target.identity()) {
            return JsValue::make_boolean(target.set_property(key, js_arg(args, 2)));
        }
        return JsValue::make_boolean(ordinary_set_with_receiver(target, key, js_arg(args, 2), receiver));
    });
    js_define_method(reflect, "deleteProperty", 2, [](Args args) {
        JsValue target = require_object(js_arg(args, 0), "Reflect.deleteProperty");
        return JsValue::make_boolean(target.delete_property(js_to_property_key(js_arg(args, 1))));
    });
    js_define_method(reflect, "setPrototypeOf", 2, [](Args args) {
        {
            const JsValue& target = require_object(js_arg(args, 0), "Reflect.setPrototypeOf");
            std::vector<std::string> exposed;
            if (litebird::dom::cross_origin_own_keys(target, true, exposed)) return JsValue::make_boolean(false);
        }
        JsValue object = require_object(js_arg(args, 0), "Reflect.setPrototypeOf");
        const JsValue& proto = js_arg(args, 1);
        if (!proto.is_object_like() && proto.type != JsType::Null) {
            js_throw_type_error("Object prototype may only be an Object or null");
        }
        JsObject* cell = object.is_function() ? object.function_cell() : object.property_cell();
        if (!cell) return JsValue::make_boolean(false);
        JsObject* target = proto.type == JsType::Null ? nullptr : proto.as_prototype();
        // Unlike Object.setPrototypeOf, a refused change (a loop, an object
        // that is not extensible) is reported, not thrown.
        return JsValue::make_boolean(js_set_prototype(cell, target));
    });
    js_define_method(reflect, "getPrototypeOf", 1, [](Args args) {
        const JsValue& reflected = require_object(js_arg(args, 0), "Reflect.getPrototypeOf");
        {
            std::vector<std::string> exposed;
            if (litebird::dom::cross_origin_own_keys(reflected, true, exposed)) return JsValue::make_null();
        }
        JsObject* proto = reflected.prototype_object();
        return proto ? JsValue::make_object(proto) : JsValue::make_null();
    });
    js_define_method(reflect, "defineProperty", 3, [](Args args) {
        // Reports a refusal where Object.defineProperty throws.
        return JsValue::make_boolean(define_from_descriptor(require_object(js_arg(args, 0), "Reflect.defineProperty"),
                                                            js_to_property_key(js_arg(args, 1)), js_arg(args, 2), false));
    });
    /// Reflect's three integrity calls are the strict half of the Object
    /// ones: a primitive has no [[GetOwnProperty]] or [[IsExtensible]] to
    /// ask, and the language throws a TypeError rather than wrapping it.
    /// (`Object.getOwnPropertyDescriptor("ab", "1")` answers, because it
    /// ToObjects first; `Reflect.getOwnPropertyDescriptor("ab", "1")` throws.)
    auto require_reflect_target = [](const JsValue& value, const char* where) -> const JsValue& {
        if (!value.is_object_like()) {
            js_throw_type_error(std::string(where) + " called on non-object");
        }
        return value;
    };
    js_define_method(reflect, "getOwnPropertyDescriptor", 2, [require_reflect_target](Args args) {
        // ECMA-262 §28.1.6. The descriptor is the receiver's own, by the same
        // descriptor_for Object.getOwnPropertyDescriptor uses, so an array's
        // indices and `length`, a string object's indices, a function's
        // `prototype` and an accessor all describe themselves here as there.
        const JsValue& object = require_reflect_target(js_arg(args, 0), "Reflect.getOwnPropertyDescriptor");
        return descriptor_for(object, js_to_property_key(js_arg(args, 1)));
    });
    js_define_method(reflect, "isExtensible", 1, [require_reflect_target](Args args) {
        // §28.1.7. A cross-origin Window or Location is never extensible
        // (HTML §7.2.3.4, §7.2.4.4): Object.isExtensible reports false on it,
        // and so does this, rather than throwing as the integrity-level
        // Object calls do.
        const JsValue& object = require_reflect_target(js_arg(args, 0), "Reflect.isExtensible");
        {
            std::vector<std::string> exposed;
            if (litebird::dom::cross_origin_own_keys(object, true, exposed)) return JsValue::make_boolean(false);
        }
        // A proxy's answer is its isExtensible trap's, the invariant against
        // its target throwing from the dispatch (§28.1.7 steps 3-4).
        if (js_value_is_proxy(object)) {
            return JsValue::make_boolean(js_proxy_is_extensible(object));
        }
        // A script function with no cell yet has one made for it here: it is
        // extensible until something asks, and the answer must not depend on
        // whether a cell happened to exist.
        JsObject* cell = object.property_cell(object.is_function());
        return JsValue::make_boolean(cell && cell->extensible);
    });
    js_define_method(reflect, "preventExtensions", 1, [require_reflect_target](Args args) {
        // §28.1.8. Reports where Object.preventExtensions throws: `true` when
        // the object became non-extensible (or already was — the call is
        // idempotent), `false` on a cross-origin Window or Location, whose
        // [[PreventExtensions]] refuses and which changes nothing.
        const JsValue& object = require_reflect_target(js_arg(args, 0), "Reflect.preventExtensions");
        {
            std::vector<std::string> exposed;
            if (litebird::dom::cross_origin_own_keys(object, true, exposed)) return JsValue::make_boolean(false);
        }
        // A proxy's answer is its preventExtensions trap's: false reported
        // where the Object call throws (§28.1.8 step 4).
        if (js_value_is_proxy(object)) {
            return JsValue::make_boolean(js_proxy_prevent_extensions(object));
        }
        // A resizable-backed typed array refuses [[PreventExtensions]]:
        // reported here, thrown by the Object call.
        if (typed_array_backed_by_resizable_buffer(object)) {
            return JsValue::make_boolean(false);
        }
        // A native function with no cell keeps its properties in a table; a
        // cell is what has the extensible bit, so one is made for it. (The
        // properties it had are carried over by function_cell().)
        JsObject* cell = object.property_cell(object.is_function());
        if (cell) cell->extensible = false;
        return JsValue::make_boolean(true);
    });
    js_define_method(reflect, "apply", 3, [](Args args) {
        const JsValue& target = js_arg(args, 0);
        // ECMA-262 §28.1.1: IsCallable is step 1 and CreateListFromArrayLike
        // is step 3, so a non-callable target is refused before the list is
        // read — in the same words `js_call` refuses it below, which is what
        // `Reflect.apply(5, null, [1])` already answered. Node v22.22.3 runs
        // no `length` getter for a non-callable target either.
        if (!target.is_function())
            js_throw_type_error(js_describe_thrown(target) + " is not a function");
        // Step 3 with no nullish shortcut: `array_like_to_vector` gives null
        // and undefined an empty list for `Function.prototype.apply`
        // (§20.2.3.1 step 2.a), and that is why a missing third argument read
        // as no list here. CreateListFromArrayLike has no such clause, and
        // Node v22.22.3 throws `TypeError: CreateListFromArrayLike called on
        // non-object` for a missing list, for null and for undefined alike.
        const JsValue& list = js_arg(args, 2);
        if (!list.is_object_like())
            js_throw_type_error("CreateListFromArrayLike called on non-object");
        return js_call(target, js_arg(args, 1), array_like_to_vector(list));
    });
    js_define_method(reflect, "construct", 2, [](Args args) {
        // The third argument is new.target: whose `prototype` the new object
        // gets. Compiled classes are built on it (Babel's `_createSuper`
        // calls `Reflect.construct(Super, arguments, NewTarget)`).
        const JsValue target = js_arg(args, 0);
        const JsValue* new_target = args.size() > 2 ? &args[2] : nullptr;
        // The list of arguments has to be an object, and it is looked at
        // only once both functions are known to be constructors.
        std::vector<JsValue> list;
        if (js_is_constructor(target) && (!new_target || js_is_constructor(*new_target))) {
            if (!js_arg(args, 1).is_object_like()) js_throw_type_error("CreateListFromArrayLike called on non-object");
            list = array_like_to_vector(js_arg(args, 1));
        }
        return js_construct(target, list, new_target);      // refuses what is not a constructor, in its own words
    });
    // §28.1.14 / §20.1.3.6: `Reflect` is a namespace object, and the standard
    // gives it an own @@toStringTag of "Reflect" with the attributes a
    // namespace's name has -- not writable, not enumerable, configurable --
    // which is the descriptor `Math` and `JSON` already carry. Without it
    // `Object.prototype.toString.call(Reflect)` answered "[object Object]".
    reflect.define_property("@@\x01toStringTag", JsValue::make_string("Reflect"), PropertyMap::Configurable);
    realm.add_global("Reflect", reflect);

    // ---- Miscellaneous globals --------------------------------------------
    // structuredClone(value, { transfer: [...] }) — HTML §2.7.7. The options
    // bag is read before the value is, as the standard orders it, so a bad
    // transfer list throws before any getter in the graph runs.
    realm.add_global("structuredClone", js_make_native("structuredClone", 1, [](Args args) {
        CloneState state;
        const JsValue& options = js_arg(args, 1);
        if (!options.is_nullish() && !options.is_object_like()) {
            js_throw_type_error(
                "Failed to execute 'structuredClone': Options cannot be converted to a dictionary");
        }
        if (options.is_object_like()) reserve_transfer_buffers(options.get_property("transfer"), state);
        JsValue copy = structured_clone(js_arg(args, 0), state);
        detach_transfer_buffers(state);
        return copy;
    }));
}

// ---------------------------------------------------------------------------
// Error and its subclasses
// ---------------------------------------------------------------------------

JsObject* JsIntrinsics::aggregate_error_prototype() {
    if (aggregate_error_proto) return aggregate_error_proto;
    JsObject* proto = Heap::default_heap().allocate_object();
    // `[[Prototype]]` is `Error.prototype`, and it is filled in by
    // install_error_builtins(): that is where `Error.prototype` is complete,
    // and §20.5.7.3 leaves `name` and `message` to the constructor's install.
    proto->prototype = error_protos[static_cast<int>(JsErrorKind::Error)];
    m_roots.push_back(JsValue::make_object(proto));
    aggregate_error_proto = proto;
    return proto;
}

void install_error_builtins(JsIntrinsics& realm) {
    JsValue error_ctor;     // `Error`, the prototype of the other six constructors
    for (int i = 0; i < 7; ++i) {
        const JsErrorKind kind = static_cast<JsErrorKind>(i);
        JsObject* proto = realm.error_protos[i];
        const char* name = kErrorNames[i];

        // Callable with or without `new`, as the built-in error types are.
        //
        // §19.5.1.1 and §19.5.6.1.1 define `message` **only** when the
        // argument is not undefined, so `new Error()` and `Error()` have no own
        // `message` at all — `hasOwnProperty('message')` is false and
        // `.message` is whatever the prototype chain answers, which for a
        // subclass whose prototype carries one is that value and not "".
        // `js_make_error` installs the property (an error the engine throws
        // needs one, since it has no script-visible argument), so the
        // constructor asks for a bare error and defines it itself.
        JsValue ctor = js_make_native(name, 1, [kind](Args args) {
            const JsValue& message = js_arg(args, 0);
            // The default prototype comes from GetPrototypeFromConstructor:
            // the newTarget's realm when it has one of its own to answer
            // with, not whichever realm happens to be current.
            JsValue error = js_make_bare_error(kind, JsValue::default_proto_realm());
            if (!message.is_undefined()) {
                error.define_property("message", JsValue::make_string(js_to_string(message)),
                                      PropertyMap::Hidden);
            }
            const JsValue& options = js_arg(args, 1);
            if (options.is_object_like() && options.has_property("cause")) {
                error.define_property("cause", options.get_property("cause"), PropertyMap::Hidden);
            }
            return error;
        });
        ctor.define_property("prototype", js_object_value(proto), 0);
        js_define_hidden(proto, "constructor", ctor);
        js_define_hidden(proto, "name", JsValue::make_string(name));
        js_define_hidden(proto, "message", JsValue::make_string(""));
        if (i == 0) {
            js_define_method(proto, "toString", 0, [](Args) {
                JsValue error = self();
                if (!error.is_object_like()) js_throw_type_error("Error.prototype.toString called on non-object");
                JsValue name_value = error.get_property("name");
                JsValue message_value = error.get_property("message");
                std::string error_name = name_value.is_undefined() ? "Error" : js_to_string(name_value);
                std::string message = message_value.is_undefined() ? "" : js_to_string(message_value);
                if (error_name.empty()) return JsValue::make_string(message);
                if (message.empty()) return JsValue::make_string(error_name);
                return JsValue::make_string(error_name + ": " + message);
            });
            // V8-specific but called unconditionally by a lot of library code.
            js_define_method(ctor, "captureStackTrace", 1, [](Args args) {
                JsValue target = js_arg(args, 0);
                // Nothing to install: `stack` is the inherited accessor on
                // Error.prototype, reported from the [[ErrorData]] slot, so a
                // target that has the slot already answers the same text. A
                // target that is not an error gets an ordinary own property
                // through the same setter an assignment would use.
                if (target.is_object_like() && !target.has_own_property("stack")) {
                    JsValue text = JsValue::make_string(js_describe_thrown(target) + "\n    at <anonymous>");
                    target.set_property("stack", text);
                }
                return JsValue::make_undefined();
            });
            // ES2025 §20.5.2.1 Error.isError — true iff the value has
            // [[ErrorData]] (klass Error). DOMException now has its own klass
            // so it is not counted.
            js_define_method(ctor, "isError", 1, [](Args args) {
                const JsValue& value = js_arg(args, 0);
                if (!value.is_object_like() || !value.object_val) return JsValue::make_boolean(false);
                return JsValue::make_boolean(value.object_val->klass == ObjectClass::Error);
            });
        }
        // `Object.getPrototypeOf(TypeError) === Error`. Code that asks whether
        // a constructor is an error type walks this chain (the
        // assert_throws_js of web-platform-tests does), and so does a lookup
        // of `TypeError.captureStackTrace`.
        if (i == 0) error_ctor = ctor;
        else js_set_prototype(ctor.function_cell(), error_ctor.as_prototype());
        realm.add_global(name, ctor);
    }

    // ---- AggregateError -----------------------------------------------------
    // §20.5.7.1. The eighth error type, and the only one that is not a kind
    // in `JsErrorKind`: its own value is a list, which the others have no
    // place for, and it is made by this file rather than by the realm's
    // constructor (see JsIntrinsics::aggregate_error_prototype).
    JsObject* proto = realm.aggregate_error_prototype();
    JsValue aggregate_ctor = js_make_native("AggregateError", 2, [](Args args) {
        // 2. Let message be ? ToString(message), when it is present: before
        //    the errors are iterated, as the standard orders the steps.
        const JsValue& message = js_arg(args, 1);
        const bool has_message = !message.is_undefined();
        std::string message_text;
        if (has_message) message_text = js_to_string(message);
        // 3. IterableToList(errors): a TypeError when it has no iterator, and
        //    the iterator is closed if reading it throws.
        std::vector<JsValue> list = js_iterable_to_vector(js_arg(args, 0));
        // 4-5. The object, with [[AggregateErrors]] and [[ErrorData]]. The
        //      prototype is the constructor's, so `new sub()` is an instance
        //      of sub and of AggregateError.
        // The cell is made here rather than by js_make_error, which always
        // defines `message`: §20.5.7.1 step 4 gives one only when the
        // argument was not undefined, and the harness of test262 checks it.
        JsObject* cell = Heap::default_heap().allocate_object();
        cell->klass = ObjectClass::Error;
        // §20.5.7.1 step 5 through OrdinaryCreateFromConstructor: when
        // newTarget's `prototype` is not an object below, the intrinsic
        // comes from newTarget's realm (JsValue::default_proto_realm), not
        // the current one.
        cell->prototype = JsValue::default_proto_realm()->aggregate_error_prototype();
        const JsValue* target = JsValue::current_new_target();
        if (target && target->is_object_like()) {
            JsValue prototype = target->get_property("prototype");
            if (prototype.is_object_like()) cell->prototype = prototype.object_val.get();
        }
        JsValue error = JsValue::make_object(cell);
        if (has_message) error.define_property("message", JsValue::make_string(message_text), PropertyMap::Hidden);
        // 6. InstallErrorCause(options).
        const JsValue& options = js_arg(args, 2);
        if (options.is_object_like() && options.has_property("cause")) {
            error.define_property("cause", options.get_property("cause"), PropertyMap::Hidden);
        }
        // 7. CreateNonEnumerableDataPropertyOrThrow(O, "errors", errorsList).
        error.define_property("errors", JsValue::make_array(std::move(list)), PropertyMap::Hidden);
        return error;
    });
    aggregate_ctor.define_property("prototype", js_object_value(proto), 0);
    js_define_hidden(proto, "constructor", aggregate_ctor);
    js_define_hidden(proto, "name", JsValue::make_string("AggregateError"));
    js_define_hidden(proto, "message", JsValue::make_string(""));
    // `Object.getPrototypeOf(AggregateError) === Error`, as for the other six.
    js_set_prototype(aggregate_ctor.function_cell(), error_ctor.as_prototype());
    realm.add_global("AggregateError", aggregate_ctor);

    // ---- SuppressedError, DisposableStack, AsyncDisposableStack ------------
    install_resource_management_builtins(realm, error_ctor);
}

} // namespace litebird
