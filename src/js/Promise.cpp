// Promises (ECMA-262 27.2).
//
// A promise's state lives in a PromiseData shared between the script-visible
// promise objects and the engine code that settles it. Reactions always run as
// microtasks, in the order they were registered.

#include "litebird/js/Promise.hpp"
#include "litebird/js/JsBuiltins.hpp"
#include "litebird/js/EventLoop.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/common/ReleaseQueue.hpp"
#include <algorithm>
#include <cstdio>
#include <mutex>

namespace litebird {

// `p = p.then(f)` in a loop, on a promise that has not settled yet, links each
// promise to the next through its reaction (PromiseHandler::next_promise, or
// a native reaction that captured the promise it will settle). Releasing the
// first one must not release the rest from inside its own destructor.
PromiseData::~PromiseData() {
    if (handlers.empty()) return;
    using Queue = ReleaseQueue<std::vector<PromiseHandler>>;
    if (Queue::busy()) {
        Queue::defer(std::move(handlers));
        return;
    }
    Queue::Drain drain;
    handlers.clear();
}

void PromiseData::release_resolvers() {
    for (auto& weak : resolver_states) {
        if (auto state = weak.lock()) state->data.reset();
    }
    resolver_states.clear();
}

namespace {

using Args = const std::vector<JsValue>&;

// ---------------------------------------------------------------------------
// Collector support
// ---------------------------------------------------------------------------
//
// A pending promise's reactions are closures over script values. The promise
// itself may be reachable only from native code (a resolver handed to a
// timer, a suspended async function, or a queued thenable job), which the
// collector cannot see, so every pending promise that has reactions is
// listed here and its stored values are roots. The resolvers own the state
// until it settles; this list is a weak second owner whose only job is to
// keep the reactions rooted while the promise is pending.

struct PendingRegistry {
    std::mutex mutex;
    std::vector<std::weak_ptr<PromiseData>> entries;

    PendingRegistry() {
        Heap::default_heap().add_root_provider(this, [this](std::vector<JsValue*>& roots) {
            std::lock_guard<std::mutex> lock(mutex);
            size_t kept = 0;
            for (size_t i = 0; i < entries.size(); ++i) {
                auto data = entries[i].lock();
                if (!data || data->state != PromiseState::Pending || data->handlers.empty()) continue;
                roots.push_back(&data->result);
                for (auto& handler : data->handlers) {
                    roots.push_back(&handler.on_fulfilled);
                    roots.push_back(&handler.on_rejected);
                    roots.push_back(&handler.resolve);
                    roots.push_back(&handler.reject);
                    if (handler.keep_alive) {
                        for (auto& value : *handler.keep_alive) roots.push_back(&value);
                    }
                }
                entries[kept++] = entries[i];
            }
            entries.resize(kept);
        });
    }

