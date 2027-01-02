// The tree-walking evaluator: statements, functions, classes and expressions.
//
// Design notes:
//  * Dispatch is a switch on AstNode::kind, not a chain of dynamic_casts.
//  * `return`, `break` and `continue` are completion values (Flow), not C++
//    exceptions. Only a JavaScript `throw` unwinds the C++ stack, as JsThrow.
//  * Every construct is evaluated here and nowhere else. There is no second
//    engine to fall back to, so a script can never run twice.

#include "litebird/js/JsInterpreter.hpp"
#include "litebird/js/BigInt.hpp"
#include "litebird/js/IterationCursor.hpp"
#include "litebird/js/JsBuiltins.hpp"
#include "litebird/js/DomBindings.hpp"
#include "litebird/js/EventLoop.hpp"
#include "litebird/js/Generator.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/JsLexer.hpp"
#include "litebird/js/Promise.hpp"
#include <chrono>
#include <cmath>
#include <limits>
#include <mutex>
#include <system_error>
#include <thread>
#include <unordered_set>

namespace litebird {

namespace {

const std::vector<const std::string*> kNoLabels;

/// The "is not a function" refusal, out of `eval_call`: the message's string
/// temporaries enlarge the frame every ordinary call level pays for, and the
/// refusal runs only when a script called something that was not one.
[[noreturn]] void throw_not_a_function(const std::string* callee_name) {
    js_throw_type_error((callee_name ? *callee_name : std::string("expression")) + " is not a function");
}

// A computed read evaluates its key expression first, then requires a
// coercible base, and only then performs ToPropertyKey. In particular, an
// object key's conversion can run arbitrary script and must not run when the
// base is nullish. Primitive keys need no user code and can still appear in
// the engine's diagnostic, preserving the familiar error message.
std::string computed_read_key(const JsValue& base, const JsValue& key) {
    if (base.is_nullish()) {
        std::string message = std::string("Cannot read properties of ") +
            (base.type == JsType::Null ? "null" : "undefined");
        if (!key.is_object_like())
            message += " (reading '" + js_to_property_key(key) + "')";
        js_throw_type_error(message);
    }
    return js_to_property_key(key);
}

// A nullish computed reference still evaluates its key expression, but never
// converts an object key. Plain assignment may defer the base error until
// after its RHS (or a destructuring iterator step/default), so make only a
// diagnostic label here; do not call user code to obtain a property name.
std::string computed_reference_key(const JsValue& base, const JsValue& key) {
    if (base.is_nullish() && key.is_object_like()) return "<computed>";
    return js_to_property_key(key);
}

bool label_matches(const std::string* label, const std::vector<const std::string*>& own) {
    if (!label) return true;                 // an unlabelled break/continue targets the nearest loop
    for (const auto* candidate : own) {
        if (*candidate == *label) return true;
    }
    return false;
}

enum class LoopAction { Next, Exit, Propagate };

struct FlagScope {
    bool& flag;
    bool saved;
    FlagScope(bool& f, bool value) : flag(f), saved(f) { flag = value; }
    ~FlagScope() { flag = saved; }
};

bool parse_copy_index(const std::string& s, size_t& out) {
    if (s.empty() || (s.size() > 1 && s[0] == '0')) return false;
    size_t v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        const size_t digit = static_cast<size_t>(c - '0');
        if (v > (std::numeric_limits<size_t>::max() - digit) / 10) return false;
        v = v * 10 + digit;
    }
    out = v;
    return true;
}

/// Checks whether `key` is currently an own enumerable property of `source`,
/// matching the live `[[GetOwnProperty]](nextKey)` + `desc.[[Enumerable]]`
/// check inside ECMA-262 §7.3.24 `CopyDataProperties`.
bool is_own_enumerable_for_copy(const JsValue& source, const std::string& key) {
    if (source.type == JsType::String) {
        size_t idx = 0;
        return parse_copy_index(key, idx) && idx < source.string_val.length();
    }
    JsObject* cell = source.property_cell();
    if (cell) {
        if (cell->klass == ObjectClass::String) {
            const auto* wrapped = static_cast<const JsValue*>(cell->internal.get());
            size_t idx = 0;
            if (wrapped && wrapped->type == JsType::String &&
                parse_copy_index(key, idx) && idx < wrapped->string_val.length()) {
                return true;
            }
        }
        if (cell->is_array) {
            if (key == "length") return false;
            size_t idx = 0;
            if (parse_copy_index(key, idx) &&
                idx < cell->array_elements.size() && !source.is_array_hole(idx)) {
                return true;
            }
        }
        auto it = cell->properties.find(key);
        if (it != cell->properties.end()) {
            return (it->flags & PropertyMap::Enumerable) != 0;
        }
        if (cell->exotic && cell->exotic->has(cell, key)) {
            bool enumerable = true;
            bool writable = false;
            if (cell->exotic->computed_property(cell, key, enumerable, writable)) {
                return enumerable;
            }
            return true;
        }
        return false;
    }
    if (const PropertyMap* map = source.loose_properties()) {
        auto it = map->find(key);
        if (it != map->end()) return (it->flags & PropertyMap::Enumerable) != 0;
    }
    return false;
}

// The helpers above stay in the anonymous namespace; this function does not:
// the bytecode VM's object-literal spread calls it, and it must keep the one
// §7.3.24 the tree-walker already ships.
} // namespace (anonymous helpers)

/// ECMA-262 §7.3.24 `CopyDataProperties(target, source, excludedItems)` — used
/// by both object spread (`{...source}`) and object rest destructuring
/// (`{...rest} = source`). Snapshots `[[OwnPropertyKeys]]` (string keys in
/// `own_keys` order followed by own symbol keys in creation order), skips any
/// key in `excluded`, checks live own-enumerability before reading, and writes
/// via `CreateDataPropertyOrThrow` (`define_property`) rather than `[[Set]]`.
void copy_data_properties(JsValue& target, const JsValue& source,
                          const std::vector<std::string>* excluded) {
    if (source.is_nullish()) return;

    auto is_excluded = [&](const std::string& key) {
        return excluded && std::find(excluded->begin(), excluded->end(), key) != excluded->end();
    };

    std::vector<std::string> cross_keys;
    if (litebird::dom::cross_origin_own_keys(source, false, cross_keys)) {
        for (const auto& key : cross_keys) {
            if (is_excluded(key)) continue;
            target.define_property(key, source.get_property(key), PropertyMap::Default);
        }
        return;
    }

    // Snapshot every own key (string keys first, then symbol keys in creation
    // order), including non-enumerable ones so a getter that flips a later
    // key's enumerability is observed when that key is reached.
    std::vector<std::string> keys = source.own_keys(/*include_non_enumerable=*/true);
    const PropertyMap* snap_map = source.property_cell() ? &source.property_cell()->properties
                                                         : source.loose_properties();
    if (snap_map) {
        for (const auto& entry : *snap_map) {
            JsValue symbol;
            if (!js_symbol_from_key(entry.first, symbol)) continue;
            keys.push_back(entry.first);
        }
    }

    for (const auto& key : keys) {
        if (is_excluded(key)) continue;
        if (!is_own_enumerable_for_copy(source, key)) continue;
        JsValue prop_val = source.get_property(key);
        target.define_property(key, std::move(prop_val), PropertyMap::Default);
    }
}

namespace {

// ---------------------------------------------------------------------------
// Active scopes
// ---------------------------------------------------------------------------
//
// The collector cannot scan native stacks, so every scope that has code running
// in it is listed here: the scopes of all the callers of the function that is
// executing, not just its own lexical chain. There is one list per thread,
// because a suspended generator or async function keeps its scopes on the
// stack of its own thread while other code runs.

struct ScopeEntry {
    JsEnvironment* env{nullptr};
    bool owned_local_ref{true};
};

struct ScopeStack {
    uint32_t agent{0};
    GeneratorData* owner_frame{nullptr};
    std::vector<ScopeEntry> scopes;
    ScopeStack();
    ~ScopeStack();
};

struct ScopeStackRegistry {
    std::mutex mutex;
    std::vector<ScopeStack*> stacks;

    ScopeStackRegistry() {
        Heap::default_heap().add_root_provider(this, [this](std::vector<JsValue*>&) {
            // Runs inside a collection. Script threads take turns, so every
            // other thread's list is at rest while this one reads it.
            // A suspended generator's scope stack is traced from the generator
            // object itself (`trace_extra`), not as an unconditional root —
            // otherwise an unreachable suspended generator roots its own
            // enclosing scope and can never be collected.
            const uint32_t current = Heap::current_agent();
            std::lock_guard<std::mutex> lock(mutex);
            for (ScopeStack* stack : stacks) {
                if (stack->agent != current) continue;
                if (stack->owner_frame && !stack->owner_frame->is_coroutine &&
                    !stack->owner_frame->is_running()) {
                    continue;
                }
                for (const ScopeEntry& entry : stack->scopes) {
                    Heap::default_heap().mark_environment(entry.env);
                }
            }
        });
    }
};

ScopeStackRegistry& scope_registry() {
    static ScopeStackRegistry* registry = new ScopeStackRegistry();     // never destroyed: threads may outlive main()
    return *registry;
}

ScopeStack::ScopeStack() : agent(Heap::current_agent()) {
    auto& registry = scope_registry();
    std::lock_guard<std::mutex> lock(registry.mutex);
    registry.stacks.push_back(this);
}

ScopeStack::~ScopeStack() {
    auto& registry = scope_registry();
    std::lock_guard<std::mutex> lock(registry.mutex);
    registry.stacks.erase(std::remove(registry.stacks.begin(), registry.stacks.end(), this), registry.stacks.end());
}

ScopeStack& active_scopes() {
    static thread_local ScopeStack stack;
    return stack;
}

/// Lists `env` as active for the lifetime of this object. The caller keeps the
/// scope alive; this only makes it visible to the collector. Passing nullptr
/// is a no-op so callers can conditionally root lexical loop scopes.
/// `owned_local_ref` records whether the enclosing C++ frame holds its own
/// local `shared_ptr<JsEnvironment>` to `env` (used when counting references
/// held on a suspended generator's parked stack).
struct EnvScope {
    ScopeStack& stack;
    bool pushed{false};
    explicit EnvScope(const std::shared_ptr<JsEnvironment>& env, bool owned_local_ref = true)
        : stack(active_scopes()), pushed(env != nullptr) {
        if (pushed) stack.scopes.push_back({env.get(), owned_local_ref});
    }
    ~EnvScope() {
        if (pushed) stack.scopes.pop_back();
    }
    EnvScope(const EnvScope&) = delete;
    EnvScope& operator=(const EnvScope&) = delete;
};

/// Associates a worker thread's ScopeStack with its GeneratorData for the
/// lifetime of the worker body, clearing the link before finish() wakes the
/// resumer.
struct FrameScopeGuard {
    GeneratorData* frame;
    ScopeStack& stack;
    FrameScopeGuard(GeneratorData* f, ScopeStack& s) : frame(f), stack(s) {
        stack.owner_frame = f;
        frame->active_scope_stack = &stack;
    }
    ~FrameScopeGuard() {
        frame->active_scope_stack = nullptr;
        stack.owner_frame = nullptr;
    }
    FrameScopeGuard(const FrameScopeGuard&) = delete;
    FrameScopeGuard& operator=(const FrameScopeGuard&) = delete;
};

JsTokenType binary_operator_for(JsTokenType assign_op) {
    switch (assign_op) {
        case JsTokenType::PlusEqual: return JsTokenType::Plus;
        case JsTokenType::MinusEqual: return JsTokenType::Minus;
        case JsTokenType::StarEqual: return JsTokenType::Star;
        case JsTokenType::SlashEqual: return JsTokenType::Slash;
        case JsTokenType::PercentEqual: return JsTokenType::Percent;
        case JsTokenType::PowerEqual: return JsTokenType::Power;
        case JsTokenType::ShiftLeftEqual: return JsTokenType::ShiftLeft;
        case JsTokenType::ShiftRightEqual: return JsTokenType::ShiftRight;
        case JsTokenType::ShiftRightUnsignedEqual: return JsTokenType::ShiftRightUnsigned;
        case JsTokenType::AmpEqual: return JsTokenType::Amp;
        case JsTokenType::PipeEqual: return JsTokenType::Pipe;
        case JsTokenType::CaretEqual: return JsTokenType::Caret;
        default: return JsTokenType::Eof;
    }
}

/// Property lookup that starts at `start` but runs getters against `receiver`:
/// what `super.x` needs. In a static method `start` is the cell of the parent
/// class, a function.
JsValue get_with_receiver(JsObject* start, const std::string& key, const JsValue& receiver) {
    return js_get_from_chain(start, key, receiver);
}


[[noreturn]] void throw_tdz_error(const std::string& name) {
    if (name == "this") {
        js_throw_error(JsErrorKind::ReferenceError,
                       "Must call super constructor in derived class before accessing 'this' or returning from "
                       "derived constructor");
    }
    js_throw_error(JsErrorKind::ReferenceError, "Cannot access '" + name + "' before initialization");
}

void declare_lexicals(const std::vector<LexicalDecl>& decls, const std::shared_ptr<JsEnvironment>& env) {
    for (const auto& decl : decls) env->declare_lexical(decl.name, decl.is_const);
}

std::shared_ptr<JsEnvironment> copy_scope(const std::shared_ptr<JsEnvironment>& source,
                                          const std::shared_ptr<JsEnvironment>& parent) {
    auto copy = std::make_shared<JsEnvironment>(parent);
    for (const auto& binding : source->bindings()) {
        if (!binding.is_initialized) copy->declare_lexical(binding.name, binding.is_const);
        else if (binding.is_lexical) copy->initialize_lexical(binding.name, binding.value, binding.is_const);
        else if (binding.is_const) copy->define_const(binding.name, binding.value);
        else copy->define(binding.name, binding.value);
    }
    return copy;
}

// ---------------------------------------------------------------------------
// CreateAsyncFromSyncIterator
// ---------------------------------------------------------------------------
//
// When an async generator's `yield*` finds no `@@asyncIterator`, the spec
// (ES §7.4.3) wraps the sync iterator in an async one. The wrapper's
// `next`/`return`/`throw` call the sync iterator with the argument they
// were handed, and return a promise; a throwing call or a non-object result
// rejects that promise, and the result's value is awaited. The wrapper has
// its own `return` and `throw` methods even if the sync iterator lacks them;
// those methods handle the missing delegate method themselves.
JsValue iterator_result_pair(const JsValue& value, bool done) {
    JsValue object = JsValue::make_object();
    object.set_property("value", value);
    object.set_property("done", JsValue::make_boolean(done));
    return object;
}

// IteratorClose for the sync iterator an async-from-sync wrapper wraps:
// called when a yielded value rejects, and when the sync iterator is closed
// without a return method. Errors are swallowed (the close never passes an
// argument), matching IteratorClose with a throw completion.
void js_close_sync_inner(const JsValue& sync_iterator) {
    JsValue ret;
    JsValue error;
    if (!js_capture_throw([&] { ret = sync_iterator.get_property("return"); }, error)) return;
    if (!ret.is_function()) return;
    js_capture_throw([&] { ret.call_with_this(sync_iterator, {}); }, error);
}

// GetMethod for the spec's wrapper protocol: GetV, where undefined and null
// both mean "absent". Returns true when a method (or undefined) came back;
// false when the get or the callable check threw — in which case `thrown`
// carries the error and the wrapper rejects with it.
bool js_get_wrapper_method(const JsValue& sync_iterator, const char* key, JsValue& method, JsValue& thrown) {
    JsValue raw;
    if (!js_capture_throw([&] { raw = sync_iterator.get_property(key); }, thrown)) return false;
    if (raw.is_nullish()) {
        method = JsValue::make_undefined();
        return true;
    }
    if (!raw.is_function()) {
        thrown = js_make_error(JsErrorKind::TypeError, std::string("Iterator does not have a '") + key + "' method.");
        return false;
    }
    method = raw;
    return true;
}

// AsyncFromSyncIteratorContinuation: await the step result's done, then its
// value, then the value itself; a rejected value closes the sync iterator
// (closeOnRejection) before it reaches the consumer.
JsValue js_call_awaited(const JsValue& sync_iterator, const char* key, const JsValue& method,
                        bool arg_present, const JsValue& arg) {
    JsValue result;
    JsValue thrown;
    const bool call_ok = js_capture_throw([&] {
        if (!method.is_function())
            js_throw_type_error(std::string("Iterator does not have a '") + key + "' method.");
        result = arg_present ? method.call_with_this(sync_iterator, {arg})
                             : method.call_with_this(sync_iterator, {});
    }, thrown);
    if (!call_ok) return Promise::make_rejected(thrown);
    // The sync iterator's result must be an object, before either property
    // is read. In particular, numbers and strings must not be boxed here.
    if (!result.is_object_like())
        return Promise::make_rejected(js_make_error(JsErrorKind::TypeError, "Iterator result is not an object."));
    JsValue done_value, value_value;
    if (!js_capture_throw([&] {
            done_value = result.get_property("done");
            value_value = result.get_property("value");
        }, thrown)) {
        return Promise::make_rejected(thrown);
    }
    const bool done = done_value.is_truthy();
    const bool close_on_rejection = std::string(key) != "return";
    // AsyncFromSyncIteratorContinuation steps 6-7: valueWrapper is
    // PromiseResolve(%Promise%, value) — which reads a promise value's
    // `constructor` (§27.2.1.4) — and an abrupt completion there, with
    // done false and closeOnRejection true, closes the sync iterator
    // before the wrapper's promise rejects with the original reason.
    // `to_promise` alone skipped the read: a poisoned `constructor`
    // getter neither rejected nor closed (Phase 1620).
    JsValue value_wrapper = value_value;
    JsValue resolve_thrown;
    if (const JsValue* promise_ctor = JsIntrinsics::get().find_global("Promise")) {
        if (!js_capture_throw(
                [&] { value_wrapper = Promise::resolve_from(*promise_ctor, value_value); },
                resolve_thrown)) {
            if (!done && close_on_rejection) js_close_sync_inner(sync_iterator);
            return Promise::make_rejected(resolve_thrown);
        }
    }
    auto data = std::make_shared<PromiseData>();
    Promise::subscribe(Promise::to_promise(value_wrapper),
                       [data, done, sync_iterator, close_on_rejection](bool rejected, const JsValue& settled) {
        if (rejected) {
            if (!done && close_on_rejection) js_close_sync_inner(sync_iterator);
            Promise::reject(data, settled);
            return;
        }
        Promise::resolve(data, iterator_result_pair(settled, done));
    });
    return Promise::create_promise_instance(data);
}

JsValue js_make_async_from_sync(const JsValue& sync_iterator) {
    // The iterator record caches `next` once, at creation time: a plain Get
    // (a throwing getter throws out of the record creation, i.e. out of
    // here). A missing next fails at the first call, not here.
    JsValue sync_next = sync_iterator.get_property("next");
    JsValue object = JsValue::make_object();

    js_define_method(object, "next", 1, [sync_iterator, sync_next](const std::vector<JsValue>& args) {
        const bool present = !args.empty();
        const JsValue arg = present ? args[0] : JsValue::make_undefined();
        return js_call_awaited(sync_iterator, "next", sync_next, present, arg);
    });

    js_define_method(object, "return", 1, [sync_iterator](const std::vector<JsValue>& args) {
        const bool present = !args.empty();
        const JsValue arg = present ? args[0] : JsValue::make_undefined();
        JsValue method, thrown;
        if (!js_get_wrapper_method(sync_iterator, "return", method, thrown))
            return Promise::make_rejected(thrown);
        if (method.is_undefined()) {
            // GetMethod returned undefined: the sync iterator is closed by
            // resolving with done: true — the value is returned to the
            // consumer without any call.
            auto data = std::make_shared<PromiseData>();
            Promise::resolve(data, iterator_result_pair(arg, /*done=*/true));
            return Promise::create_promise_instance(data);
        }
        return js_call_awaited(sync_iterator, "return", method, present, arg);
    });

    js_define_method(object, "throw", 1, [sync_iterator](const std::vector<JsValue>& args) {
        const bool present = !args.empty();
        const JsValue arg = present ? args[0] : JsValue::make_undefined();
        JsValue method, thrown;
        if (!js_get_wrapper_method(sync_iterator, "throw", method, thrown))
            return Promise::make_rejected(thrown);
        if (method.is_undefined()) {
            // No throw method: IteratorClose(syncIterator, NormalCompletion)
            // gives it a chance to clean up first (§27.1.6.2). A close that
            // itself goes abrupt — the `return` getter or the call throws —
            // rejects with that error; a close that completes is followed
            // by the protocol-violation TypeError. The consumer never sees
            // a step. (Swallowing the close's error here reported the
            // TypeError for a poisoned `return` getter: Phase 1620.)
            JsValue close_thrown;
            const bool closed = js_capture_throw([&] {
                JsValue ret = sync_iterator.get_property("return");
                if (!ret.is_nullish()) {
                    if (!ret.is_function())
                        js_throw_type_error("Iterator 'return' is not a function");
                    ret.call_with_this(sync_iterator, {});
                }
            }, close_thrown);
            if (!closed) return Promise::make_rejected(close_thrown);
            return Promise::make_rejected(js_make_error(
                JsErrorKind::TypeError, "The iterator does not provide a 'throw' method."));
        }
        return js_call_awaited(sync_iterator, "throw", method, present, arg);
    });
    return object;
}

} // namespace

JsValue js_create_async_from_sync_iterator(const JsValue& sync_iterator) {
    return js_make_async_from_sync(sync_iterator);
}

// ---------------------------------------------------------------------------
// Programs
// ---------------------------------------------------------------------------

std::vector<JsInterpreter::EvalFrame>& JsInterpreter::eval_call_stack() {
    thread_local std::vector<EvalFrame> stack;
    return stack;
}

JsValue JsInterpreter::run(std::string_view source) {
    // Functions keep a reference to the text they were parsed from.
    auto text = std::make_shared<const std::string>(source);
    JsLexer lexer(*text);
    auto tokens = lexer.tokenize_all();
    JsParser parser(std::move(tokens), text);
    auto program = parser.parse_program();
    return run_program(*program);
}

JsValue JsInterpreter::run_program(const Program& program) {
    return run_program(program, nullptr, false, false);
}

JsValue JsInterpreter::run_program(const Program& program, const std::shared_ptr<JsEnvironment>& scope,
                                   bool direct_eval, bool is_eval) {
    CallDepthGuard depth_guard(*this);
    JsIntrinsics::set_current(m_realm.get());
    const bool eval_mode = direct_eval || is_eval;
    EnvPtr target = scope ? scope : m_global_env;
    EnvScope env_scope(target);

    // A script's strictness is its own, and for as long as it runs it is the
    // global scope's too (the global scope is shared by every script). An
    // indirect eval runs in a fresh declarative child of the global scope with
    // strictness determined purely by its own text. A direct eval inherits the
    // strictness of its caller unless its own text opens with "use strict".
    struct StrictScope {
        JsEnvironment& env;
        int8_t saved;
        bool active;
        StrictScope(JsEnvironment& e, bool strict, bool is_active) : env(e), saved(e.strict_mode), active(is_active) {
            if (active) env.strict_mode = strict ? 1 : 0;
        }
        ~StrictScope() {
            if (active) env.strict_mode = saved;
        }
    } strict_scope(*target, program.is_strict, !eval_mode);

    // Every eval (direct or indirect) gets its own declarative environment
    // (`layer`) for `let`, `const`, and `class` (and for `var` / `function`
    // when strict).
    EnvPtr body = target;
    std::shared_ptr<JsEnvironment> layer;
    const bool strict_eval = eval_mode && (program.is_strict || (direct_eval && target->is_strict()));
    if (eval_mode) {
        layer = std::make_shared<JsEnvironment>(target);
        layer->strict_mode = direct_eval ? (program.is_strict ? 1 : -1) : (program.is_strict ? 1 : 0);
        body = layer;
    }
    EnvScope layer_scope(layer);

    EnvPtr var_target = strict_eval ? body : target;
    if (direct_eval && !strict_eval) var_target = target->var_scope();

    // EvalDeclarationInstantiation (ECMA-262 §19.2.1.1.1): reject `var` /
    // `function` hoisting that would collide with an intervening lexical
    // environment, catch parameter (unless simple catch under Annex B.3.5), or
    // global lexical / restricted property BEFORE mutating anything.
    //
    // §19.2.1.4's `arguments` refusal (Phase 1694): a sloppy direct eval
    // evaluated in an ordinary function's parameter environment may not
    // declare `arguments` at all — the parameter environment carries the
    // function's `arguments` object binding, so the declaration would
    // collide with it however the body is written. The check below walks
    // intervening environments for the name, which catches a parameter
    // itself named `arguments`; this one catches the environment the
    // initializers run in whether or not any parameter bears the name.
    // Arrows are exempt (their parameter environment is unmarked: no
    // `arguments` object), as are body evals, whose environment is the
    // variable environment or a body/lexical child of it, not the
    // parameter one.
    if (direct_eval && !strict_eval && target->is_parameter_scope()) {
        const bool declares_arguments =
            std::find(program.var_names.begin(), program.var_names.end(), "arguments") !=
                program.var_names.end() ||
            std::any_of(program.functions.begin(), program.functions.end(),
                        [](const auto* decl) { return decl->fn->name == "arguments"; });
        if (declares_arguments) {
            js_throw_error(JsErrorKind::SyntaxError, "Identifier 'arguments' has already been declared");
        }
    }
    if (eval_mode && !strict_eval) {
        for (JsEnvironment* s = target.get(); s && s != var_target.get(); s = s->parent_raw()) {
            for (const auto& name : program.var_names) {
                if (s->is_simple_catch && s->simple_catch_name == name) continue;
                if (s->has_own(name)) {
                    js_throw_error(JsErrorKind::SyntaxError,
                                   "Identifier '" + name + "' has already been declared");
                }
            }
            for (const auto* decl : program.functions) {
                if (s->is_simple_catch && s->simple_catch_name == decl->fn->name) continue;
                if (s->has_own(decl->fn->name)) {
                    js_throw_error(JsErrorKind::SyntaxError,
                                   "Identifier '" + decl->fn->name + "' has already been declared");
                }
            }
        }
    }

    const bool global_var_target = (var_target == m_global_env);
    JsObject* global_cell = global_var_target ? m_global_object.object_val : nullptr;

    // GlobalDeclarationInstantiation (ECMA-262 §16.1.7 step 5.a/c): reject any
    // top-level lexical declaration colliding with a permanent global binding
    // (`undefined`, `NaN`, `Infinity`) or a non-configurable own property of
    // the global object (prior script `var`/`function` or `Object.defineProperty`
    // with `configurable: false`) before hoisting or mutating anything.
    // (Cross-`js.eval()` lexical re-declarations stay REPL-like because existing
    // `TestPage` unit suites reuse names like `class C {}` across calls.)
    // §16.1.7 step 3 (HasLexicalDeclaration): a lexical declaration of a
    // *second* script refuses the name a previous script declared lexically.
    // The check was once left to the REPL's tastes because unit suites reused
    // names like `class C {}` across calls; the suites say so now, and Node
    // v22.22.3 (vm.runInThisContext) refuses with this sentence.
    if (!eval_mode && body == m_global_env) {
        for (const auto& decl : program.lexical_decls) {
            if (auto* b = m_global_env->find_own(decl.name)) {
                if (b->is_lexical || (!b->is_lexical && !m_global_env->is_configurable_binding(*b))) {
                    js_throw_error(JsErrorKind::SyntaxError,
                                   "Identifier '" + decl.name + "' has already been declared");
                }
            }
            if (global_cell) {
                auto it = global_cell->properties.find(decl.name);
                if (it != global_cell->properties.end() && !(it->flags & PropertyMap::Configurable)) {
                    js_throw_error(JsErrorKind::SyntaxError,
                                   "Identifier '" + decl.name + "' has already been declared");
                }
            }
        }
    }

    auto check_global_lexical_conflict = [&](const std::string& name) {
        if (auto* b = m_global_env->find_own(name); b && b->is_lexical) {
            js_throw_error(JsErrorKind::SyntaxError, "Identifier '" + name + "' has already been declared");
        }
    };

    if (global_var_target) {
        for (const auto& name : program.var_names) {
            check_global_lexical_conflict(name);
            if (!m_global_env->has_own(name) && global_cell) {
                auto it = global_cell->properties.find(name);
                if (it == global_cell->properties.end() && !global_cell->extensible) {
                    // Node v22.22.3 words the *creation* refusal "Cannot add
                    // property": a global binding is a store-shaped define, not
                    // Object.defineProperty's.
                    js_throw_type_error("Cannot add property " + name + ", object is not extensible");
                }
            }
        }
        for (const auto* decl : program.functions) {
            const std::string& name = decl->fn->name;
            check_global_lexical_conflict(name);
            if (auto* b = m_global_env->find_own(name)) {
                if (b->is_readonly) {
                    js_throw_type_error("Cannot redefine non-configurable property '" + name + "'");
                }
                continue;
            }
            if (global_cell) {
                auto it = global_cell->properties.find(name);
                if (it != global_cell->properties.end()) {
                    if (!(it->flags & PropertyMap::Configurable) &&
                        ((it->flags & PropertyMap::Accessor) ||
                         !(it->flags & PropertyMap::Writable) ||
                         !(it->flags & PropertyMap::Enumerable))) {
                        js_throw_type_error("Cannot redefine property: " + name);
                    }
                } else if (!global_cell->extensible) {
                    // The same store-shaped wording Node v22.22.3 uses for a
                    // fresh function binding on a non-extensible global.
                    js_throw_type_error("Cannot add property " + name + ", object is not extensible");
                }
            }
        }
    }

    // Hoist functions before `var`s (ECMA-262 §19.2.1.1.1 / §16.1.7) so a `var f`
    // without an initializer never overwrites a hoisted `function f`.
    for (const auto* decl : program.functions) {
        const std::string& name = decl->fn->name;
        JsValue fn = make_function(decl->fn, body);
        if (global_var_target) {
            if (auto* b = m_global_env->find_own(name)) {
                if (!b->is_readonly && !b->is_lexical) b->value = fn;
            } else if (global_cell) {
                auto it = global_cell->properties.find(name);
                uint8_t flags = eval_mode
                                    ? static_cast<uint8_t>(PropertyMap::Default)
                                    : static_cast<uint8_t>(PropertyMap::Writable | PropertyMap::Enumerable);
                if (it != global_cell->properties.end() && !(it->flags & PropertyMap::Configurable)) {
                    flags = it->flags;
                }
                m_global_object.define_property(name, fn, flags);
            } else {
                var_target->define(name, fn);
            }
        } else {
            const bool existed = var_target->has_own(name);
            var_target->define(name, fn);
            if (!existed && eval_mode && !strict_eval) {
                if (auto* b = var_target->find_own(name)) b->is_deletable = true;
            }
        }
    }

    for (const auto& name : program.var_names) {
        if (global_var_target) {
            if (m_global_env->has_own(name)) continue;
            if (global_cell) {
                auto existing = global_cell->properties.find(name);
                // A member the attached Window interface moved onto this
                // object takes the name over in Node-shaped global scope,
                // where no such member stood in front of the declaration —
                // and §8.1.1.6.1 step 5 has a script `var` replace a
                // configurable own property whatever kind it is, so the
                // prelude's `var print` replaces the interface's stub the
                // same way it replaces any accessor. The entry carries the
                // FromGlobalInterface bit only while the interface set it;
                // a var of an engine global or a script's own name keeps the
                // rule the rest of the table follows.
                const bool moved_member = existing != global_cell->properties.end() &&
                    (existing->flags & PropertyMap::FromGlobalInterface);
                if (moved_member ||
                    global_cell->properties.find(name) == global_cell->properties.end()) {
                    const uint8_t flags =
                        eval_mode ? static_cast<uint8_t>(PropertyMap::Default)
                                  : static_cast<uint8_t>(PropertyMap::Writable | PropertyMap::Enumerable);
                    m_global_object.define_property(name, JsValue::make_undefined(), flags);
                }
            } else if (!var_target->has_own(name)) {
                var_target->define(name, JsValue::make_undefined());
            }
        } else if (!var_target->has_own(name)) {
            var_target->define(name, JsValue::make_undefined());
            if (eval_mode && !strict_eval) {
                if (auto* b = var_target->find_own(name)) b->is_deletable = true;
            }
        }
    }

    std::vector<std::string> annex_b_skipped;
    if (!program.is_strict && !strict_eval && !program.annex_b_var_names.empty()) {
        auto is_declared = [&](const std::string& name) {
            if (std::find(program.var_names.begin(), program.var_names.end(), name) != program.var_names.end()) {
                return true;
            }
            for (const auto* decl : program.functions) {
                if (decl && decl->fn && decl->fn->name == name) return true;
            }
            return false;
        };
        for (const auto& name : program.annex_b_var_names) {
            bool skip = false;
            if (eval_mode) {
                for (JsEnvironment* s = target.get(); s && s != var_target.get(); s = s->parent_raw()) {
                    if (s->is_simple_catch && s->simple_catch_name == name) continue;
                    if (s->has_own(name)) {
                        skip = true;
                        break;
                    }
                }
            }
            if (!skip && global_var_target) {
                if (auto* b = m_global_env->find_own(name); b && b->is_lexical) {
                    skip = true;
                }
            }
            if (skip) {
                annex_b_skipped.push_back(name);
                continue;
            }
            if (is_declared(name)) continue;
            if (global_var_target) {
                if (m_global_env->has_own(name)) continue;
                if (global_cell) {
                    auto existing = global_cell->properties.find(name);
                    if (existing == global_cell->properties.end()) {
                        if (!global_cell->extensible) {
                            annex_b_skipped.push_back(name);
                            continue;
                        }
                        const uint8_t flags =
                            eval_mode ? static_cast<uint8_t>(PropertyMap::Default)
                                      : static_cast<uint8_t>(PropertyMap::Writable | PropertyMap::Enumerable);
                        m_global_object.define_property(name, JsValue::make_undefined(), flags);
                    } else if (existing->flags & PropertyMap::FromGlobalInterface) {
                        const uint8_t flags =
                            eval_mode ? static_cast<uint8_t>(PropertyMap::Default)
                                      : static_cast<uint8_t>(PropertyMap::Writable | PropertyMap::Enumerable);
                        m_global_object.define_property(name, JsValue::make_undefined(), flags);
                    }
                } else {
                    var_target->define(name, JsValue::make_undefined());
                }
            } else if (!var_target->has_own(name)) {
                var_target->define(name, JsValue::make_undefined());
                if (eval_mode) {
                    if (auto* b = var_target->find_own(name)) b->is_deletable = true;
                }
            }
        }
    }

    // Preserve configurable built-in/host global bindings on `m_global_object`
    // before a top-level lexical declaration shadows the name in `m_global_env`
    // (ECMA-262 §9.1.1.4 separates declarative and object global records, so
    // `let Array;` leaves `globalThis.Array` intact with its descriptor).
    if (!eval_mode && body == m_global_env && global_cell) {
        for (const auto& decl : program.lexical_decls) {
            if (auto* b = m_global_env->find_own(decl.name); b && !b->is_lexical) {
                if (global_cell->properties.find(decl.name) == global_cell->properties.end()) {
                    uint8_t flags = PropertyMap::Configurable;
                    if (!b->is_readonly) flags |= PropertyMap::Writable;
                    if (!b->is_builtin) flags |= PropertyMap::Enumerable;
                    m_global_object.define_property(decl.name, b->value, flags);
                }
            }
        }
    }

    declare_lexicals(program.lexical_decls, body);

    Frame frame;
    frame.track_completion = true;
    if (!annex_b_skipped.empty()) frame.annex_b_skipped = &annex_b_skipped;
    Flow flow = exec_list(program.statements, body, frame);
    if (flow == Flow::Return) return std::move(frame.return_value);
    // UpdateEmpty(completion, undefined) on the finished script: a program
    // whose last statement left no value answers `undefined`.
    if (frame.completion_empty) return JsValue::make_undefined();
    return std::move(frame.completion);
}

JsValue JsInterpreter::eval_source(const std::string& source) {
    // A call from outside any call expression -- a host calling `eval`'s
    // function value, say -- has no call site to answer for it, and is as
    // indirect as `(0, eval)` is.
    const EvalFrame frame = eval_call_stack().empty() ? EvalFrame{} : eval_call_stack().back();
    if (!frame.direct || !frame.environment) {
        auto text = std::make_shared<const std::string>(source);
        JsLexer lexer(*text);
        auto tokens = lexer.tokenize_all();
        JsParser parser(std::move(tokens), text);
        auto program = parser.parse_program();
        return run_program(*program, nullptr, /*direct_eval=*/false, /*is_eval=*/true);
    }

    auto text = std::make_shared<const std::string>(source);
    JsLexer lexer(*text);
    auto tokens = lexer.tokenize_all();
    JsParserContext parser_context;
    parser_context.direct_eval = true;
    parser_context.strict = frame.environment->is_strict();
    parser_context.allow_super_property = frame.allow_super_property;
    parser_context.allow_super_call = frame.allow_super_call;
    parser_context.allow_new_target = frame.allow_new_target;
    parser_context.forbid_arguments = frame.forbid_arguments;
    JsParser parser(std::move(tokens), text, parser_context);
    // A direct eval written inside a class body can name that class's private
    // fields; the class put them in scope when it was evaluated, so they are
    // found the same way a `let` of the caller's is found.
    {
        std::vector<std::string> visible;
        for (JsEnvironment* scope = const_cast<JsEnvironment*>(frame.environment); scope; scope = scope->parent_raw()) {
            for (const auto& binding : scope->bindings()) {
                if (!binding.name.empty() && binding.name[0] == '#') visible.push_back(binding.name);
            }
        }
        parser.seed_private_names(std::move(visible));
    }
    auto program = parser.parse_program();
    // The scope has to outlive this call: the bindings its `var`s make belong
    // to the function whose code called it, and are read after it returns.
    JsEnvironment* running = const_cast<JsEnvironment*>(frame.environment);
    return run_program(*program, running->shared_from_this(), /*direct_eval=*/true, /*is_eval=*/true);
}

void JsInterpreter::hoist_functions(const std::vector<const FunctionDeclStmt*>& functions, const EnvPtr& env) {
    for (const auto* decl : functions) {
        env->define(decl->fn->name, make_function(decl->fn, env));
    }
}

