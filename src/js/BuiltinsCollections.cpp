// Map, Set, WeakMap and WeakSet.
//
// Keys compare with SameValueZero: 1 and "1" are different keys, NaN equals
// NaN, and objects are keyed by identity. Entries keep insertion order, and an
// iterator stays valid while entries are added or deleted under it.

#include "litebird/js/JsBuiltins.hpp"
#include "litebird/js/BigInt.hpp"
#include "litebird/js/Heap.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>
#include <unordered_map>

namespace litebird {

namespace {

using Args = const std::vector<JsValue>&;

JsValue self() { return JsValue::current_this(); }

struct CollectionData {
    struct Entry {
        JsValue key;
        JsValue value;
        bool deleted{false};
    };

    // A cursor is registered only while its iterator can still produce a
    // value. Its slot makes unregistering a finished iterator constant-time:
    // removing it must not turn a run of short, completed loops into a scan
    // of every cursor that came before it.
    struct Cursor {
        static constexpr size_t kUnregistered = static_cast<size_t>(-1);
        size_t position{0};
        size_t slot{kUnregistered};
    };

    std::vector<Entry> entries;
    std::unordered_map<std::string, size_t> index;      // hash key -> position in `entries`
    size_t live{0};
    std::vector<std::weak_ptr<Cursor>> cursors;         // positions held by iterators that may resume
    static constexpr size_t kCursorPruneMinimum = 64;
    size_t cursor_prune_at{kCursorPruneMinimum};

    /// A string that is equal for two keys exactly when SameValueZero says so.
    static std::string hash_key(const JsValue& key) {
        switch (key.type) {
            case JsType::Undefined: return "u";
            case JsType::Null: return "l";
            case JsType::Boolean: return key.bool_val ? "b1" : "b0";
            case JsType::Number:
                if (std::isnan(key.number_val)) return "nNaN";
                if (key.number_val == 0.0) return "n0";         // +0 and -0 are the same key
                return "n" + js_number_to_string(key.number_val);
            case JsType::String: return "s" + key.string_val.str();
            case JsType::Symbol: return "y" + key.string_val.str();
            case JsType::BigInt: {
                // By mathematical value, like every other equality: `m.set(1n)`
                // and `m.get(10n ** 3n)` are one entry only when the digits
                // say so. The decimal form is that value's own spelling.
                const BigIntData* digits = key.big_int_value();
                return digits ? "g" + bigint_to_string(*digits) : "g?";
            }
            default: {
                char buffer[32];
                std::snprintf(buffer, sizeof(buffer), "o%p", key.identity());
                return buffer;
            }
        }
    }

    Entry* find(const JsValue& key) {
        auto it = index.find(hash_key(key));
        return it == index.end() ? nullptr : &entries[it->second];
    }

    void set(const JsValue& key, const JsValue& value) {
        std::string hash = hash_key(key);
        auto it = index.find(hash);
        if (it != index.end()) {
            entries[it->second].value = value;
            return;
        }
        Entry entry;
        // -0 is stored as +0, as the specification requires.
        entry.key = (key.type == JsType::Number && key.number_val == 0.0) ? JsValue::make_number(0) : key;
        entry.value = value;
        index.emplace(std::move(hash), entries.size());
        entries.push_back(std::move(entry));
        ++live;
    }

    bool remove(const JsValue& key) {
        auto it = index.find(hash_key(key));
        if (it == index.end()) return false;
        Entry& entry = entries[it->second];
        entry.deleted = true;
        entry.key = JsValue::make_undefined();
        entry.value = JsValue::make_undefined();
        index.erase(it);
        --live;
        compact_if_worthwhile();
        return true;
    }

    void schedule_cursor_prune() {
        if (cursors.size() < kCursorPruneMinimum) {
            cursor_prune_at = kCursorPruneMinimum;
        } else if (cursors.size() > std::numeric_limits<size_t>::max() / 2) {
            cursor_prune_at = std::numeric_limits<size_t>::max();
        } else {
            cursor_prune_at = cursors.size() * 2;
        }
    }

    /// Drop abandoned cursors and repair each live cursor's vector slot.
    /// This is called only at geometrically growing sizes, so a collection
    /// whose abandoned iterators have not been collected yet costs O(n) work
    /// in total over n new cursors, not a growing scan on every new cursor.
    void prune_expired_cursors() {
        std::vector<std::weak_ptr<Cursor>> still_alive;
        still_alive.reserve(cursors.size());
        for (auto& weak : cursors) {
            if (auto cursor = weak.lock()) {
                cursor->slot = still_alive.size();
                still_alive.push_back(std::move(weak));
            }
        }
        cursors = std::move(still_alive);
        schedule_cursor_prune();
    }

    /// A completed iterator can never resume: js_make_iterator latches its
    /// first done result. Remove its cursor now instead of waiting for a GC
    /// cycle to turn its weak pointer into an expired one.
    void release_cursor(const std::shared_ptr<Cursor>& cursor) {
        if (cursor->slot == Cursor::kUnregistered) return;
        const size_t slot = cursor->slot;
        const size_t last = cursors.size() - 1;
        if (slot != last) {
            cursors[slot] = std::move(cursors[last]);
            if (auto moved = cursors[slot].lock()) moved->slot = slot;
        }
        cursors.pop_back();
        cursor->slot = Cursor::kUnregistered;
        schedule_cursor_prune();
    }

    void clear() {
        // Iterators positioned anywhere are now past the old entries. Retain
        // only cursors that can still be asked for a next result, and give
        // each one a slot in the compacted registry.
        std::vector<std::weak_ptr<Cursor>> still_alive;
        still_alive.reserve(cursors.size());
        for (auto& weak : cursors) {
            if (auto cursor = weak.lock()) {
                cursor->position = 0;
                cursor->slot = still_alive.size();
                still_alive.push_back(std::move(weak));
            }
        }
        cursors = std::move(still_alive);
        schedule_cursor_prune();
        entries.clear();
        index.clear();
        live = 0;
    }

