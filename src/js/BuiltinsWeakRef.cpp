// WeakRef and FinalizationRegistry (ECMA-262 §26.1, §26.2, §9.10-§9.13).
//
// Both stand on the collector's weak-entry pass (Phase 931): what they hold
// weakly is counted like any other stored reference, is not marked, and is
// dropped when the mark settles without having reached it.
//
// What a script may observe is bounded by the job it runs in. Making a WeakRef
// and reading one put the target on the event loop's kept list, so that two
// reads in one job agree; the list is emptied when the job and its microtasks
// are over (EventLoop::keep_during_job). A cleanup callback is a task of its
// own and never runs inside the script whose garbage it is about.

#include "litebird/js/WeakStore.hpp"
#include "litebird/js/EventLoop.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/JsBuiltins.hpp"
#include <list>
#include <memory>
#include <string>
#include <unordered_map>

namespace litebird {

namespace {

using Args = const std::vector<JsValue>&;

struct WeakRefData : WeakStore {
    JsValue target;

    void drop(const JsValue&) override { target = JsValue::make_undefined(); }
};

struct RegistryData : std::enable_shared_from_this<RegistryData> {
    /// One `register` call: a [[Cells]] record.
    struct Cell : WeakStore {
        RegistryData* registry{nullptr};
        std::list<Cell>::iterator self;
        JsValue target;             // weak; undefined once it is collected
        JsValue held;               // strong
        JsValue token;              // weak; undefined when there is none
        std::string token_key;      // its key in `by_token`, empty when there is none
        bool collected{false};

        void drop(const JsValue& dead) override {
            // The target and the token are reported apart, and one object may
            // be both.
            if (!token_key.empty() && token.identity() == dead.identity()) registry->forget_token(*this);
            if (!collected && target.identity() == dead.identity()) {
                target = JsValue::make_undefined();
                collected = true;
                registry->ready.splice(registry->ready.end(), registry->waiting, self);
                registry->schedule();
            }
        }
    };

    JsValue cleanup;
    JsObject* object{nullptr};                                  // the registry's own cell
    std::list<Cell> waiting;                                    // the target is alive
    std::list<Cell> ready;                                      // it is not, and nobody has been told
    std::unordered_multimap<std::string, Cell*> by_token;       // for unregister()
    bool scheduled{false};

    static std::string key_of(const JsValue& token) {
        if (token.type == JsType::Symbol) return "y" + token.string_val.str();
        return "o" + std::to_string(reinterpret_cast<uintptr_t>(token.identity()));
    }

    /// The address of a dead token can be given to another object, so its key
    /// leaves the index with it.
    void forget_token(Cell& cell) {
        auto [first, last] = by_token.equal_range(cell.token_key);
        for (auto it = first; it != last; ++it) {
            if (it->second != &cell) continue;
            by_token.erase(it);
            break;
        }
        cell.token_key.clear();
        cell.token = JsValue::make_undefined();
    }

    /// HostEnqueueFinalizationRegistryCleanupJob: one task however many
    /// targets died. The task holds the registry, which roots the held values.
    /// Called from inside a collection, so it only queues.
    void schedule() {
        if (scheduled) return;
        scheduled = true;
        JsValue registry = js_object_value(object);
        EventLoop::default_loop().post_task([registry, data = shared_from_this()]() { data->run_cleanup(); },
                                            {js_roots({registry})});
    }