void JsInterpreter::exec_annex_b_function_decl(const FunctionDeclStmt* decl, const EnvPtr& env,
                                               const Frame& frame) {
    const std::string& name = decl->fn->name;
    if (frame.annex_b_skipped &&
        std::find(frame.annex_b_skipped->begin(), frame.annex_b_skipped->end(), name) !=
            frame.annex_b_skipped->end()) {
        return;
    }
    auto* local = env->find_own(name);
    if (!local) return;
    JsValue fobj = local->value;
    EnvPtr genv = env->var_scope();
    if (genv == m_global_env) {
        if (auto* b = m_global_env->find_own(name)) {
            if (!b->is_readonly && !b->is_lexical) b->value = fobj;
        } else if (m_global_object.object_val) {
            JsValue target = m_global_object;
            target.set_property(name, fobj);
        } else {
            m_global_env->define(name, fobj);
        }
        return;
    }
    if (auto* b = genv->find_own(name)) {
        if (!b->is_const && !b->is_readonly) b->value = fobj;
    } else {
        genv->define(name, fobj);
        if (auto* b = genv->find_own(name)) b->is_deletable = true;
    }
}

// ---------------------------------------------------------------------------
// Functions
// ---------------------------------------------------------------------------

/// The `name` a *definition* gives the function it makes.
///
/// §15.4.4/§15.4.5 (SetFunctionName) put the name in the hands of the
/// production: a FunctionExpression written as the value of a property takes
/// the property key, and an accessor takes the key with `get `/`set ` in front
/// of it. A symbol key is not its string form -- there is no string form -- but
/// `[` + its description + `]`, and a symbol with no description contributes
/// nothing, so an anonymous symbol-keyed method is named `""`.
///
/// `key` is the key's string form and `computed` is the value a computed key
/// evaluated to, which is the only way the key can be a symbol. Both are
/// needed: the string form is what a symbol's opaque internal text looks like,
/// and it is the whole answer for every other kind of key.
std::string js_defined_name(const std::string& key, const JsValue* computed, const char* prefix) {
    std::string name = prefix;
    if (computed && computed->type == JsType::Symbol) {
        // The description, not `toString()`: a symbol with none contributes
        // nothing at all, where `String(Symbol())` is the text "Symbol()".
        // It rides in the value's extra block (JsValue::make_symbol), which is
        // where Symbol.prototype.description reads it too.
        //
        // `Symbol("")` is not that symbol: its description is the empty string
        // and its name is `[]`, where `Symbol()`'s is `""`. The two print the
        // same and are told apart by the flag, not by the text being empty.
        if (!computed->symbol_without_description()) {
            name += "[" + computed->symbol_description_text() + "]";
        }
        return name;
    }
    return name + key;
}

static std::string defined_name(const std::string& key, const JsValue* computed, const char* prefix) {
    return js_defined_name(key, computed, prefix);
}

/// `fd.name`, overridden by the definition that made the function.
///
/// The parser gives a method or an accessor its key as a name already, because
/// that is right by default; a definition that knows better -- a private
/// name's spelling, an accessor's `get `/`set `, a symbol key's description --
/// sets the name here instead of working out which case it is standing in.
/// §10.2.9 SetFunctionName, which *defines* `name` (§10.1.7 DefinePropertyOrThrow
/// with {value: name, writable: false, enumerable: false, configurable: true})
/// rather than assigning to it. The difference is visible wherever a `name`
/// already stands and is not a plain writable data property: a static
/// `name() {}` is what a class has before its own SetFunctionName runs, and the
/// language's answer is the name from the key, in the attributes above, not the
/// method. `name_function` assigns, for the sites that are an assignment.
void JsInterpreter::set_method_name(JsValue& fn, const std::string& name) const {
    name_function(fn, name);
    if (JsObject* cell = fn.property_cell()) {
        JsValue value = JsValue::make_string(name);
        auto entry = cell->properties.find("name");
        if (entry == cell->properties.end()) cell->properties["name"] = value;
        entry = cell->properties.find("name");
        entry->flags = PropertyMap::Configurable;
        entry->second = value;
    }
}

void JsInterpreter::name_function(JsValue& fn, const std::string& name) const {
    if (auto* fd = const_cast<JsValue::FunctionData*>(fn.function_data())) fd->name = name;
    if (JsObject* cell = fn.property_cell()) {
        auto entry = cell->properties.find("name");
        if (entry != cell->properties.end()) entry->second = JsValue::make_string(name);
    }
}

JsInterpreter::ScriptOrModuleRecord JsInterpreter::active_script_or_module() const {
    for (auto it = m_script_or_module_stack.rbegin(); it != m_script_or_module_stack.rend(); ++it) {
        if (it->has_script) return *it;
    }
    return {};
}

bool JsInterpreter::push_script_or_module(const ScriptOrModuleRecord& record) {
    auto& stack = m_script_or_module_stack;
    if (stack.empty()) {
        if (!record.has_script && record.base_url.empty() &&
            !record.include_credentials && !record.omit_credentials) {
            return false;
        }
    } else {
        const auto& top = stack.back();
        if (top.has_script == record.has_script &&
            top.include_credentials == record.include_credentials &&
            top.omit_credentials == record.omit_credentials &&
            top.base_url == record.base_url) {
            return false;
        }
    }
    stack.push_back(record);
    return true;
}

void JsInterpreter::pop_script_or_module() {
    if (!m_script_or_module_stack.empty()) {
        m_script_or_module_stack.pop_back();
    }
}

JsValue JsInterpreter::make_function(const std::shared_ptr<FunctionNode>& node, const EnvPtr& env,
                                     const std::string& name_hint) {
    JsValue fn;
    fn.type = JsType::Function;
    auto& fd = fn.ensure_function_data();
    fd.node = node;
    fd.closure = env;
    fd.name = node->name.empty() ? name_hint : node->name;
    fd.length = node->length;
    fd.is_async = node->is_async;
    fd.is_generator = node->is_generator;
    fd.is_arrow = node->is_arrow;
    fd.is_class_constructor = node->is_class_constructor;
    fd.is_strict = node->is_strict;
    fd.is_constructor = !node->is_arrow && !node->is_method && !node->is_async && !node->is_generator;
    fd.body = node->body;
    fd.script_or_module = active_script_or_module();
    // §10.2.4 [[Realm]]: the realm whose code is running — an eval, a
    // script, the Function constructor with its own realm made current —
    // so a default prototype asked of this function later comes from there.
    fd.realm = &JsIntrinsics::get();
    if (node->simple_params) fd.params = node->simple_param_names();

    // The entry point deliberately does not capture the function value itself:
    // that would be a reference cycle. The callee arrives through the call
    // context instead.
    std::shared_ptr<const FunctionNode> shared_node = node;
    // The scope is owned once, by `fd.closure` above. This callable lives in
    // the same payload, so a plain pointer is enough, and a second owner here
    // would hide from the collector how many closures really share a scope.
    JsEnvironment* closure = env.get();
    fd.native_fn = [this, alive = m_alive, shared_node, closure](const std::vector<JsValue>& args) {
        JsValue this_val;
        JsValue callee;
        // Whoever called construct() holds this for as long as the call runs.
        const JsValue* new_target = nullptr;
        bool is_construct = false;
        JsValue::take_call_context(this_val, is_construct, &callee, &new_target);
        // The interpreter that created this function is gone: a timer or a
        // listener outlived it. There is nothing left to run the body with.
        if (!alive->load()) return JsValue::make_undefined();
        return invoke_function(shared_node, closure ? closure->shared_from_this() : nullptr, callee, this_val,
                               is_construct, args, new_target);
    };

    // `name` and `length` are ordinary own properties of the function, not
    // values answered out of the payload: §10.2.9/§10.2.5 give them
    // `{ writable: false, enumerable: false, configurable: true }`, so a write
    // through a non-strict reference is ignored, a strict one throws, a delete
    // removes them, and `Object.getOwnPropertyNames` lists them. They are
    // installed here, in this order, because the standard's order *is*
    // insertion order and Node prints `["length","name",...]`.
    if (JsObject* cell = fn.property_cell(/*create=*/true)) {
        cell->properties.entry("length").second = JsValue::make_number(node->length);
        cell->properties.entry("length").flags = PropertyMap::Configurable;
        cell->properties.entry("name").second = JsValue::make_string(fd.name);
        cell->properties.entry("name").flags = PropertyMap::Configurable;
        // `arguments`, `caller` and `prototype` are the three an *ordinary*
        // function has without anyone making them (§10.2.4-6), and what the
        // first two are depends on strictness: `null` data properties in
        // sloppy code, and the *poison pill* accessors in strict code, where
        // reading either throws — that is how a strict script is refused the
        // caller of a function.
        //
        // The set is narrower than "every function". An arrow, a method, a
        // generator and an async function have an exotic `%Function.prototype%`
        // that carries the pair (that prototype is not modelled yet, so they
        // have neither own property and read as `undefined`), and a class
        // constructor is strict code that inherits the pair rather than owning
        // it — Node lists `["length","name","prototype","s"]` for a class and
        // nothing else.
        // Only the sloppy ordinary function gets them, and only as data
        // properties. Everything else — a strict function, an arrow, a method,
        // a generator, an async function, a class — must have *no* own property
        // of either name (§10.2.4: "must not be created with own properties
        // named caller or arguments"), and reading one throws because the
        // lookup refuses it, not because something is stored.
        const bool sloppy_ordinary = fd.is_constructor && !node->is_class_constructor &&
                                     !node->is_method && !node->is_arrow && !node->is_generator &&
                                     !node->is_async && !node->is_strict;
        if (sloppy_ordinary) {
            for (const char* key : {"arguments", "caller"}) {
                auto& entry = cell->properties.entry(key);
                entry.second = JsValue::make_null();
                entry.flags = 0;
            }
            auto& proto_entry = cell->properties.entry("prototype");
            JsValue proto = JsValue::make_object();
            // The same back-link the lazy path makes in
            // `function_implicit_property`: `p.constructor === P` is how an
            // instance finds the function it came from.
            proto.define_property("constructor", fn, PropertyMap::Hidden);
            proto_entry.second = proto;
            proto_entry.flags = PropertyMap::Writable;
        }
        // §15.5.5 / §25.2.4 / §25.3.4: every sync or async generator function
        // (including concise/class generator methods) owns a writable,
        // non-enumerable, non-configurable `.prototype` object inheriting
        // directly from %GeneratorPrototype% or %AsyncGeneratorPrototype%.
        if (node->is_generator) {
            auto& proto_entry = cell->properties.entry("prototype");
            JsObject* proto_obj = Heap::default_heap().allocate_object();
            const JsValue& kind_proto = node->is_async ? m_async_generator_proto : m_generator_proto;
            proto_obj->prototype = kind_proto.is_object_like()
                                       ? kind_proto.as_prototype()
                                       : (m_realm ? m_realm->object_proto : nullptr);
            proto_entry.second = JsValue::make_object(proto_obj);
            proto_entry.flags = PropertyMap::Writable;
        }
    }
    return fn;
}

/// §10.4.4.2, the *mapped arguments object*: a sloppy function's `arguments`
/// shares a place with each of its simple parameters, so `a = 1` shows through
/// `arguments[0]` and `arguments[0] = 1` shows through `a`.
///
/// The two are one binding, not two values kept in step. `JsEnvironment` owns
/// the binding (§9.1.1.1's mutable binding), so the object holds its *name* and
/// looks it up in the environment that owns it: writing either side is the same
/// write, and there is no second copy that can drift. A name is enough because
/// the environment is the same one for the whole call and a parameter's binding
/// is never removed from it — only `eval`'s var declarations are deletable, and
/// a `delete a` of a parameter deletes the *mapping* below, not the binding.
///
/// §10.4.4.2 step 13 is the rest of it: `delete arguments[i]` removes that
/// index's mapping and leaves every other one. `mapped` is indexed by place, so
/// an index that is not below the count of simple parameters is never mapped.
class MappedArguments : public JsExotic, public std::enable_shared_from_this<MappedArguments> {
public:
    MappedArguments(std::shared_ptr<JsEnvironment> env, std::vector<std::string> parameter_names)
        : m_env(std::move(env)), m_names(std::move(parameter_names)) {}


    /// The environment is a heap edge, not an external root. Count the
    /// owned reference only when the exotic itself has exactly one owner:
    /// another native owner or a copied exotic is conservatively external.
    /// During marking a reachable arguments object keeps the binding scope,
    /// its parameter values, and enclosing scopes alive.
    void trace(Heap& heap) override {
        if (!m_env) return;
        if (heap.counting()) {
            if (weak_from_this().use_count() == 1) heap.count_environment(m_env.get());
        } else {
            heap.mark_environment(m_env.get());
        }
    }

    /// The binding `index` is mapped onto, or null when it is not mapped.
    JsEnvironment::Binding* mapped_binding(size_t index) {
        if (index >= m_names.size() || m_names[index].empty()) return nullptr;
        return m_env->find_own(m_names[index]);
    }

    /// `arguments[i]` when the place is mapped: the parameter's value. False
    /// when the index is not mapped, and then the element is the answer.
    bool get(JsObject*, const std::string& name, JsValue& out) override {
        const size_t index = mapped_index(name);
        JsEnvironment::Binding* binding = mapped_binding(index);
        if (binding == nullptr) return false;
        out = binding->value;
        return true;
    }

    /// `arguments[i] = v` when the place is mapped: the parameter is written.
    /// The element is written too, so a place that is later unmapped still
    /// reads back what was last put there.
    SetResult set(JsObject* self, const std::string& name, const JsValue& value) override {
        const size_t index = mapped_index(name);
        JsEnvironment::Binding* binding = mapped_binding(index);
        if (binding == nullptr) return SetResult::NotHandled;
        if (self != nullptr && self->frozen) return SetResult::Refused;
        binding->value = value;
        if (self != nullptr && index < self->array_elements.size()) {
            // A place a descriptor defined is a hole with a table entry (see
            // `defining`), and that entry is what a key walk and the descriptor
            // read see; and an element that is still there is written too, so a
            // place later unmapped reads back what was last put in it.
            if (self->has_accessors) {
                if (auto it = self->properties.find(name); it != self->properties.end()) {
                    it->second = value;
                    return SetResult::Handled;
                }
            }
            if (!self->array_holes || !self->array_holes->empty_slot(index)) {
                self->array_elements[index] = value;
            }
        }
        return SetResult::Handled;
    }

    /// `i in arguments` is true for a mapped place even if the element went.
    bool has(JsObject*, const std::string& name) override {
        return mapped_binding(mapped_index(name)) != nullptr;
    }

    /// `delete arguments[i]` (§10.4.4.5): run OrdinaryDelete first and only
    /// drop the parameter mapping when the delete actually succeeds. A sealed
    /// or frozen object, or a map entry whose `Configurable` bit was cleared
    /// by `Object.defineProperty`, refuses the delete and leaves the mapping
    /// and its parameter value intact. Every *other* index keeps its mapping —
    /// which is why this is a per-place vector and not one flag.
    bool remove(JsObject* self, const std::string& name, bool& result) override {
        const size_t index = mapped_index(name);
        if (index >= m_names.size() || m_names[index].empty()) return false;
        if (self != nullptr) {
            if (self->frozen || self->sealed) {
                result = false;
                return true;
            }
            if (auto it = self->properties.find(name); it != self->properties.end()) {
                if (!(it->flags & PropertyMap::Configurable)) {
                    result = false;
                    return true;
                }
            }
            m_names[index].clear();
            result = true;
            return false;       // let the ordinary [[Delete]] take the element
        }
        m_names[index].clear();
        result = true;
        return true;
    }

    /// [[DefineOwnProperty]] on a mapped place. The place is one binding with
    /// its parameter, so a descriptor is applied to the *binding*, and only
    /// what cannot be said of a binding breaks the mapping:
    ///
    /// - an accessor descriptor (§10.6 step 5.a.i) always unmaps;
    /// - `writable: false` (§10.6 step 4.c) always unmaps;
    /// - a value in the descriptor is written into the parameter, and the
    ///   place stays mapped (`{value: 5}` then `a = 9` reads 9);
    /// - `enumerable` and `configurable` narrow the place's attributes, which
    ///   live here because the dense elements carry none.
    ///
    /// Six test262 files (`15.2.3.6-4-291-1` and its relatives) define an
    /// accessor here and failed while the mapping answered the read instead.
    bool owns_place(JsObject*, const std::string& name) override {
        // A place this mapping still answers for. `defining` is what gives one
        // up, so it is never asked as a question: this is that question.
        return mapped_binding(mapped_index(name)) != nullptr;
    }

    Definition defining(JsObject* self, const std::string& name, const PropertyDefinition& definition) override {
        const size_t index = mapped_index(name);
        if (index >= m_names.size() || m_names[index].empty()) return Definition::NotMine;
        JsEnvironment::Binding* binding = mapped_binding(index);
        if (binding == nullptr) return Definition::NotMine;
        if (definition.accessor) {
            // An accessor descriptor always unmaps the place (§10.6 step
            // 5.a.i), and there is no value to leave behind: the table entry
            // the accessor itself is about to be written into is what answers.
            m_names[index].clear();
            return Definition::Given;
        }
        if (definition.unwritable) {
            // A place that cannot be written cannot follow its parameter any
            // more, so defining it not-writable is what unmaps it — with or
            // without a value in the descriptor (Node leaves the parameter's
            // value behind for `{writable: false}` alone).
            unmap(self, name, index, definition.value != nullptr ? *definition.value : binding->value);
            return Definition::Given;
        }
        // Everything else leaves the place mapped, and a value in the
        // descriptor is written *into the parameter*: `{value: 5}` on a place
        // whose parameter is 1 makes both 5, and a later `a = 9` is still
        // visible through `arguments[0]`. §10.6 step 5.b.i's SameValue rule,
        // which unmapped when the two differed, is not what engines do — Node
        // answers 9 for exactly that sequence.
        if (definition.value != nullptr) binding->value = *definition.value;
        // The place is still one binding with its parameter, and reads keep
        // coming from it (`get`). What a descriptor asks for besides the value
        // is an attribute, and the dense elements carry no attributes: so the
        // place becomes a hole that the property table answers for, holding the
        // descriptor's flags, and `set` mirrors every write of the parameter
        // into that entry so the table never goes stale. The value in the entry
        // is a placeholder — a read asks the binding — and the descriptor read
        // back by `Object.getOwnPropertyDescriptor` takes the value from
        // `computed_definition` below.
        if (self != nullptr &&
            (definition.enumerable.has_value() || definition.configurable.has_value())) {
            if (index < self->array_elements.size()) {
                JsValue::make_object(self).set_array_hole(index);
            }
            self->has_accessors = true;
            auto existing = self->properties.find(name);
            uint8_t flags = existing != self->properties.end()
                          ? static_cast<uint8_t>((existing->flags | PropertyMap::Writable) & ~PropertyMap::Accessor)
                          : static_cast<uint8_t>(PropertyMap::Writable | PropertyMap::Enumerable |
                                                 PropertyMap::Configurable);
            if (definition.enumerable.has_value()) {
                if (*definition.enumerable) flags = static_cast<uint8_t>(flags | PropertyMap::Enumerable);
                else flags = static_cast<uint8_t>(flags & ~PropertyMap::Enumerable);
            }
            if (definition.configurable.has_value()) {
                if (*definition.configurable) flags = static_cast<uint8_t>(flags | PropertyMap::Configurable);
                else flags = static_cast<uint8_t>(flags & ~PropertyMap::Configurable);
            }
            auto& entry = self->properties.entry(name);
            entry.second = JsValue::make_undefined();      // a placeholder: `get` and `host_value` read the binding
            entry.setter.reset();
            entry.flags = flags;
        }
        return Definition::Kept;
    }

    /// Gives the place up: the element becomes a hole, the table holds the
    /// value left behind under the *index* (not the parameter's name — the
    /// place's name is what a property read, a key walk and a descriptor look
    /// up), and later writes to the parameter no longer reach it. Both halves
    /// are needed: the elements are dense and carry no attributes, so a
    /// defined descriptor lives in the table, and a hole is what makes the
    /// table's entry the property.
    void unmap(JsObject* self, const std::string& name, size_t index, const JsValue& kept) {
        if (auto* binding = mapped_binding(index)) binding->value = kept;
        if (self != nullptr && index < self->array_elements.size()) {
            JsValue::make_object(self).set_array_hole(index);
            self->has_accessors = true;
            self->properties.entry(name).second = kept;
        } else if (self != nullptr) {
            // Index beyond dense elements (hole or sparse) – still need the
            // map entry so `Object.getOwnPropertyDescriptor` finds it.
            self->has_accessors = true;
            self->properties.entry(name).second = kept;
        }
        m_names[index].clear();
    }

    /// The value of a mapped place, which is its parameter's and is in no
    /// table. `Object.getOwnPropertyDescriptor` asks, because the entry a
    /// defined place keeps holds a placeholder and not the value.
    bool host_value(JsObject*, const std::string& name, JsValue& value) override {
        JsEnvironment::Binding* binding = mapped_binding(mapped_index(name));
        if (binding == nullptr) return false;
        value = binding->value;
        return true;
    }

    /// The mapping does not add or remove keys: the places are already elements
    /// of the object, so `Object.keys` is answered by the object itself.
    void keys(JsObject*, std::vector<std::string>&) override {}

private:
    /// "0", "1", … as an index; anything else is not a mapped place.
    static size_t mapped_index(const std::string& name) {
        if (name.empty() || name.size() > 10) return static_cast<size_t>(-1);
        size_t index = 0;
        for (const char c : name) {
            if (c < '0' || c > '9') return static_cast<size_t>(-1);
            index = index * 10 + static_cast<size_t>(c - '0');
        }
        // A leading zero is not an index key ("01" is a name, not a place).
        if (name.size() > 1 && name[0] == '0') return static_cast<size_t>(-1);
        return index;
    }

    std::shared_ptr<JsEnvironment> m_env;
    /// The parameter name each place is mapped onto, or empty when it is not
    /// mapped. Built from the formal parameters, so `arguments[2]` in
    /// `function (a, b)` is not mapped — there is no third parameter.
    std::vector<std::string> m_names;
};

void JsInterpreter::bind_parameters(const FunctionNode& node, const EnvPtr& env, const std::vector<JsValue>& args) {
    if (node.simple_params) {
        for (size_t i = 0; i < node.params.size(); ++i) {
            env->define(node.params[i].target->name, i < args.size() ? args[i] : JsValue::make_undefined());
        }
        return;
    }
    // Pre-declare parameter names uninitialised so earlier defaults cannot
    // observe later parameters before their initialisers run.
    for (const auto& param : node.params) {
        if (!param.target) continue;
        std::vector<std::string> names;
        param.target->collect_names(names);
        for (const auto& name : names) {
            if (!env->has_own(name)) env->declare_lexical(name, false);
        }
    }
    for (size_t i = 0; i < node.params.size(); ++i) {
        const auto& param = node.params[i];
        if (param.rest) {
            std::vector<JsValue> rest;
            for (size_t j = i; j < args.size(); ++j) rest.push_back(args[j]);
            bind_pattern(*param.target, JsValue::make_array(rest), env, BindMode::Let);
            break;
        }
        JsValue value = i < args.size() ? args[i] : JsValue::make_undefined();
        // A default applies when the argument is missing or explicitly
        // undefined, and may refer to earlier parameters.
        if (value.is_undefined() && param.default_value) {
            value = param.target->kind == Pattern::Kind::Identifier
                ? evaluate_named(param.default_value.get(), env, param.target->name)
                : evaluate(param.default_value.get(), env);
        }
        bind_pattern(*param.target, value, env, BindMode::Let);
    }
}

JsInterpreter::EnvPtr JsInterpreter::acquire_env(EnvPtr parent, bool is_var_scope, bool is_strict,
                                                 std::size_t reserve_cap) {
    const uint32_t current_agent = Heap::current_agent();
    while (!m_env_pool.empty()) {
        EnvPtr env = std::move(m_env_pool.back());
        m_env_pool.pop_back();
        if (env && env->agent() == current_agent && env.use_count() == 1) {
            env->reset_for_reuse(std::move(parent), is_var_scope, is_strict);
            if (reserve_cap > 1 && reserve_cap <= kMaxPooledCapacity) env->reserve_bindings(reserve_cap);
            return env;
        }
    }
    auto env = std::make_shared<JsEnvironment>(std::move(parent));
    if (reserve_cap > 1 && reserve_cap <= kMaxPooledCapacity) env->reserve_bindings(reserve_cap);
    if (is_var_scope) env->mark_var_scope();
    env->strict_mode = is_strict ? 1 : 0;
    return env;
}

JsInterpreter::EnvPtr JsInterpreter::acquire_function_frame(const void* owner, EnvPtr parent,
                                                            bool is_var_scope, bool is_strict,
                                                            std::size_t reserve_cap, bool& reused) {
    const uint32_t current_agent = Heap::current_agent();
    while (!m_env_pool.empty()) {
        EnvPtr env = std::move(m_env_pool.back());
        m_env_pool.pop_back();
        if (!env || env->agent() != current_agent || env.use_count() != 1) continue;
        if (env->frame_reusable(owner)) {
            // Same function's frame: the names stay, the parent and the mode
            // words are all that change, and the caller writes the values
            // through its binder, slot by slot.
            env->adopt_frame_for_reuse(std::move(parent), is_var_scope, is_strict);
            reused = true;
            return env;
        }
        env->reset_for_reuse(std::move(parent), is_var_scope, is_strict);
        if (reserve_cap > 1 && reserve_cap <= kMaxPooledCapacity) env->reserve_bindings(reserve_cap);
        reused = false;
        return env;
    }
    auto env = std::make_shared<JsEnvironment>(std::move(parent));
    if (reserve_cap > 1 && reserve_cap <= kMaxPooledCapacity) env->reserve_bindings(reserve_cap);
    if (is_var_scope) env->mark_var_scope();
    env->strict_mode = is_strict ? 1 : 0;
    reused = false;
    return env;
}

void JsInterpreter::release_env(EnvPtr& env) {
    if (!env) return;
    if (env.use_count() == 1 && m_alive && m_alive->load(std::memory_order_relaxed) &&
        m_env_pool.size() < kMaxPooledEnvs && env->agent() == Heap::current_agent() &&
        env->is_recyclable(kMaxPooledCapacity)) {
        env->clear_for_pool();
        m_env_pool.push_back(std::move(env));
        return;
    }
    env.reset();
}

std::vector<JsValue> JsInterpreter::acquire_args(std::size_t count) {
    if (!m_args_pool.empty()) {
        std::vector<JsValue> values = std::move(m_args_pool.back());
        m_args_pool.pop_back();
        values.clear();
        if (count > values.capacity()) values.reserve(count);
        return values;
    }
    std::vector<JsValue> values;
    values.reserve(count);
    return values;
}

void JsInterpreter::release_args(std::vector<JsValue>& args) {
    const std::size_t cap = args.capacity();
    if (cap == 0) return;
    args.clear();
    if (cap <= kMaxPooledCapacity && m_args_pool.size() < kMaxPooledArgs &&
        m_alive && m_alive->load(std::memory_order_relaxed)) {
        m_args_pool.push_back(std::move(args));
    }
}

JsInterpreter::EnvPtr JsInterpreter::prepare_function_env(const FunctionNode& node, const EnvPtr& env,
                                                          const std::vector<JsValue>& args) {
    EnvPtr param_env = env;
    if (node.has_parameter_expressions) {
        param_env = acquire_env(env, /*is_var_scope=*/false, node.is_strict, node.params.size());
        // An ordinary function's parameter environment carries its
        // `arguments` object binding in the standard's model, which is
        // what EvalDeclarationInstantiation consults (Phase 1694); an
        // arrow's carries no such binding and stays unmarked.
        if (!node.is_arrow) param_env->mark_parameter_scope();
    }
    {
        EnvScope param_scope(param_env != env ? param_env : nullptr);
        bind_parameters(node, param_env, args);
    }
    EnvPtr body_var_env = env;
    if (node.has_parameter_expressions) {
        // The body's variable environment chains to the parameter
        // environment rather than copying its bindings: a body that
        // declares no `var a` of its own assigns the parameter the
        // default's closure saw, and one that does declare `var a` gets a
        // fresh binding that shadows it (row 93: `(a, b = () => a) { a = 2
        // }` answers [2, 2], and with `var a` [2, 1]).
        body_var_env = acquire_env(param_env, /*is_var_scope=*/true, node.is_strict,
                                   param_env->bindings().size() + node.var_names.size());
    }
    for (const auto& name : node.var_names) {
        if (!body_var_env->has_own(name)) body_var_env->define_fresh(name, JsValue::make_undefined());
    }
    EnvPtr exec_env = body_var_env;
    if (node.body) {
        if (!node.body->lexical_decls.empty()) {
            auto body_lex_env = acquire_env(body_var_env, /*is_var_scope=*/false, node.is_strict,
                                            node.body->lexical_decls.size());
            declare_lexicals(node.body->lexical_decls, body_lex_env);
            exec_env = std::move(body_lex_env);
        }
        for (const auto* decl : node.body->functions) {
            body_var_env->define(decl->fn->name, make_function(decl->fn, exec_env));
        }
    }
    return exec_env;
}

namespace {

const JsValue& undefined_value() {
    static const JsValue kUndefined;
    return kUndefined;
}

[[gnu::noinline]] [[noreturn]] void throw_class_constructor_without_new(const std::string& name) {
    js_throw_type_error("Class constructor " + name + " cannot be invoked without 'new'");
}

std::size_t sync_env_capacity(const FunctionNode& node) {
    if (!node.simple_params || node.has_parameter_expressions) return 0;
    std::size_t capacity = node.params.size() + node.var_names.size();
    if (!node.is_arrow) {
        ++capacity; // `this`
        if (node.uses_arguments) ++capacity;
        if (node.is_class_constructor || node.uses_new_target) capacity += 2;
        if (node.uses_super) ++capacity;
    }
    if (node.body) capacity += node.body->functions.size();
    return capacity;
}

bool script_record_needs_push(const std::vector<JsValue::ScriptOrModuleRecord>& stack,
                              const JsValue::ScriptOrModuleRecord& record) {
    if (stack.empty()) {
        return record.has_script || !record.base_url.empty() ||
               record.include_credentials || record.omit_credentials;
    }
    const auto& top = stack.back();
    return top.has_script != record.has_script ||
           top.include_credentials != record.include_credentials ||
           top.omit_credentials != record.omit_credentials ||
           top.base_url != record.base_url;
}

/// Transfers ownership of an already-prepared synchronous JS call across a
/// sibling tail call from `eval_call_*` into `enter_pending_sync_call()`.
/// On the Itanium C++ ABI, passing a `shared_ptr` by value forces the caller
/// to destroy the argument after the call, blocking `jmp` tail calls and
/// pinning `eval_call`'s `JsValue` callee/receiver locals on the native stack
/// for the entire recursion depth. `prepare_sync_call` writes this slot only
/// on its final non-throwing move, and `enter_pending_sync_call` drains it
/// into local RAII guards on entry before executing any throwing check or JS.
struct PendingSyncCall {
    std::shared_ptr<const AstNode> node;
    std::shared_ptr<JsEnvironment> env;
    JsValue::ScriptOrModuleRecord script;
    bool has_script_record{false};
};

PendingSyncCall& pending_sync_call() {
    static thread_local PendingSyncCall slot;
    return slot;
}

/// What a returned call's callee is, for exec_return_stmt: how to evaluate
/// it and what receiver the final call passes. `None` is anything the
/// ordinary path must keep — optional chains (a short-circuit returns
/// undefined without calling), `super.m()`/`super.m``x`` ` (SuperMember
/// carries the receiver in the frame, not in the expression), a direct
/// `eval(...)` (its own machinery — the variable environment differs from an
/// indirect call), and every other shape the fast paths do not answer.
enum class TailCallee { None, Identifier, Member, General };

TailCallee classify_tail_callee(const Expr* expr) {
    if (!expr) return TailCallee::None;
    switch (expr->kind) {
        case NodeKind::Identifier: {
            const auto* id = static_cast<const IdentifierExpr*>(expr);
            return id->name == "eval" ? TailCallee::None : TailCallee::Identifier;
        }
        case NodeKind::Member: {
            const auto* member = static_cast<const MemberExpr*>(expr);
            return member->optional ? TailCallee::None : TailCallee::Member;
        }
        case NodeKind::Call: {
            const auto* call = static_cast<const CallExpr*>(expr);
            if (call->optional) return TailCallee::None;
            // `getF()`, `getF().m()` — the callee expression is evaluated
            // before the tail call starts (one sub-evaluation per trampoline
            // level, not recursion into the chain), and the result is called
            // with `undefined` this, exactly as the general path calls it.
            return classify_tail_callee(call->callee.get()) != TailCallee::None
                ? TailCallee::General : TailCallee::None;
        }
        case NodeKind::TaggedTemplate: {
            const auto* tt = static_cast<const TaggedTemplateExpr*>(expr);
            // A tag is a call with `undefined` this whatever shape resolves
            // it (§13.2.8), so any non-None tag classifies as General.
            return classify_tail_callee(tt->tag.get()) != TailCallee::None
                ? TailCallee::General : TailCallee::None;
        }
        default:
            return TailCallee::None;
    }
}

bool tail_call_shape(const Expr* expr) {
    if (!expr) return false;
    if (expr->kind == NodeKind::Call) {
        const auto* call = static_cast<const CallExpr*>(expr);
        return !call->optional && classify_tail_callee(call->callee.get()) != TailCallee::None;
    }
    if (expr->kind == NodeKind::TaggedTemplate) {
        const auto* tt = static_cast<const TaggedTemplateExpr*>(expr);
        return classify_tail_callee(tt->tag.get()) != TailCallee::None;
    }
    // A bare expression (`return f;`) is a value, not a call — the ordinary
    // path returns it as one.
    return false;
}


void bind_simple_sync_params(const FunctionNode& node, FrameBinder& binder,
                             const std::vector<JsValue>& args) {
    const JsValue& undef = undefined_value();
    const size_t param_count = node.params.size();
    if (!node.uses_arguments && param_count > 0) {
        const std::string& p0 = node.params[0].target->name;
        binder.put(p0, !args.empty() ? args[0] : undef);
        if (param_count > 1) {
            const std::string& p1 = node.params[1].target->name;
            if (p1 != p0) {
                binder.put(p1, args.size() > 1 ? args[1] : undef);
            } else {
                binder.put(p1, args.size() > 1 ? args[1] : undef);
            }
            for (size_t i = 2; i < param_count; ++i) {
                binder.put(node.params[i].target->name, i < args.size() ? args[i] : undef);
            }
        }
    } else {
        for (size_t i = 0; i < param_count; ++i) {
            binder.put(node.params[i].target->name, i < args.size() ? args[i] : undef);
        }
    }
    for (const auto& name : node.var_names) {
        if (!binder.has_own(name)) binder.put(name, undef);
    }
}

[[gnu::noinline]] void push_script_record(std::vector<JsValue::ScriptOrModuleRecord>& stack,
                                          JsValue::ScriptOrModuleRecord& pending_record,
                                          bool& has_pending, bool& pushed) {
    JsValue::ScriptOrModuleRecord record = std::move(pending_record);
    pending_record = JsValue::ScriptOrModuleRecord{};
    has_pending = false;
    stack.push_back(std::move(record));
    pushed = true;
}

} // namespace

void JsInterpreter::bind_non_arrow_special_slots(const FunctionNode& node, FrameBinder& binder,
                                                 const JsValue& callee, const JsValue& this_val,
                                                 bool is_construct, const std::vector<JsValue>& args,
                                                 const JsValue* new_target) {
    JsEnvironment& env = binder.env();
    if (!node.is_strict && !this_val.is_object_like() && !this_val.is_nullish()) {
        binder.put("this", js_to_object(this_val));
    }
    if (node.uses_arguments) {
        binder.put("arguments", make_arguments_object(node, callee, args, binder.env_ptr()));
    }
    if (node.is_class_constructor || node.uses_new_target) {
        binder.put("%fn", callee);
        binder.put("%new.target", !is_construct ? undefined_value() : new_target ? *new_target : callee);
    }
    if (node.is_derived_constructor) {
        env.this_binding = JsEnvironment::ThisBinding::Unbound;
        env.mark_uninitialized("this");
    }
    if (node.uses_super && callee.is_function()) {
        JsObject* home_cell = callee.property_cell();
        const JsValue* home_slot = home_cell ? home_cell->find_slot("home") : nullptr;
        binder.put("%home", home_slot ? *home_slot : undefined_value());
    }
}

void JsInterpreter::prepare_sync_call(const std::shared_ptr<const AstNode>& node_holder,
                                      const EnvPtr& closure, const JsValue& callee,
                                      const JsValue& this_val, const std::vector<JsValue>& args) {
    JsIntrinsics::set_current(m_realm.get());
    const auto& node = *static_cast<const FunctionNode*>(node_holder.get());
    if (node.is_class_constructor) throw_class_constructor_without_new(node.name);

    const bool simple_sync = node.simple_params && !node.has_parameter_expressions &&
                             (!node.body || (node.body->lexical_decls.empty() && node.body->functions.empty()));
    bool reused = false;

    struct EnvRecycleGuard {
        JsInterpreter& interp;
        EnvPtr env;
        ~EnvRecycleGuard() { interp.release_env(env); }
    } env_guard{*this,
                simple_sync
                    ? acquire_function_frame(static_cast<const void*>(&node), closure ? closure : m_global_env,
                                             /*is_var_scope=*/true, node.is_strict, sync_env_capacity(node), reused)
                    : acquire_env(closure ? closure : m_global_env, /*is_var_scope=*/true,
                                  node.is_strict, sync_env_capacity(node))};
    const EnvPtr& env = env_guard.env;

    // One binder for every slot of the frame, in the call's own order. Only a
    // simple-sync call can have taken a kept frame (`reused`), so the
    // non-simple path writes through the binder's plain `define_fresh` and
    // never finishes it.
    FrameBinder binder(env, &node, reused);

    if (!node.is_arrow) {
        if (node.is_strict || this_val.is_object_like()) {
            binder.put("this", this_val);
        } else if (this_val.is_nullish()) {
            binder.put("this", m_global_object);
        }
        if ((!node.is_strict && !this_val.is_object_like() && !this_val.is_nullish()) ||
            node.uses_arguments || node.uses_new_target || node.uses_super) {
            EnvScope special_scope(env);
            bind_non_arrow_special_slots(node, binder, callee, this_val, /*is_construct=*/false, args, nullptr);
        }
    }

    const auto* callee_fd = callee.function_data();
    EnvPtr exec_env;
    if (simple_sync) {
        bind_simple_sync_params(node, binder, args);
        binder.finish();
        exec_env = std::move(env_guard.env);
    } else {
        // Non-simple calls can evaluate parameter default expressions (which
        // may recurse) before `enter_pending_sync_call_into` takes the guard.
        CallDepthGuard depth_guard(*this);
        static const ScriptOrModuleRecord kEmptyScriptRecord{};
        ScriptOrModuleScope script_scope(*this, callee_fd ? callee_fd->script_or_module : kEmptyScriptRecord);
        EnvScope env_scope(env);
        exec_env = prepare_function_env(node, env, args);
    }

    const bool need_script = callee_fd && script_record_needs_push(m_script_or_module_stack,
                                                                   callee_fd->script_or_module);
    JsValue::ScriptOrModuleRecord script_copy;
    if (need_script) script_copy = callee_fd->script_or_module;

    // Publish only after every potentially-throwing step has finished.
    PendingSyncCall& slot = pending_sync_call();
    slot.node = node_holder;
    slot.env = std::move(exec_env);
    slot.script = std::move(script_copy);
    slot.has_script_record = need_script;
}