    /// Drops tombstones once they dominate, remapping every live iterator so
    /// it still points at the same logical position.
    void compact_if_worthwhile() {
        const size_t dead = entries.size() - live;
        if (dead < 32 || dead < live) return;

        std::vector<size_t> new_position(entries.size() + 1, 0);
        size_t next = 0;
        for (size_t i = 0; i < entries.size(); ++i) {
            new_position[i] = next;
            if (!entries[i].deleted) ++next;
        }
        new_position[entries.size()] = next;

        std::vector<std::weak_ptr<Cursor>> still_alive;
        still_alive.reserve(cursors.size());
        for (auto& weak : cursors) {
            if (auto cursor = weak.lock()) {
                cursor->position = new_position[std::min(cursor->position, entries.size())];
                cursor->slot = still_alive.size();
                still_alive.push_back(std::move(weak));
            }
        }
        cursors = std::move(still_alive);
        schedule_cursor_prune();

        std::vector<Entry> packed;
        packed.reserve(live);
        index.clear();
        for (auto& entry : entries) {
            if (entry.deleted) continue;
            index.emplace(hash_key(entry.key), packed.size());
            packed.push_back(std::move(entry));
        }
        entries = std::move(packed);
    }

    std::shared_ptr<Cursor> new_cursor() {
        if (cursors.size() >= cursor_prune_at) prune_expired_cursors();
        auto cursor = std::make_shared<Cursor>();
        cursor->slot = cursors.size();
        cursors.push_back(cursor);
        return cursor;
    }
};

// ---------------------------------------------------------------------------
// What a structured clone needs
// ---------------------------------------------------------------------------
//
// The anonymous namespace ends here so that these three can be declared in
// JsBuiltins.hpp; the rest of the file's helpers stay private.


// The collector finds a weak entry's key unreachable and asks this to take
// the entry out. `owner` is the CollectionData the trace reported; a pointer
// that is not one of ours is refused rather than cast, because the collector
// calls this for every weak collection it saw and has no way to check.
bool drop_weak_entry(void* owner, const JsValue& key) {
    if (!owner) return false;
    auto* data = static_cast<CollectionData*>(owner);
    return data->remove(key);
}

/// Registers the dropper once, on first construction of any collection.
void ensure_weak_dropper() {
    static const bool registered = [] {
        Heap::set_weak_entry_dropper({&drop_weak_entry});
        return true;
    }();
    (void)registered;
}

} // namespace

bool is_keyed_collection(const JsValue& value, bool& entries) {
    if (value.type != JsType::Object || !value.object_val || !value.object_val->internal) return false;
    const ObjectClass klass = value.object_val->klass;
    // A WeakMap and a WeakSet are deliberately not here: the standard refuses
    // to clone one, and reading its entries would be the one thing they exist
    // to prevent.
    if (klass == ObjectClass::Map) { entries = true; return true; }
    if (klass == ObjectClass::Set) { entries = false; return true; }
    return false;
}

bool collection_entries(const JsValue& value, bool& entries,
                        std::vector<std::pair<JsValue, JsValue>>& out) {
    out.clear();
    if (!is_keyed_collection(value, entries)) return false;
    auto data = std::static_pointer_cast<CollectionData>(value.object_val->internal);
    for (const auto& entry : data->entries) {
        if (entry.deleted) continue;
        out.emplace_back(entry.key, entries ? entry.value : entry.key);
    }
    return true;
}

JsValue make_collection_copy(bool entries, const std::vector<std::pair<JsValue, JsValue>>& items) {
    JsIntrinsics& realm = JsIntrinsics::get();
    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = entries ? realm.map_proto : realm.set_proto;
    cell->klass = entries ? ObjectClass::Map : ObjectClass::Set;
    auto data = std::make_shared<CollectionData>();
    cell->internal = data;
    JsValue copy = JsValue::make_object(cell);
    for (const auto& [key, value] : items) data->set(key, value);
    return copy;
}

void add_collection_copy_entry(const JsValue& collection, const JsValue& key, const JsValue& value) {
    bool entries = false;
    if (!is_keyed_collection(collection, entries)) return;
    auto data = std::static_pointer_cast<CollectionData>(collection.object_val->internal);
    data->set(key, entries ? value : key);
}

namespace {

std::shared_ptr<CollectionData> data_of(const JsValue& value, ObjectClass klass, const char* name) {
    if (!value.object_val || value.object_val->klass != klass || !value.object_val->internal) {
        js_throw_type_error(std::string("Method ") + name + " called on incompatible receiver " +
                            js_describe_thrown(value));
    }
    return std::static_pointer_cast<CollectionData>(value.object_val->internal);
}
/// §24.1.1.1 and its three siblings: `Map`, `Set`, `WeakMap` and `WeakSet` are
/// constructible and not callable. `Map()` built an empty map here, where V8
/// refuses with `Constructor Map requires 'new'`. Only the call is refused: a
/// derived construction and `Reflect.construct` both set
/// `current_is_construct()`, so both go on working (see
/// JsValue::current_requires_new).
void require_new(const char* name) {
    if (JsValue::current_requires_new()) {
        js_throw_type_error(std::string("Constructor ") + name + " requires 'new'");
    }
}


JsValue make_collection(ObjectClass klass, JsObject* proto, const JsValue* derived = nullptr) {
    ensure_weak_dropper();
    JsObject* cell = (derived && derived->object_val) ? derived->object_val.get()
                                                       : Heap::default_heap().allocate_object();
    // A derived constructor already received an object with new.target's
    // prototype. Keep it; a plain native construction starts at its intrinsic
    // prototype (or the one Reflect.construct supplied).
    if (!derived || !derived->object_val) cell->prototype = proto;
    cell->klass = klass;
    auto data = std::make_shared<CollectionData>();
    cell->internal = data;
    // The entries live outside the property table; tell the collector about them.
    std::weak_ptr<CollectionData> weak = data;
    // A Map or Set holds its entries the ordinary way. A WeakMap or WeakSet
    // does not: its value is reachable only through its key, so the key is
    // marked and the pair becomes an ephemeron the collector replays once the
    // mark settles (Phase 931). Marking the value here would make every entry
    // live as long as the collection does, which is the opposite of weak.
    const bool is_weak = klass == ObjectClass::WeakMap || klass == ObjectClass::WeakSet;
    const bool key_only = klass == ObjectClass::WeakSet;
    cell->trace_extra = [weak, is_weak, key_only](Heap& heap) {
        if (auto d = weak.lock()) {
            // After `class X extends Map` two cells share these entries.
            if (!heap.first_visit(d.get())) return;
            for (const auto& entry : d->entries) {
                if (entry.deleted) continue;
                if (!is_weak) {
                    heap.mark_value(entry.key);
                    heap.mark_value(entry.value);
                    continue;
                }
                // The counting pass still counts the entry: the handle in the
                // table is a real owner, and a count that skipped it would
                // leave the entry's cell looking externally held, which makes
                // it a root and keeps it alive for good. What changes is the
                // mark, which must not reach a weak key -- reaching it is the
                // whole question the drain is trying to answer.
                if (heap.counting()) {
                    heap.mark_value(entry.key);
                    heap.mark_value(entry.value);
                } else {
                    if (key_only) {
                        // A WeakSet reports its key alone: the member is the
                        // value of nothing, so only the ephemeron applies.
                        heap.mark_ephemeron(entry.key, entry.key, d.get());
                    } else {
                        heap.mark_ephemeron(entry.key, entry.value, d.get());
                    }
                }
            }
        }
    };
    return JsValue::make_object(cell);
}

/// CanBeHeldWeakly (§6.1.5 / §24.3.3, symbols since ES2023): an object or
/// function, or a symbol that is not in the GlobalSymbolRegistry. `Symbol.for`
/// keys carry the "@@for:" prefix while `Symbol()` mints "@@sym:N" and
/// well-known symbols carry their own "@@..." names (see BuiltinsObject.cpp);
/// `string_val` is the symbol's unique key, so two `Symbol('a')` never meet.
bool can_be_held_weakly(const JsValue& key) {
    if (key.type == JsType::Symbol) {
        return key.string_val.view().substr(0, 6) != "@@for:";
    }
    return key.is_object_like();
}

void require_weak_key(const JsValue& key, const char* what) {
    if (!can_be_held_weakly(key)) js_throw_type_error(std::string("Invalid value used ") + what);
}

/// §24.1.3.10 and its Set/WeakMap/WeakSet siblings: `@@toStringTag` is
/// non-writable, non-enumerable and configurable (`js_define_hidden` sets
/// Writable through PropertyMap::Hidden).
void define_collection_tag(JsObject* proto, const char* tag) {
    auto& entry = proto->properties.entry("@@toStringTag");
    entry.second = JsValue::make_string(tag);
    entry.flags = PropertyMap::Configurable;
}

/// Like `js_define_getter`, with the accessor's own `name` ("get size"),
/// which `Object.getOwnPropertyDescriptor(P, "size").get.name` exposes.
void define_named_getter(JsObject* proto, const char* name, const char* getter_name,
                         JsValue::NativeFn getter) {
    JsValue getter_fn = js_make_native(getter_name, 0, std::move(getter));
    getter_fn.mark_not_constructor();
    auto& entry = proto->properties.entry(name);
    entry.second = std::move(getter_fn);
    entry.setter.reset();
    entry.flags = PropertyMap::Configurable | PropertyMap::Accessor;
    proto->has_accessors = true;
}

enum class IterKind { Keys, Values, Entries };

JsValue make_collection_iterator(const JsValue& collection, const std::shared_ptr<CollectionData>& data,
                                 IterKind kind, JsObject* proto) {
    auto cursor = data->new_cursor();
    return js_make_iterator([data, cursor, kind](const std::vector<JsValue>&, JsValue& value) {
        while (cursor->position < data->entries.size()) {
            const auto& entry = data->entries[(cursor->position)++];
            if (entry.deleted) continue;
            switch (kind) {
                case IterKind::Keys: value = entry.key; break;
                case IterKind::Values: value = entry.value; break;
                case IterKind::Entries: value = JsValue::make_array({entry.key, entry.value}); break;
            }
            return true;
        }
        data->release_cursor(cursor);
        return false;
    }, {collection}, proto);
}

struct CursorGuard {
    std::shared_ptr<CollectionData> data;
    std::shared_ptr<CollectionData::Cursor> cursor;
    explicit CursorGuard(std::shared_ptr<CollectionData> d)
        : data(std::move(d)), cursor(data->new_cursor()) {}
    ~CursorGuard() { data->release_cursor(cursor); }
    CursorGuard(const CursorGuard&) = delete;
    CursorGuard& operator=(const CursorGuard&) = delete;
};

struct SetRecord {
    JsValue set;
    double size;
    JsValue has;
    JsValue keys;
};

struct SetIteratorRecord {
    JsValue iterator;
    JsValue next_method;
};

JsValue canonicalize_key(const JsValue& value) {
    if (value.type == JsType::Number && value.number_val == 0.0) {
        return JsValue::make_number(0.0);
    }
    return value;
}

SetRecord get_set_record(const JsValue& obj) {
    if (!obj.is_object_like()) {
        js_throw_type_error("Set operation argument is not an object");
    }
    JsValue raw_size = obj.get_property("size");
    double num_size = js_to_number(raw_size);
    if (std::isnan(num_size)) {
        js_throw_type_error("Set size is NaN");
    }
    double int_size = js_to_integer(num_size);
    if (int_size == 0.0) int_size = 0.0;
    if (int_size < 0.0) {
        js_throw_range_error("Set size cannot be negative");
    }
    JsValue has = obj.get_property("has");
    if (!has.is_function()) {
        js_throw_type_error("Set-like object must have a callable 'has' property");
    }
    JsValue keys = obj.get_property("keys");
    if (!keys.is_function()) {
        js_throw_type_error("Set-like object must have a callable 'keys' property");
    }
    return {obj, int_size, has, keys};
}

SetIteratorRecord get_iterator_from_method(const JsValue& obj, const JsValue& method) {
    JsValue iter = method.call_with_this(obj, {});
    if (!iter.is_object_like()) {
        js_throw_type_error("Iterator is not an object");
    }
    JsValue next_method = iter.get_property("next");
    return {iter, next_method};
}

bool iterator_step_value(const SetIteratorRecord& record, JsValue& out_value) {
    if (!record.next_method.is_function()) {
        js_throw_type_error("Iterator 'next' is not a function");
    }
    JsValue step = record.next_method.call_with_this(record.iterator, {});
    if (!step.is_object_like()) {
        js_throw_type_error("Iterator result is not an object");
    }
    if (step.get_property("done").is_truthy()) {
        return false;
    }
    out_value = step.get_property("value");
    return true;
}

void iterator_close_normal(const JsValue& iterator) {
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

void copy_live_entries(const CollectionData& src, CollectionData& dst) {
    dst.entries.reserve(src.live);
    for (const auto& entry : src.entries) {
        if (entry.deleted) continue;
        dst.set(entry.key, entry.key);
    }
}

} // namespace

void install_collection_builtins(JsIntrinsics& realm) {
    // ---- Map --------------------------------------------------------------
    JsObject* mp = realm.map_proto;
    JsValue map_ctor = js_make_native("Map", 0, [](Args args) {
        require_new("Map");
        // In a derived construction this is the object with new.target's
        // prototype. Under Reflect.construct it also performs that one
        // prototype lookup, so do it before any user code runs.
        const JsValue* derived_ptr = JsValue::current_is_construct() ? JsValue::current_derived_this() : nullptr;
        JsValue derived_holder;
        if (derived_ptr) derived_holder = *derived_ptr;
        JsValue map = make_collection(ObjectClass::Map, JsValue::default_proto_realm()->map_proto,
                                      derived_ptr ? &derived_holder : nullptr);
        const JsValue& source = js_arg(args, 0);
        if (!source.is_nullish()) {
            // Get once, before asking the source for its iterator. It is a
            // method of the new instance, so a subclass override is observed.
            JsValue adder = map.get_property("set");
            if (!adder.is_function()) js_throw_type_error("Map constructor: set is not a function");
            js_iterate(source, [&](const JsValue& entry) {
                if (!entry.is_object_like()) js_throw_type_error("Iterator value is not an entry object");
                js_call(adder, map, {entry.get_property("0"), entry.get_property("1")});
                return true;
            });
        }
        return map;
    });
    map_ctor.define_property("prototype", js_object_value(mp), 0);
    js_define_hidden(mp, "constructor", map_ctor);
    define_collection_tag(mp, "Map");
    {
        // Map_ctor[Symbol.species] (§24.1.2.5, §24.2.2.5): the constructor itself.
        JsValue species_getter = js_make_native("get [Symbol.species]", 0, [](Args) { return JsValue::current_this(); });
        species_getter.function_cell()->not_constructor = true;
        map_ctor.define_accessor(kSymbolSpeciesKey, species_getter, JsValue::make_undefined(),
                           PropertyMap::Configurable);
    }


    js_define_method(mp, "get", 1, [](Args args) {
        auto* entry = data_of(self(), ObjectClass::Map, "Map.prototype.get")->find(js_arg(args, 0));
        return entry ? entry->value : JsValue::make_undefined();
    });
    js_define_method(mp, "set", 2, [](Args args) {
        JsValue map = self();
        data_of(map, ObjectClass::Map, "Map.prototype.set")->set(js_arg(args, 0), js_arg(args, 1));
        return map;
    });
    js_define_method(mp, "has", 1, [](Args args) {
        return JsValue::make_boolean(data_of(self(), ObjectClass::Map, "Map.prototype.has")->find(js_arg(args, 0)) != nullptr);
    });
    js_define_method(mp, "delete", 1, [](Args args) {
        return JsValue::make_boolean(data_of(self(), ObjectClass::Map, "Map.prototype.delete")->remove(js_arg(args, 0)));
    });
    js_define_method(mp, "clear", 0, [](Args) {
        data_of(self(), ObjectClass::Map, "Map.prototype.clear")->clear();
        return JsValue::make_undefined();
    });
    js_define_method(mp, "getOrInsert", 2, [](Args args) {
        auto data = data_of(self(), ObjectClass::Map, "Map.prototype.getOrInsert");
        JsValue key = js_arg(args, 0);
        if (auto* entry = data->find(key)) return entry->value;
        JsValue defaultValue = js_arg(args, 1);
        data->set(key, defaultValue);
        return defaultValue;
    });
    js_define_method(mp, "getOrInsertComputed", 2, [](Args args) {
        auto data = data_of(self(), ObjectClass::Map, "Map.prototype.getOrInsertComputed");
        // IsCallable is asked before the key lookup: a present key does not
        // excuse a non-callable callbackfn. The callback receives the
        // canonical key (+0, never -0), and set() overwrites any same-key
        // write the callback itself made.
        const JsValue callback = js_arg(args, 1);
        if (!callback.is_function()) js_throw_type_error("Map.prototype.getOrInsertComputed: callback is not a function");
        JsValue key = canonicalize_key(js_arg(args, 0));
        if (auto* entry = data->find(key)) return entry->value;
        JsValue computed = callback.call_with_this(JsValue::make_undefined(), {key});
        data->set(key, computed);
        return computed;
    });
    define_named_getter(mp, "size", "get size", [](Args) {
        return JsValue::make_number(static_cast<double>(data_of(self(), ObjectClass::Map, "get Map.prototype.size")->live));
    });
    js_define_method(mp, "forEach", 1, [](Args args) {
        JsValue map = self();
        auto data = data_of(map, ObjectClass::Map, "Map.prototype.forEach");
        JsValue callback = js_arg(args, 0);
        if (!callback.is_function()) js_throw_type_error("Map.prototype.forEach: callback is not a function");
        const JsValue this_arg = js_arg(args, 1);
        auto cursor = data->new_cursor();
        try {
            while (cursor->position < data->entries.size()) {
                // Copy: the callback may delete or add entries.
                auto entry = data->entries[(cursor->position)++];
                if (entry.deleted) continue;
                callback.call_with_this(this_arg, {entry.value, entry.key, map});
            }
        } catch (...) {
            data->release_cursor(cursor);
            throw;
        }
        data->release_cursor(cursor);
        return JsValue::make_undefined();
    });
    auto map_iter = [](IterKind kind, const char* name) {
        return [kind, name](Args) {
            JsValue map = self();
            return make_collection_iterator(map, data_of(map, ObjectClass::Map, name), kind,
                                            JsIntrinsics::get().map_iterator_proto);
        };
    };
    js_define_method(mp, "keys", 0, map_iter(IterKind::Keys, "Map.prototype.keys"));
    js_define_method(mp, "values", 0, map_iter(IterKind::Values, "Map.prototype.values"));
    // `Map.prototype[Symbol.iterator]` is the same function object as
    // `Map.prototype.entries`, and its name is "entries": `Map.prototype.entries`
    // and the @@iterator method are one function in the language, not two that
    // iterate alike.
    JsValue map_entries = js_make_native("entries", 0, map_iter(IterKind::Entries, "Map.prototype.entries"));
    map_entries.mark_not_constructor();
    js_define_hidden(mp, "entries", map_entries);
    js_define_hidden(mp, kIteratorKey, map_entries);
    js_define_hidden(mp, "Symbol.iterator", map_entries);
    js_install_iterator_prototype(JsIntrinsics::get().map_iterator_proto, "Map Iterator");
    js_define_method(map_ctor, "groupBy", 2, [](Args args) {
        // GroupBy (§7.3.27) steps 1-2: RequireObjectCoercible(items) and
        // IsCallable(callbackfn) run before GetIterator, so an empty source
        // still refuses a null or non-callable callback.
        if (js_arg(args, 0).is_nullish()) js_throw_type_error("Map.groupBy: items is null or undefined");
        const JsValue callback = js_arg(args, 1);
        if (!callback.is_function()) js_throw_type_error("Map.groupBy: callback is not a function");
        JsValue map = make_collection(ObjectClass::Map, JsIntrinsics::get().map_proto);
        auto data = data_of(map, ObjectClass::Map, "Map.groupBy");
        double index = 0;
        js_iterate(js_arg(args, 0), [&](const JsValue& item) {
            JsValue key = js_call(callback, JsValue(), {item, JsValue::make_number(index++)});
            auto* entry = data->find(key);
            if (!entry) {
                data->set(key, JsValue::make_array());
                entry = data->find(key);
            }
            entry->value.object_val->array_elements.push_back(item);
            return true;
        });
        return map;
    });
    realm.add_global("Map", map_ctor);

    // ---- Set --------------------------------------------------------------
    JsObject* sp = realm.set_proto;
    JsValue set_ctor = js_make_native("Set", 0, [](Args args) {
        require_new("Set");
        // As for Map, let current_derived_this() make (and retain) the
        // new.target-prototype object before a source or override can run.
        const JsValue* derived_ptr = JsValue::current_is_construct() ? JsValue::current_derived_this() : nullptr;
        JsValue derived_holder;
        if (derived_ptr) derived_holder = *derived_ptr;
        JsValue set = make_collection(ObjectClass::Set, JsValue::default_proto_realm()->set_proto,
                                      derived_ptr ? &derived_holder : nullptr);
        const JsValue& source = js_arg(args, 0);
        if (!source.is_nullish()) {
            JsValue adder = set.get_property("add");
            if (!adder.is_function()) js_throw_type_error("Set constructor: add is not a function");
            js_iterate(source, [&](const JsValue& item) {
                js_call(adder, set, {item});
                return true;
            });
        }
        return set;
    });
    set_ctor.define_property("prototype", js_object_value(sp), 0);
    js_define_hidden(sp, "constructor", set_ctor);
    define_collection_tag(sp, "Set");
    {
        // Set_ctor[Symbol.species] (§24.1.2.5, §24.2.2.5): the constructor itself.
        JsValue species_getter = js_make_native("get [Symbol.species]", 0, [](Args) { return JsValue::current_this(); });
        species_getter.function_cell()->not_constructor = true;
        set_ctor.define_accessor(kSymbolSpeciesKey, species_getter, JsValue::make_undefined(),
                           PropertyMap::Configurable);
    }


    js_define_method(sp, "add", 1, [](Args args) {
        JsValue set = self();
        data_of(set, ObjectClass::Set, "Set.prototype.add")->set(js_arg(args, 0), js_arg(args, 0));
        return set;
    });
    js_define_method(sp, "has", 1, [](Args args) {
        return JsValue::make_boolean(data_of(self(), ObjectClass::Set, "Set.prototype.has")->find(js_arg(args, 0)) != nullptr);
    });
    js_define_method(sp, "delete", 1, [](Args args) {
        return JsValue::make_boolean(data_of(self(), ObjectClass::Set, "Set.prototype.delete")->remove(js_arg(args, 0)));
    });
    js_define_method(sp, "clear", 0, [](Args) {
        data_of(self(), ObjectClass::Set, "Set.prototype.clear")->clear();
        return JsValue::make_undefined();
    });
    define_named_getter(sp, "size", "get size", [](Args) {
        return JsValue::make_number(static_cast<double>(data_of(self(), ObjectClass::Set, "get Set.prototype.size")->live));
    });
    js_define_method(sp, "forEach", 1, [](Args args) {
        JsValue set = self();
        auto data = data_of(set, ObjectClass::Set, "Set.prototype.forEach");
        JsValue callback = js_arg(args, 0);
        if (!callback.is_function()) js_throw_type_error("Set.prototype.forEach: callback is not a function");
        const JsValue this_arg = js_arg(args, 1);
        auto cursor = data->new_cursor();
        try {
            while (cursor->position < data->entries.size()) {
                auto entry = data->entries[(cursor->position)++];
                if (entry.deleted) continue;
                callback.call_with_this(this_arg, {entry.key, entry.key, set});
            }
        } catch (...) {
            data->release_cursor(cursor);
            throw;
        }
        data->release_cursor(cursor);
        return JsValue::make_undefined();
    });
    auto set_iter = [](IterKind kind, const char* name) {
        return [kind, name](Args) {
            JsValue set = self();
            return make_collection_iterator(set, data_of(set, ObjectClass::Set, name), kind,
                                            JsIntrinsics::get().set_iterator_proto);
        };
    };
    // `values`, `keys` and `Symbol.iterator` are one function object, named
    // "values"; only `entries` is another.
    JsValue set_values = js_make_native("values", 0, set_iter(IterKind::Keys, "Set.prototype.values"));
    set_values.mark_not_constructor();
    js_define_hidden(sp, "values", set_values);
    js_define_hidden(sp, "keys", set_values);
    js_define_hidden(sp, kIteratorKey, set_values);
    js_define_hidden(sp, "Symbol.iterator", set_values);
    js_define_method(sp, "entries", 0, set_iter(IterKind::Entries, "Set.prototype.entries"));
    js_define_method(sp, "union", 1, [](Args args) {
        auto O = data_of(self(), ObjectClass::Set, "Set.prototype.union");
        SetRecord set_rec = get_set_record(js_arg(args, 0));
        SetIteratorRecord keys_iter = get_iterator_from_method(set_rec.set, set_rec.keys);
        JsValue result = make_collection(ObjectClass::Set, JsIntrinsics::get().set_proto);
        auto result_data = data_of(result, ObjectClass::Set, "Set.prototype.union");
        copy_live_entries(*O, *result_data);
        JsValue next_val;
        while (iterator_step_value(keys_iter, next_val)) {
            next_val = canonicalize_key(next_val);
            if (!result_data->find(next_val)) {
                result_data->set(next_val, next_val);
            }
        }
        return result;
    });
    js_define_method(sp, "intersection", 1, [](Args args) {
        auto O = data_of(self(), ObjectClass::Set, "Set.prototype.intersection");
        SetRecord set_rec = get_set_record(js_arg(args, 0));
        JsValue result = make_collection(ObjectClass::Set, JsIntrinsics::get().set_proto);
        auto result_data = data_of(result, ObjectClass::Set, "Set.prototype.intersection");
        const double this_size = static_cast<double>(O->live);
        if (this_size <= set_rec.size) {
            CursorGuard guard(O);
            while (guard.cursor->position < O->entries.size()) {
                auto entry = O->entries[(guard.cursor->position)++];
                if (entry.deleted) continue;
                JsValue e = entry.key;
                if (set_rec.has.call_with_this(set_rec.set, {e}).is_truthy() && !result_data->find(e)) {
                    result_data->set(e, e);
                }
            }
        } else {
            SetIteratorRecord keys_iter = get_iterator_from_method(set_rec.set, set_rec.keys);
            JsValue next_val;
            while (iterator_step_value(keys_iter, next_val)) {
                next_val = canonicalize_key(next_val);
                if (O->find(next_val) != nullptr && !result_data->find(next_val)) {
                    result_data->set(next_val, next_val);
                }
            }
        }
        return result;
    });
    js_define_method(sp, "difference", 1, [](Args args) {
        auto O = data_of(self(), ObjectClass::Set, "Set.prototype.difference");
        SetRecord set_rec = get_set_record(js_arg(args, 0));
        JsValue result = make_collection(ObjectClass::Set, JsIntrinsics::get().set_proto);
        auto result_data = data_of(result, ObjectClass::Set, "Set.prototype.difference");
        copy_live_entries(*O, *result_data);
        const double this_size = static_cast<double>(O->live);
        if (this_size <= set_rec.size) {
            CursorGuard guard(result_data);
            while (guard.cursor->position < result_data->entries.size()) {
                auto entry = result_data->entries[(guard.cursor->position)++];
                if (entry.deleted) continue;
                JsValue e = entry.key;
                if (set_rec.has.call_with_this(set_rec.set, {e}).is_truthy()) {
                    result_data->remove(e);
                }
            }
        } else {
            SetIteratorRecord keys_iter = get_iterator_from_method(set_rec.set, set_rec.keys);
            JsValue next_val;
            while (iterator_step_value(keys_iter, next_val)) {
                next_val = canonicalize_key(next_val);
                result_data->remove(next_val);
            }
        }
        return result;
    });
    js_define_method(sp, "symmetricDifference", 1, [](Args args) {
        auto O = data_of(self(), ObjectClass::Set, "Set.prototype.symmetricDifference");
        SetRecord set_rec = get_set_record(js_arg(args, 0));
        SetIteratorRecord keys_iter = get_iterator_from_method(set_rec.set, set_rec.keys);
        JsValue result = make_collection(ObjectClass::Set, JsIntrinsics::get().set_proto);
        auto result_data = data_of(result, ObjectClass::Set, "Set.prototype.symmetricDifference");
        copy_live_entries(*O, *result_data);
        JsValue next_val;
        while (iterator_step_value(keys_iter, next_val)) {
            next_val = canonicalize_key(next_val);
            const bool in_o = (O->find(next_val) != nullptr);
            const bool in_result = (result_data->find(next_val) != nullptr);
            if (in_o) {
                if (in_result) result_data->remove(next_val);
            } else {
                if (!in_result) result_data->set(next_val, next_val);
            }
        }
        return result;
    });
    js_define_method(sp, "isSubsetOf", 1, [](Args args) {
        auto O = data_of(self(), ObjectClass::Set, "Set.prototype.isSubsetOf");
        SetRecord set_rec = get_set_record(js_arg(args, 0));
        if (static_cast<double>(O->live) > set_rec.size) {
            return JsValue::make_boolean(false);
        }
        CursorGuard guard(O);
        while (guard.cursor->position < O->entries.size()) {
            auto entry = O->entries[(guard.cursor->position)++];
            if (entry.deleted) continue;
            if (!set_rec.has.call_with_this(set_rec.set, {entry.key}).is_truthy()) {
                return JsValue::make_boolean(false);
            }
        }
        return JsValue::make_boolean(true);
    });
    js_define_method(sp, "isSupersetOf", 1, [](Args args) {
        auto O = data_of(self(), ObjectClass::Set, "Set.prototype.isSupersetOf");
        SetRecord set_rec = get_set_record(js_arg(args, 0));
        if (static_cast<double>(O->live) < set_rec.size) {
            return JsValue::make_boolean(false);
        }
        SetIteratorRecord keys_iter = get_iterator_from_method(set_rec.set, set_rec.keys);
        JsValue next_val;
        while (iterator_step_value(keys_iter, next_val)) {
            next_val = canonicalize_key(next_val);
            if (O->find(next_val) == nullptr) {
                iterator_close_normal(keys_iter.iterator);
                return JsValue::make_boolean(false);
            }
        }
        return JsValue::make_boolean(true);
    });
    js_define_method(sp, "isDisjointFrom", 1, [](Args args) {
        auto O = data_of(self(), ObjectClass::Set, "Set.prototype.isDisjointFrom");
        SetRecord set_rec = get_set_record(js_arg(args, 0));
        if (static_cast<double>(O->live) <= set_rec.size) {
            CursorGuard guard(O);
            while (guard.cursor->position < O->entries.size()) {
                auto entry = O->entries[(guard.cursor->position)++];
                if (entry.deleted) continue;
                if (set_rec.has.call_with_this(set_rec.set, {entry.key}).is_truthy()) {
                    return JsValue::make_boolean(false);
                }
            }
        } else {
            SetIteratorRecord keys_iter = get_iterator_from_method(set_rec.set, set_rec.keys);
            JsValue next_val;
            while (iterator_step_value(keys_iter, next_val)) {
                next_val = canonicalize_key(next_val);
                if (O->find(next_val) != nullptr) {
                    iterator_close_normal(keys_iter.iterator);
                    return JsValue::make_boolean(false);
                }
            }
        }
        return JsValue::make_boolean(true);
    });
    js_install_iterator_prototype(JsIntrinsics::get().set_iterator_proto, "Set Iterator");
    realm.add_global("Set", set_ctor);

    // ---- WeakMap and WeakSet ----------------------------------------------
    //
    // Keyed by object or non-registered symbol identity. Entries are held
    // strongly: nothing is reclaimed early, which is safe, just not
    // memory-optimal.
    JsObject* wmp = realm.weakmap_proto;
    JsValue weakmap_ctor = js_make_native("WeakMap", 0, [](Args args) {
        require_new("WeakMap");
        // As for Map and Set: keep new.target's object and its prototype
        // lookup ahead of any getter or iterator user code can run.
        const JsValue* derived_ptr = JsValue::current_is_construct() ? JsValue::current_derived_this() : nullptr;
        JsValue derived_holder;
        if (derived_ptr) derived_holder = *derived_ptr;
        JsValue map = make_collection(ObjectClass::WeakMap, JsValue::default_proto_realm()->weakmap_proto,
                                      derived_ptr ? &derived_holder : nullptr);
        const JsValue& source = js_arg(args, 0);
        if (!source.is_nullish()) {
            // §24.3.1.1 steps 5-7 and AddEntriesFromIterable (§7.4.14): read
            // `map.set` once, before asking the source for its iterator, and
            // refuse a non-callable one. Each entry is read "0" then "1" and
            // handed to `adder`: weak-key validation belongs to `set`, not to
            // this loop, so an override runs, "1" is read before any key
            // check, and a throw from either read or the call closes the
            // iterator in `js_iterate`.
            JsValue adder = map.get_property("set");
            if (!adder.is_function()) js_throw_type_error("WeakMap constructor: set is not a function");
            js_iterate(source, [&](const JsValue& entry) {
                if (!entry.is_object_like()) js_throw_type_error("Iterator value is not an entry object");
                const JsValue key = entry.get_property("0");
                const JsValue value = entry.get_property("1");
                js_call(adder, map, {key, value});
                return true;
            });
        }
        return map;
    });
    weakmap_ctor.define_property("prototype", js_object_value(wmp), 0);
    js_define_hidden(wmp, "constructor", weakmap_ctor);
    define_collection_tag(wmp, "WeakMap");
    js_define_method(wmp, "get", 1, [](Args args) {
        auto data = data_of(self(), ObjectClass::WeakMap, "WeakMap.prototype.get");
        if (!can_be_held_weakly(js_arg(args, 0))) return JsValue::make_undefined();
        auto* entry = data->find(js_arg(args, 0));
        return entry ? entry->value : JsValue::make_undefined();
    });
    js_define_method(wmp, "set", 2, [](Args args) {
        JsValue map = self();
        auto data = data_of(map, ObjectClass::WeakMap, "WeakMap.prototype.set");
        require_weak_key(js_arg(args, 0), "as weak map key");
        data->set(js_arg(args, 0), js_arg(args, 1));
        return map;
    });
    js_define_method(wmp, "has", 1, [](Args args) {
        auto data = data_of(self(), ObjectClass::WeakMap, "WeakMap.prototype.has");
        if (!can_be_held_weakly(js_arg(args, 0))) return JsValue::make_boolean(false);
        return JsValue::make_boolean(data->find(js_arg(args, 0)) != nullptr);
    });
    js_define_method(wmp, "delete", 1, [](Args args) {
        auto data = data_of(self(), ObjectClass::WeakMap, "WeakMap.prototype.delete");
        if (!can_be_held_weakly(js_arg(args, 0))) return JsValue::make_boolean(false);
        return JsValue::make_boolean(data->remove(js_arg(args, 0)));
    });
    js_define_method(wmp, "getOrInsert", 2, [](Args args) {
        auto data = data_of(self(), ObjectClass::WeakMap, "WeakMap.prototype.getOrInsert");
        JsValue key = js_arg(args, 0);
        require_weak_key(key, "as weak map key");
        if (auto* entry = data->find(key)) return entry->value;
        JsValue defaultValue = js_arg(args, 1);
        data->set(key, defaultValue);
        return defaultValue;
    });
    js_define_method(wmp, "getOrInsertComputed", 2, [](Args args) {
        auto data = data_of(self(), ObjectClass::WeakMap, "WeakMap.prototype.getOrInsertComputed");
        JsValue key = js_arg(args, 0);
        require_weak_key(key, "as weak map key");
        const JsValue callback = js_arg(args, 1);
        if (!callback.is_function()) js_throw_type_error("WeakMap.prototype.getOrInsertComputed: callback is not a function");
        if (auto* entry = data->find(key)) return entry->value;
        JsValue computed = callback.call_with_this(JsValue::make_undefined(), {key});
        data->set(key, computed);
        return computed;
    });
    realm.add_global("WeakMap", weakmap_ctor);

    JsObject* wsp = realm.weakset_proto;
    JsValue weakset_ctor = js_make_native("WeakSet", 0, [](Args args) {
        require_new("WeakSet");
        const JsValue* derived_ptr = JsValue::current_is_construct() ? JsValue::current_derived_this() : nullptr;
        JsValue derived_holder;
        if (derived_ptr) derived_holder = *derived_ptr;
        JsValue set = make_collection(ObjectClass::WeakSet, JsValue::default_proto_realm()->weakset_proto,
                                      derived_ptr ? &derived_holder : nullptr);
        const JsValue& source = js_arg(args, 0);
        if (!source.is_nullish()) {
            // §24.4.1.1: read `set.add` once, check IsCallable, then hand each
            // value to it; `WeakSet.prototype.add` itself checks the key, and
            // an override is called even for a primitive (and closes the
            // iterator when it throws).
            JsValue adder = set.get_property("add");
            if (!adder.is_function()) js_throw_type_error("WeakSet constructor: add is not a function");
            js_iterate(source, [&](const JsValue& item) {
                js_call(adder, set, {item});
                return true;
            });
        }
        return set;
    });
    weakset_ctor.define_property("prototype", js_object_value(wsp), 0);
    js_define_hidden(wsp, "constructor", weakset_ctor);
    define_collection_tag(wsp, "WeakSet");
    js_define_method(wsp, "add", 1, [](Args args) {
        JsValue set = self();
        auto data = data_of(set, ObjectClass::WeakSet, "WeakSet.prototype.add");
        require_weak_key(js_arg(args, 0), "in weak set");
        data->set(js_arg(args, 0), js_arg(args, 0));
        return set;
    });
    js_define_method(wsp, "has", 1, [](Args args) {
        auto data = data_of(self(), ObjectClass::WeakSet, "WeakSet.prototype.has");
        if (!can_be_held_weakly(js_arg(args, 0))) return JsValue::make_boolean(false);
        return JsValue::make_boolean(data->find(js_arg(args, 0)) != nullptr);
    });
    js_define_method(wsp, "delete", 1, [](Args args) {
        auto data = data_of(self(), ObjectClass::WeakSet, "WeakSet.prototype.delete");
        if (!can_be_held_weakly(js_arg(args, 0))) return JsValue::make_boolean(false);
        return JsValue::make_boolean(data->remove(js_arg(args, 0)));
    });
    realm.add_global("WeakSet", weakset_ctor);
}

} // namespace litebird