    /// CleanupFinalizationRegistry (§9.12). A callback that throws ends this
    /// job, and the cells it did not reach get another one.
    void run_cleanup() {
        JsScriptScope scope;
        scheduled = false;
        try {
            while (!ready.empty()) {
                Cell& cell = ready.front();
                if (!cell.token_key.empty()) forget_token(cell);
                const JsValue held = cell.held;
                ready.pop_front();
                cleanup.call_with_this(JsValue::make_undefined(), {held});
            }
        } catch (...) {
            if (!ready.empty()) schedule();
            throw;
        }
    }
};

/// The object being constructed: `new.target`'s when there is one to ask, and
/// otherwise a new one under `proto`. Asking can run a getter of the script's,
/// so it comes after the argument checks, as OrdinaryCreateFromConstructor does.
JsValue make_receiver(ObjectClass klass, JsObject* JsIntrinsics::* proto) {
    JsValue made;
    if (const JsValue* derived = JsValue::current_derived_this()) made = *derived;
    if (!made.object_val) {
        JsObject* cell = Heap::default_heap().allocate_object();
        cell->prototype = JsValue::default_proto_realm()->*proto;
        made = JsValue::make_object(cell);
    }
    made.object_val->klass = klass;
    return made;
}

void require_new(const char* name) {
    if (JsValue::current_requires_new())
        js_throw_type_error(std::string("Constructor ") + name + " requires 'new'");
}

template <typename Data>
std::shared_ptr<Data> data_of(const JsValue& value, ObjectClass klass, const char* name) {
    if (!value.object_val || value.object_val->klass != klass || !value.object_val->internal) {
        js_throw_type_error(std::string("Method ") + name + " called on incompatible receiver " +
                            js_describe_thrown(value));
    }
    return std::static_pointer_cast<Data>(value.object_val->internal);
}

[[noreturn]] void throw_bad_token(const JsValue& token) {
    js_throw_type_error("Invalid unregisterToken ('" + js_describe_thrown(token) + "')");
}

void define_tag(JsObject* proto, const char* tag) {
    auto& entry = proto->properties.entry("@@\x01toStringTag");
    entry.second = JsValue::make_string(tag);
    entry.flags = PropertyMap::Configurable;
}

} // namespace

void install_weak_ref_builtins(JsIntrinsics& realm) {
    ensure_weak_dropper();

    // ---- WeakRef ----------------------------------------------------------
    JsObject* wp = realm.weakref_proto;
    JsValue weakref_ctor = js_make_native("WeakRef", 1, [](Args args) {
        require_new("WeakRef");
        const JsValue target = js_arg(args, 0);
        if (!can_be_held_weakly(target)) js_throw_type_error("WeakRef: invalid target");
        JsValue made = make_receiver(ObjectClass::WeakRef, &JsIntrinsics::weakref_proto);
        ensure_weak_identity(target);
        auto data = std::make_shared<WeakRefData>();
        data->target = target;
        made.object_val->internal = data;
        std::weak_ptr<WeakRefData> weak = data;
        made.object_val->trace_extra = [weak](Heap& heap) {
            auto d = weak.lock();
            if (!d || d->target.is_undefined()) return;
            if (heap.counting()) heap.mark_value(d->target);
            else heap.mark_ephemeron(d->target, JsValue(), static_cast<WeakStore*>(d.get()));
        };
        EventLoop::default_loop().keep_during_job(target);
        return made;
    });
    weakref_ctor.define_property("prototype", js_object_value(wp), 0);
    js_define_hidden(wp, "constructor", weakref_ctor);
    js_define_method(wp, "deref", 0, [](Args) {
        auto data = data_of<WeakRefData>(JsValue::current_this(), ObjectClass::WeakRef, "WeakRef.prototype.deref");
        if (!data->target.is_undefined()) EventLoop::default_loop().keep_during_job(data->target);
        return data->target;
    });
    define_tag(wp, "WeakRef");
    realm.add_global("WeakRef", weakref_ctor);

    // ---- FinalizationRegistry ----------------------------------------------
    JsObject* fp = realm.finalization_registry_proto;
    JsValue registry_ctor = js_make_native("FinalizationRegistry", 1, [](Args args) {
        require_new("FinalizationRegistry");
        const JsValue cleanup = js_arg(args, 0);
        if (!cleanup.is_function()) js_throw_type_error("FinalizationRegistry: cleanup must be callable");
        JsValue made = make_receiver(ObjectClass::FinalizationRegistry, &JsIntrinsics::finalization_registry_proto);
        auto data = std::make_shared<RegistryData>();
        data->cleanup = cleanup;
        data->object = made.object_val;
        made.object_val->internal = data;
        std::weak_ptr<RegistryData> weak = data;
        made.object_val->trace_extra = [weak](Heap& heap) {
            auto d = weak.lock();
            if (!d) return;
            heap.mark_value(d->cleanup);
            for (auto* cells : {&d->waiting, &d->ready}) {
                for (auto& cell : *cells) {
                    heap.mark_value(cell.held);
                    for (const JsValue* held_weakly : {&cell.target, &cell.token}) {
                        if (held_weakly->is_undefined()) continue;
                        if (heap.counting()) heap.mark_value(*held_weakly);
                        else heap.mark_ephemeron(*held_weakly, JsValue(), static_cast<WeakStore*>(&cell));
                    }
                }
            }
        };
        return made;
    });
    registry_ctor.define_property("prototype", js_object_value(fp), 0);
    js_define_hidden(fp, "constructor", registry_ctor);
    js_define_method(fp, "register", 2, [](Args args) {
        auto data = data_of<RegistryData>(JsValue::current_this(), ObjectClass::FinalizationRegistry,
                                          "FinalizationRegistry.prototype.register");
        const JsValue& target = js_arg(args, 0);
        const JsValue& held = js_arg(args, 1);
        const JsValue& token = js_arg(args, 2);
        if (!can_be_held_weakly(target))
            js_throw_type_error("FinalizationRegistry.prototype.register: invalid target");
        if (js_same_value(target, held))
            js_throw_type_error("FinalizationRegistry.prototype.register: target and holdings must not be same");
        const bool has_token = can_be_held_weakly(token);
        if (!has_token && !token.is_undefined()) throw_bad_token(token);
        ensure_weak_identity(target);
        if (has_token) ensure_weak_identity(token);

        auto cell = data->waiting.emplace(data->waiting.end());
        cell->registry = data.get();
        cell->self = cell;
        cell->target = target;
        cell->held = held;
        if (has_token) {
            cell->token = token;
            cell->token_key = RegistryData::key_of(token);
            data->by_token.emplace(cell->token_key, &*cell);
        }
        return JsValue::make_undefined();
    });
    js_define_method(fp, "unregister", 1, [](Args args) {
        auto data = data_of<RegistryData>(JsValue::current_this(), ObjectClass::FinalizationRegistry,
                                          "FinalizationRegistry.prototype.unregister");
        const JsValue& token = js_arg(args, 0);
        if (!can_be_held_weakly(token)) throw_bad_token(token);
        // A cell whose target has died and whose callback has not run yet is
        // still in [[Cells]], and is taken out with the others.
        auto [first, last] = data->by_token.equal_range(RegistryData::key_of(token));
        if (first == last) return JsValue::make_boolean(false);
        std::list<RegistryData::Cell> removed;
        for (auto it = first; it != last; ++it) {
            RegistryData::Cell* cell = it->second;
            removed.splice(removed.end(), cell->collected ? data->ready : data->waiting, cell->self);
        }
        data->by_token.erase(first, last);
        return JsValue::make_boolean(true);
    });
    define_tag(fp, "FinalizationRegistry");
    realm.add_global("FinalizationRegistry", registry_ctor);
}

} // namespace litebird