void JsInterpreter::enter_pending_sync_call_into(JsValue& out) {
    PendingSyncCall& slot = pending_sync_call();
    std::shared_ptr<const AstNode> node_holder = std::move(slot.node);
    struct EnvRecycleGuard {
        JsInterpreter& interp;
        EnvPtr env;
        ~EnvRecycleGuard() { interp.release_env(env); }
    } env_guard{*this, std::move(slot.env)};
    struct ScriptPopGuard {
        std::vector<ScriptOrModuleRecord>& stack;
        bool pushed{false};
        ~ScriptPopGuard() {
            if (pushed && !stack.empty()) stack.pop_back();
        }
    } script_guard{m_script_or_module_stack};
    if (slot.has_script_record) [[unlikely]] {
        push_script_record(m_script_or_module_stack, slot.script, slot.has_script_record, script_guard.pushed);
    }

    CallDepthGuard depth_guard(*this);
    EnvScope env_scope(env_guard.env);
    const auto& node = *static_cast<const FunctionNode*>(node_holder.get());
    if (!node.body) {
        out = undefined_value();
        return;
    }
    const auto& stmts = node.body->statements;
    if (stmts.size() == 1 && stmts[0]->kind == NodeKind::Return) {
        gc_stress_point();
        // One body, one return — either a return the trampoline can unwind
        // (run armed, drive the chain) or one it cannot (the frameless
        // evaluation of before). noinline: neither branch's Frame, driver,
        // or evaluator locals may enlarge this frame, which the ordinary
        // recursion's every level pays for.
        run_single_return_body(static_cast<const ReturnStmt*>(stmts[0].get()), node,
                               env_guard.env, out);
        return;
    }
    {
        Frame frame;
        frame.tail_allowed = true;
        Flow flow = exec_list(node.body->statements, env_guard.env, frame);
        if (flow == Flow::TailCall) drive_trampoline(out, flow);
        if (flow == Flow::Return && frame.returned) {
            out = std::move(frame.return_value);  // the first body returned without a tail call
        } else if (flow != Flow::Return) {
            out = undefined_value();
        }
    }
}

void JsInterpreter::run_single_return_body(const ReturnStmt* ret, const FunctionNode& node,
                                           const EnvPtr& env, JsValue& out) {
    if (ret->value && tail_call_shape(ret->value.get())) {
        Frame frame;
        frame.tail_allowed = true;
        Flow flow = exec_list(node.body->statements, env, frame);
        if (flow == Flow::TailCall) drive_trampoline(out, flow);
        if (flow == Flow::Return) {
            if (frame.returned) {
                out = std::move(frame.return_value);  // the first body returned without a tail call
            }
            return;   // a tail chain's return was written by the driver
        }
        out = undefined_value();
        return;
    }
    // No tail is possible from this body: evaluate the return the frameless
    // way, exactly as before the trampoline — the ordinary recursion's
    // per-level cost stays what Phase 901 left it.
    if (ret->value) {
        eval_into(ret->value.get(), env, out);
    } else {
        out = undefined_value();
    }
}

void JsInterpreter::drive_trampoline(JsValue& out, Flow& flow) {
    while (flow == Flow::TailCall) {
        // The call the unwinding return staged — exec_tail_return_stmt's
        // prepare_sync_call, the same publish the fast paths make — is this
        // iteration's callee. Its node and environment are moved out below,
        // so the next body's own prepare can stage the following call into
        // the same slot without anything here reading it live.
        // Own this iteration's slot contents: the body about to run can
        // stage nested calls (a `getF()` tag, an argument expression) into
        // the same thread-local slot, so nothing may keep reading it live.
        // Moving the env out also gives the iteration its own recycle guard
        // — the frame is released the moment the tail unwinds, which is
        // what keeps a 100,000-deep chain at one live environment at a time.
        PendingSyncCall& slot = pending_sync_call();
        std::shared_ptr<const AstNode> iter_holder = std::move(slot.node);
        struct IterEnvGuard {
            JsInterpreter& interp;
            EnvPtr env;
            ~IterEnvGuard() { interp.release_env(env); }
        } iter_env_guard{*this, std::move(slot.env)};
        struct IterScriptGuard {
            std::vector<ScriptOrModuleRecord>& stack;
            bool pushed{false};
            ~IterScriptGuard() {
                if (pushed && !stack.empty()) stack.pop_back();
            }
        } iter_script_guard{m_script_or_module_stack};
        if (slot.has_script_record) [[unlikely]] {
            push_script_record(m_script_or_module_stack, slot.script, slot.has_script_record,
                               iter_script_guard.pushed);
        }
        gc_stress_point();
        const auto& iter_node = *static_cast<const FunctionNode*>(iter_holder.get());
        Frame iter_frame;
        iter_frame.tail_allowed = true;
        flow = exec_list(iter_node.body->statements, iter_env_guard.env, iter_frame);
        if (flow == Flow::Return) {
            out = std::move(iter_frame.return_value);
            return;
        }
        if (flow != Flow::TailCall) {
            out = undefined_value();
            return;
        }
    }
}

JsValue JsInterpreter::invoke_sync_function_slow(const FunctionNode& node, const EnvPtr& env,
                                                 const JsValue& callee, const JsValue& this_val,
                                                 bool is_construct, const std::vector<JsValue>& args) {
    struct EnvRecycleGuard {
        JsInterpreter& interp;
        EnvPtr env;
        ~EnvRecycleGuard() { interp.release_env(env); }
    } exec_guard{*this, prepare_function_env(node, env, args)};
    if (node.is_class_constructor && !node.is_derived_constructor) {
        initialize_fields(callee, this_val);
    }
    if (is_construct && node.is_derived_constructor) {
        return finalize_derived_constructor(env, run_function_body(node, exec_guard.env));
    }
    return run_function_body(node, exec_guard.env);
}

JsValue JsInterpreter::finalize_derived_constructor(const EnvPtr& env, JsValue result) {
    // These two checks are §10.2.1.4's own steps after the body, not the
    // body's: the running execution context is the caller's again by the time
    // they run, so the error is made in the caller's realm even when the
    // constructor is another realm's (test262's `derived-*-realm`). The body's
    // own ReferenceError for an uninitialized `this` is a different one, and
    // is thrown in the realm the body runs in (`throw_tdz_error`).
    JsIntrinsics* caller_realm = js_caller_realm();
    if (!result.is_object_like()) {
        if (!result.is_undefined()) {
            js_throw_error_in_realm(JsErrorKind::TypeError,
                                    "Derived constructors may only return object or undefined", caller_realm);
        }
        if (env->this_binding == JsEnvironment::ThisBinding::Unbound) {
            js_throw_error_in_realm(JsErrorKind::ReferenceError,
                                    "Must call super constructor in derived class before accessing 'this' or returning from "
                                    "derived constructor",
                                    caller_realm);
        }
        if (env->this_binding == JsEnvironment::ThisBinding::BoundToAnother) {
            if (const auto* self = env->find_own("this"); self && self->value.is_object_like()) return self->value;
        }
    }
    return result;
}

JsValue JsInterpreter::invoke_sync_function(const FunctionNode& node, const EnvPtr& closure,
                                            const JsValue& callee, const JsValue& this_val, bool is_construct,
                                            const std::vector<JsValue>& args, const JsValue* new_target) {
    CallDepthGuard depth_guard(*this);
    JsIntrinsics::set_current(m_realm.get());
    static const ScriptOrModuleRecord kEmptyScriptRecord{};
    const auto* callee_fd = callee.function_data();
    ScriptOrModuleScope script_scope(*this, callee_fd ? callee_fd->script_or_module : kEmptyScriptRecord);

    if (node.is_class_constructor && !is_construct) {
        throw_class_constructor_without_new(node.name);
    }

    const bool simple_sync = node.simple_params && !node.has_parameter_expressions &&
                             (!node.body || (node.body->lexical_decls.empty() && node.body->functions.empty()));
    bool reused = false;

    struct EnvRecycleGuard {
        JsInterpreter& interp;
        EnvPtr env;
        ~EnvRecycleGuard() { interp.release_env(env); }
    } env_guard{*this,
                simple_sync
                    ? acquire_function_frame(static_cast<const void*>(&node), closure ? closure : m_global_env,
                                             /*is_var_scope=*/true, node.is_strict, sync_env_capacity(node), reused)
                    : acquire_env(closure ? closure : m_global_env, /*is_var_scope=*/true,
                                  node.is_strict, sync_env_capacity(node))};
    const EnvPtr& env = env_guard.env;

    // One binder for every slot of the frame, in the call's own order. Only a
    // simple-sync call can have taken a kept frame (`reused`), so the
    // non-simple path writes through the binder's plain `define_fresh` and
    // never finishes it.
    FrameBinder binder(env, &node, reused);

    if (!node.is_arrow) {
        if (node.is_strict || this_val.is_object_like()) {
            binder.put("this", this_val);
        } else if (this_val.is_nullish()) {
            binder.put("this", m_global_object);
        }
        if ((!node.is_strict && !this_val.is_object_like() && !this_val.is_nullish()) ||
            node.uses_arguments || node.is_class_constructor || node.uses_new_target ||
            node.is_derived_constructor || node.uses_super) {
            EnvScope special_scope(env);
            bind_non_arrow_special_slots(node, binder, callee, this_val, is_construct, args, new_target);
        }
    }

    EnvScope env_scope(env);

    if (!simple_sync) {
        return invoke_sync_function_slow(node, env, callee, this_val, is_construct, args);
    }
    bind_simple_sync_params(node, binder, args);
    binder.finish();
    if (node.is_class_constructor && !node.is_derived_constructor) {
        initialize_fields(callee, this_val);
    }
    if (is_construct && node.is_derived_constructor) {
        return finalize_derived_constructor(env, run_function_body(node, env));
    }
    if (node.body && node.body->statements.size() == 1 &&
        node.body->statements[0]->kind == NodeKind::Return) {
        gc_stress_point();
        const auto* ret = static_cast<const ReturnStmt*>(node.body->statements[0].get());
        return ret->value ? evaluate(ret->value.get(), env) : JsValue::make_undefined();
    }
    return run_function_body(node, env);
}

JsValue JsInterpreter::invoke_function(const std::shared_ptr<const FunctionNode>& node, const EnvPtr& closure,
                                       const JsValue& callee, const JsValue& this_val, bool is_construct,
                                       const std::vector<JsValue>& args, const JsValue* new_target) {
    if (!node->is_async && !node->is_generator) {
        return invoke_sync_function(*node, closure, callee, this_val, is_construct, args, new_target);
    }
    CallDepthGuard depth_guard(*this);
    JsIntrinsics::set_current(m_realm.get());
    static const ScriptOrModuleRecord kEmptyScriptRecord{};
    const auto* callee_fd = callee.function_data();
    ScriptOrModuleScope script_scope(*this, callee_fd ? callee_fd->script_or_module : kEmptyScriptRecord);

    struct EnvRecycleGuard {
        JsInterpreter& interp;
        EnvPtr env;
        ~EnvRecycleGuard() { interp.release_env(env); }
    } env_guard{*this, acquire_env(closure ? closure : m_global_env, /*is_var_scope=*/true,
                                   node->is_strict, 0)};
    const EnvPtr& env = env_guard.env;

    if (!node->is_arrow) {
        if (node->is_strict || this_val.is_object_like()) {
            env->define_fresh("this", this_val);
        } else if (this_val.is_nullish()) {
            env->define_fresh("this", m_global_object);
        } else {
            env->define_fresh("this", js_to_object(this_val));
        }
        if (node->uses_arguments) {
            env->define_fresh("arguments", make_arguments_object(*node, callee, args, env));
        }
        if (node->uses_new_target) {
            env->define_fresh("%fn", callee);
            env->define_fresh("%new.target", !is_construct ? JsValue::make_undefined() : new_target ? *new_target : callee);
        }
        if (node->uses_super && callee.is_function()) {
            JsObject* home_cell = callee.property_cell();
            const JsValue* home_slot = home_cell ? home_cell->find_slot("home") : nullptr;
            env->define_fresh("%home", home_slot ? *home_slot : JsValue::make_undefined());
        }
    }

    EnvScope env_scope(env);

    if (node->is_async && !node->is_generator) {
        // Everything an async function does wrong, including a throwing parameter
        // default, comes back as a rejected promise rather than a thrown error.
        EnvPtr exec_env;
        JsValue thrown;
        if (!js_capture_throw([&] { exec_env = prepare_function_env(*node, env, args); }, thrown)) {
            return Promise::make_rejected(thrown);
        }
        return run_async_body(node, exec_env);
    }
    EnvPtr exec_env = prepare_function_env(*node, env, args);
    return make_generator(node, exec_env, callee);
}

/// The §10.4.4 `arguments` object, out of `invoke_function` so the frame
/// every ordinary call level pays for stays small: its own locals (the
/// parameter-name vector, the exotic's shared pointer) belong to the functions
/// that read `arguments` and to no other call.
JsValue JsInterpreter::make_arguments_object(const FunctionNode& node, const JsValue& callee,
                                             const std::vector<JsValue>& args, const EnvPtr& env) {
    JsValue arguments = JsValue::make_array(args);
    arguments.object_val->klass = ObjectClass::Arguments;
    // §10.4.4.1 step 7: an own `length` that is the count of arguments passed,
    // writable and configurable and not enumerable. It is an entry of the
    // property map, so the count is what the object answers, and no write of a
    // place past it raises it (JsValue's set paths test the class).
    {
        auto& length_entry = arguments.object_val->properties.entry("length");
        length_entry.second = JsValue::make_number(static_cast<double>(args.size()));
        length_entry.flags = PropertyMap::Writable | PropertyMap::Configurable;
    }
    // §10.4.4: an arguments object's [[Prototype]] is
    // %Object.prototype%, not %Array.prototype% — it is an ordinary
    // object that happens to have index properties and a `length`,
    // not an Array exotic object. `make_array` installed
    // Array.prototype, so `Object.getPrototypeOf(arguments)` was
    // wrong and every inherited name came out of the wrong place:
    // `arguments.push` was a function, `Array.isArray(arguments)` was
    // refused only by the class check above, and the `#<Array>` in a
    // delete refusal's message where V8 says `#<Object>` (Phase 123's
    // row, finding 286).
    //
    // §10.4.4.7 gives the object its own `@@iterator` — *the same
    // function object* as %Array.prototype.values% — because it no
    // longer inherits one. Without it `[...arguments]`, `for…of` over
    // `arguments` and `yield* arguments` all stop working, which is
    // what 75 test262 cases said when the prototype alone was changed.
    JsObject* object_proto = JsIntrinsics::get().object_proto;
    JsObject* array_proto = JsIntrinsics::get().array_proto;
    arguments.object_val->prototype = object_proto;
    if (array_proto != nullptr) {
        {
            const auto found = array_proto->properties.find(kIteratorKey);
            if (found != array_proto->properties.end())
                arguments.define_property(kIteratorKey, found->second, PropertyMap::Writable | PropertyMap::Configurable);
        }
    }
    // §10.4.4.6: an own `callee` holding the function being run. It is
    // writable and configurable and does not enumerate — but only for a
    // sloppy function with simple parameters. Strict code, and sloppy
    // code with non-simple parameters, get unmapped arguments, whose own
    // `callee` is a non-enumerable, non-configurable accessor whose getter
    // and setter are the realm's %ThrowTypeError% (the `else` below).
    // `caller` is deliberately absent on both: test262's
    // `arguments-caller.js` is titled "arguments.caller does not exist".
    //
    // §10.4.4.2's mapping comes with the data `callee`, for the sloppy
    // simple case only: a strict function's parameters and its `arguments`
    // are separate from the first line. It needs simple parameters (an
    // identifier each) because §10.4.4 says so, and a function value to name.
    if (!node.is_strict && node.simple_params) {
        if (callee.is_function()) {
            auto& callee_entry = arguments.object_val->properties.entry("callee");
            callee_entry.second = callee;
            callee_entry.flags = PropertyMap::Writable | PropertyMap::Configurable;
        }
        if (!node.is_arrow && !node.is_method && !node.is_generator && !node.is_async) {
            // §10.4.4.7 CreateMappedArgumentsObject steps 17–21: walk formals
            // from right to left so only the last occurrence of a duplicate
            // parameter name can map, and only when an argument was passed at
            // that index (i < args.size()).
            const size_t mapped_count = std::min(args.size(), node.params.size());
            std::vector<std::string> parameter_names(mapped_count);
            std::unordered_set<std::string> seen_names;
            for (size_t i = node.params.size(); i-- > 0;) {
                const auto& param = node.params[i];
                if (!param.target || param.target->kind != Pattern::Kind::Identifier) continue;
                if (!seen_names.insert(param.target->name).second) continue;
                if (i < mapped_count) parameter_names[i] = param.target->name;
            }
            arguments.object_val->exotic =
                std::make_shared<MappedArguments>(env, std::move(parameter_names));
        }
    } else {
        // The thrower is read back off %Function.prototype%'s installed
        // `caller` accessor, so the realm keeps exactly one %ThrowTypeError%
        // and the arguments object's `get`/`set` are identical to the
        // prototype's pair (`unique-per-realm-function-proto.js`).
        JsObject* function_proto = JsIntrinsics::get().function_proto;
        if (function_proto != nullptr) {
            const auto found = function_proto->properties.find("caller");
            if (found != function_proto->properties.end()) {
                arguments.define_accessor("callee", found->second, found->second, 0);
            }
        }
    }
    return arguments;
}

void JsInterpreter::run_function_body_into(const FunctionNode& node, const EnvPtr& env, JsValue& out) {
    Frame frame;
    frame.is_async_generator_body = node.is_async && node.is_generator;
    Flow flow = exec_list(node.body->statements, env, frame);
    if (flow == Flow::Return) {
        out = std::move(frame.return_value);
    } else {
        out = undefined_value();
    }
}

JsValue JsInterpreter::run_function_body(const FunctionNode& node, const EnvPtr& env) {
    Frame frame;
    frame.is_async_generator_body = node.is_async && node.is_generator;
    Flow flow = exec_list(node.body->statements, env, frame);
    if (flow == Flow::Return) return std::move(frame.return_value);
    return JsValue::make_undefined();
}

namespace {

struct GeneratorScriptEntry {
    JsInterpreter* interp{nullptr};
    JsInterpreter::ScriptOrModuleRecord record;
};

std::mutex& generator_script_mutex() {
    static std::mutex m;
    return m;
}

std::unordered_map<const GeneratorData*, GeneratorScriptEntry>& generator_script_table() {
    static auto* table = new std::unordered_map<const GeneratorData*, GeneratorScriptEntry>();
    return *table;
}

void register_generator_script(const GeneratorData* frame,
                               JsInterpreter* interp,
                               JsInterpreter::ScriptOrModuleRecord record) {
    std::lock_guard<std::mutex> lock(generator_script_mutex());
    generator_script_table()[frame] = GeneratorScriptEntry{interp, std::move(record)};
}

void unregister_generator_script(const GeneratorData* frame) {
    std::lock_guard<std::mutex> lock(generator_script_mutex());
    generator_script_table().erase(frame);
}

bool lookup_generator_script(const GeneratorData* frame, GeneratorScriptEntry& out) {
    std::lock_guard<std::mutex> lock(generator_script_mutex());
    auto& table = generator_script_table();
    auto it = table.find(frame);
    if (it == table.end()) return false;
    out = it->second;
    return true;
}

} // namespace

void JsInterpreter::release_generator_scripts() {
    std::lock_guard<std::mutex> lock(generator_script_mutex());
    auto& table = generator_script_table();
    for (auto it = table.begin(); it != table.end();) {
        if (it->second.interp == this) it = table.erase(it);
        else ++it;
    }
}

// Prepares a suspendable frame for `node`'s body. The OS thread is started
// lazily on the first resume() so an unstarted generator owns no thread at
// all; once started, the thread parks at each suspension point and runs only
// while someone is inside resume().
std::shared_ptr<GeneratorData> JsInterpreter::spawn_frame(const std::shared_ptr<const FunctionNode>& node,
                                                          const EnvPtr& env, bool is_coroutine) {
    auto frame = std::make_shared<GeneratorData>();
    frame->is_coroutine = is_coroutine;
    frame->frame_env = env;
    frame->realm = m_realm.get();
    register_generator_script(
        frame.get(), this,
        m_script_or_module_stack.empty() ? ScriptOrModuleRecord{} : m_script_or_module_stack.back());

    // Forget frames that no longer exist before remembering another one.
    if (m_generators.size() >= 64 && (m_generators.size() & (m_generators.size() - 1)) == 0) {
        m_generators.erase(std::remove_if(m_generators.begin(), m_generators.end(),
                                          [](const std::weak_ptr<GeneratorData>& weak) { return weak.expired(); }),
                           m_generators.end());
    }
    m_generators.push_back(frame);

    // The thread holds a raw pointer: GeneratorData joins the thread in its
    // destructor, so it always outlives the thread, and a shared_ptr here
    // would keep a frame that is never resumed alive forever. It also reads
    // `raw->frame_env` by reference instead of capturing a second `EnvPtr`,
    // so the frame's own `frame_env` is the single reference to `env`.
    GeneratorData* raw = frame.get();
    JsIntrinsics* realm = m_realm.get();
    EventLoop* loop = &EventLoop::default_loop();
    const uint32_t agent = Heap::current_agent();
    frame->start_thunk = [this, raw, realm, loop, agent, node = node]() mutable {
        // The frame is part of the agent that created it.
        GeneratorContext::set_active(raw);
        JsIntrinsics::set_current(realm);
        EventLoop::set_current(loop);
        Heap::join_agent(agent);

        JsValue result;
        JsValue error;
        bool failed = false;
        {
            FrameScopeGuard scope_guard(raw, active_scopes());
            if (raw->wait_for_start()) {
                try {
                    const EnvPtr& frame_env = raw->frame_env;
                    EnvScope env_scope(frame_env, /*owned_local_ref=*/false);
                    result = run_function_body(*node, frame_env);
                } catch (const GeneratorAbortException&) {
                    // Discarded while suspended: nobody is waiting for a result.
                } catch (const GeneratorReturnException& ret) {
                    // The consumer called .return(value): the frame completes with
                    // the value the completion carried (awaited at the resumption
                    // boundary if the generator is async).
                    result = ret.value;
                } catch (const JsThrow& thrown) {
                    failed = true;
                    error = thrown.value;
                } catch (const std::exception& ex) {
                    failed = true;
                    error = js_value_from_exception(ex);
                }
            }
        }
        // Let go of the AST node before handing control back: after finish()
        // this thread must not touch anything another thread can see.
        node.reset();
        GeneratorContext::set_active(nullptr);
        raw->finish(std::move(result), failed, std::move(error));
    };
    return frame;
}

namespace {

bool resume_frame(GeneratorData& frame, JsValue sent) {
    GeneratorScriptEntry entry;
    const bool has_entry = lookup_generator_script(&frame, entry);
    std::optional<JsInterpreter::ScriptOrModuleScope> script_scope;
    if (has_entry && entry.interp) {
        script_scope.emplace(*entry.interp, std::move(entry.record));
    }
    bool ok = false;
    try {
        ok = frame.resume(std::move(sent));
    } catch (const std::system_error&) {
        if (frame.is_done) unregister_generator_script(&frame);
        js_throw_error(JsErrorKind::RangeError, "Too many suspended functions: out of threads");
    }
    if (frame.is_done) unregister_generator_script(&frame);
    return ok;
}

JsValue generator_result_object(const JsValue& value, bool done) {
    JsValue result = JsValue::make_object();
    result.define_property("value", value, PropertyMap::Default);
    result.define_property("done", JsValue::make_boolean(done), PropertyMap::Default);
    return result;
}

std::shared_ptr<GeneratorData> validate_sync_generator(const JsValue& receiver, const char* method_name) {
    if (!receiver.is_object_like() || !receiver.object_val ||
        receiver.object_val->klass != ObjectClass::Generator || !receiver.object_val->internal) {
        js_throw_type_error(std::string("Method Generator.prototype.") + method_name +
                            " called on incompatible receiver " + js_describe_thrown(receiver));
    }
    auto frame = std::static_pointer_cast<GeneratorData>(receiver.object_val->internal);
    if (frame->is_async) {
        js_throw_type_error(std::string("Method Generator.prototype.") + method_name +
                            " called on incompatible receiver " + js_describe_thrown(receiver));
    }
    return frame;
}

JsValue advance_sync_generator(const std::shared_ptr<GeneratorData>& frame, const JsValue& sent) {
    if (!frame || frame->is_done) return generator_result_object(JsValue::make_undefined(), true);
    if (!resume_frame(*frame, sent)) js_throw_type_error("Generator is already running");
    JsValue error;
    if (frame->take_error(error)) {
        frame->yielded_value = JsValue::make_undefined();
        frame->reap();
        js_throw(error);        // the body threw: it surfaces in the caller of next()
    }
    if (frame->is_done) {
        // The return value is reported once; later calls see undefined.
        JsValue returned = std::move(frame->yielded_value);
        frame->yielded_value = JsValue::make_undefined();
        frame->reap();
        return generator_result_object(returned, true);
    }
    if (frame->yielded_raw) {
        // A sync generator's `yield*` passes the delegate's raw step
        // object out; the consumer reads value/done off it lazily.
        frame->yielded_raw = false;
        JsValue raw = std::move(frame->yielded_value);
        frame->yielded_value = JsValue::make_undefined();
        return raw;
    }
    JsValue yielded = std::move(frame->yielded_value);
    frame->yielded_value = JsValue::make_undefined();
    return generator_result_object(yielded, false);
}

// Runs an async function's frame until its next `await` (or its end), then
// arranges for itself to be called again when the awaited promise settles.
void drive_coroutine(const std::shared_ptr<GeneratorData>& frame, const std::shared_ptr<PromiseData>& promise,
                     const JsValue& sent, bool is_throw) {
    if (frame->cancelled) return;       // the interpreter is gone
    // The steps here run in the job that resumed the body, and the value an
    // await or a return hands over is converted by them (PromiseResolve's
    // `then` lookup, a revoked proxy's refusal). Those belong to the body's
    // realm, as the call that started it did.
    CallRealmScope driver_realm(frame->realm);
    if (is_throw) frame->inject_throw(sent);
    resume_frame(*frame, is_throw ? JsValue::make_undefined() : sent);
    if (frame->cancelled) return;

    if (frame->is_done) {
        frame->reap();      // the body has ended; its thread exits now
        JsValue error;
        if (frame->take_error(error)) {
            frame->yielded_value = JsValue::make_undefined();
            Promise::reject(promise, error);
        } else {
            JsValue value = std::move(frame->yielded_value);
            frame->yielded_value = JsValue::make_undefined();
            Promise::resolve(promise, value);
        }
        return;
    }

    // Parked at `await value`. Await PromiseResolves first (§27.6.1,
    // §27.2.1.4): a promise value's `constructor` is read, observably, and
    // an abrupt read throws at the await point — in this same job, as the
    // async-generator driver below already does. `to_promise` alone
    // skipped the read (Phase 1620).
    JsValue awaited = std::move(frame->yielded_value);
    frame->yielded_value = JsValue::make_undefined();
    JsValue resolved = awaited;
    JsValue resolve_thrown;
    if (const JsValue* promise_ctor = JsIntrinsics::get().find_global("Promise")) {
        if (!js_capture_throw([&] { resolved = Promise::resolve_from(*promise_ctor, awaited); },
                              resolve_thrown)) {
            drive_coroutine(frame, promise, resolve_thrown, /*is_throw=*/true);
            return;
        }
    }
    Promise::subscribe(Promise::to_promise(resolved),
        [frame, promise](bool rejected, const JsValue& value) {
            drive_coroutine(frame, promise, value, rejected);
        });
}

} // namespace

JsValue JsInterpreter::generator_next(const std::vector<JsValue>& args) {
    auto frame = validate_sync_generator(JsValue::current_this(), "next");
    return advance_sync_generator(frame, js_arg(args, 0));
}

JsValue JsInterpreter::generator_return(const std::vector<JsValue>& args) {
    auto frame = validate_sync_generator(JsValue::current_this(), "return");
    const JsValue value = js_arg(args, 0);
    if (frame->is_running()) js_throw_type_error("Generator is already running");
    if (!frame->started || frame->is_done) {
        frame->terminate(false);
        return generator_result_object(value, true);
    }
    frame->inject_return(value);
    return advance_sync_generator(frame, JsValue::make_undefined());
}

JsValue JsInterpreter::generator_throw(const std::vector<JsValue>& args) {
    auto frame = validate_sync_generator(JsValue::current_this(), "throw");
    const JsValue error = js_arg(args, 0);
    if (frame->is_running()) js_throw_type_error("Generator is already running");
    if (!frame->started || frame->is_done) {
        frame->terminate(false);
        js_throw(error);
    }
    frame->inject_throw(error);
    return advance_sync_generator(frame, JsValue::make_undefined());
}

JsValue JsInterpreter::async_generator_enqueue(const JsValue& receiver, AsyncGenReqKind kind,
                                                 const JsValue& value, const char* method_name) {
    auto cap_data = std::make_shared<PromiseData>();
    JsValue cap_obj = Promise::create_promise_instance(cap_data);
    if (!receiver.is_object_like() || !receiver.object_val ||
        receiver.object_val->klass != ObjectClass::Generator || !receiver.object_val->internal) {
        Promise::reject(cap_data,
                        js_make_error(JsErrorKind::TypeError,
                                      std::string("Method AsyncGenerator.prototype.") + method_name +
                                          " called on incompatible receiver " + js_describe_thrown(receiver)));
        return cap_obj;
    }
    auto frame = std::static_pointer_cast<GeneratorData>(receiver.object_val->internal);
    if (!frame->is_async) {
        Promise::reject(cap_data,
                        js_make_error(JsErrorKind::TypeError,
                                      std::string("Method AsyncGenerator.prototype.") + method_name +
                                          " called on incompatible receiver " + js_describe_thrown(receiver)));
        return cap_obj;
    }
    frame->async_queue.push_back(AsyncGenRequest{kind, value, cap_data, cap_obj});
    if (frame->async_state != AsyncGenState::Executing) {
        async_generator_resume_next(receiver, frame);
    }
    return cap_obj;
}

bool JsInterpreter::drive_async_generator_step(const JsValue& gen_obj,
                                               const std::shared_ptr<GeneratorData>& frame, JsValue sent) {
    for (;;) {
        if (frame->cancelled) return false;
        resume_frame(*frame, std::move(sent));
        if (frame->cancelled) return false;

        if (frame->is_done) {
            frame->reap();
            frame->async_state = AsyncGenState::Completed;
            JsValue error;
            if (frame->take_error(error)) {
                frame->yielded_value = JsValue::make_undefined();
                if (!frame->async_queue.empty()) {
                    AsyncGenRequest done_req = std::move(frame->async_queue.front());
                    frame->async_queue.pop_front();
                    Promise::reject(done_req.promise, error);
                }
            } else {
                JsValue returned = std::move(frame->yielded_value);
                frame->yielded_value = JsValue::make_undefined();
                if (!frame->async_queue.empty()) {
                    AsyncGenRequest done_req = std::move(frame->async_queue.front());
                    frame->async_queue.pop_front();
                    Promise::resolve(done_req.promise, generator_result_object(returned, true));
                }
            }
            return true;
        }

        if (frame->pause_kind == FramePauseKind::Yield) {
            frame->pause_kind = FramePauseKind::None;
            JsValue yielded = std::move(frame->yielded_value);
            frame->yielded_value = JsValue::make_undefined();
            frame->async_state = AsyncGenState::SuspendedYield;
            if (!frame->async_queue.empty()) {
                AsyncGenRequest done_req = std::move(frame->async_queue.front());
                frame->async_queue.pop_front();
                Promise::resolve(done_req.promise, generator_result_object(yielded, false));
            }
            return true;
        }

        frame->pause_kind = FramePauseKind::None;
        JsValue awaited = std::move(frame->yielded_value);
        frame->yielded_value = JsValue::make_undefined();

        JsValue resolved;
        JsValue resolve_thrown;
        const JsValue* promise_ctor = m_realm ? m_realm->find_global("Promise") : nullptr;
        const bool resolve_ok = js_capture_throw([&] {
            resolved = promise_ctor ? Promise::resolve_from(*promise_ctor, awaited)
                                    : Promise::create_promise_instance(Promise::to_promise(awaited));
        }, resolve_thrown);
        if (!resolve_ok) {
            frame->inject_throw(resolve_thrown);
            sent = JsValue::make_undefined();
            continue;
        }

        auto awaited_data = Promise::state_of(resolved);
        if (!awaited_data) awaited_data = Promise::to_promise(resolved);
        awaited_data->handled = true;
        std::shared_ptr<std::atomic<bool>> alive = m_alive;
        Promise::subscribe(awaited_data,
            [this, alive, gen_obj](bool rejected, const JsValue& value) {
                if (!alive->load()) return;
                if (!gen_obj.object_val || !gen_obj.object_val->internal) return;
                auto f = std::static_pointer_cast<GeneratorData>(gen_obj.object_val->internal);
                if (f->cancelled) return;
                if (rejected) f->inject_throw(value);
                if (drive_async_generator_step(gen_obj, f, rejected ? JsValue::make_undefined() : value)) {
                    async_generator_resume_next(gen_obj, f);
                }
            },
            js_roots({gen_obj}));
        return false;
    }
}

void JsInterpreter::async_generator_resume_next(const JsValue& gen_obj,
                                                const std::shared_ptr<GeneratorData>& frame) {
    for (;;) {
        if (frame->cancelled) return;
        if (frame->async_state == AsyncGenState::Executing ||
            frame->async_state == AsyncGenState::AwaitingReturn) {
            return;
        }
        if (frame->async_queue.empty()) return;

        AsyncGenRequest& front = frame->async_queue.front();
        if (frame->async_state == AsyncGenState::SuspendedStart ||
            frame->async_state == AsyncGenState::Completed) {
            if (front.kind == AsyncGenReqKind::Return) {
                if (frame->async_state == AsyncGenState::SuspendedStart) {
                    frame->terminate(false);
                }
                frame->async_state = AsyncGenState::AwaitingReturn;
                JsValue ret_val = front.value;
                JsValue resolved;
                JsValue thrown;
                const JsValue* promise_ctor = m_realm ? m_realm->find_global("Promise") : nullptr;
                const bool resolve_ok = js_capture_throw([&] {
                    resolved = promise_ctor ? Promise::resolve_from(*promise_ctor, ret_val)
                                            : Promise::create_promise_instance(Promise::to_promise(ret_val));
                }, thrown);
                if (!resolve_ok) {
                    frame->async_state = AsyncGenState::Completed;
                    AsyncGenRequest done_req = std::move(frame->async_queue.front());
                    frame->async_queue.pop_front();
                    Promise::reject(done_req.promise, thrown);
                    continue;
                }
                auto awaited_data = Promise::state_of(resolved);
                if (!awaited_data) awaited_data = Promise::to_promise(resolved);
                awaited_data->handled = true;
                std::shared_ptr<std::atomic<bool>> alive = m_alive;
                Promise::subscribe(awaited_data,
                    [this, alive, gen_obj](bool rejected, const JsValue& settled) {
                        if (!alive->load()) return;
                        if (!gen_obj.object_val || !gen_obj.object_val->internal) return;
                        auto f = std::static_pointer_cast<GeneratorData>(gen_obj.object_val->internal);
                        if (f->cancelled || f->async_queue.empty()) return;
                        f->async_state = AsyncGenState::Completed;
                        AsyncGenRequest done_req = std::move(f->async_queue.front());
                        f->async_queue.pop_front();
                        if (rejected) {
                            Promise::reject(done_req.promise, settled);
                        } else {
                            Promise::resolve(done_req.promise, generator_result_object(settled, true));
                        }
                        async_generator_resume_next(gen_obj, f);
                    },
                    js_roots({gen_obj}));
                return;
            }
            if (frame->async_state == AsyncGenState::Completed) {
                if (front.kind == AsyncGenReqKind::Throw) {
                    JsValue err = front.value;
                    AsyncGenRequest done_req = std::move(frame->async_queue.front());
                    frame->async_queue.pop_front();
                    Promise::reject(done_req.promise, err);
                    continue;
                }
                AsyncGenRequest done_req = std::move(frame->async_queue.front());
                frame->async_queue.pop_front();
                Promise::resolve(done_req.promise, generator_result_object(JsValue::make_undefined(), true));
                continue;
            }
            if (front.kind == AsyncGenReqKind::Throw) {
                frame->async_state = AsyncGenState::Completed;
                frame->terminate(false);
                JsValue err = front.value;
                AsyncGenRequest done_req = std::move(frame->async_queue.front());
                frame->async_queue.pop_front();
                Promise::reject(done_req.promise, err);
                continue;
            }
        }

        const AsyncGenReqKind kind = front.kind;
        const JsValue req_val = front.value;
        frame->async_state = AsyncGenState::Executing;
        if (kind == AsyncGenReqKind::Throw) frame->inject_throw(req_val);
        else if (kind == AsyncGenReqKind::Return) frame->inject_return(req_val);
        const JsValue sent = (kind == AsyncGenReqKind::Next) ? req_val : JsValue::make_undefined();
        if (!drive_async_generator_step(gen_obj, frame, sent)) {
            return;
        }
    }
}