    void add(const std::shared_ptr<PromiseData>& data) {
        std::lock_guard<std::mutex> lock(mutex);
        if (entries.size() >= 256 && (entries.size() & (entries.size() - 1)) == 0) {
            // Prune whenever the list doubles, so it stays proportional to the
            // number of promises that are actually pending.
            entries.erase(std::remove_if(entries.begin(), entries.end(), [](const std::weak_ptr<PromiseData>& weak) {
                auto data = weak.lock();
                return !data || data->state != PromiseState::Pending || data->handlers.empty();
            }), entries.end());
        }
        entries.push_back(data);
    }
};

PendingRegistry& pending_registry() {
    static PendingRegistry* registry = new PendingRegistry();   // outlives every static destructor
    return *registry;
}

// ---------------------------------------------------------------------------
// Settling and reactions
// ---------------------------------------------------------------------------

void settle(const std::shared_ptr<PromiseData>& data, PromiseState state, JsValue value);

/// Settles the promise a reaction produced. When the reaction was made by a
/// constructor that is not %Promise% (`capability` holds that constructor's
/// own resolve/reject), the engine calls those, as PromiseReactionJob does;
/// the promise state is the engine's own only when the constructor is.
void settle_through(const PromiseHandler& handler, bool rejected, const JsValue& value) {
    // PromiseReactionJob steps 8-9: the reaction settles the capability with
    // the function that matches the outcome -- [[Reject]] for a rejection and
    // [[Resolve]] for a value. Calling the resolve for both fulfilled and
    // rejected, as this did, turned every rejection that passed through a
    // `then` with no handler for it into a value: a chain's `catch` was never
    // reached and the reason arrived at the next `then` as an answer.
    const JsValue& settle_fn = rejected ? handler.reject : handler.resolve;
    if (settle_fn.is_function()) {
        // What that call throws does not reach the caller of `then`: the job
        // is not the script's, and the answer is a new rejected promise.
        JsValue thrown;
        if (!js_capture_throw([&] { settle_fn.call({value}); }, thrown)) {
            js_report_unhandled_rejection(thrown);
        }
        return;
    }
    settle(handler.next_promise, rejected ? PromiseState::Rejected : PromiseState::Fulfilled, value);
}

void run_reaction(const PromiseHandler& handler, bool rejected, const JsValue& value) {
    if (handler.native) {
        handler.native(rejected, value);
        return;
    }
    const JsValue& callback = rejected ? handler.on_rejected : handler.on_fulfilled;
    if (!callback.is_function()) {
        // No callback for this outcome: it passes through to the derived
        // promise, through the capability the constructor gave (if any).
        settle_through(handler, rejected, value);
        return;
    }
    JsValue result;
    JsValue thrown;
    if (js_capture_throw([&] { result = callback.call({value}); }, thrown)) {
        // The reaction's own resolve, exactly, not PromiseResolve: a subclass's
        // resolve was handed to the constructor and is what the job calls.
        settle_through(handler, false, result);
    } else {
        // What the callback threw becomes the rejection reason, as a value:
        // `catch (e)` further down the chain sees the same object.
        settle_through(handler, true, thrown);
    }
}

void queue_reaction(PromiseHandler handler, bool rejected, const JsValue& value) {
    std::vector<JsRootSet> roots;
    roots.push_back(js_roots({handler.on_fulfilled, handler.on_rejected, handler.resolve, handler.reject, value}));
    if (handler.keep_alive) roots.push_back(handler.keep_alive);
    EventLoop::default_loop().post_microtask(
        [handler = std::move(handler), rejected, value]() { run_reaction(handler, rejected, value); },
        std::move(roots));
}

void add_reaction(const std::shared_ptr<PromiseData>& data, PromiseHandler handler) {
    data->handled = true;
    if (data->state == PromiseState::Pending) {
        const bool first = data->handlers.empty();
        data->handlers.push_back(std::move(handler));
        if (first) pending_registry().add(data);
    } else {
        queue_reaction(std::move(handler), data->state == PromiseState::Rejected, data->result);
    }
}

void settle(const std::shared_ptr<PromiseData>& data, PromiseState state, JsValue value) {
    if (!data || data->state != PromiseState::Pending) return;
    data->state = state;
    data->result = std::move(value);
    data->locked = false;
    data->release_resolvers();

    auto handlers = std::move(data->handlers);
    data->handlers.clear();
    // Entries are weak and the registry prunes settled promises during root
    // tracing / amortized cleanup. Erasing here would scan the full registry
    // for every promise in a long chain, making settlement quadratic.
    for (auto& handler : handlers) {
        queue_reaction(std::move(handler), state == PromiseState::Rejected, data->result);
    }

    if (state == PromiseState::Rejected && !data->handled) {
        // Nothing is listening yet. Give the script until the end of the
        // current task to attach a handler, then report it: a rejection that
        // vanishes silently is the hardest kind of bug to find.
        //
        // The task holds the promise weakly and roots nothing. It used to
        // capture the state and root the result, which pinned a rejected
        // promise's whole graph for the life of the process: the loop
        // outlives every interpreter, and a host that never ticks again (a
        // unit test, an embedder, a page torn down without settling) never
        // runs the task, so the capture kept the promise, its result and
        // everything they reach marked for ever. A report for a promise the
        // program can no longer reach says nothing worth reading: when the
        // weak state has gone, the promise has gone, and the report with it.
        EventLoop::default_loop().post_task([weak = std::weak_ptr<PromiseData>(data)]() {
            if (auto held = weak.lock(); held && !held->handled)
                js_report_unhandled_rejection(held->result);
        });
    }
}

JsValue arg_or_undefined(Args args, size_t index) {
    return index < args.size() ? args[index] : JsValue::make_undefined();
}

/// The pair of functions handed to an executor or a thenable. Only the first
/// call to either has any effect.
std::pair<JsValue, JsValue> make_resolving_functions(const std::shared_ptr<PromiseData>& data) {
    auto state = std::make_shared<ResolverState>();
    state->data = data;
    data->resolver_states.push_back(state);
    // §27.2.1.3.2 steps 3-4 and §27.2.1.4.2: the pair is made by
    // CreateBuiltinFunction with the empty string for a name, `length` 1 and no
    // `[[Construct]]` -- they are not `new resolve()`. Node prints ` 1` for
    // `resolve.name + ' ' + resolve.length` for exactly this reason, and a
    // script can tell: `new resolve(function () {})` was accepted here.
    JsValue resolve_fn = js_make_native("", 1, [state](Args args) {
        auto data = state->data;
        if (!data) return JsValue::make_undefined();
        if (state->called) return JsValue::make_undefined();
        state->called = true;
        data->locked = false;
        Promise::resolve(data, arg_or_undefined(args, 0));
        return JsValue::make_undefined();
    });
    JsValue reject_fn = js_make_native("", 1, [state](Args args) {
        auto data = state->data;
        if (!data) return JsValue::make_undefined();
        if (state->called) return JsValue::make_undefined();
        state->called = true;
        data->locked = false;
        settle(data, PromiseState::Rejected, arg_or_undefined(args, 0));
        return JsValue::make_undefined();
    });
    resolve_fn.function_cell()->not_constructor = true;
    reject_fn.function_cell()->not_constructor = true;
    return {resolve_fn, reject_fn};
}

// NewPromiseCapability (§27.2.1.5) and the two halves it needs.
//
// A capability's resolve and reject are the constructor's own two functions,
// captured by the GetCapabilitiesExecutor the constructor is handed. Where the
// constructor is %Promise% itself the engine knows the pair it is about to
// make, and makes it directly: the promise it settles is then the engine's own
// state, which is the case every script's `new Promise` takes.

JsValue make_capability_executor(const std::shared_ptr<PromiseCapability>& capability) {
    // §27.2.1.5.1: the executor notes the first pair of functions it is given
    // and throws on a second, and it is anonymous (no name), length 2, and has
    // no [[Construct]]. Keep the capability in a GC-traced holder so calling a
    // retained executor later neither touches dead stack frames nor loses GC roots.
    JsValue cap_holder = JsValue::make_object();
    std::weak_ptr<PromiseCapability> weak_cap = capability;
    cap_holder.object_val->internal = capability;
    cap_holder.object_val->trace_extra = [weak_cap](Heap& heap) {
        if (auto c = weak_cap.lock()) {
            if (!heap.first_visit(c.get())) return;
            heap.mark_value(c->promise);
            heap.mark_value(c->resolve);
            heap.mark_value(c->reject);
        }
    };
    JsValue executor = js_make_native("", 2, [capability](Args args) {
        if (capability->resolve.is_undefined() && capability->reject.is_undefined()) {
            capability->resolve = arg_or_undefined(args, 0);
            capability->reject = arg_or_undefined(args, 1);
            return JsValue::make_undefined();
        }
        js_throw_type_error("Promise executor has already been invoked with non-undefined arguments");
    });
    executor.function_cell()->not_constructor = true;
    executor.set_payload_captured({cap_holder});
    return executor;
}

} // namespace

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

std::shared_ptr<PromiseData> Promise::state_of(const JsValue& value) {
    if (auto payload = value.promise_value()) return payload;
    // The cell, when the value did not keep the payload: see the declaration.
    JsObject* cell = value.object_val.get();
    if (cell && cell->klass == ObjectClass::Promise && cell->internal) {
        return std::static_pointer_cast<PromiseData>(cell->internal);
    }
    return nullptr;
}

bool Promise::is_promise(const JsValue& value) {
    return static_cast<bool>(state_of(value));
}

PromiseCapability Promise::capability_for(const JsValue& promise) {
    // A capability over a promise that already exists: the object is the one
    // the constructor answered, and the engine settles it where it can.
    PromiseCapability capability;
    capability.promise = promise;
    std::shared_ptr<PromiseData> data = Promise::state_of(promise);
    if (!data) return capability;
    auto [resolve_fn, reject_fn] = make_resolving_functions(data);
    capability.resolve = resolve_fn;
    capability.reject = reject_fn;
    return capability;
}

PromiseCapability Promise::new_capability(const JsValue& constructor) {
    if (!constructor.is_function() || !js_is_constructor(constructor)) {
        js_throw_type_error(js_describe_thrown(constructor) + " is not a constructor");
    }
    // %Promise%: the pair the engine makes is the pair the constructor would
    // have been handed, so it is made here and the constructor is not called.
    // A subclass overriding the constructor is not %Promise%, and goes below.
    const JsValue* builtin = JsIntrinsics::get().find_global("Promise");
    if (builtin && strict_equals(constructor, *builtin)) {
        auto data = std::make_shared<PromiseData>();
        PromiseCapability capability;
        capability.promise = Promise::create_promise_instance(data);
        auto [resolve_fn, reject_fn] = make_resolving_functions(data);
        capability.resolve = resolve_fn;
        capability.reject = reject_fn;
        return capability;
    }
    auto capability = std::make_shared<PromiseCapability>();
    JsValue executor = make_capability_executor(capability);
    JsValue made = js_construct(constructor, {executor});
    if (!made.is_object_like()) {
        js_throw_type_error("Promise constructor returned a non-object");
    }
    if (!capability->resolve.is_function() || !capability->reject.is_function()) {
        if (capability->resolve.is_undefined() && capability->reject.is_undefined()) {
            js_throw_type_error("Promise constructor did not call the executor");
        }
        js_throw_type_error("Promise resolve or reject function is not callable");
    }
    capability->promise = made;
    return *capability;
}

JsValue Promise::resolve_from(const JsValue& constructor, const JsValue& value) {
    if (!constructor.is_object_like()) {
        js_throw_type_error("Promise.resolve called on non-object");
    }
    // §27.2.4.7.1, steps 1-2: if IsPromise(x) is true, read x.constructor and
    // return x untouched only when SameValue(xConstructor, C) holds.
    if (Promise::is_promise(value)) {
        JsValue value_constructor = value.get_property("constructor");
        if (strict_equals(value_constructor, constructor)) return value;
    }
    const JsValue* builtin = JsIntrinsics::get().find_global("Promise");
    if (builtin && strict_equals(constructor, *builtin)) return Promise::make_resolved(value);
    PromiseCapability capability = Promise::new_capability(constructor);
    capability.resolve.call({value});
    return capability.promise;
}

namespace {

/// Shared GC-traced state for Promise combinators (`all`, `allSettled`, `any`).
/// Stored inside a hidden JsObject with `trace_extra` so the collector traces
/// the capability functions, intrinsic AggregateError constructor, and accumulated
/// element results without keeping anything alive past settlement.
struct CombinatorState {
    std::vector<JsValue> values;
    size_t remaining{1};  // Starts at 1 so synchronous callbacks cannot finish before loop end.
    JsValue resolve;
    JsValue reject;
    JsValue aggregate_error_ctor;
};

JsValue make_combinator_state(const PromiseCapability& capability,
                              JsValue aggregate_error_ctor = JsValue::make_undefined()) {
    auto state = std::make_shared<CombinatorState>();
    state->resolve = capability.resolve;
    state->reject = capability.reject;
    state->aggregate_error_ctor = std::move(aggregate_error_ctor);

    JsValue holder = JsValue::make_object();
    JsObject* cell = holder.object_val.get();
    cell->internal = state;
    std::weak_ptr<CombinatorState> weak = state;
    cell->trace_extra = [weak](Heap& heap) {
        if (auto st = weak.lock()) {
            if (!heap.first_visit(st.get())) return;
            heap.mark_value(st->resolve);
            heap.mark_value(st->reject);
            heap.mark_value(st->aggregate_error_ctor);
            for (auto& value : st->values) heap.mark_value(value);
        }
    };
    return holder;
}

std::shared_ptr<CombinatorState> get_combinator_state(const JsValue& holder) {
    return std::static_pointer_cast<CombinatorState>(holder.object_val->internal);
}

// Invoke(nextPromise, "then", « onFulfilled, onRejected »).
void invoke_then(const JsValue& next_promise, const JsValue& on_fulfilled, const JsValue& on_rejected) {
    if (next_promise.is_nullish()) {
        js_throw_type_error("Cannot read properties of " + js_describe_thrown(next_promise) + " (reading 'then')");
    }
    JsValue then_fn = next_promise.get_property("then");
    if (!then_fn.is_function()) {
        js_throw_type_error(js_describe_thrown(then_fn) + " is not a function");
    }
    then_fn.call_with_this(next_promise, {on_fulfilled, on_rejected});
}

JsValue aggregate_error_constructor() {
    JsIntrinsics& realm = JsIntrinsics::get();
    if (const JsValue* found = realm.find_global("AggregateError")) return *found;
    return JsValue::make_undefined();
}

JsValue make_aggregate_error(const JsValue& ctor, std::vector<JsValue> errors) {
    JsValue errors_array = JsValue::make_array(std::move(errors));
    if (!ctor.is_function()) {
        JsValue aggregate = js_make_error(JsErrorKind::Error, "All promises were rejected");
        aggregate.define_property("name", JsValue::make_string("AggregateError"), PropertyMap::Hidden);
        aggregate.define_property("errors", errors_array, PropertyMap::Hidden);
        return aggregate;
    }
    return js_construct(ctor, {errors_array, JsValue::make_string("All promises were rejected")});
}

template <typename SubscribeItem, typename FinishRemaining>
JsValue run_combinator(Args args, JsValue aggregate_error_ctor,
                       SubscribeItem subscribe_item, FinishRemaining finish_remaining) {
    // §27.2.4.{1,2,3,5}: C is `this` and NewPromiseCapability(C) rejects non-constructors.
    JsValue constructor = JsValue::current_this();
    PromiseCapability capability = Promise::new_capability(constructor);
    JsValue holder = make_combinator_state(capability, std::move(aggregate_error_ctor));
    auto state = get_combinator_state(holder);

    JsValue thrown;
    const bool ok = js_capture_throw([&] {
        JsValue resolve = constructor.get_property("resolve");
        if (!resolve.is_function()) js_throw_type_error("Promise resolve is not a function");
        size_t index = 0;
        js_iterate(js_arg(args, 0), [&](const JsValue& item) {
            const size_t i = index++;
            JsValue next_promise = resolve.call_with_this(constructor, {item});
            subscribe_item(holder, state, i, next_promise);
            return true;
        });
        // Runs after js_iterate completes (iteratorRecord.[[Done]] == true) and inside
        // js_capture_throw so IfAbruptRejectPromise handles capability throws without IteratorClose.
        finish_remaining(state);
    }, thrown);
    if (!ok) capability.reject.call({thrown});
    return capability.promise;
}

/// Shared GC-traced state for the keyed combinators (`allKeyed`,
/// `allSettledKeyed`). The entries keep the order of `[[OwnPropertyKeys]]`:
/// each is the key and the value the result object will hold for it.
struct KeyedCombinatorState {
    std::vector<std::pair<std::string, JsValue>> entries;
    size_t remaining{1};  // Starts at 1 so synchronous callbacks cannot finish before loop end.
    JsValue resolve;
    JsValue reject;
};

JsValue make_keyed_state(const PromiseCapability& capability) {
    auto state = std::make_shared<KeyedCombinatorState>();
    state->resolve = capability.resolve;
    state->reject = capability.reject;

    JsValue holder = JsValue::make_object();
    JsObject* cell = holder.object_val.get();
    cell->internal = state;
    std::weak_ptr<KeyedCombinatorState> weak = state;
    cell->trace_extra = [weak](Heap& heap) {
        if (auto st = weak.lock()) {
            if (!heap.first_visit(st.get())) return;
            heap.mark_value(st->resolve);
            heap.mark_value(st->reject);
            for (auto& entry : st->entries) heap.mark_value(entry.second);
        }
    };
    return holder;
}

std::shared_ptr<KeyedCombinatorState> get_keyed_state(const JsValue& holder) {
    return std::static_pointer_cast<KeyedCombinatorState>(holder.object_val->internal);
}

/// CreateKeyedPromiseCombinatorResultObject (await-dictionary): a
/// null-prototype object with one data property per entry, in the entries'
/// order. A key named `__proto__` is an ordinary property here, as it is on
/// every object with no `Object.prototype` to carry the accessor.
JsValue make_keyed_result(const std::vector<std::pair<std::string, JsValue>>& entries) {
    JsValue result = JsValue::make_object();
    result.object_val->prototype = nullptr;
    for (const auto& entry : entries) {
        if (!js_create_data_property(result, entry.first, entry.second)) {
            js_throw_type_error("Cannot create property " + entry.first + " on the result object");
        }
    }
    return result;
}

/// One entry's `onFulfilled` or, for ~all-settled~, its `onRejected`: a
/// function of length 1 with no name and no [[Construct]], over the
/// `[[AlreadyCalled]]` record the spec shares between the two.
JsValue make_keyed_handler(const JsValue& holder, size_t index,
                           const std::shared_ptr<bool>& already_called, bool settled, bool rejected) {
    JsValue fn = js_make_native("", 1, [index, already_called, settled, rejected](Args inner) {
        if (*already_called) return JsValue::make_undefined();
        *already_called = true;
        const auto& caps = JsValue::current_captured();
        auto st = get_keyed_state(caps[0]);
        const JsValue value = arg_or_undefined(inner, 0);
        if (!settled) {
            st->entries[index].second = value;
        } else {
            JsValue entry = JsValue::make_object();
            js_create_data_property(entry, "status", JsValue::make_string(rejected ? "rejected" : "fulfilled"));
            js_create_data_property(entry, rejected ? "reason" : "value", value);
            st->entries[index].second = entry;
        }
        if (--st->remaining == 0) {
            return st->resolve.call({make_keyed_result(st->entries)});
        }
        return JsValue::make_undefined();
    });
    fn.function_cell()->not_constructor = true;
    fn.set_payload_captured({holder});
    return fn;
}

/// `Promise.allKeyed` / `Promise.allSettledKeyed` (await-dictionary, Stage 3):
/// the keyed forms of `all` and `allSettled`. `settled` is the variant — ~all~
/// answers with the values, ~all-settled~ with one `{ status, value }` or
/// `{ status, reason }` object per key. Where the iterable forms walk an
/// iterator, these walk the own keys of an object: every enumerable own
/// property, strings and symbols, in `[[OwnPropertyKeys]]` order.
JsValue run_keyed_combinator(Args args, bool settled, const char* name) {
    const JsValue constructor = JsValue::current_this();   // a copy; see `resolve`
    // Step 2: NewPromiseCapability, which throws for a `this` that is not a
    // constructor — the one failure the method does not turn into a rejection.
    PromiseCapability capability = Promise::new_capability(constructor);

    // Steps 3-4: GetPromiseResolve, an abrupt completion rejecting the capability.
    JsValue promise_resolve;
    JsValue thrown;
    if (!js_capture_throw([&] {
            promise_resolve = constructor.get_property("resolve");
            if (!promise_resolve.is_function()) js_throw_type_error("Promise resolve is not a function");
        }, thrown)) {
        capability.reject.call({thrown});
        return capability.promise;
    }

    // Step 5: a `promises` that is not an Object rejects with a new TypeError,
    // through the capability's reject — whose own abrupt completion propagates.
    const JsValue promises = js_arg(args, 0);
    if (!promises.is_object_like()) {
        capability.reject.call({js_make_error(JsErrorKind::TypeError,
                                              std::string(name) + ": promises must be an object")});
        return capability.promise;
    }

    // Steps 6-7: PerformPromiseAllKeyed, an abrupt completion rejecting the capability.
    JsValue holder = make_keyed_state(capability);
    auto state = get_keyed_state(holder);
    if (!js_capture_throw([&] {
            // The key list is a snapshot; each descriptor is asked for when
            // its key is reached, so a getter that deletes a later key or
            // makes it non-enumerable leaves that key out.
            const std::vector<std::string> all_keys = js_own_property_keys(promises);
            size_t index = 0;
            for (const std::string& key : all_keys) {
                if (!js_own_property_is_enumerable(promises, key)) continue;
                const JsValue property_value = promises.get_property(key);
                state->entries.emplace_back(key, JsValue::make_undefined());
                const JsValue next_promise = promise_resolve.call_with_this(constructor, {property_value});
                auto already_called = std::make_shared<bool>(false);
                const JsValue on_fulfilled =
                    make_keyed_handler(holder, index, already_called, settled, /*rejected=*/false);
                const JsValue on_rejected = settled
                    ? make_keyed_handler(holder, index, already_called, settled, /*rejected=*/true)
                    : state->reject;
                ++state->remaining;
                invoke_then(next_promise, on_fulfilled, on_rejected);
                ++index;
            }
            // An ill-behaved thenable may have called every callback already.
            if (--state->remaining == 0) {
                capability.resolve.call({make_keyed_result(state->entries)});
            }
        }, thrown)) {
        capability.reject.call({thrown});
    }
    return capability.promise;
}

} // namespace

void Promise::resolve(const std::shared_ptr<PromiseData>& data, JsValue val) {
    if (!data || data->state != PromiseState::Pending || data->locked) return;

    if (val.is_object_like()) {
        if (Promise::state_of(val) == data) {
            settle(data, PromiseState::Rejected,
                   js_make_error(JsErrorKind::TypeError, "Chaining cycle detected for promise"));
            return;
        }
        JsValue then_fn;
        JsValue thrown;
        if (!js_capture_throw([&] { then_fn = val.get_property("then"); }, thrown)) {
            settle(data, PromiseState::Rejected, thrown);
            return;
        }
        if (then_fn.is_function()) {
            // Adopt the thenable's eventual state. Its then() is called from a
            // microtask, never synchronously, so a misbehaving thenable cannot
            // run code in the middle of whoever is resolving this promise.
            data->locked = true;
            EventLoop::default_loop().post_microtask([data, val, then_fn]() {
                auto [resolve_fn, reject_fn] = make_resolving_functions(data);
                JsValue error;
                if (!js_capture_throw([&] { then_fn.call_with_this(val, {resolve_fn, reject_fn}); }, error)) {
                    // Only counts if the thenable had not already settled us.
                    reject_fn.call({error});
                }
            }, {js_roots({val, then_fn})});
            return;
        }
    }
    settle(data, PromiseState::Fulfilled, std::move(val));
}

void Promise::reject(const std::shared_ptr<PromiseData>& data, JsValue reason) {
    if (!data || data->state != PromiseState::Pending || data->locked) return;
    settle(data, PromiseState::Rejected, std::move(reason));
}

std::shared_ptr<PromiseData> Promise::to_promise(const JsValue& value) {
    if (auto data = Promise::state_of(value)) return data;
    auto data = std::make_shared<PromiseData>();
    resolve(data, value);
    return data;
}

std::shared_ptr<PromiseData> Promise::then(const std::shared_ptr<PromiseData>& data,
                                           JsValue on_fulfilled, JsValue on_rejected) {
    auto next = std::make_shared<PromiseData>();
    PromiseHandler handler;
    handler.on_fulfilled = std::move(on_fulfilled);
    handler.on_rejected = std::move(on_rejected);
    handler.next_promise = next;
    add_reaction(data, std::move(handler));
    return next;
}

PromiseCapability Promise::capability_for(const std::shared_ptr<PromiseData>& data,
                                          const JsValue& constructor) {
    const JsValue* builtin = JsIntrinsics::get().find_global("Promise");
    if (builtin && strict_equals(constructor, *builtin)) {
        // %Promise%: the engine's own state, settled directly. It has to be a
        // state of its own -- the promise `then` answers is a different
        // promise from the receiver, and giving the two one state made every
        // settlement of the new one settle the source as well: `p.then(g)`
        // handed g what f had already received.
        (void)data;
        PromiseCapability capability;
        auto next = std::make_shared<PromiseData>();
        capability.promise = Promise::create_promise_instance(next);
        // Bind the pair to the new state: the reaction settles the promise
        // through these, and Promise::resolve is what adopts a thenable a
        // handler answered with (`then(function (r) { return r.json(); })`).
        // Settling the state directly would fulfil with the promise itself.
        auto [resolve_fn, reject_fn] = make_resolving_functions(next);
        capability.resolve = resolve_fn;
        capability.reject = reject_fn;
        return capability;
    }
    // The constructor's promise is made, and settled through its own
    // functions; the engine's state carries the reactions either way.
    return Promise::new_capability(constructor);
}

JsValue Promise::then_into(const JsValue& promise, const std::shared_ptr<PromiseData>& data,
                           JsValue on_fulfilled, JsValue on_rejected, PromiseCapability capability) {
    // NewPromiseCapability has already run: a constructor that throws, refuses
    // the executor or answers a non-object has thrown in `then` itself, before
    // anything is registered.
    // What the reaction settles is the promise NewPromiseCapability made. For
    // %Promise% that promise is the engine's own, carrying the state it was
    // made with; a fresh one here would be settled while the promise handed
    // back stayed pending, and a chain would give every step the first value
    // (`p.then(f).then(g)` -- g saw what f was given, not what it returned).
    auto next = Promise::state_of(capability.promise);
    if (!next) next = std::make_shared<PromiseData>();
    PromiseHandler handler;
    handler.on_fulfilled = std::move(on_fulfilled);
    handler.on_rejected = std::move(on_rejected);
    handler.next_promise = next;
    handler.resolve = capability.resolve;       // undefined for %Promise%
    handler.reject = capability.reject;
    add_reaction(data, std::move(handler));
    (void)promise;
    return capability.promise;
}

void Promise::subscribe(const std::shared_ptr<PromiseData>& data,
                        std::function<void(bool rejected, const JsValue& value)> reaction,
                        JsRootSet keep_alive) {
    PromiseHandler handler;
    handler.native = std::move(reaction);
    handler.keep_alive = std::move(keep_alive);
    add_reaction(data, std::move(handler));
}

JsValue Promise::create_promise_instance(std::shared_ptr<PromiseData> data) {
    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = JsIntrinsics::get().promise_proto;
    cell->klass = ObjectClass::Promise;
    // The state is reachable from the cell as well as from the value: a class
    // that extends Promise takes its parent's object over into the one `new`
    // made (JsInterpreter::eval_super_call, take_over), and what travels
    // between two cells is what a cell holds. The value's payload is what the
    // engine copies around; `internal` is what survives a cell being copied.
    cell->internal = data;
    // The promise's state lives outside the cell; whoever can reach the
    // promise can reach its result and its reactions. Pending reactions are
    // registered in `pending_registry`, so a promise held only by native code
    // still keeps them rooted; a settled promise's result has no such need and
    // is counted like any other reference stored in the cell.
    std::weak_ptr<PromiseData> weak_data = data;
    cell->trace_extra = [weak_data](Heap& heap) {
        const auto state = weak_data.lock();
        if (!state) return;
        const PromiseData& data = *state;
        if (!heap.first_visit(state.get())) return;
        heap.mark_value(data.result);
        for (const auto& handler : data.handlers) {
            heap.mark_value(handler.on_fulfilled);
            heap.mark_value(handler.on_rejected);
            heap.mark_value(handler.resolve);
            heap.mark_value(handler.reject);
            if (handler.keep_alive) {
                for (const auto& kept : *handler.keep_alive) heap.mark_value(kept);
            }
        }
    };
    JsValue promise = JsValue::make_object(cell);
    promise.set_promise_value(std::move(data));
    return promise;
}

JsValue Promise::make_resolved(JsValue val) {
    auto data = std::make_shared<PromiseData>();
    resolve(data, std::move(val));
    return create_promise_instance(data);
}

JsValue Promise::make_rejected(JsValue reason) {
    auto data = std::make_shared<PromiseData>();
    settle(data, PromiseState::Rejected, std::move(reason));
    return create_promise_instance(data);
}

JsValue Promise::create_constructor() {
    const JsValue* ctor = JsIntrinsics::get().find_global("Promise");
    return ctor ? *ctor : JsValue::make_undefined();
}

// ---------------------------------------------------------------------------
// The Promise object
// ---------------------------------------------------------------------------

void install_promise_builtins(JsIntrinsics& realm) {
    JsObject* pp = realm.promise_proto;

    JsValue ctor = js_make_native("Promise", 1, [](Args args) {
        if (!JsValue::current_is_construct()) {
            js_throw_type_error("Promise constructor cannot be invoked without 'new'");
        }
        // §27.2.3.1: the object is OrdinaryCreateFromConstructor(new.target,
        // "%Promise.prototype%", « [[PromiseState]] ... »). The executor is
        // checked afterwards -- `Reflect.construct(Promise, [], NewTarget)`
        // complains about the executor before NewTarget.prototype is read --
        // and a new.target whose prototype is not an object leaves the
        // promise with %Promise.prototype% (`get-prototype-abrupt.js`).
        const JsValue executor = js_arg(args, 0);
        // The executor is asked about first, before new.target's prototype is
        // read, and nothing of the promise exists until it has been accepted:
        // §27.2.3.1 steps 3-7 read `NewTarget.prototype` only after step 3 has
        // refused a non-callable executor. (`Reflect.construct(Promise, [],
        // NewTarget)` with a counting prototype getter reads it zero times.)
        if (!executor.is_function()) {
            js_throw_type_error("Promise resolver " + js_describe_thrown(executor) + " is not a function");
        }
        auto data = std::make_shared<PromiseData>();
        JsValue promise = Promise::create_promise_instance(data);
        // OrdinaryCreateFromConstructor(new.target, "%Promise.prototype%"): the
        // object gets new.target's `prototype` when that is an object, and
        // %Promise.prototype% otherwise. current_derived_this() is the engine's
        // one place for that question: it reads the property once per call and
        // remembers the answer in the call's slot, which js_construct then
        // uses instead of reading the property a second time (`Reflect
        // .construct(Promise, [fn], NewTarget)` with a counting getter: one
        // read). Null there means it was read and was not an object; no
        // answer at all means this is an ordinary call and there is nothing to
        // do.
        if (const JsValue* chosen = JsValue::current_derived_this()) {
            if (chosen->is_object_like()) {
                if (JsObject* target = chosen->as_prototype()) promise.object_val->prototype = target;
            }
        } else if (JsValue::current_new_target()) {
            // Null there means new.target's `prototype` was read and was not
            // an object: §10.1.14 step 4 takes %Promise.prototype% from
            // new.target's realm, which is where default_proto_realm points.
            if (JsObject* cell = promise.object_val)
                cell->prototype = JsValue::default_proto_realm()->promise_proto;
        }
        auto [resolve_fn, reject_fn] = make_resolving_functions(data);
        JsValue thrown;
        // The executor runs synchronously; if it throws, the promise rejects.
        if (!js_capture_throw([&] { executor.call({resolve_fn, reject_fn}); }, thrown)) {
            reject_fn.call({thrown});
        }
        return promise;
    });
    ctor.define_property("prototype", js_object_value(pp), 0);
    js_define_hidden(pp, "constructor", ctor);
    js_object_value(pp).define_property("@@\x01toStringTag", JsValue::make_string("Promise"), PropertyMap::Configurable);

    // Promise[Symbol.species] (§27.2.4.7): returns `this`; consulted by
    // `Promise.prototype.then` and `Promise.prototype.finally` via SpeciesConstructor.
    {
        JsValue species_getter = js_make_native("get [Symbol.species]", 0, [](Args) { return JsValue::current_this(); });
        species_getter.function_cell()->not_constructor = true;
        ctor.define_accessor(kSymbolSpeciesKey, species_getter, JsValue::make_undefined(),
                             PropertyMap::Configurable);
    }

    // ---- Promise.prototype ------------------------------------------------
    // §27.2.5.4: the receiver, then SpeciesConstructor(promise, %Promise%),
    // then NewPromiseCapability(C). The promise the reaction fills is the
    // species constructor's, so `class P extends Promise {}` gets a P back.
    js_define_method(pp, "then", 2, [](Args args) {
        JsValue me = JsValue::current_this();
        if (!Promise::is_promise(me)) {
            js_throw_type_error("Method Promise.prototype.then called on incompatible receiver " +
                                js_describe_thrown(me));
        }
        auto data = Promise::state_of(me);
        JsValue constructor = species_constructor(me, Promise::create_constructor());
        PromiseCapability capability = Promise::capability_for(data, constructor);
        return Promise::then_into(me, data, js_arg(args, 0), js_arg(args, 1), capability);
    });
    // §27.2.5.1: a call to `then`, whatever the receiver it was found on --
    // so a receiver that only has `then` is enough, and its own `then` is what
    // runs (`SpeciesConstructor` is asked by `then`, not here).
    js_define_method(pp, "catch", 1, [](Args args) {
        JsValue me = JsValue::current_this();
        JsValue then = me.get_property("then");
        if (!then.is_function()) js_throw_type_error("Promise.prototype.catch: then is not a function");
        return then.call_with_this(me, {JsValue::make_undefined(), js_arg(args, 0)});
    });
    // §27.2.5.3: SpeciesConstructor(promise, %Promise%) first; non-callable
    // onFinally passes straight through to `then(onFinally, onFinally)`;
    // callable onFinally creates ThenFinally/CatchFinally (not constructors)
    // that resolve via PromiseResolve(C, result).
    {
        JsValue finally_fn = js_make_method("finally", 1, [](Args args) {
            JsValue me = JsValue::current_this();
            if (!me.is_object_like()) {
                js_throw_type_error("Method Promise.prototype.finally called on incompatible receiver " +
                                    js_describe_thrown(me));
            }
            const JsValue& intrinsic_promise = JsValue::current_captured()[0];
            JsValue constructor = species_constructor(me, intrinsic_promise);
            if (!js_is_constructor(constructor)) {
                js_throw_type_error("Symbol.species is not a constructor");
            }
            const JsValue on_finally = js_arg(args, 0);
            JsValue then_finally = on_finally;
            JsValue catch_finally = on_finally;
            if (on_finally.is_function()) {
                auto make_finally_fn = [&](bool fulfilled) {
                    JsValue fn = js_make_native("", 1, [fulfilled](Args inner) {
                        const auto& caps = JsValue::current_captured();
                        const JsValue& ctor = caps[0];
                        const JsValue& cb = caps[1];
                        const JsValue& value = arg_or_undefined(inner, 0);
                        JsValue result = cb.call_with_this(JsValue::make_undefined(), {});
                        JsValue from_finally = Promise::resolve_from(ctor, result);
                        JsValue thunk = fulfilled
                            ? js_make_native("", 0, [](Args) {
                                  return JsValue::current_captured()[0];
                              })
                            : js_make_native("", 0, [](Args) -> JsValue {
                                  js_throw(JsValue::current_captured()[0]);
                                  return JsValue::make_undefined();
                              });
                        thunk.function_cell()->not_constructor = true;
                        thunk.set_payload_captured({value});
                        if (from_finally.is_nullish()) {
                            js_throw_type_error("Cannot read properties of " +
                                                js_describe_thrown(from_finally) + " (reading 'then')");
                        }
                        JsValue p_then = from_finally.get_property("then");
                        if (!p_then.is_function()) {
                            js_throw_type_error(js_describe_thrown(p_then) + " is not a function");
                        }
                        return p_then.call_with_this(from_finally, {thunk});
                    });
                    fn.function_cell()->not_constructor = true;
                    fn.set_payload_captured({constructor, on_finally});
                    return fn;
                };
                then_finally = make_finally_fn(true);
                catch_finally = make_finally_fn(false);
            }
            JsValue then_fn = me.get_property("then");
            if (!then_fn.is_function()) js_throw_type_error("Promise.prototype.finally: then is not a function");
            return then_fn.call_with_this(me, {then_finally, catch_finally});
        });
        finally_fn.set_payload_captured({ctor});
        auto& entry = pp->properties.entry("finally");
        entry.second = std::move(finally_fn);
        entry.flags = PropertyMap::Hidden;
    }

    // ---- Static methods ---------------------------------------------------
    // All four of these are generic in their receiver (§27.2.4): `this` is a
    // constructor, and what it makes is the promise the answer is. `resolve`
    // and `reject` are on %Promise% itself too, where the receiver is the
    // constructor and the engine makes the promise and its state together.
    js_define_method(ctor, "resolve", 1, [](Args args) {
        // A copy: current_this() is a reference into the call context, and the
        // constructor below starts a call that overwrites it. Held by reference
        // the receiver became that call's `this` -- an object -- and the
        // constructor it stood for was lost (Phase 196).
        const JsValue constructor = JsValue::current_this();
        return Promise::resolve_from(constructor, js_arg(args, 0));
    });
    js_define_method(ctor, "reject", 1, [](Args args) {
        const JsValue constructor = JsValue::current_this();   // a copy; see `resolve`
        PromiseCapability capability = Promise::new_capability(constructor);
        capability.reject.call({js_arg(args, 0)});
        return capability.promise;
    });
    js_define_method(ctor, "withResolvers", 0, [](Args) {
        // §27.2.4.8: the object has `promise`, then `resolve`, then `reject`,
        // in that order, and they are the capability's own functions.
        const JsValue constructor = JsValue::current_this();   // a copy; see `resolve`
        PromiseCapability capability = Promise::new_capability(constructor);
        JsValue result = JsValue::make_object();
        result.set_property("promise", capability.promise);
        result.set_property("resolve", capability.resolve);
        result.set_property("reject", capability.reject);
        return result;
    });
    // §27.2.4.9 Promise.try: call the callback before making a capability.
    // A successful result goes through PromiseResolve(this, result), which
    // preserves a same-constructor promise and adopts other values/thenables.
    // A thrown completion instead creates a capability and rejects it. Keep
    // the receiver by value: callback invocation and capability construction
    // both perform nested calls that replace the current call context.
    js_define_method(ctor, "try", 1, [](Args args) {
        const JsValue constructor = JsValue::current_this();
        if (!constructor.is_object_like())
            js_throw_type_error("Promise.try: this is not an object");

        std::vector<JsValue> callback_args;
        if (args.size() > 1) callback_args.assign(args.begin() + 1, args.end());
        JsValue callback_result;
        JsValue thrown;
        const JsValue callback = js_arg(args, 0);
        if (!js_capture_throw([&] {
                if (!callback.is_function())
                    js_throw_type_error("Promise.try callback is not callable");
                callback_result = callback.call_with_this(JsValue::make_undefined(), callback_args);
            }, thrown)) {
            PromiseCapability capability = Promise::new_capability(constructor);
            capability.reject.call({thrown});
            return capability.promise;
        }
        return Promise::resolve_from(constructor, callback_result);
    });

    js_define_method(ctor, "all", 1, [](Args args) {
        return run_combinator(args, JsValue::make_undefined(),
            [](const JsValue& holder, const std::shared_ptr<CombinatorState>& state,
               size_t i, const JsValue& next_promise) {
                state->values.push_back(JsValue::make_undefined());
                ++state->remaining;
                auto already_called = std::make_shared<bool>(false);
                JsValue resolve_el = js_make_native("", 1, [i, already_called](Args inner) {
                    if (*already_called) return JsValue::make_undefined();
                    *already_called = true;
                    const auto& caps = JsValue::current_captured();
                    auto st = get_combinator_state(caps[0]);
                    st->values[i] = arg_or_undefined(inner, 0);
                    if (--st->remaining == 0) {
                        return st->resolve.call({JsValue::make_array(st->values)});
                    }
                    return JsValue::make_undefined();
                });
                resolve_el.function_cell()->not_constructor = true;
                resolve_el.set_payload_captured({holder});
                invoke_then(next_promise, resolve_el, state->reject);
            },
            [](const std::shared_ptr<CombinatorState>& state) {
                if (--state->remaining == 0) {
                    state->resolve.call({JsValue::make_array(state->values)});
                }
            });
    });

    js_define_method(ctor, "allKeyed", 1, [](Args args) {
        return run_keyed_combinator(args, /*settled=*/false, "Promise.allKeyed");
    });

    js_define_method(ctor, "allSettled", 1, [](Args args) {
        return run_combinator(args, JsValue::make_undefined(),
            [](const JsValue& holder, const std::shared_ptr<CombinatorState>& state,
               size_t i, const JsValue& next_promise) {
                state->values.push_back(JsValue::make_undefined());
                ++state->remaining;
                auto already_called = std::make_shared<bool>(false);
                auto make_handler = [&](bool rejected) {
                    JsValue fn = js_make_native("", 1, [i, already_called, rejected](Args inner) {
                        if (*already_called) return JsValue::make_undefined();
                        *already_called = true;
                        const auto& caps = JsValue::current_captured();
                        auto st = get_combinator_state(caps[0]);
                        JsValue entry = JsValue::make_object();
                        entry.set_property("status", JsValue::make_string(rejected ? "rejected" : "fulfilled"));
                        entry.set_property(rejected ? "reason" : "value", arg_or_undefined(inner, 0));
                        st->values[i] = entry;
                        if (--st->remaining == 0) {
                            return st->resolve.call({JsValue::make_array(st->values)});
                        }
                        return JsValue::make_undefined();
                    });
                    fn.function_cell()->not_constructor = true;
                    fn.set_payload_captured({holder});
                    return fn;
                };
                invoke_then(next_promise, make_handler(false), make_handler(true));
            },
            [](const std::shared_ptr<CombinatorState>& state) {
                if (--state->remaining == 0) {
                    state->resolve.call({JsValue::make_array(state->values)});
                }
            });
    });

    js_define_method(ctor, "allSettledKeyed", 1, [](Args args) {
        return run_keyed_combinator(args, /*settled=*/true, "Promise.allSettledKeyed");
    });

    {
        JsValue any_fn = js_make_method("any", 1, [](Args args) {
            const JsValue agg_ctor = JsValue::current_captured().empty()
                ? aggregate_error_constructor()
                : JsValue::current_captured()[0];
            return run_combinator(args, agg_ctor,
                [](const JsValue& holder, const std::shared_ptr<CombinatorState>& state,
                   size_t i, const JsValue& next_promise) {
                    state->values.push_back(JsValue::make_undefined());
                    ++state->remaining;
                    auto already_called = std::make_shared<bool>(false);
                    JsValue reject_el = js_make_native("", 1, [i, already_called](Args inner) {
                        if (*already_called) return JsValue::make_undefined();
                        *already_called = true;
                        const auto& caps = JsValue::current_captured();
                        auto st = get_combinator_state(caps[0]);
                        st->values[i] = arg_or_undefined(inner, 0);
                        if (--st->remaining == 0) {
                            JsValue err = make_aggregate_error(st->aggregate_error_ctor, st->values);
                            return st->reject.call({err});
                        }
                        return JsValue::make_undefined();
                    });
                    reject_el.function_cell()->not_constructor = true;
                    reject_el.set_payload_captured({holder});
                    invoke_then(next_promise, state->resolve, reject_el);
                },
                [](const std::shared_ptr<CombinatorState>& state) {
                    if (--state->remaining == 0) {
                        JsValue err = make_aggregate_error(state->aggregate_error_ctor, state->values);
                        state->reject.call({err});
                    }
                });
        });
        any_fn.set_payload_captured({aggregate_error_constructor()});
        ctor.define_property("any", any_fn, PropertyMap::Hidden);
    }

    js_define_method(ctor, "race", 1, [](Args args) {
        return run_combinator(args, JsValue::make_undefined(),
            [](const JsValue&, const std::shared_ptr<CombinatorState>& state,
               size_t, const JsValue& next_promise) {
                invoke_then(next_promise, state->resolve, state->reject);
            },
            [](const std::shared_ptr<CombinatorState>&) {});
    });

    realm.add_global("Promise", ctor);
}

} // namespace litebird