JsValue JsInterpreter::async_generator_next(const std::vector<JsValue>& args) {
    return async_generator_enqueue(JsValue::current_this(), AsyncGenReqKind::Next, js_arg(args, 0), "next");
}

JsValue JsInterpreter::async_generator_return(const std::vector<JsValue>& args) {
    return async_generator_enqueue(JsValue::current_this(), AsyncGenReqKind::Return, js_arg(args, 0), "return");
}

JsValue JsInterpreter::async_generator_throw(const std::vector<JsValue>& args) {
    return async_generator_enqueue(JsValue::current_this(), AsyncGenReqKind::Throw, js_arg(args, 0), "throw");
}

JsValue JsInterpreter::run_async_body(const std::shared_ptr<const FunctionNode>& node, const EnvPtr& env) {
    auto promise = std::make_shared<PromiseData>();

    if (!node->uses_await) {
        // No await in the body: it runs straight through on this stack.
        JsValue result;
        JsValue thrown;
        if (js_capture_throw([&] { result = run_function_body(*node, env); }, thrown)) {
            Promise::resolve(promise, result);
        } else {
            Promise::reject(promise, thrown);
        }
        return Promise::create_promise_instance(promise);
    }

    // The body may suspend, so it needs a stack of its own. Its first segment
    // still runs synchronously, as the language requires: the caller gets the
    // promise back only once the body has reached its first await.
    auto frame = spawn_frame(node, env, /*is_coroutine=*/true);
    drive_coroutine(frame, promise, JsValue::make_undefined(), false);
    return Promise::create_promise_instance(promise);
}

JsValue JsInterpreter::instantiate_async_module(
    const std::string& body_source,
    const JsValue& imports_obj,
    const JsValue& exports_obj,
    const std::vector<std::pair<std::string, std::string>>& export_bindings) {
    auto source_holder = std::make_shared<const std::string>(body_source);
    JsLexer lexer(*source_holder);
    JsParserContext parse_ctx;
    parse_ctx.strict = true;
    parse_ctx.is_module = true;
    auto program = JsParser(lexer.tokenize_all(), source_holder, parse_ctx).parse_program();

    auto fn = std::make_shared<FunctionNode>();
    fn->is_async = true;
    fn->is_strict = true;
    fn->uses_await = program->has_top_level_await;
    fn->var_names = std::move(program->var_names);
    fn->body = std::shared_ptr<BlockStmt>(std::move(program));

    auto with_env = JsEnvironment::make_with_scope(m_global_env, imports_obj);
    auto body_var_env = acquire_env(with_env, /*is_var_scope=*/true, /*is_strict=*/true,
                                    1 + fn->var_names.size() + fn->body->functions.size());
    body_var_env->define("this", JsValue::make_undefined());
    EnvScope var_scope(body_var_env);
    EnvPtr exec_env = prepare_function_env(*fn, body_var_env, {});
    EnvScope exec_scope(exec_env);

    JsValue target_exports = exports_obj;
    for (const auto& [exported_name, local_name] : export_bindings) {
        auto getter_node = std::make_shared<FunctionNode>();
        getter_node->is_strict = true;
        getter_node->is_method = true;
        getter_node->body = std::make_shared<BlockStmt>();
        getter_node->body->statements.push_back(
            std::make_unique<ReturnStmt>(std::make_unique<IdentifierExpr>(local_name)));
        JsValue getter = make_function(getter_node, exec_env);
        target_exports.define_accessor(exported_name, getter, JsValue::make_undefined(),
                                       PropertyMap::Enumerable | PropertyMap::Configurable);
    }

    ScriptOrModuleRecord captured_record = active_script_or_module();
    std::shared_ptr<std::atomic<bool>> alive = m_alive;
    JsValue trigger = JsValue::make_native_function(
        [this, alive, fn, exec_env, captured_record](const std::vector<JsValue>&) -> JsValue {
            if (!alive->load()) return JsValue::make_undefined();
            JsIntrinsics::set_current(m_realm.get());
            ScriptOrModuleScope scope(*this, captured_record);
            EnvScope run_scope(exec_env);
            return run_async_body(fn, exec_env);
        });
    return trigger;
}

JsValue JsInterpreter::make_generator(const std::shared_ptr<const FunctionNode>& node, const EnvPtr& env,
                                      const JsValue& callee) {
    const JsValue& default_proto = node->is_async ? m_async_generator_proto : m_generator_proto;
    JsValue proto = callee.is_object_like() ? callee.get_property("prototype") : JsValue::make_undefined();
    JsObject* inst_proto = proto.is_object_like()
                               ? proto.as_prototype()
                               : (default_proto.is_object_like() ? default_proto.as_prototype()
                                                                 : m_realm->object_proto);
    auto gen = spawn_frame(node, env, /*is_coroutine=*/false);
    gen->is_async = node->is_async;    // an async generator: the result objects cross to the consumer

    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = inst_proto;
    cell->klass = ObjectClass::Generator;
    cell->internal = gen;
    cell->trace_extra = [cell](Heap& heap) {
        if (!cell->internal) return;
        auto* frame = static_cast<GeneratorData*>(cell->internal.get());
        const bool sole_owner = (cell->internal.use_count() == 1);
        if (heap.counting()) {
            // Only count the frame's references when this cell is the sole
            // owner of the GeneratorData and the frame is not actively running
            // on its worker thread. Otherwise native code (an in-progress
            // resume() or interpreter teardown) holds it, so it stays rooted.
            if (!sole_owner || frame->is_running()) return;
            if (!heap.first_visit(frame)) return;
            if (frame->frame_env) heap.count_environment(frame->frame_env.get(), 1);
            if (frame->active_scope_stack) {
                auto* stack = static_cast<ScopeStack*>(frame->active_scope_stack);
                for (const ScopeEntry& entry : stack->scopes) {
                    if (entry.owned_local_ref) heap.count_environment(entry.env, 1);
                }
            }
            heap.mark_value(frame->send_value);
            heap.mark_value(frame->yielded_value);
            heap.mark_value(frame->error);
            heap.mark_value(frame->pending_throw);
            heap.mark_value(frame->pending_return);
            for (auto& req : frame->async_queue) {
                heap.mark_value(req.value);
                heap.mark_value(req.promise_obj);
            }
            return;
        }
        if (!heap.first_visit(frame)) return;
        if (frame->frame_env) heap.mark_environment(frame->frame_env.get());
        if (frame->active_scope_stack) {
            auto* stack = static_cast<ScopeStack*>(frame->active_scope_stack);
            for (const ScopeEntry& entry : stack->scopes) {
                heap.mark_environment(entry.env);
            }
        }
        heap.mark_value(frame->send_value);
        heap.mark_value(frame->yielded_value);
        heap.mark_value(frame->error);
        heap.mark_value(frame->pending_throw);
        heap.mark_value(frame->pending_return);
        for (auto& req : frame->async_queue) {
            heap.mark_value(req.value);
            heap.mark_value(req.promise_obj);
        }
    };
    return JsValue::make_object(cell);
}

JsValue JsInterpreter::call_legacy_function(const JsValue& fn, const std::vector<JsValue>& args,
                                            const JsValue* this_val, const JsValue* new_target) {
    // Function values produced by the bytecode compiler: parameters by name
    // and a body block, no FunctionNode.
    const auto* fd = fn.function_data();
    if (!fd || !fd->body) return JsValue::make_undefined();
    auto* body = dynamic_cast<const BlockStmt*>(fd->body.get());
    if (!body) return JsValue::make_undefined();

    CallDepthGuard depth_guard(*this);
    ScriptOrModuleScope script_scope(*this, fd->script_or_module);
    auto env = std::make_shared<JsEnvironment>(fd->closure ? fd->closure : m_global_env);
    if (!fd->is_arrow) {
        JsValue raw_this = this_val ? *this_val : JsValue::make_undefined();
        JsValue bound_this = (fd->is_strict || raw_this.is_object_like())
            ? std::move(raw_this)
            : (raw_this.is_nullish() ? m_global_object : js_to_object(raw_this));
        env->define("this", std::move(bound_this));
        env->define("%new.target", new_target ? *new_target : JsValue::make_undefined());
    }
    for (size_t i = 0; i < fd->params.size(); ++i) {
        env->define(fd->params[i], i < args.size() ? args[i] : JsValue::make_undefined());
    }
    hoist_functions(body->functions, env);
    Frame frame;
    Flow flow = exec_list(body->statements, env, frame);
    return flow == Flow::Return ? std::move(frame.return_value) : JsValue::make_undefined();
}

// ---------------------------------------------------------------------------
// Classes
// ---------------------------------------------------------------------------

JsValue JsInterpreter::define_class(const std::shared_ptr<ClassNode>& cls, const EnvPtr& env,
                                    const std::string& name_hint, bool name_from_definition) {
    // The class name is in its own TDZ while `extends` and computed property
    // keys are evaluated, and stays immutable inside the class body.
    auto class_env = std::make_shared<JsEnvironment>(env);
    class_env->strict_mode = 1;     // class bodies are always strict code
    if (!cls->name.empty()) class_env->declare_lexical(cls->name, true);

    JsValue parent;
    bool has_parent = false;
    if (cls->super_class) {
        parent = evaluate(cls->super_class.get(), class_env);
        if (parent.type != JsType::Null) {
            // An arrow function, a method, an async or a generator function
            // cannot be constructed, so it cannot be a parent either.
            if (!js_is_constructor(parent)) {
                js_throw_type_error("Class extends value " + js_describe_thrown(parent) +
                                    " is not a constructor or null");
            }
            has_parent = true;
        }
    }

    JsValue proto = JsValue::make_object();
    if (has_parent) {
        JsValue parent_proto = parent.get_property("prototype");
        if (parent_proto.is_object_like()) {
            if (JsObject* target = parent_proto.as_prototype()) proto.object_val->prototype = target;
        } else if (parent_proto.type == JsType::Null) {
            proto.object_val->prototype = nullptr;
        } else {
            // §15.7.14 step 5: the parent's `prototype` must be an object or
            // null, and anything else is a TypeError. A *bound* function is
            // the case this exists for: it is a constructor (§10.4.1.3 gives
            // it [[Construct]]) but it has no `prototype` property at all, so
            // `class X extends f.bind(null) {}` has nothing to put in the
            // chain and Node refuses it. Reading the property and quietly
            // ignoring a missing one accepted the class and left its instances
            // inheriting straight from `%Object.prototype%`.
            js_throw_type_error("Class extends value does not have valid prototype property " +
                                js_describe_thrown(parent_proto));
        }
    } else if (cls->super_class) {
        proto.object_val->prototype = nullptr;       // `extends null`
    }

    // NamedEvaluation (§8.6.3 applies to a class as it does to a function):
    // `cls->name` is the name the source *spells*, and is empty for
    // `class {}`. A class written as an initialiser takes the name of what it
    // is bound to instead — `var a = class {}` is named `a`, and so is
    // `{ p: class {} }` and `function f(x = class {})`.
    //
    // It takes it as a *name*, not as a binding. That distinction is the whole
    // of this phase: a class that spells a name gets a binding for it inside
    // its own body, but one that is merely *inferred* does not, so the body
    // still reads whatever `a` means where the class was written. Two cases in
    // the corpus turn on it: `for (...) C = class extends C {}` has to keep
    // extending the *previous* `C`, and a static method's `this === C` has to
    // answer against the outer binding, not a copy of the class. An inner
    // binding here shadows both.
    // §10.2.9 SetFunctionName for the class itself is step 26 of
    // ClassDefinitionEvaluation and runs *after* step 20 has defined every
    // method and accessor, so it defines `name` over any method called `name`
    // that step 20 installed (a static `name() {}` gives the class the name
    // from its key, and the descriptor is not writable). What it is called is
    // chosen below, where the member that may be named `name` is known.
    JsValue ctor = make_function(cls->constructor, class_env, {});
    {
        // Still unshared: safe to finish building the payload.
        auto& fd = ctor.ensure_function_data();
        fd.class_node = cls;
        fd.is_class_constructor = true;
        fd.is_constructor = true;
    }
    ctor.define_property("prototype", proto, 0);
    proto.define_property("constructor", ctor, PropertyMap::Hidden);
    // The parent is the prototype of the class itself: static members are
    // found along that link, `Object.getPrototypeOf(Derived)` is `Base`, and
    // `super(...)` calls whatever is there when the constructor runs. The
    // class was made a moment ago, so it cannot be in its parent's chain and
    // there is no loop to look for (which would cost the length of the chain
    // for every class of a long one).
    if (has_parent) ctor.function_cell()->prototype = parent.as_prototype();
    if (auto* cell = ctor.property_cell(true)) cell->slots["home"] = proto;

    // The private names this evaluation declares. The key carries a serial
    // number, so `#p` in two classes (or in two evaluations of one class
    // expression) is two slots, and no string a script can write is one of
    // them: they do not live in the property table at all.
    const std::string private_prefix = "\x01" + std::to_string(++m_next_private_id) + ":";
    for (const auto& member : cls->members) {
        if (member.is_private) class_env->define(member.key, JsValue::make_string(private_prefix + member.key));
    }

    std::vector<std::string> member_keys;
    // What each computed key evaluated to, for the `name` of the function the
    // member defines: a symbol key is named from its description, which the
    // string form has already thrown away.
    std::vector<JsValue> member_key_values;
    member_keys.reserve(cls->members.size());
    member_key_values.reserve(cls->members.size());
    for (const auto& member : cls->members) {
        JsValue host_value;
        if (member.computed_key) host_value = evaluate(member.computed_key.get(), class_env);
        member_keys.push_back(member.computed_key
                                  ? js_to_property_key(host_value)
                                  : member.is_private ? private_prefix + member.key
                                                      : member.key);
        member_key_values.push_back(std::move(host_value));
    }

    if (!cls->name.empty()) class_env->initialize_lexical(cls->name, ctor, true);

    // A private method, getter or setter is not a property of the prototype:
    // it is part of the brand every instance gets when it is made, so it is
    // collected here and installed by initialize_fields(). A getter and a
    // setter for one name share the slot they are installed under.
    struct PrivateInstall {
        std::string key;
        JsValue value;          // the method, or the getter
        JsValue setter;
        bool accessor{false};
    };
    std::vector<PrivateInstall> private_installs;

    std::vector<JsValue> field_keys;

    // A class's static fields and static blocks run *after* §10.2.9
    // SetFunctionName has named the class, and after every element has been
    // defined (§15.7.14 step 31, ClassDefinitionEvaluation: methods and
    // accessors first, the name, then FieldsDefinition's initialisers in source
    // order). The order is observable: `({k: class { static name = "f" }})`
    // keeps `f`, because the field is the last word on `name`, and a static
    // block that defines `name` has the same last word. Their initialisers are
    // evaluated there — one environment per initialiser, but in the class's own
    // scope — so they are gathered here and run below.
    struct StaticInitialiser {
        size_t member;
        std::string key;
    };
    std::vector<StaticInitialiser> static_initialisers;
    // Whether a member is called `name`: a method or accessor defines it before
    // step 26 runs, a static field or block writes it after (see below).
    bool members_define_name = false;
    bool static_defines_name = false;

    // Where each element whose definition is an error is reported: while its
    // key is computed (step 19 of ClassDefinitionEvaluation, before anything is
    // installed), not when its initialiser runs (step 31). A static field or
    // block called `prototype` is that element.
    for (size_t i = 0; i < cls->members.size(); ++i) {
        const auto& member = cls->members[i];
        if (member.is_private || !member.is_static) continue;
        if (member.kind != ClassMember::Kind::Field && member.kind != ClassMember::Kind::StaticBlock) continue;
        if (member_keys[i] == "prototype") {
            js_throw_type_error("Classes may not have a static property named 'prototype'");
        }
    }

    for (size_t i = 0; i < cls->members.size(); ++i) {
        const auto& member = cls->members[i];
        JsValue target = member.is_static ? ctor : proto;
        const std::string& key = member_keys[i];
        // What the function is called. A method is named after the key it was
        // defined by; an accessor with `get `/`set ` in front of it. A private
        // name is spelled as it was written, so `#m` stays `#m` and
        // `get #x` stays `get #x` — it can only be written literally.
        const bool key_computed = !member.is_private && member.computed_key != nullptr;

        switch (member.kind) {
            case ClassMember::Kind::Method: {
                if (!member.is_private && member.is_static && key == "prototype") {
                    js_throw_type_error("Classes may not have a static property named 'prototype'");
                }
                JsValue fn = make_function(member.fn, class_env);
                // A private name is spelled as written (`#m`), never with the
                // prefix the environment uses to keep it apart from a string.
                // §15.7.10 DefineMethod defines `name` with SetFunctionName:
                // a *definition*, so a `name` that already stands on the
                // function (the parser's own) takes the key's value and the
                // attributes the language gives it — writable, not enumerable,
                // configurable.
                set_method_name(fn, member.is_private ? member.key
                                                      : defined_name(key, key_computed ? &member_key_values[i] : nullptr, ""));
                if (member.fn->uses_super) if (auto* c = fn.property_cell(true)) c->slots["home"] = target;
                if (!member.is_private && member.is_static && key == "name") members_define_name = true;
                if (!member.is_private) {
                    target.define_property(key, fn, PropertyMap::Hidden);
                } else if (member.is_static) {
                    // A method is not writable: `this.#m = 1` is a TypeError.
                    // It is installed on the constructor the engine has just
                    // made, which is no field of anybody's.
                    ctor.define_private(key, fn, PropertyMap::Configurable, /*reinstall=*/true);
                } else {
                    private_installs.push_back({key, fn, JsValue(), false});
                }
                break;
            }
            case ClassMember::Kind::Getter:
            case ClassMember::Kind::Setter: {
                if (!member.is_private && member.is_static && key == "name") members_define_name = true;
                if (!member.is_private && member.is_static && key == "prototype") {
                    js_throw_type_error("Classes may not have a static property named 'prototype'");
                }
                JsValue fn = make_function(member.fn, class_env);
                set_method_name(fn, member.is_private
                                        ? std::string(member.kind == ClassMember::Kind::Getter ? "get " : "set ") +
                                              member.key
                                        : defined_name(key, key_computed ? &member_key_values[i] : nullptr,
                                                       member.kind == ClassMember::Kind::Getter ? "get " : "set "));
                if (member.fn->uses_super) if (auto* c = fn.property_cell(true)) c->slots["home"] = target;
                if (member.is_private) {
                    if (!member.is_static) {
                        PrivateInstall* slot = nullptr;
                        for (auto& install : private_installs) {
                            if (install.key == key && install.accessor) slot = &install;
                        }
                        if (!slot) {
                            private_installs.push_back({key, JsValue(), JsValue(), true});
                            slot = &private_installs.back();
                        }
                        if (member.kind == ClassMember::Kind::Getter) slot->value = fn;
                        else slot->setter = fn;
                        break;
                    }
                    // A static private accessor, paired in the class object's
                    // own private table the same way.
                    JsValue getter;
                    JsValue setter;
                    ctor.private_accessor(key, getter, setter);
                    if (member.kind == ClassMember::Kind::Getter) getter = fn;
                    else setter = fn;
                    ctor.define_private_accessor(key, getter, setter, PropertyMap::Configurable, /*reinstall=*/true);
                    break;
                }
                // A getter and a setter for the same name share one property.
                JsValue getter;
                JsValue setter;
                JsObject* cell = target.property_cell(true);
                auto existing = cell->properties.find(key);
                if (existing != cell->properties.end() && (existing->flags & PropertyMap::Accessor)) {
                    getter = existing->second;
                    if (existing->setter) setter = *existing->setter;
                }
                if (member.kind == ClassMember::Kind::Getter) getter = fn;
                else setter = fn;
                target.define_accessor(key, getter, setter, PropertyMap::Configurable);
                break;
            }
            case ClassMember::Kind::Field: {
                if (!member.is_static) {
                    // A field of an instance is installed when the instance is
                    // made, and its initialiser is named then too: the row is
                    // the key and what it is named after, which for a computed
                    // key is the key's string form -- `@@sym:1` is this
                    // engine's spelling of a symbol in a key list, and a
                    // `class` written as a symbol-keyed field's value would
                    // otherwise be named that.
                    field_keys.push_back(JsValue::make_string(key));
                    field_keys.push_back(key_computed ? member_key_values[i] : JsValue());
                    break;
                }
                // Run below, after the class has its name: a field called
                // `name` is the last word on it.
                if (key == "name") static_defines_name = true;
                static_initialisers.push_back({i, key});
                break;
            }
            case ClassMember::Kind::StaticBlock: {
                static_initialisers.push_back({i, std::string()});
                break;
            }
        }
    }
    if (!field_keys.empty()) {
        if (auto* c = ctor.property_cell(true)) c->slots["field_keys"] = JsValue::make_array(field_keys);
    }

    // The class's own name (§10.2.9, ClassDefinitionEvaluation step 26, which
    // is §10.2.9's SetFunctionName). Three facts decide it, and the loop above
    // is what knows the first two:
    //
    //  - a class that wrote its own name is named here, and only where it has no
    //    own `name` already: `class Named { static name() {} }` keeps its
    //    method (test262 `fn-name-static-precedence`, and Node answers
    //    `typeof Named.name === "function"`);
    //  - a name inferred from a binding or a default (`var C = class { static
    //    name() {} }`) is the same rule: the own `name` -- the static method --
    //    is left alone;
    //  - a class written as the *value of a property* takes the property's key
    //    whatever it has of its own: Node answers a string-keyed property's
    //    class `function` (its static method `name`) and a symbol-keyed one
    //    `[d]`, and only the symbol-keyed branch of `eval_object_literal` asks
    //    for that form, which is the arm this phase mends.
    //
    // A static *field* or *block* called `name` is none of these: it runs after
    // step 26 (step 31) and is the last word on `name`, so nothing is defined
    // here when one is to come -- `({[k]: class { static name = "f" }})[k]`
    // keeps `f`, and so does `class Anon { static name = "f" }`.
    if (!static_defines_name) {
        if (!cls->name.empty()) {
            if (!members_define_name) set_method_name(ctor, cls->name);
        } else if (name_from_definition) {
            set_method_name(ctor, name_hint);
        } else if (!members_define_name && !name_hint.empty()) {
            set_method_name(ctor, name_hint);
        }
    }

    for (const auto& initialiser : static_initialisers) {
        const auto& member = cls->members[initialiser.member];
        const std::string& key = initialiser.key;
        const bool key_computed = !member.is_private && member.computed_key != nullptr;
        if (member.kind == ClassMember::Kind::StaticBlock) {
            JsValue block = make_function(member.fn, class_env);
            if (auto* c = block.property_cell(true)) c->slots["home"] = ctor;
            block.call_with_this(ctor, {});
            continue;
        }
        JsValue value;
        if (member.value) {
            auto field_env = std::make_shared<JsEnvironment>(class_env);
            field_env->mark_var_scope();
            field_env->strict_mode = 1;
            field_env->define("this", ctor);
            field_env->define("%home", ctor);
            field_env->define("%new.target", JsValue::make_undefined());
            // A function or arrow written *in* the initialiser is named by its
            // field, as `x = function () {}` is named `x`; that is a different
            // question from what the member's own function is called, above. A
            // symbol key names it `[description]`, which is what `defined_name`
            // is for. A private field's name is the one written, `#field`, not
            // the prefixed spelling the environment keeps it apart with.
            value = evaluate_named(member.value.get(), field_env,
                                   member.is_private
                                       ? std::string(member.key)
                                       : defined_name(key, key_computed ? &member_key_values[initialiser.member] : nullptr, ""));
        }
        if (member.is_private) ctor.define_private(key, value, PropertyMap::Default);
        else ctor.define_property(key, value, PropertyMap::Default);
    }
    if (!private_installs.empty()) {
        std::vector<JsValue> rows;
        rows.reserve(private_installs.size());
        for (const auto& install : private_installs) {
            std::vector<JsValue> row;
            row.push_back(JsValue::make_string(install.key));
            row.push_back(install.value);
            row.push_back(install.setter);
            row.push_back(JsValue::make_boolean(install.accessor));
            rows.push_back(JsValue::make_array(std::move(row)));
        }
        if (auto* c = ctor.property_cell(true)) c->slots["privates"] = JsValue::make_array(std::move(rows));
    }
    return ctor;
}

void JsInterpreter::initialize_fields(const JsValue& ctor, const JsValue& instance) {
    const auto* fd = ctor.function_data();
    if (!fd || !fd->class_node || !instance.is_object_like()) return;
    JsObject* ctor_cell = ctor.property_cell();
    if (!ctor_cell) return;

    // The private methods and accessors first: they are the brand, and a field
    // initialiser may call one of them (`#area = this.#side() * ...`).
    if (auto* privates_slot = ctor_cell->find_slot("privates")) {
        for (const auto& row : privates_slot->array_elements()) {
            const auto& parts = row.array_elements();
            if (parts.size() < 4) continue;
            const std::string key = parts[0].string_val.str();
            JsValue target = instance;      // a handle: the slot is on the shared object
            if (parts[3].is_truthy()) target.define_private_accessor(key, parts[1], parts[2], PropertyMap::Configurable);
            else target.define_private(key, parts[1], PropertyMap::Configurable);   // a method: not writable
        }
    }

    auto* keys_slot = ctor_cell->find_slot("field_keys");
    if (!keys_slot) return;
    const auto& keys = keys_slot->array_elements();

    const auto* cls = static_cast<const ClassNode*>(fd->class_node.get());
    auto field_env = std::make_shared<JsEnvironment>(fd->closure);
    field_env->mark_var_scope();
    field_env->strict_mode = 1;
    field_env->define("this", instance);
    field_env->define("%new.target", JsValue::make_undefined());
    if (auto* home = ctor_cell->find_slot("home")) field_env->define("%home", *home);

    JsValue target = instance;
    // Two rows a field: the key, and what a function it defines is named after
    // (the key's own value when it was computed, so a symbol key names the
    // function `[description]` rather than the engine's spelling of it).
    size_t index = 0;
    for (const auto& member : cls->members) {
        if (member.kind != ClassMember::Kind::Field || member.is_static) continue;
        if (index + 1 >= keys.size()) break;
        const std::string key = keys[index].string_val.str();
        const JsValue& named_after = keys[index + 1];
        index += 2;
        JsValue value = member.value
            ? evaluate_named(member.value.get(), field_env,
                             member.is_private
                                 ? std::string(member.key)
                                 : defined_name(key, named_after.is_symbol() ? &named_after : nullptr, ""))
            : JsValue::make_undefined();
        if (member.is_private) {
            target.define_private(key, value, PropertyMap::Default);
            continue;
        }
        // §7.3.14 DefineField step 9.b is CreateDataPropertyOrThrow, not a
        // define: the field is a new own property with the default attributes,
        // and the throw is what makes an object that refuses it — one a field
        // of the class froze or sealed (`f = Object.freeze(this)`), or one a
        // parent constructor closed — stop the construction with a TypeError
        // instead of taking the field silently. `create_data_property` is that
        // operation, and answers false exactly where §10.1.9.2 refuses.
        //
        // A proxy receiver is the one place the two operations part: §10.1.9.3
        // CreateDataPropertyOrThrow is [[DefineOwnProperty]] with the full
        // data descriptor, so the proxy's defineProperty trap is asked —
        // and its throw propagates, its falsish answer is the proxy
        // TypeError. `create_data_property` writes the proxy's own cell
        // instead: no trap fires, and the field lands where a [[Get]]
        // through the proxy, which answers from the target, cannot see it
        // (Phase 1512).
        if (js_value_is_proxy(target)) {
            JsValue descriptor = JsValue::make_object();
            descriptor.set_property("value", value);
            descriptor.set_property("writable", JsValue::make_boolean(true));
            descriptor.set_property("enumerable", JsValue::make_boolean(true));
            descriptor.set_property("configurable", JsValue::make_boolean(true));
            define_from_descriptor(target, key, descriptor, /*should_throw=*/true);
        } else if (!target.create_data_property(key, value)) {
            js_throw_type_error("Cannot add a field, object is not extensible");
        }
    }
}

JsValue JsInterpreter::super_base(const EnvPtr& env) {
    auto* home = env->lookup("%home");
    if (!home || !home->value.is_object_like()) {
        js_throw_error(JsErrorKind::SyntaxError, "'super' keyword unexpected here");
    }
    // One step up from where the method lives: the prototype of the class's
    // prototype object, or for a static method the parent class, a function.
    // A null prototype returns null (ECMA-262 §9.1.1.3.5 GetSuperBase), which
    // RequireObjectCoercible rejects with a TypeError in GetValue / PutValue.
    JsObject* proto = home->value.prototype_object();
    if (!proto) return JsValue::make_null();
    return JsValue::make_object(proto);
}

JsValue JsInterpreter::eval_super_call(const SuperCallExpr* expr, const EnvPtr& env) {
    auto* active = env->lookup("%fn");
    if (!active || !active->value.is_function()) {
        js_throw_error(JsErrorKind::SyntaxError, "'super' keyword unexpected here");
    }
    JsValue ctor = active->value;
    // `this` of the constructor super(...) stands in: the binding this call
    // may give another object, and through an arrow function too.
    JsEnvironment* const constructor_scope = env->derived_constructor_scope();
    JsValue this_val;
    if (constructor_scope) {
        if (auto* self = constructor_scope->find_own("this")) this_val = self->value;
    } else {
        this_val = lookup_identifier("this", env);
    }
    // new.target goes up unchanged: in a parent's constructor it is still the
    // class `new` was applied to. (A copy: the binding can move while the
    // parent's constructor runs.)
    JsValue new_target_value;
    if (auto* binding = env->lookup("%new.target")) new_target_value = binding->value;
    const JsValue* new_target = new_target_value.is_function() ? &new_target_value : nullptr;
    // The parent is the constructor's prototype at this moment, as the
    // language has it: `Object.setPrototypeOf(Derived, Other)` changes what
    // `super(...)` calls. A class that extends null has Function.prototype
    // there, a function that is not a constructor.
    JsValue parent;
    if (JsObject* link = ctor.prototype_object()) parent = JsValue::make_object(link);
    // GetSuperConstructor precedes ArgumentListEvaluation, but IsConstructor
    // follows it. Keep the selected parent rooted while arguments run: they
    // may mutate the constructor's prototype or trigger collection.
    std::vector<JsValue> args = eval_arguments(expr->args, env);
    if (!js_is_constructor(parent)) {
        js_throw_type_error("Super constructor is not a constructor");
    }
    const auto* parent_fd = parent.function_data();

    // `this` is bound once. A second `super(...)` runs the parent all the
    // same, as the language has it, and is refused when the parent comes
    // back. It is given an object of its own to work on, so that what the
    // first one made is left as it was.
    JsValue spare;
    if (constructor_scope && constructor_scope->this_binding != JsEnvironment::ThisBinding::Unbound) {
        spare = JsValue::make_object();
        const JsValue proto = new_target ? new_target->get_property("prototype") : JsValue::make_undefined();
        if (proto.is_object_like()) {
            if (JsObject* target = proto.as_prototype()) spare.object_val->prototype = target;
        }
    }
    const JsValue& receiver = spare.is_object() ? spare : this_val;

    JsValue made;       // an object the parent gave back in place of the one it was given
    if ((parent_fd && (parent_fd->node || parent_fd->bytecode_fn)) || parent.forwards_construct()) {
        // A script parent initialises the object it is given, unless its
        // constructor returns another: then that one is `this` from here on,
        // as it is, with the prototype it has. A bound function constructs
        // its target on an object of its own, which comes back the same way.
        made = parent.construct(args, &receiver, new_target);
        if (!made.is_object_like() || made.identity() == receiver.identity()) made = JsValue::make_undefined();
    } else {
        // A built-in parent (Error, Array, Map, ...) builds its own object;
        // take over its state so `this` becomes that kind of object. A host
        // constructor (Event, HTMLElement) is handed `this` and makes it the
        // object it constructs, and then there is nothing to take over.
        const auto take_over = [](JsObject* from, JsObject* to) {
            for (const auto& entry : from->properties) {
                auto& slot = to->properties.entry(entry.first);
                slot.second = entry.second;
                slot.setter = entry.setter;
                slot.flags = entry.flags;
            }
            to->is_array = from->is_array;
            to->array_elements = from->array_elements;
            // Which of those places are holes travels with them: `class List
            // extends Array {}` with `new List(3)` is three holes, because the
            // Array constructor made holes and this is where they are handed on.
            to->array_holes = from->array_holes ? std::make_unique<JsObject::Holes>(*from->array_holes)
                                                : nullptr;
            if (to->array_holes) {
                to->array_elements.account_aux_growth(sizeof(JsObject::Holes));
                to->account_array_hole_growth(0);
            }
            to->klass = from->klass;
            to->internal = from->internal;
            to->exotic = from->exotic;
            to->trace_extra = from->trace_extra;
            to->has_accessors = to->has_accessors || from->has_accessors;
            to->has_legacy_getters = to->has_legacy_getters || from->has_legacy_getters;
            if (from->dom_node) to->dom_node = from->dom_node;
        };
        JsValue in_place;
        JsValue built = parent.construct_as_super(args, receiver, new_target, &in_place);
        if (in_place.is_object()) {
            // The interface built on an object of its own and handed it back:
            // it is the element an upgrade is running for, which is what this
            // construction makes (JsValue::hand_back_constructed_object). That
            // object is `this` from here; an interface that builds its own
            // object whatever it is offered (Text) has its state taken over
            // into the one it was given, as below.
            made = in_place;
            if (built.object_val && built.object_val != in_place.object_val) {
                take_over(built.object_val, in_place.object_val);
            }
        } else if (built.is_function()) {
            made = built;
        } else if (built.object_val && receiver.object_val && built.object_val != receiver.object_val) {
            if (receiver.object_val->dom_node) {
                // `this` is an element that is being upgraded, and the parent
                // is no interface of the DOM at all: a class that extends Map
                // was given to customElements.define. The element is not made
                // a map. What the parent built is `this`, with the prototype
                // new.target has, as Reflect.construct(Map, [], NewTarget)
                // makes it, and the upgrade fails because that is not the
                // element.
                const JsValue proto = new_target ? new_target->get_property("prototype") : JsValue::make_undefined();
                if (proto.is_object_like()) {
                    if (JsObject* target = proto.as_prototype()) js_set_prototype(built.object_val, target);
                }
                made = built;
            } else {
                take_over(built.object_val, receiver.object_val);
            }
        }
    }
    // The parent has run; now `this` is bound. (The flag is read again: the
    // parent's constructor may have bound `this` itself, through an arrow
    // function it was passed.)
    if (constructor_scope) {
        if (constructor_scope->this_binding != JsEnvironment::ThisBinding::Unbound) {
            js_throw_error(JsErrorKind::ReferenceError, "Super constructor may only be called once");
        }
        constructor_scope->this_binding = made.is_object_like() ? JsEnvironment::ThisBinding::BoundToAnother
                                                                : JsEnvironment::ThisBinding::Bound;
        if (auto* self = constructor_scope->find_own("this")) {
            if (made.is_object_like()) self->value = made;
            self->is_initialized = true;
        }
    }
    if (made.is_object_like()) {
        this_val = made;
    }
    initialize_fields(ctor, this_val);
    return this_val;        // `super(...)` is an expression, and its value is `this`
}

// ---------------------------------------------------------------------------
// Variables, properties and patterns
// ---------------------------------------------------------------------------

namespace {

/// V8's words for a refused `delete`: `Cannot delete property 'x' of …`,
/// where the object is named by the same rule every other refusal sentence
/// uses — `#<Object>`, `[object Array]`, `[object String]`, a function's own
/// source (finding 1073, extended in 1094). This used to be a second, older
/// implementation of the naming rule, written for `delete` alone; the two
/// disagreed the moment a primitive string was refused, which is how a third
/// one came to be written here instead of a fourth.
std::string delete_refusal_message(const JsValue& base, const std::string& key) {
    // A proxy's refusal is its deleteProperty trap's, worded the way V8 words
    // it; a delete the target refused on its own keeps the ordinary sentence.
    if (js_value_is_proxy(base) && js_proxy_has_working_trap(base, "deleteProperty")) {
        JsValue symbol;
        return js_proxy_trap_refusal_text(base, "deleteProperty",
                                          js_symbol_from_key(key, symbol) ? symbol.to_string() : key);
    }
    return "Cannot delete property '" + key + "' of " + base.describe_for_refusal();
}

/// ECMA-262 §9.1.1.2.1 Object Environment Record HasBinding(N) with
/// `[[IsWithEnvironment]] = true`. Checks `HasProperty(O, N)` first and only
/// consults `O[@@unscopables]` when the property exists.
bool with_object_has_binding(const JsValue& obj, const std::string& name) {
    // `this` and internal synthetic slots (`%fn`, `%home`, `%new.target`, `#...`)
    // are never resolved against a `with` binding object.
    if (name == "this" || (!name.empty() && (name[0] == '%' || name[0] == '#'))) return false;
    if (!obj.has_property(name)) return false;
    JsValue unscopables = obj.get_property("@@\x01unscopables");
    if (unscopables.is_object_like()) {
        struct UnscopablesRoot {
            JsValue& value;
            explicit UnscopablesRoot(JsValue& v) : value(v) {
                Heap::default_heap().add_root_provider(this, [this](std::vector<JsValue*>& roots) {
                    roots.push_back(&value);
                });
            }
            ~UnscopablesRoot() { Heap::default_heap().remove_root_provider(this); }
        } root(unscopables);
        if (unscopables.get_property(name).is_truthy()) return false;
    }
    return true;
}

} // namespace

bool js_with_has_binding(const JsValue& obj, const std::string& name) {
    return with_object_has_binding(obj, name);
}

std::string js_delete_refusal_message(const JsValue& base, const std::string& key) {
    return delete_refusal_message(base, key);
}

bool JsInterpreter::try_lookup_global_property(const std::string& name, JsValue& out_value) const {
    if (JsObject* global = m_global_object.object_val) {
        int guard = 0;
        for (JsObject* obj = global; obj && guard < kMaxPrototypeChain; obj = obj->prototype, ++guard) {
            auto it = obj->properties.find(name);
            if (it == obj->properties.end()) continue;
            if (it->flags & PropertyMap::Accessor) {
                out_value = it->second.is_function() ? it->second.call_with_this(m_global_object, {})
                                                     : JsValue::make_undefined();
                return true;
            }
            out_value = it->second;
            return true;
        }
        // What the global object computes: the elements of the page by id.
        if (global->exotic) {
            JsValue computed;
            if (global->exotic->get(global, name, computed) || global->exotic->get_last(global, name, computed)) {
                out_value = std::move(computed);
                return true;
            }
        }
    }
    return false;
}

bool JsInterpreter::try_lookup_identifier(const std::string& name, const EnvPtr& env, JsValue& out_value,
                                          JsValue* out_with_base) {
    if (env->has_with_ancestor()) {
        for (JsEnvironment* cur = env.get(); cur; cur = cur->parent_raw()) {
            if (cur->is_with_scope()) {
                if (with_object_has_binding(cur->with_object(), name)) {
                    if (out_with_base) {
                        // Module workers use an object environment to supply
                        // live imported bindings, but it is not a source-level
                        // `with` environment and must not become a bare call's
                        // `this` value (ECMA-262 module imports are references
                        // to immutable bindings).
                        const JsObject* object = cur->with_object().property_cell();
                        const bool module_imports =
                            object && object->klass == ObjectClass::ModuleImportEnvironment;
                        *out_with_base = module_imports ? JsValue::make_undefined() : cur->with_object();
                    }
                    out_value = cur->with_object().get_property(name);
                    return true;
                }
                continue;
            }
            if (auto* binding = cur->find_own(name)) {
                if (!binding->is_initialized) throw_tdz_error(name);
                out_value = binding->value;
                return true;
            }
        }
    } else if (auto* binding = env->lookup(name)) {
        if (!binding->is_initialized) throw_tdz_error(name);
        out_value = binding->value;
        return true;
    }

    // Properties of the global object are global variables too: `window.x = 1`
    // makes `x` resolvable.
    return try_lookup_global_property(name, out_value);
}

bool JsInterpreter::try_lookup_identifier(const IdentifierExpr& id, const EnvPtr& env, JsValue& out_value,
                                          JsValue* out_with_base) {
    const std::string& name = id.name;
    // The slot the frame already found: two compares where the walk compared
    // the name against every binding of every scope it has. A hit is the same
    // answer the walk's first hop gives — a running frame is never a `with`
    // scope, so nothing stands between the walk and this environment's own
    // bindings — and the flags are read live, so a TDZ binding throws exactly
    // as the walk would throw. A miss (the environment was pooled and taken
    // by another function, say) falls through to the walk, which recaptures.
    if (id.slot_hint.valid) {
        if (JsEnvironment::Binding* slot = env->frame_slot_hint(id.slot_hint.owner, id.slot_hint.slot)) {
            if (!slot->is_initialized) throw_tdz_error(name);
            out_value = slot->value;
            return true;
        }
        id.slot_hint.valid = false;
    }
    if (env->has_with_ancestor()) {
        for (JsEnvironment* cur = env.get(); cur; cur = cur->parent_raw()) {
            if (cur->is_with_scope()) {
                if (with_object_has_binding(cur->with_object(), name)) {
                    if (out_with_base) {
                        const JsObject* object = cur->with_object().property_cell();
                        const bool module_imports =
                            object && object->klass == ObjectClass::ModuleImportEnvironment;
                        *out_with_base = module_imports ? JsValue::make_undefined() : cur->with_object();
                    }
                    out_value = cur->with_object().get_property(name);
                    return true;
                }
                continue;
            }
            if (auto* binding = cur->find_own(name)) {
                if (!binding->is_initialized) throw_tdz_error(name);
                out_value = binding->value;
                if (cur == env.get() && cur->m_frame_owner) {
                    id.slot_hint.owner = cur->m_frame_owner;
                    id.slot_hint.slot = cur->own_index(binding);
                    id.slot_hint.valid = true;
                }
                return true;
            }
        }
    } else {
        // The plain walk, one environment at a time — what lookup does — so
        // a capture can only ever name what this environment itself holds:
        // `cur == env.get()` is the whole of the capture's guard, and a
        // binding found in an enclosing scope is structurally out of the
        // hint's reach.
        for (JsEnvironment* cur = env.get(); cur; cur = cur->parent_raw()) {
            if (auto* binding = cur->find_own(name)) {
                if (!binding->is_initialized) throw_tdz_error(name);
                out_value = binding->value;
                if (cur == env.get() && cur->m_frame_owner) {
                    id.slot_hint.owner = cur->m_frame_owner;
                    id.slot_hint.slot = cur->own_index(binding);
                    id.slot_hint.valid = true;
                }
                return true;
            }
        }
    }

    // Properties of the global object are global variables too: `window.x = 1`
    // makes `x` resolvable.
    return try_lookup_global_property(name, out_value);
}

JsInterpreter::Reference JsInterpreter::resolve_identifier_reference(const std::string& name, const EnvPtr& env) {
    Reference ref;
    ref.name = name;
    const bool check_with = env->has_with_ancestor();
    for (JsEnvironment* cur = env.get(); cur; cur = cur->parent_raw()) {
        if (check_with && cur->is_with_scope()) {
            if (with_object_has_binding(cur->with_object(), name)) {
                ref.is_property = true;
                ref.is_with = true;
                ref.base = cur->with_object();
                return ref;
            }
            continue;
        }
        if (cur->find_own(name)) {
            ref.resolved_env = cur;
            return ref;
        }
    }
    if (JsObject* global = m_global_object.object_val) {
        if (global->properties.find(name) != global->properties.end()) {
            ref.resolved_global = true;
            return ref;
        }
    }
    ref.is_unresolvable = true;
    return ref;
}

JsInterpreter::Reference JsInterpreter::resolve_identifier_reference(const IdentifierExpr& id, const EnvPtr& env) {
    const std::string& name = id.name;
    Reference ref;
    ref.name = name;
    // The slot the frame already found, honoured the way the walk's answer is
    // honoured below: `resolved_env` with the slot carried beside it, so
    // `read_reference` and `write_reference` answer without a second walk.
    if (id.slot_hint.valid) {
        if (env->frame_slot_hint(id.slot_hint.owner, id.slot_hint.slot)) {
            ref.resolved_env = env.get();
            ref.has_slot = true;
            ref.slot_owner = id.slot_hint.owner;
            ref.slot = id.slot_hint.slot;
            return ref;
        }
        id.slot_hint.valid = false;
    }
    const bool check_with = env->has_with_ancestor();
    for (JsEnvironment* cur = env.get(); cur; cur = cur->parent_raw()) {
        if (check_with && cur->is_with_scope()) {
            if (with_object_has_binding(cur->with_object(), name)) {
                ref.is_property = true;
                ref.is_with = true;
                ref.base = cur->with_object();
                return ref;
            }
            continue;
        }
        if (auto* binding = cur->find_own(name)) {
            ref.resolved_env = cur;
            if (cur == env.get() && cur->m_frame_owner) {
                id.slot_hint.owner = cur->m_frame_owner;
                id.slot_hint.slot = cur->own_index(binding);
                id.slot_hint.valid = true;
                ref.has_slot = true;
                ref.slot_owner = cur->m_frame_owner;
                ref.slot = id.slot_hint.slot;
            }
            return ref;
        }
    }
    if (JsObject* global = m_global_object.object_val) {
        if (global->properties.find(name) != global->properties.end()) {
            ref.resolved_global = true;
            return ref;
        }
    }
    ref.is_unresolvable = true;
    return ref;
}

JsValue JsInterpreter::lookup_identifier(const std::string& name, const EnvPtr& env) {
    JsValue value;
    if (try_lookup_identifier(name, env, value, nullptr)) return value;
    js_throw_error(JsErrorKind::ReferenceError, name + " is not defined");
}

JsValue JsInterpreter::lookup_identifier(const IdentifierExpr& id, const EnvPtr& env) {
    JsValue value;
    if (try_lookup_identifier(id, env, value, nullptr)) return value;
    js_throw_error(JsErrorKind::ReferenceError, id.name + " is not defined");
}

void JsInterpreter::lookup_identifier_into(const IdentifierExpr& id, const EnvPtr& env, JsValue& out) {
    if (!try_lookup_identifier(id, env, out, nullptr)) {
        js_throw_error(JsErrorKind::ReferenceError, id.name + " is not defined");
    }
}

void JsInterpreter::assign_identifier(const std::string& name, const JsValue& value, const EnvPtr& env) {
    if (env->has_with_ancestor()) {
        for (JsEnvironment* cur = env.get(); cur; cur = cur->parent_raw()) {
            if (cur->is_with_scope()) {
                if (with_object_has_binding(cur->with_object(), name)) {
                    JsValue target = cur->with_object();
                    if (!target.set_property(name, value) && env->is_strict()) {
                        js_throw_type_error(target.set_refusal_text(name, name));
                    }
                    return;
                }
                continue;
            }
            if (auto* b = cur->find_own(name)) {
                if (!b->is_initialized) throw_tdz_error(name);
                if (b->is_const) js_throw_type_error("Assignment to constant variable.");
                if (b->is_readonly) {
                    if (env->is_strict()) {
                        js_throw_type_error("Cannot assign to read only property '" + name + "' of object '#<Object>'");
                    }
                    return;
                }
                b->value = value;
                return;
            }
        }
    } else {
        switch (env->try_assign(name, value)) {
            case JsEnvironment::AssignResult::Ok:
                return;
            case JsEnvironment::AssignResult::Uninitialized:
                throw_tdz_error(name);
            case JsEnvironment::AssignResult::Const:
                js_throw_type_error("Assignment to constant variable.");
            case JsEnvironment::AssignResult::ReadOnly:
                // `undefined = 1`: ignored in sloppy code, an error in strict code.
                if (env->is_strict()) {
                    js_throw_type_error("Cannot assign to read only property '" + name + "' of object '#<Object>'");
                }
                return;
            case JsEnvironment::AssignResult::NotFound:
                break;
        }
    }
    if (JsObject* global = m_global_object.object_val) {
        if (auto property = global->properties.find(name); property != global->properties.end()) {
            // `try_assign` above found no environment binding. An own writable
            // data property on an unfrozen global object is the global-object
            // record for a script `var`; the WindowExotic and assign-hook would
            // only repeat that failed binding lookup before ordinary [[Set]]
            // stores it. Skip those misses on the hot path; accessors,
            // read-only properties, and frozen globals still need the generic
            // setter, including its strict-mode refusal.
            if (!global->frozen && !(property->flags & PropertyMap::Accessor) &&
                (property->flags & PropertyMap::Writable)) {
                property->second = value;
                return;
            }
            JsValue target = m_global_object;
            if (!target.set_property(name, value) && env->is_strict()) {
                js_throw_type_error(target.set_refusal_text(name, name));
            }
            return;
        }
    }
    if (env->is_strict()) js_throw_error(JsErrorKind::ReferenceError, name + " is not defined");
    // Sloppy mode: an implicit global. §9.1.1.4 gives it
    // `{writable: true, enumerable: true, configurable: true}` — it is neither
    // a built-in nor a declaration, so it is the one kind of global that is
    // deletable and enumerable both. `define` is what a built-in's binding
    // went through, and it cannot tell the two apart, so the name was left
    // looking like a library global: `zz = 3` reported `configurable: false`
    // and `delete globalThis.zz` refused. `define_script_global` says which
    // it is (Phase 431's remainder, closed here).
    m_global_env->define_script_global(name, value);
}

std::string JsInterpreter::private_key_for(const std::string& display, const EnvPtr& env) const {
    // The class that declared the name put it in scope when it was evaluated;
    // the code that mentions it looks it up the way any other name is looked
    // up, so a method of an outer class can read its field from a nested class.
    auto* binding = env->lookup(display);
    if (binding && binding->value.type == JsType::String) return binding->value.string_val.str();
    js_throw_error(JsErrorKind::SyntaxError,
                   "Private field '" + display + "' must be declared in an enclosing class");
}

JsValue JsInterpreter::read_private_member(const JsValue& base, const std::string& display, const EnvPtr& env) {
    if (base.is_nullish()) {
        js_throw_type_error(std::string("Cannot read properties of ") +
                            (base.type == JsType::Null ? "null" : "undefined") + " (reading '" + display + "')");
    }
    return base.get_private(private_key_for(display, env), display);
}

JsValue JsInterpreter::get_member(const JsValue& base, const std::string& key) {
    if (base.is_nullish()) {
        js_throw_type_error(std::string("Cannot read properties of ") +
                            (base.type == JsType::Null ? "null" : "undefined") + " (reading '" + key + "')");
    }
    return base.get_property(key);
}

void JsInterpreter::set_member(const JsValue& base, const std::string& key, const JsValue& value) {
    if (base.is_nullish()) {
        js_throw_type_error(std::string("Cannot set properties of ") +
                            (base.type == JsType::Null ? "null" : "undefined") + " (setting '" + key + "')");
    }
    JsValue target = base;      // a handle: the write lands on the shared object
    target.set_property(key, value);
}

JsInterpreter::Reference JsInterpreter::resolve_reference(const Expr* target, const EnvPtr& env,
                                                            bool throw_on_nullish) {
    Reference ref;
    switch (target->kind) {
        case NodeKind::Identifier: {
            return resolve_identifier_reference(*static_cast<const IdentifierExpr*>(target), env);
        }
        case NodeKind::Member: {
            auto* member = static_cast<const MemberExpr*>(target);
            ref.is_property = true;
            ref.base = evaluate(member->object.get(), env);
            ref.name = member->property;
            ref.is_private = member->private_name;
            if (ref.is_private) {
                if (ref.base.is_nullish()) {
                    js_throw_type_error(std::string("Cannot write properties of ") +
                                        (ref.base.type == JsType::Null ? "null" : "undefined") +
                                        " (writing '" + ref.name + "')");
                }
                ref.private_key = private_key_for(ref.name, env);
            }
            break;
        }
        case NodeKind::Index: {
            auto* index = static_cast<const IndexExpr*>(target);
            ref.is_property = true;
            ref.base = evaluate(index->object.get(), env);
            // §13.3.2 & §6.2.5.6: evaluate the key expression now, but defer
            // ToPropertyKey until GetValue / PutValue (after RHS or iterator step).
            ref.pending_key = evaluate(index->index.get(), env);
            ref.has_pending_key = true;
            break;
        }
        case NodeKind::SuperMember: {
            auto* super_member = static_cast<const SuperMemberExpr*>(target);
            ref.is_property = true;
            ref.is_super = true;
            // §13.3.7.1 + §13.3.7.3: GetThisBinding(), evaluate computed key
            // expression, then GetSuperBase() — all prior to ToPropertyKey.
            ref.this_value = lookup_identifier("this", env);
            if (super_member->computed) {
                ref.pending_key = evaluate(super_member->computed.get(), env);
                ref.has_pending_key = true;
            } else {
                ref.name = super_member->property;
            }
            ref.base = super_base(env);
            break;
        }
        default:
            js_throw_error(JsErrorKind::SyntaxError, "Invalid assignment target");
    }
    if (throw_on_nullish) check_reference_base(ref);
    return ref;
}

void JsInterpreter::check_reference_base(const Reference& ref) {
    if (!ref.is_property || !ref.base.is_nullish()) return;
    std::string label = ref.name;
    if (ref.has_pending_key) {
        label = ref.pending_key.is_object_like() ? "<computed>" : js_to_property_key(ref.pending_key);
    }
    js_throw_type_error(std::string("Cannot set properties of ") +
                        (ref.base.type == JsType::Null ? "null" : "undefined") +
                        " (setting '" + label + "')");
}

void JsInterpreter::resolve_reference_key(Reference& ref) {
    if (!ref.has_pending_key) return;
    // The reference retains the raw key, not its first conversion. GetValue
    // and PutValue each apply ToPropertyKey; user code can change its result
    // (or throw) between the two. The retained JsValue also roots the key
    // while getters, the RHS, numeric conversion and setters may run GC.
    ref.name = js_to_property_key(ref.pending_key);
}

JsValue JsInterpreter::read_reference(Reference& ref, const EnvPtr& env) {
    if (ref.is_private) return ref.base.get_private(ref.private_key, ref.name);
    if (ref.is_property) {
        if (ref.base.is_nullish()) {
            std::string label = ref.name;
            if (ref.has_pending_key) {
                label = ref.pending_key.is_object_like() ? "<computed>" : js_to_property_key(ref.pending_key);
            }
            js_throw_type_error(std::string("Cannot read properties of ") +
                                (ref.base.type == JsType::Null ? "null" : "undefined") +
                                " (reading '" + label + "')");
        }
        resolve_reference_key(ref);
        if (ref.is_super) return get_with_receiver(ref.base.property_cell(), ref.name, ref.this_value);
        return ref.base.get_property(ref.name);
    }
    if (ref.resolved_env) {
        JsEnvironment::Binding* b = nullptr;
        if (ref.has_slot) {
            b = ref.resolved_env->frame_slot_hint(ref.slot_owner, ref.slot);
            if (!b) ref.has_slot = false;  // stale mid-life: the walk below answers, and is not a fault
        }
        if (!b) b = ref.resolved_env->find_own(ref.name);
        if (b) {
            if (!b->is_initialized) throw_tdz_error(ref.name);
            return b->value;
        }
        if (ref.resolved_env == m_global_env.get()) {
            JsValue global_val;
            if (try_lookup_global_property(ref.name, global_val)) return global_val;
        }
        js_throw_error(JsErrorKind::ReferenceError, ref.name + " is not defined");
    }
    if (ref.resolved_global || ref.is_unresolvable) {
        JsValue global_val;
        if (try_lookup_global_property(ref.name, global_val)) return global_val;
        js_throw_error(JsErrorKind::ReferenceError, ref.name + " is not defined");
    }
    return lookup_identifier(ref.name, env);
}

void JsInterpreter::write_reference(Reference& ref, const JsValue& value, const EnvPtr& env) {
    if (ref.is_private) {
        JsValue target = ref.base;
        target.set_private(ref.private_key, value, ref.name);
        return;
    }
    if (ref.is_property) {
        resolve_reference_key(ref);
        if (ref.is_super) {
            if (ref.base.is_nullish()) check_reference_base(ref);
            if (!js_set_with_receiver(ref.base.property_cell(), ref.name, value, ref.this_value) &&
                env->is_strict()) {
                // `super.x = v` refuses in the same three ways an ordinary
                // write does, and names the object the way V8 does: the
                // *holder* of a read-only property ("#<A>" for a getter on
                // A.prototype) and the receiver for anything else. The start
                // of the walk is the holder's prototype — `ref.base` is the
                // home object's prototype already.
                js_throw_type_error(ref.this_value.is_object_like()
                                        ? ref.this_value.set_refusal_text(ref.name, ref.name)
                                        : ref.base.set_refusal_text(ref.name, ref.name));
            }
            return;
        }
        JsValue target = ref.base;
        // ECMA-262 §9.1.1.2.5 SetMutableBinding(N, V, S): if the property was
        // deleted from the `with` binding object between ResolveBinding and
        // PutValue, strict mode throws ReferenceError instead of recreating it.
        if (ref.is_with && env->is_strict() && target.object_val && !target.object_val->exotic &&
            !target.has_property(ref.name)) {
            js_throw_error(JsErrorKind::ReferenceError, ref.name + " is not defined");
        }
        // A write to a property this object does not take (a getter-only
        // index of a collection, say) is refused; strict mode throws, as
        // [[Set]]'s false requires.
        if (!target.set_property(ref.name, value) && env->is_strict()) {
            // Why, not just that: a getter with no setter, a read-only
            // property, and a non-extensible object say three different
            // things to a page's error log, and a strict assignment used to
            // say none of them (finding 1073). A write to `undefined.x` has
            // no chain to read and V8 still words it as #<Object>.
            js_throw_type_error(target.set_refusal_text(ref.name, ref.name));
        }
        return;
    }
    if (ref.resolved_env) {
        JsEnvironment::Binding* b = nullptr;
        if (ref.has_slot) {
            b = ref.resolved_env->frame_slot_hint(ref.slot_owner, ref.slot);
            if (!b) ref.has_slot = false;
        }
        if (!b) b = ref.resolved_env->find_own(ref.name);
        if (b) {
            if (!b->is_initialized) throw_tdz_error(ref.name);
            if (b->is_const) js_throw_type_error("Assignment to constant variable.");
            if (b->is_readonly) {
                if (env->is_strict()) {
                    js_throw_type_error("Cannot assign to read only property '" + ref.name + "' of object '#<Object>'");
                }
                return;
            }
            b->value = value;
            return;
        }
        if (env->is_strict()) {
            js_throw_error(JsErrorKind::ReferenceError, ref.name + " is not defined");
        }
        m_global_env->define_script_global(ref.name, value);
        return;
    }
    if (ref.resolved_global) {
        if (JsObject* global = m_global_object.object_val) {
            if (auto property = global->properties.find(ref.name); property != global->properties.end()) {
                if (!global->frozen && !(property->flags & PropertyMap::Accessor) &&
                    (property->flags & PropertyMap::Writable)) {
                    property->second = value;
                    return;
                }
                JsValue target = m_global_object;
                if (!target.set_property(ref.name, value) && env->is_strict()) {
                    js_throw_type_error(target.set_refusal_text(ref.name, ref.name));
                }
                return;
            }
        }
        if (env->is_strict()) {
            js_throw_error(JsErrorKind::ReferenceError, ref.name + " is not defined");
        }
        m_global_env->define_script_global(ref.name, value);
        return;
    }
    if (ref.is_unresolvable) {
        if (env->is_strict()) {
            js_throw_error(JsErrorKind::ReferenceError, ref.name + " is not defined");
        }
        if (JsObject* global = m_global_object.object_val) {
            if (global->properties.find(ref.name) != global->properties.end()) {
                JsValue target = m_global_object;
                target.set_property(ref.name, value);
                return;
            }
        }
        if (auto* b = m_global_env->find_own(ref.name)) {
            if (!b->is_const && !b->is_readonly) b->value = value;
            return;
        }
        m_global_env->define_script_global(ref.name, value);
        return;
    }
    assign_identifier(ref.name, value, env);
}

void JsInterpreter::bind_pattern(const Pattern& pattern, const JsValue& value, const EnvPtr& env, BindMode mode) {
    js_check_stack();       // patterns nest: [[[[x]]]] = v
    switch (pattern.kind) {
        case Pattern::Kind::Identifier:
            switch (mode) {
                case BindMode::Let:
                    env->initialize_lexical(pattern.name, value, false);
                    return;
                case BindMode::Const:
                    env->initialize_lexical(pattern.name, value, true);
                    return;
                case BindMode::Var: {
                    // Inside a `with` scope, `var x = v` / `var [x] = ...`
                    // resolves through the `with` object environment record
                    // before falling back to the hoisted variable binding.
                    if (env->has_with_ancestor()) {
                        Reference ref = resolve_identifier_reference(pattern.name, env);
                        if (ref.is_with) {
                            write_reference(ref, value, env);
                            return;
                        }
                    }
                    // The binding was hoisted to the function scope on entry,
                    // or lives as a property on the global object.
                    if (auto* binding = env->lookup(pattern.name)) {
                        if (binding->is_readonly) return;      // `var undefined = 1` at the top level
                        binding->value = value;
                        binding->is_const = false;
                    } else if (JsObject* global = m_global_object.object_val) {
                        if (global->properties.find(pattern.name) != global->properties.end()) {
                            JsValue target = m_global_object;
                            if (!target.set_property(pattern.name, value) && env->is_strict()) {
                                js_throw_type_error("Cannot assign to read only property '" + pattern.name + "'");
                            }
                        } else {
                            m_global_object.define_property(pattern.name, value,
                                                            PropertyMap::Writable | PropertyMap::Enumerable);
                        }
                    } else {
                        m_global_env->define(pattern.name, value);
                    }
                    return;
                }
                case BindMode::Assign:
                    assign_identifier(pattern.name, value, env);
                    return;
            }
            return;

        case Pattern::Kind::Target: {
            Reference ref = resolve_reference(pattern.target.get(), env);
            write_reference(ref, value, env);
            return;
        }

        case Pattern::Kind::Array: {
            if (value.is_nullish()) {
                js_throw_type_error(js_describe_thrown(value) + " is not iterable");
            }
            IterationCursor cursor(value);
            // Every way out of this loop other than `cursor.close()` at the
            // end — a throwing default, a target that throws, a `return` that
            // cannot be reached — must still tell the iterator it will not be
            // drained (7.4.11, an abrupt completion), and must let the
            // original throw through even when that close throws too.
            try {
                for (const auto& element : pattern.elements) {
                    if (element.rest) {
                        // AssignmentRestEvaluation resolves a simple target
                        // before draining the iterator. Nested array/object
                        // patterns instead receive the collected rest array
                        // and evaluate their own targets while binding it.
                        Reference target_ref;
                        const bool has_target_ref = mode == BindMode::Assign && element.target &&
                                                    (element.target->kind == Pattern::Kind::Target ||
                                                     element.target->kind == Pattern::Kind::Identifier);
                        if (has_target_ref) {
                            if (element.target->kind == Pattern::Kind::Target) {
                                target_ref = resolve_reference(element.target->target.get(), env,
                                                               /*throw_on_nullish=*/false);
                            } else {
                                target_ref = resolve_identifier_reference(element.target->name, env);
                            }
                        }
                        std::vector<JsValue> rest;
                        while (true) {
                            JsValue item = cursor.pull();
                            if (cursor.done()) break;
                            rest.push_back(std::move(item));
                        }
                        JsValue rest_value = JsValue::make_array(rest);
                        if (has_target_ref) {
                            check_reference_base(target_ref);
                            write_reference(target_ref, rest_value, env);
                        } else {
                            bind_pattern(*element.target, rest_value, env, mode);
                        }
                        break;
                    }
                    // An assignment target is evaluated before IteratorStep:
                    // `[object[yield]] = iterable` can suspend or throw
                    // while resolving the reference, and IteratorClose must
                    // see that completion before `next` is called. Defer the
                    // nullish-base check until the value (and any default) is
                    // ready, just as plain `=` does.
                    Reference target_ref;
                    const bool has_target_ref = mode == BindMode::Assign && element.target &&
                                                (element.target->kind == Pattern::Kind::Target ||
                                                 element.target->kind == Pattern::Kind::Identifier);
                    if (has_target_ref) {
                        if (element.target->kind == Pattern::Kind::Target) {
                            target_ref = resolve_reference(element.target->target.get(), env,
                                                           /*throw_on_nullish=*/false);
                        } else {
                            target_ref = resolve_identifier_reference(element.target->name, env);
                        }
                    }
                    JsValue item = cursor.pull(/*for_of=*/false, /*elision=*/!element.target);
                    if (!element.target) continue;       // hole: `[a, , b]`
                    if (item.is_undefined() && element.default_value) {
                        item = element.target->kind == Pattern::Kind::Identifier
                            ? evaluate_named(element.default_value.get(), env, element.target->name)
                            : evaluate(element.default_value.get(), env);
                    }
                    if (has_target_ref) {
                        check_reference_base(target_ref);
                        write_reference(target_ref, item, env);
                    } else {
                        bind_pattern(*element.target, item, env, mode);
                    }
                }
            } catch (const GeneratorReturnException&) {
                // IteratorClose observes the original completion. A throwing
                // `return` method, or a non-object result, replaces a Return
                // completion (unlike a Throw completion, which wins over the
                // close's result). `close_quietly()` is only correct for an
                // existing throw, so let this close report its own failure.
                if (!cursor.next_threw()) cursor.close();
                throw;
            } catch (const GeneratorAbortException& abort) {
                if (abort.run_finalizers && !cursor.next_threw()) cursor.close_quietly();
                throw;
            } catch (...) {
                if (!cursor.next_threw()) cursor.close_quietly();
                throw;
            }
            cursor.close();
            return;
        }

        case Pattern::Kind::Object: {
            if (value.is_nullish()) {
                js_throw_type_error("Cannot destructure '" + js_describe_thrown(value) +
                                    "' as it is " + (value.type == JsType::Null ? "null" : "undefined") + ".");
            }
            std::vector<std::string> used;
            for (const auto& element : pattern.elements) {
                if (element.rest) {
                    Reference target_ref;
                    const bool has_target_ref = mode == BindMode::Assign && element.target &&
                                                (element.target->kind == Pattern::Kind::Target ||
                                                 element.target->kind == Pattern::Kind::Identifier);
                    if (has_target_ref) {
                        if (element.target->kind == Pattern::Kind::Target) {
                            target_ref = resolve_reference(element.target->target.get(), env,
                                                           /*throw_on_nullish=*/false);
                        } else {
                            target_ref = resolve_identifier_reference(element.target->name, env);
                        }
                    }
                    // ECMA-262 §7.3.24 CopyDataProperties: everything own and
                    // enumerable (string and symbol keys) not already picked out.
                    JsValue rest = JsValue::make_object();
                    copy_data_properties(rest, value, &used);
                    if (has_target_ref) {
                        check_reference_base(target_ref);
                        write_reference(target_ref, rest, env);
                    } else {
                        bind_pattern(*element.target, rest, env, mode);
                    }
                    continue;
                }
                std::string key = element.computed_key
                    ? js_to_property_key(evaluate(element.computed_key.get(), env))
                    : element.key;
                used.push_back(key);
                // ECMA-262 §13.15.5.3 KeyedDestructuringAssignmentEvaluation:
                // a simple target (not a nested object/array pattern) resolves
                // its reference before GetV(value, key), deferring nullish
                // checks and computed ToPropertyKey until PutValue.
                Reference target_ref;
                const bool has_target_ref = mode == BindMode::Assign && element.target &&
                                            (element.target->kind == Pattern::Kind::Target ||
                                             element.target->kind == Pattern::Kind::Identifier);
                if (has_target_ref) {
                    if (element.target->kind == Pattern::Kind::Target) {
                        target_ref = resolve_reference(element.target->target.get(), env,
                                                       /*throw_on_nullish=*/false);
                    } else {
                        target_ref = resolve_identifier_reference(element.target->name, env);
                    }
                }
                JsValue item = value.get_property(key);
                if (item.is_undefined() && element.default_value) {
                    item = element.target->kind == Pattern::Kind::Identifier
                        ? evaluate_named(element.default_value.get(), env, element.target->name)
                        : evaluate(element.default_value.get(), env);
                }
                if (has_target_ref) {
                    check_reference_base(target_ref);
                    write_reference(target_ref, item, env);
                } else {
                    bind_pattern(*element.target, item, env, mode);
                }
            }
            return;
        }
    }
}

// ---------------------------------------------------------------------------
// Statements
// ---------------------------------------------------------------------------

namespace {
// A `switch` clause is a StatementList whose completion is settled by the
// clause, then by the switch (§14.12.11), not by §13.2.2's UpdateEmpty(result,
// sl): a clause starts from the clause before it but nothing after a statement
// in it may reinstate the switch's earlier slot. `exec_list` is one statement
// short of that, which is why the clause has its own loop.
// Statement forms that pass UpdateEmpty(C, undefined) to the slot themselves
// (§14.6 if, 14.7 loops, 14.11 with, 14.12 switch, 14.15 try). A block, a
// label and an `;` do not: they carry forward what they were given.
bool stmt_owns_completion(const Stmt* stmt) {
    if (!stmt) return false;
    switch (stmt->kind) {
        case NodeKind::If:
        case NodeKind::While:
        case NodeKind::DoWhile:
        case NodeKind::For:
        case NodeKind::ForEach:
        case NodeKind::With:
        case NodeKind::Switch:
        case NodeKind::Try:
            return true;
        default:
            return false;
    }
}
} // namespace

JsInterpreter::Flow JsInterpreter::exec_list(const std::vector<std::unique_ptr<Stmt>>& list,
                                             const EnvPtr& env, Frame& frame) {
    return exec_list_impl(list, env, frame, /*is_clause=*/false);
}

JsInterpreter::Flow JsInterpreter::exec_list_tracked(const std::vector<std::unique_ptr<Stmt>>& list,
                                                     const EnvPtr& env, Frame& frame, bool is_clause) {
    for (const auto& stmt : list) {
        // ECMA-262 §13.2.2: each statement's completion is UpdateEmpty(result,
        // sl), where sl is what the statements before it left. An empty
        // completion therefore takes the earlier value — `1; { }` is 1 — and
        // so does an abrupt one that carries nothing: a `break` after a value
        // carries that value out (`label: { 2; break label }` is 2). A
        // statement that answers `undefined` of its own has already written
        // `undefined` and is not empty, which is what separates the two.
        const bool before_empty = frame.completion_empty;
        const JsValue before_value = frame.completion;
        Flow flow = exec(stmt.get(), env, frame);
        // A construct with an UpdateEmpty of its own settles the slot itself —
        // `1; switch (5) { case 1: 2 }` is `undefined`, not 1 — so its answer
        // stands even when it is empty. It also stops the list from restoring
        // an older value over it: `label: { 2; switch (1) { } }` is `undefined`
        // because the switch wrote `undefined` and a `break` here would carry
        // that out, not the 2 the block left.
        const bool owns_slot = stmt_owns_completion(stmt.get());
        if (!is_clause && frame.completion_empty && !owns_slot) {
            frame.completion_empty = before_empty;
            frame.completion = before_value;
        }
        if (flow != Flow::Normal) return flow;
    }
    return Flow::Normal;
}

JsInterpreter::Flow JsInterpreter::exec_list_impl(const std::vector<std::unique_ptr<Stmt>>& list,
                                                  const EnvPtr& env, Frame& frame, bool is_clause) {
    if (frame.track_completion) return exec_list_tracked(list, env, frame, is_clause);
    // Function bodies do not track statement completion values: keeping the
    // 88-byte `before_value` local in `exec_list_tracked` avoids reserving and
    // copying a `JsValue` on every statement of every function call.
    for (const auto& stmt : list) {
        Flow flow = exec(stmt.get(), env, frame);
        if (flow != Flow::Normal) return flow;
    }
    return Flow::Normal;
}

JsInterpreter::Flow JsInterpreter::exec_block(const BlockStmt* block, const EnvPtr& env, Frame& frame) {
    // A block only needs a scope of its own when it declares something.
    if (!block->has_lexical) return exec_list(block->statements, env, frame);
    auto scope = std::make_shared<JsEnvironment>(env);
    EnvScope env_scope(scope);
    declare_lexicals(block->lexical_decls, scope);
    hoist_functions(block->functions, scope);
    return exec_list(block->statements, scope, frame);
}

void JsInterpreter::exec_var_decl_with(const std::string& name, const Pattern& target,
                                       const Expr* init, const EnvPtr& env) {
    // ECMA-262 §14.3.2.1: ResolveBinding(bindingId) runs before the initializer.
    Reference lhs = resolve_identifier_reference(name, env);
    JsValue value = evaluate_named(init, env, name);
    if (lhs.is_with) {
        write_reference(lhs, value, env);
    } else {
        bind_pattern(target, value, env, BindMode::Var);
    }
}

void JsInterpreter::exec_var_decl(const VarDeclStmt* stmt, const EnvPtr& env) {
    const BindMode mode = stmt->kind == JsDeclKind::Var
        ? BindMode::Var
        : (stmt->kind == JsDeclKind::Const ? BindMode::Const : BindMode::Let);
    for (const auto& decl : stmt->decls) {
        if (mode == BindMode::Var && !decl.init) continue; // `var x;` was hoisted and has no effect here
        const bool is_name = decl.target->kind == Pattern::Kind::Identifier;
        if (mode == BindMode::Var && is_name && env->has_with_ancestor()) {
            exec_var_decl_with(decl.target->name, *decl.target, decl.init.get(), env);
            continue;
        }
        JsValue value;
        if (decl.init) {
            value = is_name ? evaluate_named(decl.init.get(), env, decl.target->name)
                            : evaluate(decl.init.get(), env);
        }
        bind_pattern(*decl.target, value, env, mode);
    }
}

void JsInterpreter::gc_stress_point() {
    Heap& heap = Heap::default_heap();
    if (!heap.take_gc_stress_request()) return;
    // The collector finds its own roots, so nothing needs naming here; what
    // the stress mode adds is that the moment is chosen by an allocation count
    // rather than by the script.
    heap.collect_garbage();
}

// ECMA-262 gives several statement forms an UpdateEmpty(C, undefined) of their
// own — a loop that did not run (§14.7.4), an `if` arm (§14.6), a `try`
// (§14.15.3), a case block (§14.12.11) — so those answer `undefined` where a
// block or a label would keep the earlier value: `1; { }` and `1; label: {}`
// are 1, `1; if (true) { }` and `1; try { } finally { }` are `undefined`.
// `wrote_a_value` is false when the construct's own statements settled
// nothing, which is the only case the standard folds to `undefined`; a body
// that ended in `2` keeps that 2 even if the slot started empty.
void JsInterpreter::settle_construct_completion(Frame& frame, bool wrote_a_value) {
    if (!frame.track_completion) return;
    if (wrote_a_value) {
        frame.completion_empty = false;
        return;
    }
    frame.completion_empty = false;
    frame.completion = JsValue::make_undefined();
}

JsInterpreter::Flow JsInterpreter::exec_expr_stmt(const ExprStmt* stmt, const EnvPtr& env, Frame& frame) {
    if (frame.track_completion) {
        eval_into(stmt->expression.get(), env, frame.completion);
        frame.completion_empty = false;
    } else {
        JsValue value;
        eval_into(stmt->expression.get(), env, value);
    }
    return Flow::Normal;
}

JsInterpreter::Flow JsInterpreter::exec_if_tracked(const IfStmt* if_stmt, const EnvPtr& env, Frame& frame) {
    // ECMA-262 §14.6.2: the arm's Completion, then UpdateEmpty(C, undefined).
    frame.completion_empty = true;
    if (eval_truthy(if_stmt->condition.get(), env)) {
        Flow flow = exec(if_stmt->then_branch.get(), env, frame);
        if (flow == Flow::Normal) settle_construct_completion(frame, !frame.completion_empty);
        return flow;
    }
    if (if_stmt->else_branch) {
        Flow flow = exec(if_stmt->else_branch.get(), env, frame);
        if (flow == Flow::Normal) settle_construct_completion(frame, !frame.completion_empty);
        return flow;
    }
    settle_construct_completion(frame, false);
    return Flow::Normal;
}

JsInterpreter::Flow JsInterpreter::exec_return_stmt(const ReturnStmt* ret, const EnvPtr& env, Frame& frame) {
    // §10.2.3: a return whose expression is a call in one of the trampoline's
    // shapes is a proper tail call — the running frame is reused, so the call
    // is recorded for the body loop to rebind instead of recursing here. The
    // recognition is shallow on purpose: a `return eval(...)` inside a `with`,
    // an optional chain, or anything else the fast paths do not answer takes
    // the ordinary path below, which is today's recursion and is correct.
    // (A try/finally arm never takes this: its finalizer has to run between
    // the call's completion and the return's, which the trampoline's unwinding
    // would skip — exec_try clears frame.tail_allowed before running an arm
    // whose completion a finally will settle.)
    if (frame.tail_allowed && ret->value && tail_call_shape(ret->value.get())) {
        // noinline: this branch's locals must not enlarge this frame — every
        // ordinary return in the engine pays for the frame its caller sees.
        return exec_tail_return_stmt(ret, env, frame);
    }
    if (ret->value) {
        eval_into(ret->value.get(), env, frame.return_value);
        if (frame.is_async_generator_body) [[unlikely]] await_return_value(frame);
    } else {
        frame.return_value = undefined_value();
    }
    frame.returned = true;
    return Flow::Return;
}

JsInterpreter::Flow JsInterpreter::exec_tail_return_stmt(const ReturnStmt* ret, const EnvPtr& env, Frame& frame) {
    // The callee, its receiver and its arguments are evaluated into locals —
    // never into the pending-sync-call slot — because evaluating them can run
    // a nested call (`return target(...args.map(f))`), and a nested call
    // stages itself into the same slot the fast paths publish through; a
    // staged-but-unread tail call would be overwritten mid-flight. The slot
    // is written once, by prepare_sync_call below, after everything is
    // evaluated, and the body loop reads it before anything else runs.
    const Expr* value = ret->value.get();
    const Expr* callee_expr = value->kind == NodeKind::Call
        ? static_cast<const CallExpr*>(value)->callee.get()
        : static_cast<const TaggedTemplateExpr*>(value)->tag.get();
    JsValue fn;
    JsValue this_val;
    // The receiver mirrors the fast paths: a member call passes its base
    // (sloppy-mode boxing happens in the callee's own binding), everything
    // else passes `undefined`.
    if (classify_tail_callee(callee_expr) == TailCallee::Member) {
        const auto* member = static_cast<const MemberExpr*>(callee_expr);
        eval_into(member->object.get(), env, this_val);
        if (m_chain_short_circuit) {
            frame.return_value = undefined_value();
            frame.returned = true;
            return Flow::Return;
        }
        fn = member->private_name
            ? read_private_member(this_val, member->property, env)
            : get_member(this_val, member->property);
    } else {
        eval_into(callee_expr, env, fn);
        this_val = undefined_value();
    }
    struct ArgsGuard {
        JsInterpreter& interp;
        std::vector<JsValue> values;
        ~ArgsGuard() { interp.release_args(values); }
    } args_guard{*this, {}};
    if (value->kind == NodeKind::Call) {
        const auto* call = static_cast<const CallExpr*>(value);
        if (!call->args.empty()) {
            args_guard.values = acquire_args(call->args.size());
            eval_arguments_into(call->args, env, args_guard.values);
        }
    } else {
        const auto* tt = static_cast<const TaggedTemplateExpr*>(value);
        // §13.2.8 over the tag: the template object first, the
        // substitutions after — the arguments the tag call would pass.
        std::vector<JsValue> cooked;
        std::vector<JsValue> raw;
        for (size_t i = 0; i < tt->cooked.size(); ++i) {
            if (i < tt->cooked_invalid.size() && tt->cooked_invalid[i]) {
                cooked.push_back(JsValue::make_undefined());
            } else {
                cooked.push_back(JsValue::make_string(tt->cooked[i]));
            }
        }
        for (const auto& s : tt->raw) raw.push_back(JsValue::make_string(s));
        args_guard.values.push_back(js_template_object_for(tt->source.get(), tt->site_start,
                                                           cooked, raw, tt->source));
        for (const auto& e : tt->expressions) args_guard.values.push_back(evaluate(e.get(), env));
    }
    // §13.3.x: the call's arguments are evaluated before a non-callable
    // callee is refused — the same order the fast paths answer with.
    if (!fn.is_function()) {
        std::string described = js_describe_thrown(fn);
        throw_not_a_function(&described);
    }
    const auto* fd = fn.function_data();
    const bool trampolines = fd && fd->node && fd->native_fn && !fd->is_async &&
                             !fd->is_generator && owns_env(fd->closure.get());
    if (trampolines) {
        // The call the body loop will rebind. Nothing runs between this
        // publish and the loop's read: only Flow::TailCall propagates out of
        // this statement, and no frame on the way runs code for it (a
        // for-in/of body is not in tail position, §14.6.2 — exec_for_each
        // disarms the flag — so an IteratorClose cannot land in between).
        prepare_sync_call(fd->node, fd->closure, fn, this_val, args_guard.values);
        return Flow::TailCall;
    }
    // A native callee, an async, a generator, or a closure this heap did
    // not make: run it the ordinary way, here, as the return's value.
    frame.return_value = fn.call_with_this(this_val, args_guard.values);
    frame.returned = true;
    if (frame.is_async_generator_body) [[unlikely]] await_return_value(frame);
    return Flow::Return;
}

JsInterpreter::Flow JsInterpreter::exec_throw_stmt(const ThrowStmt* stmt, const EnvPtr& env) {
    js_throw(evaluate(stmt->argument.get(), env));
}

JsInterpreter::Flow JsInterpreter::exec_labeled_entry(const Stmt* stmt, const EnvPtr& env, Frame& frame) {
    std::vector<const std::string*> labels;
    return exec_labeled(stmt, env, frame, labels);
}

JsInterpreter::Flow JsInterpreter::exec_class_decl(const ClassDeclStmt* decl, const EnvPtr& env) {
    env->initialize_lexical(decl->cls->name, define_class(decl->cls, env), false);
    return Flow::Normal;
}

JsInterpreter::Flow JsInterpreter::exec(const Stmt* stmt, const EnvPtr& env, Frame& frame) {
    // Statements nest too (`if (a) if (b) ...`, an `else if` ladder, blocks in
    // blocks), with no expression in between for evaluate()'s guard to catch.
    for (;;) {
        js_check_stack();
        gc_stress_point();
        switch (stmt->kind) {
            case NodeKind::ExprStmt:
                return exec_expr_stmt(static_cast<const ExprStmt*>(stmt), env, frame);
            case NodeKind::VarDecl:
                exec_var_decl(static_cast<const VarDeclStmt*>(stmt), env);
                // `var x = 2` binds 2 and its statement answers `undefined` —
                // `1; var x = 2` is `undefined` (§14.3.2), not the 1 before it.
                if (frame.track_completion) frame.completion_empty = true;
                return Flow::Normal;
            case NodeKind::Block: {
                auto* block = static_cast<const BlockStmt*>(stmt);
                if (!block->has_lexical && block->statements.size() == 1 && !frame.track_completion) {
                    stmt = block->statements[0].get();
                    continue;
                }
                return exec_block(block, env, frame);
            }
            case NodeKind::If: {
                auto* if_stmt = static_cast<const IfStmt*>(stmt);
                if (frame.track_completion) return exec_if_tracked(if_stmt, env, frame);
                stmt = eval_truthy(if_stmt->condition.get(), env) ? if_stmt->then_branch.get()
                                                                  : if_stmt->else_branch.get();
                if (!stmt) return Flow::Normal;
                continue;
            }
            case NodeKind::While:
                return exec_while(static_cast<const WhileStmt*>(stmt), env, frame, kNoLabels);
            case NodeKind::DoWhile:
                return exec_do_while(static_cast<const DoWhileStmt*>(stmt), env, frame, kNoLabels);
            case NodeKind::For:
                return exec_for(static_cast<const ForStmt*>(stmt), env, frame, kNoLabels);
            case NodeKind::ForEach:
                return exec_for_each(static_cast<const ForEachStmt*>(stmt), env, frame, kNoLabels);
            case NodeKind::Return:
                return exec_return_stmt(static_cast<const ReturnStmt*>(stmt), env, frame);
            case NodeKind::Break: {
                auto* brk = static_cast<const BreakStmt*>(stmt);
                frame.label = brk->label.empty() ? nullptr : &brk->label;
                return Flow::Break;
            }
            case NodeKind::Continue: {
                auto* cont = static_cast<const ContinueStmt*>(stmt);
                frame.label = cont->label.empty() ? nullptr : &cont->label;
                return Flow::Continue;
            }
            case NodeKind::Throw:
                return exec_throw_stmt(static_cast<const ThrowStmt*>(stmt), env);
            case NodeKind::Try:
                return exec_try(static_cast<const TryStmt*>(stmt), env, frame);
            case NodeKind::Switch:
                return exec_switch(static_cast<const SwitchStmt*>(stmt), env, frame);
            case NodeKind::With:
                return exec_with(static_cast<const WithStmt*>(stmt), env, frame);
            case NodeKind::Labeled:
                return exec_labeled_entry(stmt, env, frame);
            case NodeKind::ClassDecl:
                return exec_class_decl(static_cast<const ClassDeclStmt*>(stmt), env);
            case NodeKind::FunctionDecl: {
                auto* decl = static_cast<const FunctionDeclStmt*>(stmt);
                if (decl->annex_b_hoist) exec_annex_b_function_decl(decl, env, frame);
                return Flow::Normal;
            }
            case NodeKind::Empty:
            default:
                return Flow::Normal;
        }
    }
}

JsInterpreter::Flow JsInterpreter::exec_with(const WithStmt* stmt, const EnvPtr& env, Frame& frame) {
    // A WithStatement answers from its own start (§14.11.2).
    if (frame.track_completion) frame.completion_empty = true;
    // ECMA-262 §14.11.2: ToObject(GetValue(expr)) throws TypeError on null/undefined.
    JsValue obj = js_to_object(evaluate(stmt->object.get(), env));
    auto with_env = JsEnvironment::make_with_scope(env, std::move(obj));
    EnvScope env_scope(with_env);
    // The wrapper never answers for the body: `with ({}) { 2 }` is 2 and
    // `with ({}) { }` is `undefined` — a WithStatement has its own
    // UpdateEmpty(C, undefined) (§14.11.2), unlike a bare block.
    Flow flow = exec(stmt->body.get(), with_env, frame);
    if (flow == Flow::Normal) settle_construct_completion(frame, !frame.completion_empty);
    return flow;
}

JsInterpreter::Flow JsInterpreter::exec_labeled(const Stmt* stmt, const EnvPtr& env, Frame& frame,
                                                std::vector<const std::string*>& labels) {
    auto* labeled = static_cast<const LabeledStmt*>(stmt);
    labels.push_back(&labeled->label);
    const Stmt* body = labeled->body.get();

    // A loop owns its labels so that `continue label` reaches it.
    switch (body->kind) {
        case NodeKind::Labeled:
            return exec_labeled(body, env, frame, labels);
        case NodeKind::While:
            return exec_while(static_cast<const WhileStmt*>(body), env, frame, labels);
        case NodeKind::DoWhile:
            return exec_do_while(static_cast<const DoWhileStmt*>(body), env, frame, labels);
        case NodeKind::For:
            return exec_for(static_cast<const ForStmt*>(body), env, frame, labels);
        case NodeKind::ForEach:
            return exec_for_each(static_cast<const ForEachStmt*>(body), env, frame, labels);
        default:
            break;
    }

    // Any other statement: only `break label` can target it. 14.13.3's
    // UpdateEmpty(C, undefined) settles what the body left, and the body does
    // not inherit from the statement before the label: `1; label: {}` is 1,
    // `1; label: 2` is 2, and `1; label: if (true) break label` is
    // `undefined`. A block body inherits the (empty) slot and so writes
    // nothing itself, which is why `label: { 2; break label }` keeps the 2 its
    // block left and `label: { 2; if (true) break label }` does not.
    if (frame.track_completion) frame.completion_empty = true;
    const bool had_value = false;
    Flow flow = exec(body, env, frame);
    const bool wrote_value = !frame.completion_empty;
    if (flow == Flow::Break && frame.label) {
        for (const auto* own : labels) {
            if (*own == *frame.label) {
                frame.label = nullptr;
                // The statement the break left was interrupted, not completed,
                // and its value is not the label's (§14.13.3): `label: { 2;
                // break label }` is 2 because the block left the 2 in the slot
                // and nothing after it replaced that. A statement that answers
                // `undefined` of its own — `label: { 2; if (true) break label }`,
                // `label: { 2; try { } finally { } }` — leaves `undefined`,
                // because its completion was settled before the break ran.
                if (!wrote_value) settle_construct_completion(frame, false);
                (void)had_value;
                return Flow::Normal;
            }
        }
    }
    return flow;
}

namespace {
LoopAction loop_action(JsInterpreter*, int flow_value, const std::string*& label,
                       const std::vector<const std::string*>& labels) {
    // flow_value: 0 Normal, 1 Break, 2 Continue, 3 Return
    switch (flow_value) {
        case 0: return LoopAction::Next;
        case 1:
            if (label_matches(label, labels)) { label = nullptr; return LoopAction::Exit; }
            return LoopAction::Propagate;
        case 2:
            if (label_matches(label, labels)) { label = nullptr; return LoopAction::Next; }
            return LoopAction::Propagate;
        default:
            return LoopAction::Propagate;
    }
}
}

JsInterpreter::Flow JsInterpreter::exec_while(const WhileStmt* stmt, const EnvPtr& env, Frame& frame,
                                              const std::vector<const std::string*>& labels) {
    // A loop answers for its body from its own start (§14.7.4).
    if (frame.track_completion) frame.completion_empty = true;
    while (evaluate(stmt->condition.get(), env).is_truthy()) {
        Flow flow = exec(stmt->body.get(), env, frame);
        LoopAction action = loop_action(this, static_cast<int>(flow), frame.label, labels);
        if (action == LoopAction::Exit) break;
        if (action == LoopAction::Propagate) return flow;
    }
    // 14.7.4: a loop that wrote no value of its own answers `undefined` —
    // `1; while (false) { }` and `1; do { } while (false)` — and one whose
    // body ended in an expression keeps it: `1; do 2; while (false)` is 2.
    if (frame.track_completion && frame.completion_empty) {
        frame.completion = JsValue::make_undefined();
    }
    if (frame.track_completion) frame.completion_empty = false;
    return Flow::Normal;
}

JsInterpreter::Flow JsInterpreter::exec_do_while(const DoWhileStmt* stmt, const EnvPtr& env, Frame& frame,
                                                 const std::vector<const std::string*>& labels) {
    // A loop answers for its body from its own start (§14.7.4).
    if (frame.track_completion) frame.completion_empty = true;
    do {
        Flow flow = exec(stmt->body.get(), env, frame);
        LoopAction action = loop_action(this, static_cast<int>(flow), frame.label, labels);
        if (action == LoopAction::Exit) break;
        if (action == LoopAction::Propagate) return flow;
    } while (evaluate(stmt->condition.get(), env).is_truthy());
    // 14.7.4: a loop that wrote no value of its own answers `undefined` —
    // `1; while (false) { }` and `1; do { } while (false)` — and one whose
    // body ended in an expression keeps it: `1; do 2; while (false)` is 2.
    if (frame.track_completion && frame.completion_empty) {
        frame.completion = JsValue::make_undefined();
    }
    if (frame.track_completion) frame.completion_empty = false;
    return Flow::Normal;
}

JsInterpreter::Flow JsInterpreter::exec_for(const ForStmt* stmt, const EnvPtr& env, Frame& frame,
                                            const std::vector<const std::string*>& labels) {
    EnvPtr owned_loop_env = stmt->has_lexical_init ? std::make_shared<JsEnvironment>(env) : nullptr;
    const EnvPtr& loop_env = owned_loop_env ? owned_loop_env : env;
    EnvScope loop_scope(owned_loop_env);
    if (stmt->has_lexical_init && stmt->init && stmt->init->kind == NodeKind::VarDecl) {
        auto* var_decl = static_cast<const VarDeclStmt*>(stmt->init.get());
        const bool is_const = var_decl->kind == JsDeclKind::Const;
        std::vector<std::string> names;
        for (const auto& d : var_decl->decls) {
            if (d.target) d.target->collect_names(names);
        }
        for (const auto& name : names) loop_env->declare_lexical(name, is_const);
    }
    if (stmt->init) exec(stmt->init.get(), loop_env, frame);

    // A loop answers for its body from its own start (§14.7.4): the clear
    // comes after the initializer, which is a statement the loop ran, not
    // the loop's own completion. Left before the initializer (Phase 1706),
    // an expression initializer's value seeded the completion and survived
    // whenever the body wrote no value of its own —
    // `eval("for(false;false;false);")` answered `false`.
    if (frame.track_completion) frame.completion_empty = true;

    // `for (let i ...)` gives every iteration its own `i`, which is what makes
    // closures created in the body see the value from their own iteration.
    const bool per_iteration = !stmt->per_iteration_names.empty();
    EnvPtr owned_iter_env = per_iteration ? copy_scope(loop_env, env) : nullptr;

    while (true) {
        {
            const EnvPtr& iter_env = owned_iter_env ? owned_iter_env : loop_env;
            EnvScope iter_scope(owned_iter_env);
            if (stmt->test && !evaluate(stmt->test.get(), iter_env).is_truthy()) break;
            Flow flow = exec(stmt->body.get(), iter_env, frame);
            LoopAction action = loop_action(this, static_cast<int>(flow), frame.label, labels);
            if (action == LoopAction::Exit) break;
            if (action == LoopAction::Propagate) return flow;
        }
        if (per_iteration) {
            EnvPtr next_env = copy_scope(owned_iter_env, env);
            EnvScope next_scope(next_env);
            if (stmt->update) evaluate(stmt->update.get(), next_env);
            owned_iter_env = std::move(next_env);
        } else if (stmt->update) {
            evaluate(stmt->update.get(), loop_env);
        }
    }
    // 14.7.4: a loop that wrote no value of its own answers `undefined` —
    // `1; while (false) { }` and `1; do { } while (false)` — and one whose
    // body ended in an expression keeps it: `1; do 2; while (false)` is 2.
    if (frame.track_completion && frame.completion_empty) {
        frame.completion = JsValue::make_undefined();
    }
    if (frame.track_completion) frame.completion_empty = false;
    return Flow::Normal;
}

JsInterpreter::Flow JsInterpreter::exec_for_each(const ForEachStmt* stmt, const EnvPtr& env, Frame& frame,
                                                 const std::vector<const std::string*>& labels) {
    // A loop answers for its body from its own start (§14.7.4).
    if (frame.track_completion) frame.completion_empty = true;
    JsValue subject;
    if (stmt->declares && stmt->decl_kind != JsDeclKind::Var) {
        auto head_env = std::make_shared<JsEnvironment>(env);
        EnvScope head_scope(head_env);
        const bool is_const = stmt->decl_kind == JsDeclKind::Const;
        std::vector<std::string> names;
        if (stmt->target) stmt->target->collect_names(names);
        for (const auto& name : names) head_env->declare_lexical(name, is_const);
        subject = evaluate(stmt->iterable.get(), head_env);
    } else {
        subject = evaluate(stmt->iterable.get(), env);
    }

    // Binds the loop variable for one iteration and returns a newly allocated
    // lexical scope if needed (or nullptr when the enclosing `env` is used).
    auto bind_iteration = [&](const JsValue& value) -> EnvPtr {
        if (!stmt->declares) {
            bind_pattern(*stmt->target, value, env, BindMode::Assign);
            return nullptr;
        }
        if (stmt->decl_kind == JsDeclKind::Var) {
            bind_pattern(*stmt->target, value, env, BindMode::Var);
            return nullptr;
        }
        auto iter_env = std::make_shared<JsEnvironment>(env);
        const bool is_const = stmt->decl_kind == JsDeclKind::Const;
        std::vector<std::string> names;
        if (stmt->target) stmt->target->collect_names(names);
        for (const auto& name : names) iter_env->declare_lexical(name, is_const);
        bind_pattern(*stmt->target, value, iter_env, is_const ? BindMode::Const : BindMode::Let);
        return iter_env;
    };

    Flow result = Flow::Normal;
    // Returns true to keep iterating.
    auto run_body = [&](const JsValue& value) -> bool {
        EnvPtr owned_iter = bind_iteration(value);
        const EnvPtr& iter_env = owned_iter ? owned_iter : env;
        EnvScope iter_scope(owned_iter);
        // §14.6.2: the body of a for-in/of is not in tail position — when the
        // body returns, the iterator's close runs between the call's
        // completion and the return's, so a call there keeps its ordinary
        // nesting. Restored so an enclosing body keeps trampolining.
        const bool body_tail = frame.tail_allowed;
        frame.tail_allowed = false;
        Flow flow = exec(stmt->body.get(), iter_env, frame);
        frame.tail_allowed = body_tail;
        LoopAction action = loop_action(this, static_cast<int>(flow), frame.label, labels);
        if (action == LoopAction::Next) return true;
        if (action == LoopAction::Propagate) result = flow;
        return false;
    };

    if (!stmt->is_of) {
        // for...in: enumerable string keys, own first, then inherited, each once.
        if (subject.is_nullish()) return Flow::Normal;
        std::vector<std::string> keys;
        std::unordered_set<std::string> seen;
        std::vector<std::string> cross_keys;
        const bool cross_origin = litebird::dom::cross_origin_own_keys(subject, true, cross_keys);
        if (cross_origin) {
            for (const auto& key : cross_keys) seen.insert(key);
            for (const auto& key : cross_keys) {
                // The cross-origin table names are not enumerable; only the
                // indices are seen for-in.
                if (!key.empty() && key.find_first_not_of("0123456789") == std::string::npos) keys.push_back(key);
            }
        } else {
            for (const auto& key : subject.own_keys(true)) {
                seen.insert(key);
            }
            for (auto& key : subject.own_keys(false)) keys.push_back(std::move(key));
        }
        int guard = 0;
        // A cross-origin WindowProxy or Location has no prototype (HTML
        // §7.2.3.1), so the chain contributes nothing.
        for (JsObject* proto = (cross_origin || subject.type == JsType::String) ? nullptr
                               : subject.prototype_object();
             proto && guard < kMaxPrototypeChain; proto = proto->prototype, ++guard) {
            JsValue holder = JsValue::make_object(proto);
            std::vector<std::string> all = holder.own_keys(true);
            for (auto& key : holder.own_keys(false)) {
                if (seen.count(key)) continue;
                keys.push_back(key);
            }
            for (auto& key : all) seen.insert(std::move(key));
        }
        for (const auto& key : keys) {
            // §7.4.9: the enumeration iterator asks HasProperty at each
            // step, so a key deleted before its turn — own, inherited or
            // an array index — is passed over, while a deleted-and-
            // re-added key is there again when asked (Phase 1757). The
            // ask is existence, not enumerability: a key made
            // non-enumerable mid-loop is still visited.
            if (!subject.has_property(key)) continue;
            if (!run_body(JsValue::make_string(key))) break;
        }
        return result;
    }

    if (stmt->is_await) {
        // for await: GetIterator(subject, ASYNC) (§7.4.1, §14.13.5) — the
        // @@asyncIterator when there is one, otherwise the sync iterator
        // wrapped by CreateAsyncFromSyncIterator, so each item is awaited
        // twice (the wrapper's continuation, then this loop's Await) and
        // closing goes through the wrapper's return. Awaiting the values
        // straight off js_iterate skipped the wrapper: one suspension and
        // one PromiseResolve constructor read fewer per item (Phase 1620).
        // The iterator and its `next` sit in a scope of the loop's own,
        // under names no script can write, because a scope is what a
        // collection sees of a frame, running or parked at an await.
        auto held = std::make_shared<JsEnvironment>(env);
        EnvScope held_scope(held);
        JsValue iterator;
        JsValue async_method =
            subject.is_nullish() ? JsValue::make_undefined() : subject.get_property(kAsyncIteratorKey);
        if (async_method.is_function()) {
            iterator = async_method.call_with_this(subject, {});
        } else if (!async_method.is_nullish()) {
            js_throw_type_error("Symbol.asyncIterator is not a function");
        } else {
            JsValue sync_method =
                subject.is_nullish() ? JsValue::make_undefined() : subject.get_property(kIteratorKey);
            if (!sync_method.is_function())
                js_throw_type_error(js_describe_thrown(subject) + " is not iterable");
            JsValue sync_iterator = sync_method.call_with_this(subject, {});
            if (!sync_iterator.is_object_like())
                js_throw_type_error("Result of the Symbol.iterator method is not an object");
            iterator = js_make_async_from_sync(sync_iterator);
        }
        held->define("%iterator%", iterator);
        if (!iterator.is_object_like()) js_throw_type_error("Result of the Symbol.asyncIterator method is not an object");
        JsValue next = iterator.get_property("next");
        held->define("%next%", next);
        const auto await_value = [this](const JsValue& value) { return eval_await(value); };
        while (true) {
            JsValue step = eval_await(js_call(next, iterator, {}));
            if (!step.is_object_like()) js_throw_type_error("Iterator result is not an object");
            if (step.get_property("done").is_truthy()) break;
            const JsValue value = step.get_property("value");
            bool keep_going = false;
            // Set when the body left by an exception. The iterator is closed
            // outside the handler: closing it waits, and a frame must not be
            // parked in the middle of a `catch`.
            std::exception_ptr leaving;
            try {
                keep_going = run_body(value);
            } catch (const GeneratorAbortException& abort) {
                if (!abort.run_finalizers) throw;       // the frame is being discarded: no script
                leaving = std::current_exception();
            } catch (...) {
                leaving = std::current_exception();
            }
            if (keep_going) continue;
            // AsyncIteratorClose (ECMA-262 §7.4.13). A throw wins over what
            // `return` does; a `return()` of the generator the loop is in does
            // not, and neither do `break` and `return`.
            bool is_throw = false;
            if (leaving) {
                is_throw = true;
                try {
                    std::rethrow_exception(leaving);
                } catch (const GeneratorReturnException&) {
                    is_throw = false;
                } catch (...) {
                }
            }
            close_async_iterator(iterator, JsValue::make_undefined(), is_throw, await_value);
            if (leaving) std::rethrow_exception(leaving);
            break;
        }
        return result;
    }

    js_iterate(subject, [&](const JsValue& value) {
        return run_body(stmt->is_await ? eval_await(value) : value);
    });
    return result;
}

JsInterpreter::Flow JsInterpreter::exec_try(const TryStmt* stmt, const EnvPtr& env, Frame& frame) {
    // §14.16's tail positions for a try: the statements of the guarded Block
    // are never in tail position — under a catch, the call has to happen
    // inside the arm's own protection (the trampoline would run it after the
    // try block's native scope is gone, and a throw from the tail callee
    // would escape the handler); under a finally, the finalizer runs between
    // the call's completion and the return's. The catch and finally arms
    // themselves are in tail position — the catch only when the completion it
    // settles is not re-settled by a finalizer, which is why a try that has
    // both keeps them ordinary too. Restored on the way out so an enclosing
    // body keeps trampolining.
    const bool arm_tail = frame.tail_allowed && !stmt->finalizer;
    frame.tail_allowed = false;
    struct TailRestore {
        JsInterpreter::Frame& frame;
        bool value;
        ~TailRestore() { frame.tail_allowed = value; }
    } tail_restore{frame, arm_tail};
    Flow flow = Flow::Normal;
    std::exception_ptr pending;
    // ECMA-262 §14.15.3 settles the completion of whichever arm ran with
    // UpdateEmpty(C, undefined): `1; try { } finally { }` and
    // `1; try { throw 2 } catch (e) { }` are `undefined`, and a finalizer whose
    // own statements complete normally does not keep its value —
    // `1; try { 2 } finally { 3 }` is 2. Each arm records what it left, and
    // the finalizer runs with the slot marked empty so its value cannot be
    // mistaken for the try's.
    struct ArmCompletion {
        bool empty{false};
        JsValue value;
    };
    // The value is captured too — `1; try { throw 2 } catch (e) { }` is
    // `undefined`, and it is the 1 the slot held that has to stay hidden.
    auto take_arm = [&frame]() {
        ArmCompletion arm;
        arm.empty = frame.completion_empty;
        arm.value = std::move(frame.completion);
        return arm;
    };
    auto put_arm = [&frame](const ArmCompletion& arm) {
        frame.completion_empty = arm.empty;
        frame.completion = arm.value;
    };
    ArmCompletion try_arm;
    ArmCompletion handler_arm;
    ArmCompletion finalizer_arm;
    // The catch arm's completion replaces the block's only when it runs: the
    // block may have completed normally, or been superseded by a throw that
    // `pending` now carries.
    bool handler_armed = false;

    auto run_handler = [&](const JsValue& thrown) {
        try {
            if (stmt->param || stmt->handler->has_lexical) {
                auto scope = std::make_shared<JsEnvironment>(env);
                EnvScope env_scope(scope);
                if (stmt->param) {
                    if (stmt->param->kind == Pattern::Kind::Identifier) {
                        scope->is_simple_catch = true;
                        scope->simple_catch_name = stmt->param->name;
                    }
                    std::vector<std::string> param_names;
                    stmt->param->collect_names(param_names);
                    for (const auto& name : param_names) scope->declare_lexical(name, false);
                    bind_pattern(*stmt->param, thrown, scope, BindMode::Let);
                }
                declare_lexicals(stmt->handler->lexical_decls, scope);
                hoist_functions(stmt->handler->functions, scope);
                if (frame.track_completion) frame.completion_empty = true;
                // §14.16: the catch's statements are in tail position — the
                // trampoline may unwind from here — unless a finalizer will
                // settle this completion after the arm (arm_tail said no).
                frame.tail_allowed = arm_tail;
                flow = exec_list(stmt->handler->statements, scope, frame);
                frame.tail_allowed = false;
            } else {
                if (frame.track_completion) frame.completion_empty = true;
                frame.tail_allowed = arm_tail;
                flow = exec_list(stmt->handler->statements, env, frame);
                frame.tail_allowed = false;
            }
            // The catch arm ran: its own result, not the block's, is the
            // try's completion unless the finalizer supersedes it.
            handler_arm = take_arm();
            handler_armed = true;
        } catch (const GeneratorAbortException& abort) {
            if (!abort.run_finalizers) throw;
            pending = std::current_exception();
        } catch (...) {
            pending = std::current_exception();     // still has to pass through `finally`
        }
    };

    try {
        if (frame.track_completion) frame.completion_empty = true;
        flow = exec_block(stmt->block.get(), env, frame);
        try_arm = take_arm();
    } catch (const GeneratorAbortException& abort) {
        // The frame is being closed while suspended in this block. `catch`
        // never sees that. `finally` runs when script asked for the close
        // (iterator.return()), not when the engine is discarding the frame.
        if (stmt->finalizer && abort.run_finalizers) {
            Frame scratch;
            scratch.is_async_generator_body = frame.is_async_generator_body;
            exec_block(stmt->finalizer.get(), env, scratch);
        }
        throw;
    } catch (const GeneratorReturnException&) {
        // `.return(value)` was called by the consumer. `catch` never sees
        // that either; `finally` always runs. An abrupt completion inside the
        // finalizer (`return` / `break` / `continue` / throw) supersedes the
        // pending generator return (ECMA-262 §14.15.3).
        if (stmt->finalizer) {
            Frame scratch;
            scratch.is_async_generator_body = frame.is_async_generator_body;
            if (frame.track_completion) frame.completion_empty = true;
            Flow final_flow = exec_block(stmt->finalizer.get(), env, scratch);
            if (frame.track_completion) {
                finalizer_arm = take_arm();
                // `.return()` leaves the block abruptly, so no arm ran; a
                // finalizer that completes normally leaves the block's value.
                put_arm(final_flow == Flow::Normal ? try_arm : finalizer_arm);
            }
            if (final_flow != Flow::Normal) {
                frame.return_value = std::move(scratch.return_value);
                frame.label = scratch.label;
                return final_flow;
            }
        }
        throw;
    } catch (const JsThrow& thrown) {
        if (stmt->has_handler) {
            JsValue value = thrown.value;
            run_handler(value);
        } else {
            pending = std::current_exception();
        }
    } catch (const std::exception& ex) {
        // Errors raised by native code (including stack exhaustion) are
        // catchable like any other.
        if (stmt->has_handler) {
            JsValue value = js_value_from_exception(ex);
            run_handler(value);
        } else {
            pending = std::current_exception();
        }
    }

    if (stmt->finalizer) {
        // The finalizer may contain loops or calls of its own; they must not
        // disturb a `return value` or `break label` that is passing through.
        JsValue saved_return = frame.return_value;
        const std::string* saved_label = frame.label;
        // Its statements settle a value the standard throws away: only an
        // abrupt completion of the finalizer replaces the try's completion.
        if (frame.track_completion) frame.completion_empty = true;
        Flow final_flow = exec_block(stmt->finalizer.get(), env, frame);
        if (frame.track_completion) {
            finalizer_arm = take_arm();
            // A finalizer that ran to the end leaves what 14.15.3's
            // UpdateEmpty leaves: the arm's completion. One that returned,
            // threw, broke or continued gets the finalizer's own value back,
            // for whoever catches it next to read.
            put_arm(final_flow == Flow::Normal ? (stmt->has_handler && handler_armed ? handler_arm
                                                                                     : try_arm)
                                               : finalizer_arm);
        }
        if (final_flow != Flow::Normal) return final_flow;     // overrides everything, even a throw
        frame.return_value = std::move(saved_return);
        frame.label = saved_label;
    } else if (frame.track_completion) {
        put_arm(stmt->has_handler && handler_armed ? handler_arm : try_arm);
    }
    // §14.15.3: UpdateEmpty(C, undefined) — an arm that wrote no value is
    // `undefined`, never the statement before the try.
    if (!pending && frame.track_completion) {
        settle_construct_completion(frame, !frame.completion_empty);
    }
    if (pending) std::rethrow_exception(pending);
    return flow;
}

JsInterpreter::Flow JsInterpreter::exec_switch(const SwitchStmt* stmt, const EnvPtr& env, Frame& frame) {
    // The case block answers from the switch's own start (§14.12.11).
    if (frame.track_completion) frame.completion_empty = true;
    JsValue discriminant = evaluate(stmt->discriminant.get(), env);
    auto scope = std::make_shared<JsEnvironment>(env);
    EnvScope env_scope(scope);
    declare_lexicals(stmt->lexical_decls, scope);
    hoist_functions(stmt->functions, scope);

    std::ptrdiff_t selected = -1;
    std::ptrdiff_t default_case = -1;
    for (std::size_t i = 0; i < stmt->cases.size(); ++i) {
        const auto& clause = stmt->cases[i];
        if (!clause.test) {
            default_case = static_cast<std::ptrdiff_t>(i);
            continue;
        }
        if (strict_equals(discriminant, evaluate(clause.test.get(), scope))) {
            selected = static_cast<std::ptrdiff_t>(i);
            break;
        }
    }
    if (selected < 0) selected = default_case;
    if (selected < 0) {
        // No clause matched. §14.12.11 splits here: a switch with no clauses
        // at all evaluates nothing and answers `undefined` of its own (so
        // `label: { 2; switch (1) { } }` is `undefined`), while a switch whose
        // clauses were tried and missed completes empty (so
        // `label: { 2; switch (5) { case 1: 2 } }` keeps the block's 2 through
        // §13.2.2's UpdateEmpty). Node agrees on both; the row's oracle found
        // the second.
        if (frame.track_completion) {
            frame.completion_empty = !stmt->cases.empty();
            frame.completion = JsValue::make_undefined();
        }
        return Flow::Normal;
    }

    // `wrote` is the case block's own answer: a clause's statements run in
    // order, and the last one to write settles it. Reading the slot's flag is
    // not enough, because the switch cleared it on entry to mean "nothing
    // written yet".
    bool written = false;
    for (std::size_t i = static_cast<std::size_t>(selected); i < stmt->cases.size(); ++i) {
        for (const auto& clause_stmt : stmt->cases[i].statements) {
            Flow flow = exec(clause_stmt.get(), scope, frame);
            if (flow != Flow::Normal) {
                if (flow == Flow::Break && !frame.label) {   // the switch consumes a plain break
                    // What the clause left is the switch's answer, an empty
                    // clause's `undefined` included. What it left is read from
                    // the slot and not from the count of statements that
                    // ended normally: a statement that left abruptly wrote
                    // too — `try { 10; break } finally { … }` leaves the 10
                    // in the slot for §14.12.11's UpdateEmpty to carry out,
                    // and counting only the Normal ones answered `undefined`
                    // for it (row 95, finding 1414). An empty slot is the
                    // UpdateEmpty of the case block itself, and it writes
                    // `undefined` as a value, not as another emptiness.
                    if (frame.track_completion && frame.completion_empty) {
                        frame.completion = JsValue::make_undefined();
                        frame.completion_empty = false;
                    }
                    return Flow::Normal;
                }
                return flow;
            }
            if (frame.track_completion) written = true;
        }
    }
    if (frame.track_completion && !written) frame.completion = JsValue::make_undefined();
    return Flow::Normal;
}

// ---------------------------------------------------------------------------
// Expressions
// ---------------------------------------------------------------------------

JsValue JsInterpreter::evaluate_named(const Expr* expr, const EnvPtr& env, const std::string& name_hint,
                                      bool name_from_definition) {
    // `const f = function () {}` names the function after the binding. What
    // the parentheses around the *initialiser* are does not matter: test262
    // asserts `[cover = (function () {})]` names it `cover`, so the named
    // evaluation is chosen by the context, not by the expression's own
    // grouping. Only a grouped *assignment target* changes the answer, and
    // that is decided where the target is (see eval_assign).
    if (expr->kind == NodeKind::Function) {
        auto* fn_expr = static_cast<const FunctionExpr*>(expr);
        if (fn_expr->fn->name.empty()) return make_function(fn_expr->fn, env, name_hint);
    } else if (expr->kind == NodeKind::Class) {
        auto* cls_expr = static_cast<const ClassExpr*>(expr);
        if (cls_expr->cls->name.empty()) return define_class(cls_expr->cls, env, name_hint, name_from_definition);
    }
    return evaluate(expr, env);
}

void JsInterpreter::eval_spread_argument(const SpreadExpr* spread, const EnvPtr& env,
                                         std::vector<JsValue>& values) {
    JsValue iterable = evaluate(spread->argument.get(), env);
    if (spread->synthesised && iterable.is_array()) {
        // The implicit `constructor(...args) { super(...args); }` of a derived
        // class forwards the arguments list; the language does not iterate it
        // (ECMA-262 15.7.14), so a script that patched
        // `Array.prototype[Symbol.iterator]` is not called by `new Derived(1, 2)`.
        for (const JsValue& item : iterable.array_elements()) values.push_back(item);
    } else {
        js_iterate(iterable, [&](const JsValue& item) {
            values.push_back(item);
            return true;
        });
    }
}

void JsInterpreter::eval_arguments_into(const std::vector<std::unique_ptr<Expr>>& args,
                                        const EnvPtr& env, std::vector<JsValue>& values) {
    if (args.size() > values.capacity()) values.reserve(args.size());
    for (const auto& arg : args) {
        if (arg->kind == NodeKind::Spread) {
            eval_spread_argument(static_cast<const SpreadExpr*>(arg.get()), env, values);
        } else {
            values.emplace_back();
            eval_into(arg.get(), env, values.back());
        }
    }
}

std::vector<JsValue> JsInterpreter::eval_arguments(const std::vector<std::unique_ptr<Expr>>& args,
                                                   const EnvPtr& env) {
    std::vector<JsValue> values;
    eval_arguments_into(args, env, values);
    return values;
}

namespace {

// §32's arithmetic over two ToNumeric operands, at least one a BigInt: exact
// digits when both are one, and the standard's refusal when they mix — never
// a silent Number conversion. `lp` and `rp` are already primitives (the
// caller ToPrimitive'd them with the Number hint, as ToNumeric does).
JsValue apply_bigint_binary(JsTokenType op, const JsValue& lp, const JsValue& rp) {
    if (lp.is_bigint() && rp.is_bigint()) {
        const BigIntData& l = *lp.big_int_value();
        const BigIntData& r = *rp.big_int_value();
        switch (op) {
            case JsTokenType::Minus: return bigint_sub(l, r);
            case JsTokenType::Star: return bigint_mul(l, r);
            case JsTokenType::Slash: return bigint_divmod(l, r, nullptr);
            case JsTokenType::Percent: {
                BigIntData remainder;
                bigint_divmod(l, r, &remainder);
                return bigint_make(remainder.negative, std::move(remainder.limbs));
            }
            case JsTokenType::Power: return bigint_pow(l, r);
            case JsTokenType::Amp: return bigint_bit_and(l, r);
            case JsTokenType::Pipe: return bigint_bit_or(l, r);
            case JsTokenType::Caret: return bigint_bit_xor(l, r);
            case JsTokenType::ShiftLeft: return bigint_shift_left(l, r);
            case JsTokenType::ShiftRight: return bigint_shift_right(l, r);
            case JsTokenType::ShiftRightUnsigned:
                js_throw_type_error("BigInts have no unsigned right shift, use >> instead");
            default: break;
        }
    }
    js_throw_type_error("Cannot mix BigInt and other types, use explicit conversions");
}

// The Number arithmetic of the operators apply_binary dispatches: `l` and `r`
// are the ToPrimitive results, which for a primitive operand is the operand
// itself, so the hot path converts nothing twice.
JsValue apply_number_binary(JsTokenType op, const JsValue& l, const JsValue& r) {
    switch (op) {
        case JsTokenType::Minus:
            return JsValue::make_number(js_to_number(l) - js_to_number(r));
        case JsTokenType::Star:
            return JsValue::make_number(js_to_number(l) * js_to_number(r));
        case JsTokenType::Slash:
            return JsValue::make_number(js_to_number(l) / js_to_number(r));
        case JsTokenType::Percent:
            return JsValue::make_number(std::fmod(js_to_number(l), js_to_number(r)));
        case JsTokenType::Power: {
            double base = js_to_number(l);
            double exponent = js_to_number(r);
            // C's pow(1, Infinity) is 1; ECMAScript says NaN.
            if (std::isnan(exponent) || (std::fabs(base) == 1.0 && std::isinf(exponent))) {
                return JsValue::make_number(std::numeric_limits<double>::quiet_NaN());
            }
            return JsValue::make_number(std::pow(base, exponent));
        }
        case JsTokenType::Amp:
            return JsValue::make_number(js_to_int32(js_to_number(l)) & js_to_int32(js_to_number(r)));
        case JsTokenType::Pipe:
            return JsValue::make_number(js_to_int32(js_to_number(l)) | js_to_int32(js_to_number(r)));
        case JsTokenType::Caret:
            return JsValue::make_number(js_to_int32(js_to_number(l)) ^ js_to_int32(js_to_number(r)));
        case JsTokenType::ShiftLeft: {
            uint32_t value = js_to_uint32(js_to_number(l));
            uint32_t count = js_to_uint32(js_to_number(r)) & 31u;
            return JsValue::make_number(static_cast<int32_t>(value << count));
        }
        case JsTokenType::ShiftRight: {
            int32_t value = js_to_int32(js_to_number(l));
            uint32_t count = js_to_uint32(js_to_number(r)) & 31u;
            // Arithmetic shift, spelled out so it does not depend on the compiler.
            int32_t shifted = value < 0 ? ~(~value >> count) : value >> count;
            return JsValue::make_number(shifted);
        }
        case JsTokenType::ShiftRightUnsigned: {
            uint32_t value = js_to_uint32(js_to_number(l));
            uint32_t count = js_to_uint32(js_to_number(r)) & 31u;
            return JsValue::make_number(value >> count);
        }
        default:
            return JsValue::make_undefined();
    }
}

}  // namespace

JsValue JsInterpreter::apply_binary(JsTokenType op, const JsValue& left, const JsValue& right) {
    switch (op) {
        case JsTokenType::Plus:
            return js_add(left, right);
        // §13.5.5–13.5.14: ToNumeric the left operand completely — ToPrimitive
        // then ToNumber — before the right operand is touched at all, so a
        // Symbol out of the left valueOf stops the run before the right
        // valueOf can fire (test262's order-of-evaluation). Then the BigInt
        // rules when either result is a BigInt (two of them run the exact
        // operators; a mix is the standard's TypeError), or the Number
        // arithmetic below. valueOf runs exactly once either way.
        case JsTokenType::Minus:
        case JsTokenType::Star:
        case JsTokenType::Slash:
        case JsTokenType::Percent:
        case JsTokenType::Power:
        case JsTokenType::Amp:
        case JsTokenType::Pipe:
        case JsTokenType::Caret:
        case JsTokenType::ShiftLeft:
        case JsTokenType::ShiftRight:
        case JsTokenType::ShiftRightUnsigned: {
            JsValue lp = js_to_primitive(left, JsPrimitiveHint::Number);
            JsValue ln = lp.is_bigint() ? lp : JsValue::make_number(js_to_number(lp));
            JsValue rp = js_to_primitive(right, JsPrimitiveHint::Number);
            JsValue rn = rp.is_bigint() ? rp : JsValue::make_number(js_to_number(rp));
            if (ln.is_bigint() || rn.is_bigint()) return apply_bigint_binary(op, ln, rn);
            return apply_number_binary(op, ln, rn);
        }
        case JsTokenType::EqualEqual:
            return JsValue::make_boolean(js_loose_equals(left, right));
        case JsTokenType::NotEqual:
            return JsValue::make_boolean(!js_loose_equals(left, right));
        case JsTokenType::StrictEqual:
            return JsValue::make_boolean(strict_equals(left, right));
        case JsTokenType::StrictNotEqual:
            return JsValue::make_boolean(!strict_equals(left, right));
        case JsTokenType::Less:
            return JsValue::make_boolean(js_less_than(left, right) == 1);
        case JsTokenType::Greater:
        case JsTokenType::LessEqual: {
            // §13.5.2 compares these right-to-left but converts
            // left-to-right: `js_less_than` converts its first argument
            // first, so swapping first (the old form) ran the right
            // operand's valueOf before the left one's (Phase 1738).
            // Convert both, left first; the swapped comparison then
            // converts primitives, which is the identity.
            JsValue lp = js_to_primitive(left, JsPrimitiveHint::Number);
            JsValue rp = js_to_primitive(right, JsPrimitiveHint::Number);
            return JsValue::make_boolean(js_less_than(rp, lp) == (op == JsTokenType::Greater ? 1 : 0));
        }
        case JsTokenType::GreaterEqual:
            return JsValue::make_boolean(js_less_than(left, right) == 0);
        case JsTokenType::In: {
            if (!right.is_object_like()) {
                js_throw_type_error("Cannot use 'in' operator to search for a key in " + js_describe_thrown(right));
            }
            return JsValue::make_boolean(right.has_property(js_to_property_key(left)));
        }
        case JsTokenType::InstanceOf:
            return JsValue::make_boolean(js_instance_of(left, right));
        default:
            break;
    }
    return JsValue::make_undefined();
}

JsValue JsInterpreter::eval_binary_chain(const BinaryExpr* expr, const EnvPtr& env) {
    // `a + b + c + ...` is ((a + b) + c) + ...: a chain of nodes linked through
    // `left`. Collect the chain, evaluate its innermost operand, then apply
    // the operators on the way back out. The order of evaluation is the same
    // as recursing; the native stack used does not grow with the chain.
    std::vector<const BinaryExpr*> chain;
    chain.reserve(expr->left_chain + 1);
    const BinaryExpr* node = expr;
    while (true) {
        chain.push_back(node);
        if (node->left->kind != NodeKind::Binary) break;
        node = static_cast<const BinaryExpr*>(node->left.get());
    }
    JsValue acc = evaluate(chain.back()->left.get(), env);
    for (size_t i = chain.size(); i-- > 0;) {
        acc = combine_binary(chain[i], std::move(acc), env);
    }
    return acc;
}

namespace {

inline bool apply_fast_number_binary_in_place(JsTokenType op, double a, double b, JsValue& out) {
    switch (op) {
        case JsTokenType::Plus: out.type = JsType::Number; out.number_val = a + b; return true;
        case JsTokenType::Minus: out.type = JsType::Number; out.number_val = a - b; return true;
        case JsTokenType::Star: out.type = JsType::Number; out.number_val = a * b; return true;
        case JsTokenType::Slash: out.type = JsType::Number; out.number_val = a / b; return true;
        case JsTokenType::Percent: out.type = JsType::Number; out.number_val = std::fmod(a, b); return true;
        case JsTokenType::Amp: out.type = JsType::Number; out.number_val = js_to_int32(a) & js_to_int32(b); return true;
        case JsTokenType::Pipe: out.type = JsType::Number; out.number_val = js_to_int32(a) | js_to_int32(b); return true;
        case JsTokenType::Caret: out.type = JsType::Number; out.number_val = js_to_int32(a) ^ js_to_int32(b); return true;
        case JsTokenType::Less: out.type = JsType::Boolean; out.number_val = 0.0; out.bool_val = (a < b); return true;
        case JsTokenType::Greater: out.type = JsType::Boolean; out.number_val = 0.0; out.bool_val = (a > b); return true;
        case JsTokenType::LessEqual: out.type = JsType::Boolean; out.number_val = 0.0; out.bool_val = (a <= b); return true;
        case JsTokenType::GreaterEqual: out.type = JsType::Boolean; out.number_val = 0.0; out.bool_val = (a >= b); return true;
        case JsTokenType::StrictEqual:
        case JsTokenType::EqualEqual: out.type = JsType::Boolean; out.number_val = 0.0; out.bool_val = (a == b); return true;
        case JsTokenType::StrictNotEqual:
        case JsTokenType::NotEqual: out.type = JsType::Boolean; out.number_val = 0.0; out.bool_val = (a != b); return true;
        default: return false;
    }
}

} // namespace

void JsInterpreter::apply_binary_num_left_in_place(JsTokenType op, double left_num, JsValue& right) {
    right = apply_binary(op, JsValue::make_number(left_num), right);
}

void JsInterpreter::eval_binary_num_left_into(JsTokenType op, double a, const Expr* right_expr,
                                              const EnvPtr& env, JsValue& out) {
    // Only the 8-byte `double a` stays live across evaluating `right_expr`;
    // `out` receives the right operand directly instead of keeping two 88-byte
    // `JsValue` locals on the native stack per level.
    eval_into(right_expr, env, out);
    if (out.type == JsType::Number && apply_fast_number_binary_in_place(op, a, out.number_val, out)) [[likely]] {
        return;
    }
    apply_binary_num_left_in_place(op, a, out);
}

void JsInterpreter::combine_binary_non_number_into(JsTokenType op, const JsValue& left,
                                                   const Expr* right_expr, const EnvPtr& env,
                                                   JsValue& out) {
    JsValue right;
    eval_into(right_expr, env, right);
    out = apply_binary(op, left, right);
}

void JsInterpreter::eval_binary_short_circuit_into(const BinaryExpr* expr, const EnvPtr& env,
                                                   JsValue& out) {
    const Expr* cur = expr;
    for (;;) {
        auto* bin = static_cast<const BinaryExpr*>(cur);
        if (bin->left_chain >= 8) {
            out = eval_binary_chain(bin, env);
            return;
        }
        eval_into(bin->left.get(), env, out);
        if ((bin->op == JsTokenType::PipePipe && out.is_truthy()) ||
            (bin->op == JsTokenType::AmpAmp && !out.is_truthy()) ||
            (bin->op == JsTokenType::Nullish && !out.is_nullish())) {
            return;
        }
        cur = bin->right.get();
        if (cur->kind != NodeKind::Binary) break;
        const JsTokenType next_op = static_cast<const BinaryExpr*>(cur)->op;
        if (next_op != JsTokenType::PipePipe && next_op != JsTokenType::AmpAmp &&
            next_op != JsTokenType::Nullish) {
            break;
        }
    }
    eval_into(cur, env, out);
}

void JsInterpreter::eval_binary_expr_into(const BinaryExpr* expr, const EnvPtr& env, JsValue& out) {
    if (expr->left->kind == NodeKind::Literal) {
        const JsValue& lv = static_cast<const LiteralExpr*>(expr->left.get())->value;
        if (lv.type == JsType::Number) {
            eval_binary_num_left_into(expr->op, lv.number_val, expr->right.get(), env, out);
            return;
        }
    }
    if (expr->right->kind == NodeKind::Literal) {
        const JsValue& rv = static_cast<const LiteralExpr*>(expr->right.get())->value;
        if (rv.type == JsType::Number) {
            eval_into(expr->left.get(), env, out);
            if (out.type == JsType::Number &&
                apply_fast_number_binary_in_place(expr->op, out.number_val, rv.number_val, out)) [[likely]] {
                return;
            }
            out = apply_binary(expr->op, out, rv);
            return;
        }
    }
    double left_num = 0.0;
    {
        JsValue left;
        eval_into(expr->left.get(), env, left);
        if (left.type != JsType::Number) {
            combine_binary_non_number_into(expr->op, left, expr->right.get(), env, out);
            return;
        }
        left_num = left.number_val;
    }
    // `left` is destroyed above and the return type is `void`, so the compiler
    // emits a genuine sibling tail call (`jmp`) before descending into `right`.
    eval_binary_num_left_into(expr->op, left_num, expr->right.get(), env, out);
}

/// Finishes one binary operator whose left operand is already evaluated
/// (used by `eval_binary_chain` for long left-nested chains).
JsValue JsInterpreter::combine_binary(const BinaryExpr* expr, JsValue left, const EnvPtr& env) {
    // Short-circuit operators evaluate their right side only when needed and
    // yield an operand, not a boolean.
    if (expr->op == JsTokenType::PipePipe) {
        if (left.is_truthy()) return left;
        return evaluate(expr->right.get(), env);
    }
    if (expr->op == JsTokenType::AmpAmp) {
        if (!left.is_truthy()) return left;
        return evaluate(expr->right.get(), env);
    }
    if (expr->op == JsTokenType::Nullish) {
        if (!left.is_nullish()) return left;
        return evaluate(expr->right.get(), env);
    }
    JsValue right = evaluate(expr->right.get(), env);
    if (left.type == JsType::Number && right.type == JsType::Number) {
        // The hot path for loops and arithmetic.
        const double a = left.number_val;
        const double b = right.number_val;
        switch (expr->op) {
            case JsTokenType::Plus: return JsValue::make_number(a + b);
            case JsTokenType::Minus: return JsValue::make_number(a - b);
            case JsTokenType::Star: return JsValue::make_number(a * b);
            case JsTokenType::Slash: return JsValue::make_number(a / b);
            case JsTokenType::Less: return JsValue::make_boolean(a < b);
            case JsTokenType::Greater: return JsValue::make_boolean(a > b);
            case JsTokenType::LessEqual: return JsValue::make_boolean(a <= b);
            case JsTokenType::GreaterEqual: return JsValue::make_boolean(a >= b);
            case JsTokenType::StrictEqual:
            case JsTokenType::EqualEqual: return JsValue::make_boolean(a == b);
            case JsTokenType::StrictNotEqual:
            case JsTokenType::NotEqual: return JsValue::make_boolean(a != b);
            default: break;
        }
    }
    return apply_binary(expr->op, left, right);
}

JsValue JsInterpreter::eval_unary(const UnaryExpr* expr, const EnvPtr& env) {
    const Expr* operand = expr->operand.get();
    switch (expr->op) {
        case JsTokenType::Typeof: {
            // `typeof neverDeclared` is "undefined", not a ReferenceError.
            if (operand->kind == NodeKind::Identifier) {
                const std::string& name = static_cast<const IdentifierExpr*>(operand)->name;
                if (env->has_with_ancestor()) {
                    JsValue val;
                    if (!try_lookup_identifier(name, env, val, nullptr)) {
                        return js_typeof_value(JsValue::make_undefined());
                    }
                    return js_typeof_value(val);
                }
                if (!env->lookup(name) && !m_global_object.has_property(name)) {
                    return js_typeof_value(JsValue::make_undefined());
                }
            }
            return js_typeof_value(evaluate(operand, env));
        }
        case JsTokenType::Delete: {
            // A super reference gets its this binding before evaluating a
            // computed key expression. Either operation may complete abruptly.
            // Delete rejects the reference without converting the key or
            // checking whether the super base is null.
            if (operand->kind == NodeKind::SuperMember) {
                (void)lookup_identifier("this", env);
                const auto* super_member = static_cast<const SuperMemberExpr*>(operand);
                if (super_member->computed) evaluate(super_member->computed.get(), env);
                js_throw_error(JsErrorKind::ReferenceError,
                               "Unsupported reference to 'super'");
            }
            // OptionalChain normally returns a value, but delete needs the
            // final property reference, not a read of that property. Keep a
            // chain-local short-circuit flag while evaluating its base.
            FlagScope scope(m_chain_short_circuit, false);
            const bool optional_chain = operand->kind == NodeKind::OptionalChain;
            if (optional_chain)
                operand = static_cast<const OptionalChainExpr*>(operand)->expression.get();
            if (operand->kind == NodeKind::Member || operand->kind == NodeKind::Index) {
                JsValue base;
                std::string key;
                if (operand->kind == NodeKind::Member) {
                    auto* member = static_cast<const MemberExpr*>(operand);
                    base = evaluate(member->object.get(), env);
                    if (optional_chain && (m_chain_short_circuit || (member->optional && base.is_nullish())))
                        return JsValue::make_boolean(true);
                    key = member->property;
                } else {
                    auto* index = static_cast<const IndexExpr*>(operand);
                    base = evaluate(index->object.get(), env);
                    if (optional_chain && (m_chain_short_circuit || (index->optional && base.is_nullish())))
                        return JsValue::make_boolean(true);
                    key = computed_reference_key(base, evaluate(index->index.get(), env));
                }
                if (base.is_nullish()) {
                    js_throw_type_error("Cannot convert undefined or null to object");
                }
                if (base.delete_property(key)) return JsValue::make_boolean(true);
                // [[Delete]] answers false for a property that is not
                // configurable. Sloppy code reads that as the answer `false`;
                // strict code makes it a TypeError, which is DeletePropertyOrThrow.
                if (env->is_strict()) js_throw_type_error(delete_refusal_message(base, key));
                return JsValue::make_boolean(false);
            }
            if (operand->kind == NodeKind::Identifier) {
                const std::string& name = static_cast<const IdentifierExpr*>(operand)->name;
                // `this` is kept as an identifier by the parser and is not a
                // reference, so there is no property to refuse.
                if (name == "this") return JsValue::make_boolean(true);
                // The parser refuses this in strict code; a direct eval
                // inherits its caller's strictness only once it runs.
                if (env->is_strict()) {
                    js_throw_error(JsErrorKind::SyntaxError, "Delete of an unqualified identifier in strict mode.");
                }
                // A declarative binding is not a property and is not
                // deletable. A name the global object carries is one: a
                // `globalThis.x = 1` goes, a `var` is not configurable and
                // stays; and a name that resolves to nothing is deletable,
                // which is what `delete notDeclared` answers rather than a
                // ReferenceError.
                if (env->has_with_ancestor()) {
                    for (JsEnvironment* e = env.get(); e; e = e->parent_raw()) {
                        if (e->is_with_scope()) {
                            if (with_object_has_binding(e->with_object(), name)) {
                                return JsValue::make_boolean(e->with_object().delete_property(name));
                            }
                            continue;
                        }
                        if (JsEnvironment::Binding* own = e->find_own(name)) {
                            if (own->is_deletable ||
                                (e == m_global_env.get() && m_global_env->is_configurable_binding(*own))) {
                                e->remove_own(name);
                                if (e == m_global_env.get()) m_global_object.delete_property(name);
                                return JsValue::make_boolean(true);
                            }
                            return JsValue::make_boolean(false);
                        }
                    }
                } else if (JsEnvironment::Binding* b = env->lookup(name)) {
                    // A binding in a declarative scope is not a property: only
                    // what a sloppy `eval` made there (`is_deletable`) may go.
                    // The global environment is different — it is the Global
                    // Environment Record, and the name is an own property of
                    // the global object, so the question is the one §19.1.1.4
                    // asks of that property: is it configurable? That is
                    // `is_configurable_binding`, the same table the property
                    // form uses. Reading `is_deletable` alone here made a bare
                    // `delete JSON` answer `false` and keep the name while
                    // `delete globalThis.JSON` answered `true` and removed it:
                    // two spellings of one [[Delete]], disagreeing.
                    JsEnvironment* owner = nullptr;
                    for (JsEnvironment* e = env.get(); e; e = e->parent_raw()) {
                        if (e->find_own(name)) { owner = e; break; }
                    }
                    if (b->is_deletable) {
                        if (owner) {
                            owner->remove_own(name);
                            return JsValue::make_boolean(true);
                        }
                    }
                    // The global environment holds two kinds of name, and only
                    // one of them is a property of the global object: a
                    // top-level `let`/`const`/`class` is a declarative binding
                    // that no delete can reach, and the table says so
                    // (`is_lexical`), exactly as it does for the property form.
                    if (owner && owner == m_global_env.get() &&
                        m_global_env->is_configurable_binding(*b)) {
                        owner->remove_own(name);
                        // The property has to go with the binding, or the name
                        // would still be found on the global object by
                        // `typeof`, by a property read, and by the next script.
                        m_global_object.delete_property(name);
                        return JsValue::make_boolean(true);
                    }
                    return JsValue::make_boolean(false);
                }
                if (JsObject* global = m_global_object.object_val) {
                    if (global->properties.find(name) != global->properties.end()) {
                        return JsValue::make_boolean(m_global_object.delete_property(name));
                    }
                }
                return JsValue::make_boolean(!m_global_object.has_property(name));
            }
            evaluate(operand, env);
            return JsValue::make_boolean(true);
        }
        case JsTokenType::Void:
            evaluate(operand, env);
            return JsValue::make_undefined();
        case JsTokenType::Bang:
            return JsValue::make_boolean(!evaluate(operand, env).is_truthy());
        case JsTokenType::Minus: {
            // ToNumeric: a BigInt negates over the digits; anything else
            // converts to a Number, where a BigInt refuses (js_to_number).
            JsValue value = js_to_primitive(evaluate(operand, env), JsPrimitiveHint::Number);
            if (value.is_bigint()) return bigint_negate(*value.big_int_value());
            return JsValue::make_number(-js_to_number(value));
        }
        case JsTokenType::Plus:
            // ToNumber, and a BigInt refuses it — `+1n` is a TypeError.
            return JsValue::make_number(js_to_number(evaluate(operand, env)));
        case JsTokenType::Tilde: {
            JsValue value = js_to_primitive(evaluate(operand, env), JsPrimitiveHint::Number);
            if (value.is_bigint()) return bigint_bit_not(*value.big_int_value());
            return JsValue::make_number(~js_to_int32(js_to_number(value)));
        }
        default:
            return evaluate(operand, env);
    }
}

JsValue JsInterpreter::eval_assign(const AssignExpr* expr, const EnvPtr& env) {
    if (expr->pattern) {
        JsValue value = evaluate(expr->value.get(), env);
        bind_pattern(*expr->pattern, value, env, BindMode::Assign);
        return value;
    }

    const Expr* target = expr->target.get();
    if (expr->op == JsTokenType::Equal) {
        if (target->kind == NodeKind::Identifier) {
            const auto* target_id = static_cast<const IdentifierExpr*>(target);
            const std::string& name = target_id->name;
            // §13.15.2: ResolveBinding(name) runs before evaluating the RHS.
            Reference ref = resolve_identifier_reference(*target_id, env);
            // `(f) = function () {}` leaves the function anonymous: the target
            // is a parenthesised expression, not an IdentifierReference, so
            // this is not a named evaluation (see evaluate_named).
            JsValue value = target->explicitly_grouped ? evaluate(expr->value.get(), env)
                                                       : evaluate_named(expr->value.get(), env, name);
            write_reference(ref, value, env);
            return value;
        }
            // The object and key are evaluated before the right-hand side, and
            // a base that is null or undefined is only an error *then*: the
            // right-hand side still runs, because the reference it would be
            // assigned to is resolved before it (§13.15.2). `base.prop =
            // count += 1` throws and leaves `count` at 1.
            Reference ref = resolve_reference(target, env, /*throw_on_nullish=*/false);
            JsValue value = evaluate(expr->value.get(), env);
            check_reference_base(ref);
            write_reference(ref, value, env);
            return value;
    }

    Reference ref = resolve_reference(target, env);
    JsValue current = read_reference(ref, env);

    // Logical assignment only evaluates and stores when it has to.
    if (expr->op == JsTokenType::AmpAmpEqual || expr->op == JsTokenType::PipePipeEqual ||
        expr->op == JsTokenType::NullishEqual) {
        const bool assign = expr->op == JsTokenType::AmpAmpEqual ? current.is_truthy()
                          : expr->op == JsTokenType::PipePipeEqual ? !current.is_truthy()
                          : current.is_nullish();
        if (!assign) return current;
        const bool named = target->kind == NodeKind::Identifier && !target->explicitly_grouped;
        JsValue value = named
            ? evaluate_named(expr->value.get(), env, static_cast<const IdentifierExpr*>(target)->name)
            : evaluate(expr->value.get(), env);
        write_reference(ref, value, env);
        return value;
    }

    JsValue right = evaluate(expr->value.get(), env);
    JsValue result = apply_binary(binary_operator_for(expr->op), current, right);
    write_reference(ref, result, env);
    return result;
}

/// The `super.m()` callee: the receiver, the base and the lookup, or the
/// TypeError a nullish base gets. Kept out of `eval_call` itself so that every
/// ordinary call level's frame is smaller; see
/// `docs/tasks/705-a-js-call-level-costs-4-kb-of-native-stack.md`.
void JsInterpreter::eval_super_member_callee(const SuperMemberExpr* super_member, const EnvPtr& env,
                                             JsValue& fn, JsValue& this_val, std::string& computed_name) {
    this_val = lookup_identifier("this", env);
    JsValue key_val;
    if (super_member->computed) key_val = evaluate(super_member->computed.get(), env);
    JsValue base = super_base(env);
    if (base.is_nullish()) {
        std::string message = std::string("Cannot read properties of ") +
            (base.type == JsType::Null ? "null" : "undefined");
        if (super_member->computed) {
            if (!key_val.is_object_like()) message += " (reading '" + js_to_property_key(key_val) + "')";
        } else {
            message += " (reading '" + super_member->property + "')";
        }
        js_throw_type_error(message);
    }
    computed_name = super_member->computed ? js_to_property_key(key_val) : super_member->property;
    fn = get_with_receiver(base.property_cell(), computed_name, this_val);
}

JsValue JsInterpreter::finish_dynamic_import(const std::string& specifier, bool has_options,
                                             const JsValue& options,
                                             const ScriptOrModuleRecord& referrer) const {
    return finish_dynamic_import_with(specifier, has_options, options, referrer,
                                      m_dynamic_import_handler);
}

JsValue JsInterpreter::finish_dynamic_import_with(const std::string& specifier, bool has_options,
                                                  const JsValue& options,
                                                  const ScriptOrModuleRecord& referrer,
                                                  const DynamicImportHandler& handler) {
    // The optional second argument is the ImportCallOptions bag: a runtime
    // TypeError (as a rejected promise, never a synchronous throw) when it is
    // not an object, when its `with` is neither absent nor an object, or when
    // an attribute value is not a string — Node v22.22.3 answers all three
    // this way, with these words.
    ImportAttributes attributes;
    if (has_options && !options.is_undefined()) {
        if (!options.is_object_like()) {
            return Promise::make_rejected(js_make_error(
                JsErrorKind::TypeError, "The second argument to import() must be an object"));
        }
        JsValue with = options.get_property("with");
        if (!with.is_undefined()) {
            if (!with.is_object_like()) {
                return Promise::make_rejected(js_make_error(
                    JsErrorKind::TypeError, "The 'assert' option must be an object"));
            }
            struct WithRoot {
                JsValue& value;
                explicit WithRoot(JsValue& v) : value(v) {
                    Heap::default_heap().add_root_provider(this, [this](std::vector<JsValue*>& roots) {
                        roots.push_back(&value);
                    });
                }
                ~WithRoot() { Heap::default_heap().remove_root_provider(this); }
            } with_root(with);
            for (const std::string& key : with.own_keys(/*include_non_enumerable=*/false)) {
                JsValue value = with.get_property(key);
                if (value.type != JsType::String) {
                    return Promise::make_rejected(js_make_error(
                        JsErrorKind::TypeError, "Import assertion value must be a string"));
                }
                attributes.emplace_back(key, value.string_val.str());
            }
        }
    }
    if (handler) {
        return handler(specifier, attributes, referrer);
    }
    JsValue error = js_make_error(JsErrorKind::TypeError,
                                  "'import()' is not available: this engine does not load modules (asked for '" +
                                      specifier + "')");
    return Promise::make_rejected(error);
}

JsValue JsInterpreter::eval_import_call(const ImportCallExpr* expr, const EnvPtr& env) {
    // ECMA-262 §13.3.12: capture GetActiveScriptOrModule() at the call site,
    // evaluate and ToString-coerce the specifier synchronously, then delegate
    // to HostLoadImportedModule when a Document or Worker module graph is
    // attached (falling back to a rejected Promise on a bare interpreter).
    const ScriptOrModuleRecord referrer = active_script_or_module();
    JsValue specifier = evaluate(expr->specifier.get(), env);
    const std::string text = js_to_string(specifier);
    if (expr->options) {
        JsValue options = evaluate(expr->options.get(), env);
        return finish_dynamic_import(text, /*has_options=*/true, options, referrer);
    }
    return finish_dynamic_import(text, /*has_options=*/false, JsValue::make_undefined(), referrer);
}

void JsInterpreter::eval_call_identifier_into(const CallExpr* expr, const EnvPtr& env, JsValue& out) {
    const auto* callee_id = static_cast<const IdentifierExpr*>(expr->callee.get());
    const std::string& name = callee_id->name;
    if (name == "eval" || !eval_call_stack().empty()) {
        eval_call_general_into(expr, env, out);
        return;
    }
    {
        JsValue fn;
        lookup_identifier_into(*callee_id, env, fn);
        struct ArgsGuard {
            JsInterpreter& interp;
            std::vector<JsValue> values;
            ~ArgsGuard() { interp.release_args(values); }
        } args_guard{*this, {}};
        if (!expr->args.empty()) {
            args_guard.values = acquire_args(expr->args.size());
            eval_arguments_into(expr->args, env, args_guard.values);
        }
        if (!fn.is_function()) throw_not_a_function(&name);
        if (const auto* fd = fn.function_data();
            fd && fd->node && fd->native_fn && !fd->is_async && !fd->is_generator &&
            owns_env(fd->closure.get())) {
            if (!m_alive->load(std::memory_order_relaxed)) {
                out = undefined_value();
                return;
            }
            prepare_sync_call(fd->node, fd->closure, fn, undefined_value(), args_guard.values);
        } else {
            out = fn.call_with_this(undefined_value(), args_guard.values);
            return;
        }
    }
    // `fn` is released, `args_guard.values` is recycled back into `m_args_pool`,
    // and `void` return avoids hidden `sret`, so the compiler sibling-tail-calls
    // (`jmp`) into `enter_pending_sync_call_into` with zero frame left behind.
    enter_pending_sync_call_into(out);
}

void JsInterpreter::eval_call_member_into(const CallExpr* expr, const EnvPtr& env, JsValue& out) {
    if (!eval_call_stack().empty()) {
        eval_call_general_into(expr, env, out);
        return;
    }
    {
        auto* member = static_cast<const MemberExpr*>(expr->callee.get());
        JsValue base;
        eval_into(member->object.get(), env, base);
        if (m_chain_short_circuit) {
            out = undefined_value();
            return;
        }
        if (member->optional && base.is_nullish()) {
            m_chain_short_circuit = true;
            out = undefined_value();
            return;
        }
        JsValue fn = member->private_name ? read_private_member(base, member->property, env)
                                          : get_member(base, member->property);
        struct ArgsGuard {
            JsInterpreter& interp;
            std::vector<JsValue> values;
            ~ArgsGuard() { interp.release_args(values); }
        } args_guard{*this, {}};
        if (!expr->args.empty()) {
            args_guard.values = acquire_args(expr->args.size());
            eval_arguments_into(expr->args, env, args_guard.values);
        }
        if (!fn.is_function()) throw_not_a_function(&member->property);
        if (const auto* fd = fn.function_data();
            fd && fd->node && fd->native_fn && !fd->is_async && !fd->is_generator &&
            owns_env(fd->closure.get())) {
            if (!m_alive->load(std::memory_order_relaxed)) {
                out = undefined_value();
                return;
            }
            prepare_sync_call(fd->node, fd->closure, fn, base, args_guard.values);
        } else {
            out = fn.call_with_this(base, args_guard.values);
            return;
        }
    }
    enter_pending_sync_call_into(out);
}

void JsInterpreter::eval_call_general_into(const CallExpr* expr, const EnvPtr& env, JsValue& out) {
    {
        const Expr* callee = expr->callee.get();
        JsValue this_val;
        JsValue fn;
        const std::string* callee_name = nullptr;
        std::string computed_name;

        switch (callee->kind) {
            case NodeKind::Member: {
                auto* member = static_cast<const MemberExpr*>(callee);
                JsValue base = evaluate(member->object.get(), env);
                if (m_chain_short_circuit) {
                    out = undefined_value();
                    return;
                }
                if (member->optional && base.is_nullish()) {
                    m_chain_short_circuit = true;
                    out = undefined_value();
                    return;
                }
                fn = member->private_name ? read_private_member(base, member->property, env)
                                          : get_member(base, member->property);
                this_val = std::move(base);
                callee_name = &member->property;
                break;
            }
            case NodeKind::Index: {
                auto* index = static_cast<const IndexExpr*>(callee);
                JsValue base = evaluate(index->object.get(), env);
                if (m_chain_short_circuit) {
                    out = undefined_value();
                    return;
                }
                if (index->optional && base.is_nullish()) {
                    m_chain_short_circuit = true;
                    out = undefined_value();
                    return;
                }
                this_val = evaluate(index->index.get(), env);
                computed_name = computed_read_key(base, this_val);
                fn = get_member(base, computed_name);
                this_val = std::move(base);
                callee_name = &computed_name;
                break;
            }
            case NodeKind::SuperMember:
                eval_super_member_callee(static_cast<const SuperMemberExpr*>(callee), env, fn, this_val,
                                         computed_name);
                callee_name = &computed_name;
                break;
            case NodeKind::Identifier: {
                const auto* callee_id = static_cast<const IdentifierExpr*>(callee);
                const std::string& name = callee_id->name;
                callee_name = &name;
                if (env->has_with_ancestor()) {
                    // ECMA-262 §13.3.6.1 step 4.b: calling a binding resolved on a
                    // `with` object environment record passes `WithBaseObject()` as `this`.
                    if (!try_lookup_identifier(*callee_id, env, fn, &this_val)) {
                        js_throw_error(JsErrorKind::ReferenceError, name + " is not defined");
                    }
                } else {
                    fn = lookup_identifier(*callee_id, env);
                }
                break;
            }
            default:
                fn = evaluate(callee, env);
                if (m_chain_short_circuit) {
                    out = undefined_value();
                    return;
                }
                break;
        }

        if (expr->optional && fn.is_nullish()) {
            m_chain_short_circuit = true;
            out = undefined_value();
            return;
        }

        struct ArgsGuard {
            JsInterpreter& interp;
            std::vector<JsValue> values;
            ~ArgsGuard() { interp.release_args(values); }
        } args_guard{*this, {}};
        if (!expr->args.empty()) {
            args_guard.values = acquire_args(expr->args.size());
            eval_arguments_into(expr->args, env, args_guard.values);
        }
        const std::vector<JsValue>& args = args_guard.values;
        if (!fn.is_function()) throw_not_a_function(callee_name);
        const bool is_eval = callee->kind == NodeKind::Identifier &&
                             static_cast<const IdentifierExpr*>(callee)->name == "eval";
        const bool direct = !expr->optional && is_eval && m_eval_function.is_function() &&
                            strict_equals(m_eval_function, fn);
        std::vector<EvalFrame>& stack = eval_call_stack();
        const bool need_eval_frame = direct || !stack.empty();
        if (!need_eval_frame) {
            if (const auto* fd = fn.function_data();
                fd && fd->node && fd->native_fn && !fd->is_async && !fd->is_generator &&
                owns_env(fd->closure.get())) {
                if (!m_alive->load(std::memory_order_relaxed)) {
                    out = undefined_value();
                    return;
                }
                prepare_sync_call(fd->node, fd->closure, fn, this_val, args);
            } else {
                out = fn.call_with_this(this_val, args);
                return;
            }
        } else {
            struct EvalFramePop {
                std::vector<EvalFrame>* stack{nullptr};
                ~EvalFramePop() { if (stack) stack->pop_back(); }
            } eval_pop{&stack};
            stack.push_back(EvalFrame{env.get(), direct,
                                      direct && expr->direct_eval_allows_super_property,
                                      direct && expr->direct_eval_allows_super_call,
                                      direct && expr->direct_eval_allows_new_target,
                                      direct && expr->direct_eval_forbid_arguments});
            if (const auto* fd = fn.function_data();
                fd && fd->node && fd->native_fn && !fd->is_async && !fd->is_generator &&
                owns_env(fd->closure.get())) {
                if (!m_alive->load(std::memory_order_relaxed)) {
                    out = undefined_value();
                    return;
                }
                out = invoke_sync_function(*static_cast<const FunctionNode*>(fd->node.get()), fd->closure,
                                           fn, this_val, /*is_construct=*/false, args, /*new_target=*/nullptr);
                return;
            }
            out = fn.call_with_this(this_val, args);
            return;
        }
    }
    enter_pending_sync_call_into(out);
}

void JsInterpreter::eval_call_into(const CallExpr* expr, const EnvPtr& env, JsValue& out) {
    const Expr* callee = expr->callee.get();
    if (!expr->optional) {
        if (callee->kind == NodeKind::Identifier && !env->has_with_ancestor()) {
            eval_call_identifier_into(expr, env, out);
            return;
        }
        if (callee->kind == NodeKind::Member) {
            eval_call_member_into(expr, env, out);
            return;
        }
    }
    eval_call_general_into(expr, env, out);
}

JsValue JsInterpreter::eval_call(const CallExpr* expr, const EnvPtr& env) {
    JsValue out;
    eval_call_into(expr, env, out);
    return out;
}

JsValue JsInterpreter::eval_new(const NewExpr* expr, const EnvPtr& env) {
    // `new tag`...`` needs nothing of its own here: the parser now attaches
    // the template to `new`'s MemberExpression (MemberExpression :
    // MemberExpression TemplateLiteral), so evaluating the callee is the
    // tag's own call with the template object (§13.3.2.1) and the result —
    // what the tag returned — is what this constructs with the parenthesized
    // arguments, as constructor-invocation.js grades it.
    JsValue ctor = evaluate(expr->callee.get(), env);
    std::vector<JsValue> args = eval_arguments(expr->args, env);
    if (!ctor.is_function()) {
        std::string name = expr->callee->kind == NodeKind::Identifier
            ? static_cast<const IdentifierExpr*>(expr->callee.get())->name
            : js_describe_thrown(ctor);
        js_throw_type_error(name + " is not a constructor");
    }
    return js_construct(ctor, args);
}

JsValue JsInterpreter::eval_object_literal(const ObjectLiteralExpr* expr, const EnvPtr& env) {
    JsValue object = JsValue::make_object();
    for (const auto& prop : expr->properties) {
        if (prop.kind == ObjectProperty::Kind::Spread) {
            // {...source}: ECMA-262 §7.3.24 CopyDataProperties (own enumerable
            // string and symbol keys, written via CreateDataProperty).
            JsValue source = evaluate(prop.value.get(), env);
            copy_data_properties(object, source, nullptr);
            continue;
        }

        // The key, and — for a computed one — the value it evaluated to, which
        // is what an anonymous function defined by this property is named
        // after when the key is a symbol (see defined_name).
        JsValue key_value;
        if (prop.computed_key) key_value = evaluate(prop.computed_key.get(), env);
        std::string key = prop.computed_key ? js_to_property_key(key_value) : prop.key;

        if (prop.kind == ObjectProperty::Kind::Getter || prop.kind == ObjectProperty::Kind::Setter) {
            auto* fn_expr = static_cast<const FunctionExpr*>(prop.value.get());
            JsValue fn = make_function(fn_expr->fn, env);
            name_function(fn, defined_name(key, prop.computed_key ? &key_value : nullptr,
                                           prop.kind == ObjectProperty::Kind::Getter ? "get " : "set "));
            if (fn_expr->fn->uses_super) if (auto* c = fn.property_cell(true)) c->slots["home"] = object;
            JsValue getter;
            JsValue setter;
            auto existing = object.object_val->properties.find(key);
            if (existing != object.object_val->properties.end() && (existing->flags & PropertyMap::Accessor)) {
                getter = existing->second;
                if (existing->setter) setter = *existing->setter;
            }
            if (prop.kind == ObjectProperty::Kind::Getter) getter = fn;
            else setter = fn;
            object.define_accessor(key, getter, setter, PropertyMap::Enumerable | PropertyMap::Configurable);
            continue;
        }

        if (prop.is_method) {
            auto* fn_expr = static_cast<const FunctionExpr*>(prop.value.get());
            JsValue fn = make_function(fn_expr->fn, env);
            name_function(fn, defined_name(key, prop.computed_key ? &key_value : nullptr, ""));
            if (fn_expr->fn->uses_super) if (auto* c = fn.property_cell(true)) c->slots["home"] = object;
            object.define_property(key, fn, PropertyMap::Default);
            continue;
        }

        // `{ __proto__: base }` sets the prototype rather than a property, so
        // a function or a class written there is not named after the key.
        const bool sets_prototype = key == "__proto__" && !prop.computed_key && !prop.shorthand;
        // A function or class written as the value is named after the key too
        // (the third form SetFunctionName is applied to), and a symbol key
        // needs the `[description]` the string form has thrown away.
        JsValue value;
        if (sets_prototype) {
            value = evaluate(prop.value.get(), env);
        } else if (prop.computed_key && key_value.type == JsType::Symbol &&
                   (prop.value->kind == NodeKind::Function || prop.value->kind == NodeKind::Class)) {
            // A symbol key names the function or class written under it
            // `[description]` (§12.2.6.8, §13.15.2). The name is handed to the
            // definition as the hint rather than written over the value
            // afterwards: §10.2.9 puts a class's name before its static fields
            // run, so a `static name` field is the last word on it, and naming
            // it here afterwards would take that away.
            value = evaluate_named(prop.value.get(), env, defined_name(key, &key_value, ""),
                                   /*name_from_definition=*/true);
        } else {
            value = evaluate_named(prop.value.get(), env, key);
        }
        if (sets_prototype) {
            if (value.is_object_like()) {
                if (JsObject* target = value.as_prototype()) object.object_val->prototype = target;
            } else if (value.type == JsType::Null) {
                object.object_val->prototype = nullptr;
            }
            continue;
        }
        object.define_property(key, value, PropertyMap::Default);
    }
    return object;
}

JsValue JsInterpreter::eval_yield(const YieldExpr* expr, const EnvPtr& env) {
    auto* generator = GeneratorContext::get_active();
    if (!generator || generator->is_coroutine) {
        js_throw_error(JsErrorKind::SyntaxError, "yield is only valid in generator functions");
    }

    const bool async_gen = generator->is_async;

    // Hands a value to the consumer and waits to be resumed. throw() on the
    // generator object surfaces here, inside the body's own try/catch.
    auto suspend = [&](const JsValue& value) -> JsValue {
        JsValue sent = generator->yield_to_main(value);
        JsValue error;
        if (generator->take_pending_throw(error)) js_throw(error);
        // A return completion: unwind as a return, past every `catch`,
        // through every `finally`. The value of an async generator's return
        // completion is awaited at the resumption boundary first
        // (AsyncGeneratorUnwrapYieldResumption) — a rejected one is raised
        // at the yield point, where the body's own `catch` can see it.
        JsValue ret;
        if (generator->take_pending_return(ret)) {
            if (async_gen) ret = eval_await(ret);
            throw GeneratorReturnException(std::move(ret));
        }
        return sent;
    };

    if (expr->delegate) {
        JsValue iterable = expr->argument ? evaluate(expr->argument.get(), env) : JsValue::make_undefined();

        // Which protocol: in an async generator, the async one — a sync
        // iterator wrapped in an async one when the value has no `@@asyncIterator`
        // (CreateAsyncFromSyncIterator) — the sync one everywhere else.
        JsValue iterator;
        if (async_gen) {
            JsValue method =
                iterable.is_nullish() ? JsValue::make_undefined() : iterable.get_property(kAsyncIteratorKey);
            if (method.is_nullish()) {
                // Absent: GetMethod returned undefined, so the sync protocol
                // applies and a sync iterator is wrapped in an async one.
                JsValue sync_method =
                    iterable.is_nullish() ? JsValue::make_undefined() : iterable.get_property(kIteratorKey);
                if (!sync_method.is_function())
                    js_throw_type_error(js_describe_thrown(iterable) + " is not iterable");
                JsValue sync_iterator = js_call(sync_method, iterable, {});
                if (!sync_iterator.is_object_like()) js_throw_type_error("Iterator is not an object");
                iterator = js_make_async_from_sync(sync_iterator);
            } else if (method.is_function()) {
                iterator = js_call(method, iterable, {});
            } else {
                // GetMethod throws when the property exists but is not a
                // function — this is not "no asyncIterator", it is a TypeError.
                js_throw_type_error("Symbol.asyncIterator is not a function");
            }
        } else {
            JsValue method =
                iterable.is_nullish() ? JsValue::make_undefined() : iterable.get_property(kIteratorKey);
            if (!method.is_function())
                js_throw_type_error(js_describe_thrown(iterable) + " is not iterable");
            iterator = js_call(method, iterable, {});
        }
        if (!iterator.is_object_like()) js_throw_type_error("Iterator is not an object");
        // GetIteratorDirect: the next method is read exactly once, here,
        // before any of it runs.
        JsValue next_method = iterator.get_property("next");

        // IteratorClose for the delegated iterator, called when the frame is
        // being aborted (an outer `return()`, or a for-of that broke out):
        // the delegate is closed before the body's own finally blocks run.
        // Errors from `return` are swallowed — the completion that caused
        // the close wins — and a throwing `return` getter is treated as
        // "not callable", so an abort is never masked.
        auto close_inner = [&]() {
            JsValue ret;
            JsValue error;
            if (!js_capture_throw([&] { ret = iterator.get_property("return"); }, error)) return;
            if (!ret.is_function()) return;
            js_capture_throw([&] {
                JsValue closed = js_call(ret, iterator, {});
                if (async_gen) eval_await(closed);
            }, error);
        };

        // IteratorClose for the script-visible cleanup in the yield* throw
        // path: an abrupt get of `return`, an abrupt call, or a rejected
        // promise out of it propagates in place of the normal completion the
        // close was made with (the injected throw is then never raised).
        auto close_inner_propagating = [&]() {
            JsValue ret = iterator.get_property("return");
            if (ret.is_nullish()) return;
            if (!ret.is_function()) js_throw_type_error("Iterator return is not callable.");
            JsValue closed = js_call(ret, iterator, {});
            if (async_gen) closed = eval_await(closed);
            if (!closed.is_object_like()) js_throw_type_error("Iterator result is not an object.");
        };

        // The sent value flows into the delegate; the delegate's return value
        // is the value of the `yield*` expression; an injected throw is the
        // delegate's to receive (its `throw` method), not this body's.
        JsValue sent;    // undefined: the first next() is called with no argument
        bool first = true;
        try {
            for (;;) {
                JsValue pending;
                JsValue step;
                if (generator->take_pending_throw(pending)) {
                    // Throw into the delegate, not into this body. GetMethod
                    // semantics: a throwing `throw` getter propagates; an
                    // absent (or null) `throw` closes the iterator and then
                    // raises a TypeError.
                    JsValue thrown_method = iterator.get_property("throw");
                    if (thrown_method.is_nullish()) {
                        close_inner_propagating();
                        js_throw_type_error("The iterator does not provide a 'throw' method.");
                    }
                    if (!thrown_method.is_function()) js_throw_type_error("Iterator throw is not callable.");
                    step = js_call(thrown_method, iterator, {pending});
                } else if (generator->take_pending_return(pending)) {
                    // A return completion at the yield point: the value of an
                    // async generator's return is awaited first
                    // (AsyncGeneratorUnwrapYieldResumption); a rejected one
                    // is raised at the yield point, in this body.
                    JsValue received = async_gen ? eval_await(std::move(pending)) : std::move(pending);
                    JsValue return_method = iterator.get_property("return");
                    if (return_method.is_nullish()) {
                        // ReturnCompletion(received): in an async generator,
                        // §15.5.5 step 7.c.iii.1 awaits received.[[Value]].
                        if (async_gen) received = eval_await(std::move(received));
                        throw GeneratorReturnException(std::move(received));
                    }
                    if (!return_method.is_function()) js_throw_type_error("Iterator return is not callable.");
                    JsValue return_result = js_call(return_method, iterator, {received});
                    if (async_gen) return_result = eval_await(std::move(return_result));
                    if (!return_result.is_object_like())
                        js_throw_type_error("Iterator result is not an object.");
                    const bool ret_done = return_result.get_property("done").is_truthy();
                    if (ret_done) {
                        // IteratorValue: the yield* completes with the value.
                        JsValue ret_value = return_result.get_property("value");   // abrupt propagates
                        throw GeneratorReturnException(std::move(ret_value));
                    }
                    // A yield again: an async generator must read the value
                    // (AsyncGeneratorYield(? IteratorValue(...))); a sync one
                    // hands the raw return-result object out untouched
                    // (GeneratorYield), and reads nothing more off it.
                    if (async_gen) {
                        JsValue ret_value = return_result.get_property("value");   // abrupt propagates
                        sent = generator->yield_to_main(std::move(ret_value));
                    } else {
                        sent = generator->yield_to_main(std::move(return_result), /*raw=*/true);
                    }
                    first = false;
                    continue;
                } else {
                    step = js_call(next_method, iterator,
                                   std::vector<JsValue>{first ? JsValue::make_undefined() : sent});
                }
                first = false;
                // Await the step promise (or, for a non-promise from a
                // hand-written sync iterator, take the object as it is).
                // The step's *value* is never awaited here: it crosses to
                // the consumer as it is.
                if (async_gen) step = eval_await(step);
                if (!step.is_object_like()) js_throw_type_error("Iterator result is not an object.");
                // IteratorComplete reads `done` — both kinds read it here.
                const bool done = step.get_property("done").is_truthy();
                if (done) return step.get_property("value");   // IteratorValue; a throwing getter propagates
                // A yield: an async generator hands the consumer a value
                // (never the promise); a sync one hands out the raw step
                // object, untouched, and reads nothing more off it.
                if (async_gen) {
                    sent = generator->yield_to_main(step.get_property("value"));
                } else {
                    sent = generator->yield_to_main(std::move(step), /*raw=*/true);
                }
            }
        } catch (const GeneratorAbortException& abort) {
            if (abort.run_finalizers) close_inner();
            throw;
        }
    }

    JsValue value = expr->argument ? evaluate(expr->argument.get(), env) : JsValue::make_undefined();
    // A direct `yield` in an async generator awaits its operand first; the
    // suspension carries the settled value. (An `await` inside a generator
    // is a blocking wait in this engine — see eval_await — so a thenable
    // whose settlement depends on the very `next()` that reached the yield
    // cannot be awaited here.)
    if (async_gen) value = eval_await(value);
    return suspend(value);
}

void JsInterpreter::await_return_value(Frame& frame) {
    frame.return_value = eval_await(frame.return_value);
}

JsValue JsInterpreter::eval_await(const JsValue& value) {
    // Inside an async function or async generator: park this frame.
    // drive_coroutine() / drive_async_generator_step() resumes it from a
    // microtask with whatever the awaited value settles to.
    if (auto* frame = GeneratorContext::get_active(); frame && (frame->is_coroutine || frame->is_async)) {
        JsValue settled = frame->yield_to_main(value, /*raw=*/false, FramePauseKind::Await);
        JsValue error;
        if (frame->take_pending_throw(error)) js_throw(error);
        return settled;
    }

    // Anywhere else (the top level of a script) there is no frame to park, so
    // the wait is a blocking one: run the event loop here until the promise
    // settles. Await still PromiseResolves first (§27.6.1): the
    // `constructor` read happens, and an abrupt one throws from the await
    // (Phase 1620, as in drive_coroutine above).
    JsValue resolved = value;
    if (const JsValue* promise_ctor = JsIntrinsics::get().find_global("Promise")) {
        resolved = Promise::resolve_from(*promise_ctor, value);
    }
    auto promise = Promise::to_promise(resolved);
    promise->handled = true;
    auto& loop = EventLoop::default_loop();
    while (promise->state == PromiseState::Pending) {
        if (loop.spin_once() == 0) {
            if (!loop.has_pending_tasks()) {
                // Nothing left that could ever settle it.
                js_throw_type_error("await: the promise can never settle, nothing is pending");
            }
            loop.wait_for_work(false);
        }
    }
    if (promise->state == PromiseState::Rejected) js_throw(promise->result);
    return promise->result;
}

JsValue JsInterpreter::eval_tagged_template(const TaggedTemplateExpr* expr, const EnvPtr& env) {
    JsValue this_val;
    JsValue fn;
    const Expr* tag = expr->tag.get();
    if (tag->kind == NodeKind::Member) {
        auto* member = static_cast<const MemberExpr*>(tag);
        this_val = evaluate(member->object.get(), env);
        fn = get_member(this_val, member->property);
    } else if (tag->kind == NodeKind::Index) {
        auto* index = static_cast<const IndexExpr*>(tag);
        this_val = evaluate(index->object.get(), env);
        JsValue key = evaluate(index->index.get(), env);
        fn = get_member(this_val, computed_read_key(this_val, key));
    } else if (tag->kind == NodeKind::Identifier && env->has_with_ancestor()) {
        const std::string& name = static_cast<const IdentifierExpr*>(tag)->name;
        if (!try_lookup_identifier(name, env, fn, &this_val)) {
            js_throw_error(JsErrorKind::ReferenceError, name + " is not defined");
        }
    } else {
        fn = evaluate(tag, env);
    }

    std::vector<JsValue> cooked;
    std::vector<JsValue> raw;
    for (size_t i = 0; i < expr->cooked.size(); ++i) {
        if (i < expr->cooked_invalid.size() && expr->cooked_invalid[i]) {
            cooked.push_back(JsValue::make_undefined());
        } else {
            cooked.push_back(JsValue::make_string(expr->cooked[i]));
        }
    }
    for (const auto& s : expr->raw) raw.push_back(JsValue::make_string(s));

    std::vector<JsValue> args;
    args.push_back(js_template_object_for(expr->source.get(), expr->site_start,
                                          cooked, raw, expr->source));
    for (const auto& e : expr->expressions) args.push_back(evaluate(e.get(), env));
    return js_call(fn, this_val, args);
}

JsValue JsInterpreter::eval_update(const UpdateExpr* update, const EnvPtr& env) {
    const double delta = update->op == JsTokenType::PlusPlus ? 1.0 : -1.0;
    // `i++` is the counter of every loop ever written. For a scope binding,
    // one lookup finds it and the write lands there instead of constructing a
    // `Reference` and walking the chain again. A top-level `var` is a global
    // object's own property in this tree, so its primitive data-property case
    // gets the same treatment below. With scopes, accessors, read-only
    // properties, coercions that can call user code and unresolved names keep
    // the general reference path (and its refusal behavior).
    if (update->target->kind == NodeKind::Identifier && !env->has_with_ancestor()) {
        const auto* target_id = static_cast<const IdentifierExpr*>(update->target.get());
        const std::string& name = target_id->name;
        // The slot the frame already found, before the chain walk: the counter
        // of every loop resolves here once per iteration.
        JsEnvironment::Binding* binding = nullptr;
        if (target_id->slot_hint.valid) {
            binding = env->frame_slot_hint(target_id->slot_hint.owner, target_id->slot_hint.slot);
            if (!binding) target_id->slot_hint.valid = false;
        }
        if (!binding) {
            // The plain walk, one environment at a time — what lookup does —
            // with the capture guarded by `cur == env.get()` as
            // try_lookup_identifier's is: a hit in an enclosing scope is no
            // hint for this frame.
            for (JsEnvironment* cur = env.get(); cur && !binding; cur = cur->parent_raw()) {
                binding = cur->find_own(name);
                if (binding && cur == env.get() && cur->m_frame_owner) {
                    target_id->slot_hint.owner = cur->m_frame_owner;
                    target_id->slot_hint.slot = cur->own_index(binding);
                    target_id->slot_hint.valid = true;
                }
            }
        }
        if (binding) {
            if (binding->is_initialized && !binding->is_const && !binding->is_readonly) {
                switch (binding->value.type) {
                    case JsType::Undefined:
                    case JsType::Null:
                    case JsType::Boolean:
                    case JsType::Number:
                    case JsType::String: {
                        const double before = js_to_number(binding->value);
                        const double after = before + delta;
                        binding->value = JsValue::make_number(after);
                        return JsValue::make_number(update->prefix ? after : before);
                    }
                    case JsType::BigInt: {
                        // `x++` over the digits: the step is an exact ±1n and
                        // the answer before the write is the old value.
                        JsValue before = binding->value;
                        JsValue one = bigint_make(false, {1});
                        JsValue after = delta > 0
                                            ? bigint_add(*before.big_int_value(), *one.big_int_value())
                                            : bigint_sub(*before.big_int_value(), *one.big_int_value());
                        binding->value = after;
                        return update->prefix ? after : before;
                    }
                    case JsType::Object:
                    case JsType::Function:
                    case JsType::NativeFunction:
                    case JsType::Symbol:
                        break;
                }
            }
        } else if (JsObject* global = m_global_object.object_val) {
            if (auto property = global->properties.find(name); property != global->properties.end() &&
                !global->frozen && !(property->flags & PropertyMap::Accessor) &&
                (property->flags & PropertyMap::Writable)) {
                switch (property->second.type) {
                    case JsType::Undefined:
                    case JsType::Null:
                    case JsType::Boolean:
                    case JsType::Number:
                    case JsType::String: {
                        const double before = js_to_number(property->second);
                        const double after = before + delta;
                        property->second = JsValue::make_number(after);
                        return JsValue::make_number(update->prefix ? after : before);
                    }
                    case JsType::BigInt: {
                        JsValue before = property->second;
                        JsValue one = bigint_make(false, {1});
                        JsValue after = delta > 0
                                            ? bigint_add(*before.big_int_value(), *one.big_int_value())
                                            : bigint_sub(*before.big_int_value(), *one.big_int_value());
                        property->second = after;
                        return update->prefix ? after : before;
                    }
                    case JsType::Object:
                    case JsType::Function:
                    case JsType::NativeFunction:
                    case JsType::Symbol:
                        break;
                }
            }
        }
    }
    // The target is resolved once, so `a[i++]++` evaluates `i++` once.
    Reference ref = resolve_reference(update->target.get(), env);
    JsValue old_value = read_reference(ref, env);
    if (old_value.is_object_like()) old_value = js_to_primitive(old_value, JsPrimitiveHint::Number);
    if (old_value.is_bigint()) {
        // ToNumeric: an exact ±1n step for a BigInt — `x++` never rounds it
        // through a double (9007199254740992n++ must stay exact).
        JsValue one = bigint_make(false, {1});
        JsValue after = delta > 0 ? bigint_add(*old_value.big_int_value(), *one.big_int_value())
                                  : bigint_sub(*old_value.big_int_value(), *one.big_int_value());
        write_reference(ref, after, env);
        return update->prefix ? after : old_value;
    }
    double before = js_to_number(old_value);
    double after = before + delta;
    write_reference(ref, JsValue::make_number(after), env);
    return JsValue::make_number(update->prefix ? after : before);
}

JsValue JsInterpreter::eval_member(const MemberExpr* member, const EnvPtr& env) {
    JsValue base = evaluate(member->object.get(), env);
    if (m_chain_short_circuit) return JsValue::make_undefined();
    if (member->optional && base.is_nullish()) {
        m_chain_short_circuit = true;
        return JsValue::make_undefined();
    }
    if (member->private_name) return read_private_member(base, member->property, env);
    return get_member(base, member->property);
}

JsValue JsInterpreter::eval_index(const IndexExpr* index, const EnvPtr& env) {
    JsValue base = evaluate(index->object.get(), env);
    if (m_chain_short_circuit) return JsValue::make_undefined();
    if (index->optional && base.is_nullish()) {
        m_chain_short_circuit = true;
        return JsValue::make_undefined();
    }
    JsValue key = evaluate(index->index.get(), env);
    // Fast path: array[number]. A hole is not one of the array's properties,
    // so it is not an answer here: `[, ][0]` has to reach the prototype with
    // `get_member`, as `HasProperty` says it does. An element still answers
    // without the call, which is the case this path exists for.
    // A host object is excluded: its `[[Get]]` is asked before its elements
    // (JsValue::get_property says so), so an `arguments` with a mapped place
    // must not be read past the mapping — `function (a) { a = 9; return
    // arguments[0] }` reads the parameter through the hook, and this path
    // answered the stale element instead.
    if (key.type == JsType::Number && base.is_array() && !base.object_val->exotic) {
        double n = key.number_val;
        const auto& elements = base.object_val->array_elements;
        if (n >= 0 && n < static_cast<double>(elements.size()) && n == std::floor(n)) {
            const size_t i = static_cast<size_t>(n);
            if (!base.is_array_hole(i)) return elements[i];
        }
    }
    return get_member(base, computed_read_key(base, key));
}

JsValue JsInterpreter::eval_private_in(const PrivateInExpr* private_in, const EnvPtr& env) {
    // `#p in obj`: is this object branded with the name? A private name is not
    // a property, so this is the one way to ask without reading.
    JsValue object = evaluate(private_in->object.get(), env);
    // Only an object can carry a brand: `#p in 1` is a TypeError, not `false`
    // (a private name is not a property, so `in` is not the HasProperty it is
    // for strings).
    if (!object.is_object_like()) {
        js_throw_type_error("Cannot use 'in' operator to search for '" + private_in->name + "' in " +
                            js_describe_thrown(object));
    }
    return JsValue::make_boolean(object.has_private(private_key_for(private_in->name, env)));
}

JsValue JsInterpreter::eval_sequence(const SequenceExpr* sequence, const EnvPtr& env) {
    JsValue last;
    for (const auto& item : sequence->expressions) {
        last = evaluate(item.get(), env);
    }
    return last;
}

JsValue JsInterpreter::eval_array_literal(const ArrayLiteralExpr* literal, const EnvPtr& env) {
    std::vector<JsValue> elements;
    std::vector<size_t> holes;      // an elision is a hole, not an element
    for (const auto& element : literal->elements) {
        if (!element) {
            holes.push_back(elements.size());
            elements.push_back(JsValue::make_undefined());
        } else if (element->kind == NodeKind::Spread) {
            JsValue iterable = evaluate(static_cast<const SpreadExpr*>(element.get())->argument.get(), env);
            js_iterate(iterable, [&](const JsValue& item) {
                elements.push_back(item);
                return true;
            });
        } else {
            elements.push_back(evaluate(element.get(), env));
        }
    }
    JsValue array = JsValue::make_array(elements);
    // `[1, , 3]` has three places and two elements. Marked after the array is
    // made, because a spread in the literal may have added places that shift the
    // ones after it.
    for (size_t index : holes) array.set_array_hole(index);
    return array;
}

JsValue JsInterpreter::eval_template_literal(const TemplateLiteralExpr* literal, const EnvPtr& env) {
    // parts alternates text, substitution, text, ..., text. Position is what
    // tells them apart: a substitution can itself be a literal (`${200000}`,
    // `${true}`), and that has to be converted, not read as if it were a piece
    // of the template's own text.
    const auto& parts = literal->parts;
    std::string result;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i % 2 == 0) {
            result += static_cast<const LiteralExpr*>(parts[i].get())->value.string_val.view();
        } else {
            JsValue part = evaluate(parts[i].get(), env);
            if (part.type == JsType::String) result += part.string_val.view();
            else result += js_to_string(part);
        }
    }
    return JsValue::make_string(result);
}

JsValue JsInterpreter::eval_super_member(const SuperMemberExpr* super_member, const EnvPtr& env) {
    JsValue receiver = lookup_identifier("this", env);
    JsValue key_val;
    if (super_member->computed) key_val = evaluate(super_member->computed.get(), env);
    JsValue base = super_base(env);
    if (base.is_nullish()) {
        std::string message = std::string("Cannot read properties of ") +
            (base.type == JsType::Null ? "null" : "undefined");
        if (super_member->computed) {
            if (!key_val.is_object_like()) message += " (reading '" + js_to_property_key(key_val) + "')";
        } else {
            message += " (reading '" + super_member->property + "')";
        }
        js_throw_type_error(message);
    }
    std::string key = super_member->computed ? js_to_property_key(key_val) : super_member->property;
    return get_with_receiver(base.property_cell(), key, receiver);
}

bool JsInterpreter::eval_truthy(const Expr* expr, const EnvPtr& env) {
    JsValue v;
    eval_into(expr, env, v);
    return v.is_truthy();
}

void JsInterpreter::eval_discard(const Expr* expr, const EnvPtr& env) {
    JsValue v;
    eval_into(expr, env, v);
}

JsValue JsInterpreter::eval_optional_chain(const OptionalChainExpr* expr, const EnvPtr& env) {
    // A short-circuit inside the chain ends the whole chain here.
    FlagScope scope(m_chain_short_circuit, false);
    JsValue value = evaluate(expr->expression.get(), env);
    return m_chain_short_circuit ? JsValue::make_undefined() : value;
}

JsValue JsInterpreter::eval_function_expr(const FunctionExpr* fn_expr, const EnvPtr& env) {
    const auto& node = fn_expr->fn;
    if (!node->name.empty() && !node->is_arrow && !node->is_method) {
        // A named function expression can call itself by name even if nothing
        // outside binds that name.
        auto scope = std::make_shared<JsEnvironment>(env);
        JsValue fn = make_function(node, scope);
        // The inner name of a named function expression is an immutable
        // binding: sloppy writes are ignored and strict writes throw,
        // including writes made by direct eval.
        scope->define_readonly(node->name, fn);
        return fn;
    }
    return make_function(node, env);
}

JsValue JsInterpreter::eval_await_expr(const AwaitExpr* expr, const EnvPtr& env) {
    return eval_await(evaluate(expr->expression.get(), env));
}

JsValue JsInterpreter::eval_regex_expr(const RegexLiteralExpr* regex) {
    return js_regexp_create(regex->pattern, regex->flags);
}

JsValue JsInterpreter::eval_spread_error() {
    js_throw_error(JsErrorKind::SyntaxError, "Unexpected spread element");
}

void JsInterpreter::lookup_identifier_into(const std::string& name, const EnvPtr& env, JsValue& out) {
    if (!try_lookup_identifier(name, env, out, nullptr)) {
        js_throw_error(JsErrorKind::ReferenceError, name + " is not defined");
    }
}

void JsInterpreter::eval_other_into(const Expr* expr, const EnvPtr& env, JsValue& out) {
    switch (expr->kind) {
        case NodeKind::PrivateIn:
            out = eval_private_in(static_cast<const PrivateInExpr*>(expr), env);
            return;
        case NodeKind::OptionalChain:
            out = eval_optional_chain(static_cast<const OptionalChainExpr*>(expr), env);
            return;
        case NodeKind::New:
            out = eval_new(static_cast<const NewExpr*>(expr), env);
            return;
        case NodeKind::ImportCall:
            out = eval_import_call(static_cast<const ImportCallExpr*>(expr), env);
            return;
        case NodeKind::ObjectLiteral:
            out = eval_object_literal(static_cast<const ObjectLiteralExpr*>(expr), env);
            return;
        case NodeKind::ArrayLiteral:
            out = eval_array_literal(static_cast<const ArrayLiteralExpr*>(expr), env);
            return;
        case NodeKind::TemplateLiteral:
            out = eval_template_literal(static_cast<const TemplateLiteralExpr*>(expr), env);
            return;
        case NodeKind::TaggedTemplate:
            out = eval_tagged_template(static_cast<const TaggedTemplateExpr*>(expr), env);
            return;
        case NodeKind::Function:
            out = eval_function_expr(static_cast<const FunctionExpr*>(expr), env);
            return;
        case NodeKind::Class:
            out = define_class(static_cast<const ClassExpr*>(expr)->cls, env);
            return;
        case NodeKind::Regex:
            out = eval_regex_expr(static_cast<const RegexLiteralExpr*>(expr));
            return;
        case NodeKind::Yield:
            out = eval_yield(static_cast<const YieldExpr*>(expr), env);
            return;
        case NodeKind::Await:
            out = eval_await_expr(static_cast<const AwaitExpr*>(expr), env);
            return;
        case NodeKind::SuperCall:
            out = eval_super_call(static_cast<const SuperCallExpr*>(expr), env);
            return;
        case NodeKind::SuperMember:
            out = eval_super_member(static_cast<const SuperMemberExpr*>(expr), env);
            return;
        case NodeKind::NewTarget: {
            auto* binding = env->lookup("%new.target");
            out = binding ? binding->value : undefined_value();
            return;
        }
        case NodeKind::Spread:
            out = eval_spread_error();
            return;
        default:
            out = undefined_value();
            return;
    }
}

void JsInterpreter::eval_into(const Expr* expr, const EnvPtr& env, JsValue& out) {
    // Returning `void` (writing into `out`) and using the destructor-free stack
    // probe where native stack bounds are available lets GCC/Clang emit genuine
    // sibling tail calls (`jmp`) for every hot arm instead of pinning frames
    // behind x86-64 hidden `sret` pointers and `~CallDepthGuard()`.
#if !defined(LITEBIRD_HAVE_STACK_PROBE)
    CallDepthGuard depth_guard(*this);
#endif
    // The probe runs once per call of this walker, not once per loop pass: the
    // `continue` arms (Conditional, Sequence) reuse this very frame, and
    // everything they evaluate goes through a nested `evaluate` that is
    // checked at its own entry (row 110: the re-check ran 3M times in the
    // `call` benchmark for 11M expressions).
#if defined(LITEBIRD_HAVE_STACK_PROBE)
    js_check_stack();
#endif
    for (;;) {
        switch (expr->kind) {
            case NodeKind::Literal: {
                const JsValue& lv = static_cast<const LiteralExpr*>(expr)->value;
                if (out.type <= JsType::Number && lv.type == JsType::Number) [[likely]] {
                    out.type = JsType::Number;
                    out.number_val = lv.number_val;
                    return;
                }
                out = lv;
                return;
            }

            case NodeKind::Identifier: {
                auto* id = static_cast<const IdentifierExpr*>(expr);
                if (id->is_undefined && !JsEnvironment::undefined_shadowed() && !env->has_with_ancestor()) {
                    if (out.type <= JsType::Number) {
                        out.type = JsType::Undefined;
                        return;
                    }
                    out = undefined_value();
                    return;
                }
                lookup_identifier_into(*id, env, out);
                return;
            }

            case NodeKind::Binary: {
                auto* binary = static_cast<const BinaryExpr*>(expr);
                if (binary->left_chain >= 8) {
                    out = eval_binary_chain(binary, env);
                    return;
                }
                if (binary->op == JsTokenType::PipePipe || binary->op == JsTokenType::AmpAmp ||
                    binary->op == JsTokenType::Nullish) {
                    eval_binary_short_circuit_into(binary, env, out);
                    return;
                }
                eval_binary_expr_into(binary, env, out);
                return;
            }

            case NodeKind::Unary:
                out = eval_unary(static_cast<const UnaryExpr*>(expr), env);
                return;

            case NodeKind::Assign:
                out = eval_assign(static_cast<const AssignExpr*>(expr), env);
                return;

            case NodeKind::Update:
                out = eval_update(static_cast<const UpdateExpr*>(expr), env);
                return;

            case NodeKind::Member:
                out = eval_member(static_cast<const MemberExpr*>(expr), env);
                return;

            case NodeKind::Index:
                out = eval_index(static_cast<const IndexExpr*>(expr), env);
                return;

            case NodeKind::Conditional: {
                auto* cond = static_cast<const ConditionalExpr*>(expr);
                expr = eval_truthy(cond->test.get(), env) ? cond->consequent.get() : cond->alternate.get();
                continue;
            }

            case NodeKind::Sequence: {
                auto* seq = static_cast<const SequenceExpr*>(expr);
                if (seq->expressions.empty()) {
                    out = undefined_value();
                    return;
                }
                const size_t last = seq->expressions.size() - 1;
                for (size_t i = 0; i < last; ++i) {
                    eval_discard(seq->expressions[i].get(), env);
                }
                expr = seq->expressions[last].get();
                continue;
            }

            case NodeKind::Call:
                eval_call_into(static_cast<const CallExpr*>(expr), env, out);
                return;

            default:
                eval_other_into(expr, env, out);
                return;
        }
    }
}

JsValue JsInterpreter::evaluate(const Expr* expr, const EnvPtr& env) {
    JsValue out;
    eval_into(expr, env, out);
    return out;
}

// ---------------------------------------------------------------------------
// Legacy entry point
// ---------------------------------------------------------------------------

JsValue JsInterpreter::execute(const AstNode* node, std::shared_ptr<JsEnvironment> env) {
    if (!node) return JsValue::make_undefined();
    EnvScope env_scope(env);

    switch (node->kind) {
        case NodeKind::FunctionNode:
        case NodeKind::ClassNode:
            return JsValue::make_undefined();
        default:
            break;
    }

    if (auto* stmt = dynamic_cast<const Stmt*>(node)) {
        Frame frame;
        frame.track_completion = true;
        Flow flow;
        if (stmt->kind == NodeKind::Block) {
            auto* block = static_cast<const BlockStmt*>(stmt);
            declare_lexicals(block->lexical_decls, env);
            hoist_functions(block->functions, env);
            flow = exec_list(block->statements, env, frame);
        } else {
            flow = exec(stmt, env, frame);
        }
        if (flow == Flow::Return) return std::move(frame.return_value);
        return frame.completion_empty ? JsValue::make_undefined() : std::move(frame.completion);
    }
    if (auto* expr = dynamic_cast<const Expr*>(node)) return evaluate(expr, env);
    return JsValue::make_undefined();
}

} // namespace litebird
