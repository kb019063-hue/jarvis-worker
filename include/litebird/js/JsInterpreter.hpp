#pragma once

#include "litebird/js/JsValue.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/JsParser.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/BytecodeCompiler.hpp"
#include "litebird/js/VM.hpp"
#include "litebird/dom/Document.hpp"
#include "litebird/common/StackLimit.hpp"
#include <atomic>
#include <unordered_map>
#include <memory>
#include <string>

namespace litebird {

namespace dom {
struct Realm;
}

enum class AsyncGenReqKind;
struct GeneratorData;

/// One lexical scope: a function activation, a block, or the global scope.
///
/// Bindings live in a small vector because most scopes hold a handful of
/// names; the global scope, which holds a hundred or more, gets an index.
class JsEnvironment : public std::enable_shared_from_this<JsEnvironment> {
public:
    struct Binding {
        std::string name;
        JsValue value;
        bool is_const{false};
        /// A non-writable property of the global object (`undefined`, `NaN`,
        /// `Infinity`): assigning to it does nothing in sloppy code and throws
        /// in strict code, and it cannot be redeclared.
        bool is_readonly{false};
        /// Declared with `let`, `const` or `class`. In the global scope such
        /// a binding is visible to every script and is not a property of the
        /// global object: `let x = 1; window.x` is undefined.
        bool is_lexical{false};
        /// False while a lexical binding (`let`, `const`, `class`, or a
        /// non-simple parameter) or a derived constructor's `this` is in its
        /// Temporal Dead Zone before initialisation.
        bool is_initialized{true};
        /// True for bindings created by a sloppy direct `eval` in a local
        /// function scope (§19.2.1.1.1), which `delete x` may remove.
        bool is_deletable{false};
        /// True for a declaration the engine made before any script ran: a
        /// library global (`Object`, `Math`), a host global (`console`,
        /// `setTimeout`) or one of `undefined`/`NaN`/`Infinity`. §9.1.1.4
        /// makes every one of those a non-enumerable property of the global
        /// object, which is what tells them from a `var`, whose property is
        /// enumerable. It does *not* make them all non-configurable: see
        /// `is_permanent_global`.
        bool is_builtin{false};
        /// True for `undefined`, `NaN` and `Infinity` — §18.1.1-§18.1.3 make
        /// those three `{writable: false, enumerable: false, configurable:
        /// false}`. Every other built-in is configurable, and deleting one
        /// has to take its binding with it or the bare name would still
        /// resolve to a global this interpreter no longer has.
        bool is_permanent{false};
    };

    enum class AssignResult { Ok, NotFound, Const, ReadOnly, Uninitialized };

    /// True once any scope other than a global one has declared a binding
    /// named `undefined`. Until then every use of that name means the global,
    /// whose value cannot change, so the evaluator skips the lookup.
    static bool undefined_shadowed() { return s_undefined_shadowed.load(std::memory_order_relaxed); }

    explicit JsEnvironment(std::shared_ptr<JsEnvironment> parent = nullptr)
        : m_parent(std::move(parent)), m_is_var_scope(!m_parent),
          m_has_with_ancestor(m_parent ? m_parent->m_has_with_ancestor : false),
          m_agent(Heap::current_agent()) {
        register_scope();
    }

    /// Creates an Object Environment Record with `[[IsWithEnvironment]] = true`
    /// (ECMA-262 §9.1.1.2 / §14.11). Not a variable scope: `var` hoists past it.
    static std::shared_ptr<JsEnvironment> make_with_scope(std::shared_ptr<JsEnvironment> parent, JsValue object) {
        auto scope = std::make_shared<JsEnvironment>(std::move(parent));
        scope->m_is_with_scope = true;
        scope->m_has_with_ancestor = true;
        scope->m_with_object = std::move(object);
        return scope;
    }

    bool is_with_scope() const { return m_is_with_scope; }
    bool has_with_ancestor() const { return m_has_with_ancestor; }
    JsValue& with_object() { return m_with_object; }
    const JsValue& with_object() const { return m_with_object; }
    ~JsEnvironment() {
        unregister_scope();
        // A scope owns its parent. Let go of a run of parents that only this
        // chain keeps alive in a loop, not by one destructor calling the next.
        std::shared_ptr<JsEnvironment> parent = std::move(m_parent);
        while (parent && parent.use_count() == 1) {
            std::shared_ptr<JsEnvironment> next = std::move(parent->m_parent);
            parent = std::move(next);       // the old parent dies here, already detached
        }
    }
    JsEnvironment(const JsEnvironment&) = delete;
    JsEnvironment& operator=(const JsEnvironment&) = delete;

    /// Every scope of `agent` that exists right now, each kept alive by the
    /// returned pointer. The collector starts from this list: a scope can be
    /// garbage (a closure and its scope referring to each other) without any
    /// object pointing at it.
    static void snapshot(uint32_t agent, std::vector<std::shared_ptr<void>>& out) {
        RegistryLock lock;
        out.reserve(out.size() + s_registry_size);
        for (JsEnvironment* scope = s_registry_head; scope; scope = scope->m_registry_next) {
            if (scope->m_agent != agent) continue;
            // A scope whose last owner has just let go is skipped.
            if (auto owner = scope->weak_from_this().lock()) out.push_back(std::move(owner));
        }
    }

    /// Drops every binding. Used by the collector on scopes nothing can reach.
    void clear_bindings() {
        m_with_object = JsValue::make_undefined();
        if (m_bindings.empty() && !m_frame_owner) return;
        std::vector<Binding> dropped = std::move(m_bindings);
        m_bindings.clear();
        m_index.clear();
        m_frame_owner = nullptr;
        m_frame_slot_count = 0;
    }

    /// Declares `name` in this scope, replacing an existing declaration.
    void define(const std::string& name, JsValue value) {
        Binding* existing = find_own(name);
        if (existing) {
            if (existing->is_readonly) return;
            existing->value = std::move(value);
            existing->is_const = false;
            existing->is_lexical = false;
            existing->is_initialized = true;
            return;
        }
        add(name, std::move(value), false, false, true);
    }

    /// Declares `name` when the caller has already verified it is not yet own.
    void define_fresh(const std::string& name, JsValue value) {
        add(name, std::move(value), false, false, true);
    }

    /// Re-initialises a recycled empty scope for a new call or lexical block.
    /// A frame a previous call left here keeps its binding *names* (only the
    /// values were dropped at release), so a scope taken for anything but the
    /// same call's frame wipes them first: a block or a catch must not meet
    /// another function's parameters.
    void reset_for_reuse(std::shared_ptr<JsEnvironment> parent, bool is_var_scope, bool is_strict) {
        drop_frame();
        m_parent = std::move(parent);
        m_is_var_scope = is_var_scope;
        m_is_parameter_scope = false;
        m_is_with_scope = false;
        m_has_with_ancestor = m_parent ? m_parent->m_has_with_ancestor : false;
        is_simple_catch = false;
        gc_epoch = 0;
        strict_mode = is_strict ? 1 : 0;
        this_binding = ThisBinding::NotDerived;
    }

    /// Takes `parent` and the mode words for a kept frame whose binding names
    /// stay: the next call's FrameBinder overwrites the slots in place, so
    /// only what reset_for_reuse would clear is cleared here, and the
    /// bindings are left alone.
    void adopt_frame_for_reuse(std::shared_ptr<JsEnvironment> parent, bool is_var_scope,
                               bool is_strict) {
        m_parent = std::move(parent);
        m_is_var_scope = is_var_scope;
        m_is_parameter_scope = false;
        m_is_with_scope = false;
        m_has_with_ancestor = m_parent ? m_parent->m_has_with_ancestor : false;
        is_simple_catch = false;
        gc_epoch = 0;
        strict_mode = is_strict ? 1 : 0;
        this_binding = ThisBinding::NotDerived;
    }

    /// Releases every binding and parent pointer while keeping `m_bindings`'s
    /// heap capacity so the next small call reuses the buffer without malloc
    /// or touching the global scope registry lock.
    void clear_for_pool() {
        // A call frame keeps its binding names: the next call of the same
        // function overwrites the slots in place, and no string is copied and
        // no binding re-constructed for it. The values go — they may hold
        // objects the collector would otherwise keep alive for the pool's
        // lifetime. A scope that was no call frame loses everything.
        if (m_frame_owner) {
            for (Binding& binding : m_bindings) binding.value = JsValue::make_undefined();
            if (!m_index.empty()) m_index.clear();
        } else {
            m_bindings.clear();
        }
        m_with_object = JsValue::make_undefined();
        m_global_object_value = JsValue::make_undefined();
        m_is_var_scope = false;
        m_is_parameter_scope = false;
        m_is_with_scope = false;
        m_has_with_ancestor = false;
        is_simple_catch = false;
        gc_epoch = 0;
        strict_mode = -1;
        this_binding = ThisBinding::NotDerived;
        std::shared_ptr<JsEnvironment> parent = std::move(m_parent);
        while (parent && parent.use_count() == 1) {
            std::shared_ptr<JsEnvironment> next = std::move(parent->m_parent);
            parent = std::move(next);
        }
    }

    uint32_t agent() const { return m_agent; }

    /// The call frame this scope last held: the function node that shaped its
    /// bindings, and how many bindings that shape made. Only a hint — a new
    /// call re-checks every binding name against what it is about to write,
    /// so a stale owner (the AST of an unloaded script or a collected
    /// `new Function` whose address a new node reused) falls back to the
    /// ordinary rebuild and nothing is wrong.
    const void* m_frame_owner{nullptr};
    std::size_t m_frame_slot_count{0};

    /// True when this scope can take `owner`'s frame again: it last was that
    /// frame, holds exactly the bindings that frame shaped (an `eval` in the
    /// body, or a `delete` of one, adds or removes some), and stayed a plain
    /// record — no hash index (a frame of more than 16 bindings never pools),
    /// no masked places, no catch name.
    bool frame_reusable(const void* owner) const {
        return m_frame_owner == owner && owner != nullptr &&
               m_bindings.size() == m_frame_slot_count && m_index.empty() && m_masked.empty() &&
               simple_catch_name.empty();
    }

    /// Forgets a kept frame: the bindings go with their names.
    void drop_frame() {
        if (m_frame_owner) {
            m_bindings.clear();
            if (!m_index.empty()) m_index.clear();
            m_frame_owner = nullptr;
            m_frame_slot_count = 0;
        }
    }

    void frame_done(const void* owner, std::size_t slot_count) {
        // The frame this call shaped is what the next one must meet: drop any
        // bindings a body or an `eval` appended after the slots, and refuse
        // the frame if any slot went missing.
        if (m_bindings.size() > slot_count) {
            m_bindings.erase(m_bindings.begin() + static_cast<std::ptrdiff_t>(slot_count),
                             m_bindings.end());
        }
        if (m_bindings.size() != slot_count) {
            m_frame_owner = nullptr;
            m_frame_slot_count = 0;
            return;
        }
        m_frame_owner = owner;
        m_frame_slot_count = slot_count;
    }
    Binding& frame_slot(std::size_t i) { return m_bindings[i]; }
    const Binding& frame_slot(std::size_t i) const { return m_bindings[i]; }

    /// The binding at `slot` of the frame `owner` shaped — the one way a
    /// slot hint is honoured. The owner must be the frame's own (`this is
    /// the environment that FunctionNode shaped, in the slot order
    /// `frame_done` sealed), and the slot must exist. A frame's planned
    /// region never moves after the shape is written: a sloppy direct
    /// `eval` only appends bindings after it, and what `delete` may take —
    /// a binding `eval` made — sits in that appended region, so a captured
    /// index stays the same name for as long as the owner matches. An
    /// environment a different node took from the pool has its owner
    /// cleared (`reset_for_reuse`) or replaced, and every hint against it
    /// misses.
    Binding* frame_slot_hint(const void* owner, std::uint32_t slot) {
        if (owner && m_frame_owner == owner && slot < m_bindings.size()) return &m_bindings[slot];
        return nullptr;
    }

    /// The index of a binding this environment owns — what a slot hint
    /// captures. The caller passes what `find_own` answered for the same
    /// name, so the answer is never `end()`.
    std::uint32_t own_index(const Binding* binding) const {
        return static_cast<std::uint32_t>(binding - m_bindings.data());
    }

    /// True when `name` is already one of the frame slots written so far —
    /// a second `var` of the same name, or a parameter named like an earlier
    /// one, overwrites its place instead of taking a new one.
    bool frame_has_slot(const std::string& name, std::size_t written) const {
        for (std::size_t i = 0; i < written; ++i) {
            if (m_bindings[i].name == name) return true;
        }
        return false;
    }

    bool is_recyclable(std::size_t max_capacity) const {
        return !m_is_with_scope && m_bindings.capacity() <= max_capacity && m_index.empty() &&
               m_masked.empty() && simple_catch_name.empty();
    }

    /// Declares a name a running script created, as opposed to one the engine
    /// declared before any script ran. A sloppy assignment to an undeclared
    /// name (`zz = 3`) makes such a property, and §9.1.1.4 has it
    /// `{writable: true, enumerable: true, configurable: true}` — the exact
    /// opposite of a built-in, which is why the distinction has to be made
    /// where the name is created rather than assumed from "the engine's
    /// environment holds it". `define` is used for both, so it cannot say;
    /// this says.
    void define_script_global(const std::string& name, JsValue value) {
        define(name, std::move(value));
        if (Binding* binding = find_own(name)) binding->is_builtin = false;
    }

    /// See Binding::is_lexical.
    void mark_lexical(const std::string& name) {
        if (Binding* binding = find_own(name)) binding->is_lexical = true;
    }

    /// Creates an uninitialised lexical binding in this scope's TDZ.
    void declare_lexical(const std::string& name, bool is_const) {
        Binding* existing = find_own(name);
        if (existing) {
            if (existing->is_readonly) return;
            existing->value = JsValue::make_undefined();
            existing->is_const = is_const;
            existing->is_lexical = true;
            existing->is_initialized = false;
            return;
        }
        add(name, JsValue::make_undefined(), is_const, true, false);
    }

    /// Initialises a lexical binding (declared earlier via declare_lexical, or
    /// created on demand in this scope).
    void initialize_lexical(const std::string& name, JsValue value, bool is_const) {
        Binding* existing = find_own(name);
        if (existing) {
            if (existing->is_readonly) return;
            existing->value = std::move(value);
            existing->is_const = is_const;
            existing->is_lexical = true;
            existing->is_initialized = true;
            return;
        }
        add(name, std::move(value), is_const, true, true);
    }

    /// Marks an existing own binding (such as a derived constructor's `this`)
    /// uninitialised until `super(...)` binds it.
    void mark_uninitialized(const std::string& name) {
        if (Binding* binding = find_own(name)) binding->is_initialized = false;
    }

    void define_const(const std::string& name, JsValue value) {
        Binding* existing = find_own(name);
        if (existing) {
            if (existing->is_readonly) return;
            existing->value = std::move(value);
            existing->is_const = true;
            existing->is_initialized = true;
            return;
        }
        add(name, std::move(value), true, false, true);
    }

    /// Declares a non-writable global such as `undefined`.
    void define_readonly(const std::string& name, JsValue value) {
        define(name, std::move(value));
        if (Binding* b = find_own(name)) b->is_readonly = true;
    }

    Binding* find_own(const std::string& name) {
        if (m_bindings.size() > kIndexThreshold) {
            auto it = m_index.find(name);
            return it == m_index.end() ? nullptr : &m_bindings[it->second];
        }
        for (auto& b : m_bindings) {
            if (b.name == name) return &b;
        }
        return nullptr;
    }

    bool has_own(const std::string& name) const {
        return const_cast<JsEnvironment*>(this)->find_own(name) != nullptr;
    }

    /// Every binding this environment owns, in declaration order, with the
    /// ones a `let`/`const`/`class` made left out when `properties_only`:
    /// those are not properties of the global object (§9.1.1.4), and the
    /// global object is the only caller. `enumerable_only` drops the
    /// built-ins, whose properties are non-enumerable, leaving what a script
    /// declared. There was no way to ask before — `find_own` answers one name
    /// — which is why the global object could find what it could not list.
    std::vector<std::string> own_names(bool properties_only, bool enumerable_only) const {
        std::vector<std::string> names;
        names.reserve(m_bindings.size());
        for (const Binding& binding : m_bindings) {
            if (properties_only && binding.is_lexical) continue;
            if (enumerable_only && binding.is_builtin) continue;
            names.push_back(binding.name);
        }
        return names;
    }

    /// Marks every binding this environment already owns as a built-in. Called
    /// once, at the end of the interpreter's construction, when the
    /// environment holds exactly what the engine declared and no script has
    /// run — so what it covers is exactly the set §9.1.1.4 calls built-in.
    void mark_all_builtin() {
        for (Binding& binding : m_bindings) binding.is_builtin = true;
    }

    /// Marks a name this environment already owns as one of the three
    /// permanent values (§18.1.1-§18.1.3), the only engine globals that are
    /// not configurable.
    void mark_permanent(const std::string& name) {
        if (Binding* binding = find_own(name)) binding->is_permanent = true;
    }

    /// Whether a name this environment owns is one §9.1.1.4 makes
    /// non-configurable: the three permanent values, and a declaration a
    /// script's own `var`/`function` made at the top level. Everything the
    /// engine declares is configurable — §18's table says of RangeError and
    /// of Math exactly what it says of Array, "configurable: true" — and a
    /// binding a sloppy direct `eval` made is configurable too, so `delete`
    /// takes it away.
    bool is_configurable_binding(const Binding& binding) const {
        // Only the two kinds §9.1.1.4 names are not: the permanent values and
        // a top-level declaration. Everything else — a library global, an
        // implicit global, a `eval`-made name — is.
        //
        // This read `if (!binding.is_builtin) return binding.is_deletable;`
        // and that was wrong in the one case it was written for: an implicit
        // global is not a built-in *and* not deletable-by-`is_deletable`
        // (which marks what a sloppy `eval` made), so it answered `false` and
        // `zz = 3` could not be deleted. A three-way table written as two
        // branches looks right from either side and is wrong from the third.
        // A lexical binding is not a property of the global object at all
        // (§9.1.1.4's separate Object and Declarative record), so nothing can
        // make it configurable: `delete` on one answers `false` and leaves it,
        // which is Node's answer to a top-level `let x = 1; delete x`.
        if (binding.is_lexical) return false;
        return !binding.is_permanent;
    }

    /// The name a global `let`/`const`/`class` shadows, once it has shadowed
    /// it: §9.1.1.4 has such a declaration shadow rather than replace, so the
    /// built-in property has to come back when the declaration goes away.
    /// A binding keeps no value of its own here — the caller's `define`
    /// masked it — so this remembers only which names are masked.
    void note_masked(const std::string& name, JsValue value) {
        m_masked.emplace_back(name, std::move(value));
    }

    /// Answers a masked name with whatever it was before the declaration
    /// masked it, and gets rid of it.
    bool take_masked(const std::string& name, JsValue& out) {
        for (size_t i = 0; i < m_masked.size(); ++i) {
            if (m_masked[i].first != name) continue;
            out = m_masked[i].second;
            m_masked.erase(m_masked.begin() + static_cast<std::vector<std::pair<std::string, JsValue>>::difference_type>(i));
            return true;
        }
        return false;
    }

    bool remove_own(const std::string& name) {
        for (size_t i = 0; i < m_bindings.size(); ++i) {
            if (m_bindings[i].name == name) {
                m_bindings.erase(m_bindings.begin() + static_cast<std::vector<Binding>::difference_type>(i));
                m_index.clear();
                if (m_bindings.size() > kIndexThreshold) {
                    for (size_t k = 0; k < m_bindings.size(); ++k) {
                        m_index[m_bindings[k].name] = static_cast<uint32_t>(k);
                    }
                }
                return true;
            }
        }
        return false;
    }

    /// Finds `name` in this scope or an enclosing one.
    Binding* lookup(const std::string& name) {
        for (JsEnvironment* env = this; env; env = env->m_parent.get()) {
            if (Binding* b = env->find_own(name)) return b;
        }
        return nullptr;
    }

    /// Assigns to an existing binding without ever creating one.
    AssignResult try_assign(const std::string& name, const JsValue& value) {
        Binding* b = lookup(name);
        if (!b) return AssignResult::NotFound;
        if (!b->is_initialized) return AssignResult::Uninitialized;
        if (b->is_const) return AssignResult::Const;
        if (b->is_readonly) return AssignResult::ReadOnly;
        b->value = value;
        return AssignResult::Ok;
    }

    /// Function and global environments are variable environments. Lexical
    /// block, catch and loop environments deliberately are not.
    void mark_var_scope() { m_is_var_scope = true; }
    /// The parameter environment of an ordinary (non-arrow) function whose
    /// parameter list is not simple (§10.2.11): the environment its
    /// initializers run in, and the one carrying the function's `arguments`
    /// object binding in the standard's model. EvalDeclarationInstantiation
    /// (§19.2.1.4) refuses a sloppy direct eval's `var`/`function`
    /// declaration of `arguments` from here (Phase 1694); an arrow's
    /// parameter environment is not marked, having no `arguments` object.
    void mark_parameter_scope() { m_is_parameter_scope = true; }
    bool is_parameter_scope() const { return m_is_parameter_scope; }
    std::shared_ptr<JsEnvironment> var_scope() {
        auto scope = shared_from_this();
        while (scope->m_parent && !scope->m_is_var_scope) scope = scope->m_parent;
        return scope;
    }
    void hoist_var(const std::string& name) {
        auto scope = var_scope();
        if (!scope->has_own(name)) {
            scope->define(name, JsValue::make_undefined());
            // §9.1.1.4: a `var` or function declaration a script makes at the
            // top level is a non-configurable property of the global object,
            // so `delete globalThis.fn` is `false` — and in strict code a
            // TypeError. This is the one kind of engine-defined global the
            // standard does make non-configurable, along with
            // `undefined`/`NaN`/`Infinity`; a sloppy assignment that creates
            // the name instead (`zz = 3`) goes through `assign` below and
            // stays configurable.
            if (Binding* binding = scope->find_own(name)) binding->is_permanent = true;
        }
    }

    /// Legacy assignment: creates the binding in the outermost scope when the
    /// name is not declared anywhere (sloppy-mode implicit global).
    bool assign(const std::string& name, JsValue value) {
        if (Binding* b = lookup(name)) {
            if (!b->is_readonly) b->value = std::move(value);
            return true;
        }
        JsEnvironment* root = this;
        while (root->m_parent) root = root->m_parent.get();
        root->define(name, std::move(value));
        return true;
    }

    /// Legacy read: undefined when the name is not declared.
    JsValue get(const std::string& name) const {
        if (const Binding* b = const_cast<JsEnvironment*>(this)->lookup(name)) return b->value;
        if (m_global_object_value.is_object_like() && m_global_object_value.object_val) {
            auto it = m_global_object_value.object_val->properties.find(name);
            if (it != m_global_object_value.object_val->properties.end() && !(it->flags & PropertyMap::Accessor)) {
                return it->second;
            }
        }
        return JsValue::make_undefined();
    }

    /// The global object this scope is the record of, held for the legacy
    /// `get` above: a top-level `var` of a script is a property of the global
    /// object (non-configurable, `hoist_var` makes it), not a binding here,
    /// so the record alone cannot answer for it. It used to be found through
    /// the `globalThis` binding's value, which the Web IDL [Global] member
    /// move takes off the record — the accessor on the object itself is the
    /// one `delete` can take away, and a binding behind it would come apart
    /// from the property exactly as `document` did.
    void set_global_object(JsValue value) { m_global_object_value = std::move(value); }
    /// What the collector's environment walk marks; see environment_trace.
    const JsValue& global_object_value() const { return m_global_object_value; }

    /// True on a simple `catch (e)` scope (ECMA-262 Annex B.3.5), where
    /// sloppy `eval("var e")` may still hoist without colliding with `e`.
    bool is_simple_catch{false};
    std::string simple_catch_name;

    std::shared_ptr<JsEnvironment> parent() const { return m_parent; }
    JsEnvironment* parent_raw() const { return m_parent.get(); }
    std::vector<Binding>& bindings() { return m_bindings; }
    const std::vector<Binding>& bindings() const { return m_bindings; }
    void reserve_bindings(std::size_t capacity) { m_bindings.reserve(capacity); }

    void collect_roots(std::vector<JsValue*>& roots) {
        if (m_is_with_scope) roots.push_back(&m_with_object);
        for (auto& b : m_bindings) {
            roots.push_back(&b.value);
        }
        if (m_parent) {
            m_parent->collect_roots(roots);
        }
    }

    /// The collection in which this scope was last traced; stops the collector
    /// from walking a scope shared by many closures more than once.
    uint64_t gc_epoch{0};

    /// Whether code running directly in this scope is strict: 1 strict,
    /// 0 sloppy, -1 inherit from the enclosing scope. Set on function, class
    /// and program scopes.
    int8_t strict_mode{-1};

    bool is_strict() const {
        for (const JsEnvironment* env = this; env; env = env->m_parent.get()) {
            if (env->strict_mode >= 0) return env->strict_mode == 1;
        }
        return false;
    }

    /// In the scope of a derived class's constructor: has `super(...)`
    /// returned? That is the moment `this` is bound, and it happens once: to
    /// the object the constructor was entered with, or to another that the
    /// parent's constructor gave back. Every other scope is NotDerived.
    enum class ThisBinding : uint8_t { NotDerived, Unbound, Bound, BoundToAnother };
    ThisBinding this_binding{ThisBinding::NotDerived};

    /// The scope of the derived constructor that code in this scope belongs
    /// to, through the blocks and arrow functions in between; null outside
    /// one. `super(...)` binds `this` there.
    JsEnvironment* derived_constructor_scope() {
        for (JsEnvironment* env = this; env; env = env->m_parent.get()) {
            if (env->this_binding != ThisBinding::NotDerived) return env;
        }
        return nullptr;
    }

private:
    static constexpr size_t kIndexThreshold = 16;

    void add(const std::string& name, JsValue value, bool is_const, bool is_lexical, bool is_initialized) {
        if (m_parent && name.size() == 9 && name == "undefined") {
            s_undefined_shadowed.store(true, std::memory_order_relaxed);
        }
        m_bindings.push_back(Binding{name, std::move(value), is_const, false, is_lexical, is_initialized});
        if (m_bindings.size() == kIndexThreshold + 1) {
            for (size_t i = 0; i < m_bindings.size(); ++i) m_index[m_bindings[i].name] = static_cast<uint32_t>(i);
        } else if (m_bindings.size() > kIndexThreshold + 1) {
            m_index[name] = static_cast<uint32_t>(m_bindings.size() - 1);
        }
    }


    // All live scopes, as an intrusive list. Scopes are created and destroyed
    // on every call, so the lock is a spin lock: it is held for a few
    // instructions and only ever contended by a worker thread.
    struct RegistryLock {
        RegistryLock() { while (s_registry_lock.test_and_set(std::memory_order_acquire)) {} }
        ~RegistryLock() { s_registry_lock.clear(std::memory_order_release); }
    };
    void register_scope() {
        RegistryLock lock;
        m_registry_next = s_registry_head;
        if (s_registry_head) s_registry_head->m_registry_prev = this;
        s_registry_head = this;
        ++s_registry_size;
    }
    void unregister_scope() {
        RegistryLock lock;
        if (m_registry_prev) m_registry_prev->m_registry_next = m_registry_next;
        else s_registry_head = m_registry_next;
        if (m_registry_next) m_registry_next->m_registry_prev = m_registry_prev;
        --s_registry_size;
    }
    static inline std::atomic_flag s_registry_lock = ATOMIC_FLAG_INIT;
    static inline JsEnvironment* s_registry_head = nullptr;
    static inline size_t s_registry_size = 0;
    static inline std::atomic<bool> s_undefined_shadowed{false};

    std::shared_ptr<JsEnvironment> m_parent;
    bool m_is_var_scope{false};
    bool m_is_parameter_scope{false};
    bool m_is_with_scope{false};
    bool m_has_with_ancestor{false};
    uint32_t m_agent{0};
    JsValue m_with_object;
    JsEnvironment* m_registry_prev{nullptr};
    JsEnvironment* m_registry_next{nullptr};
    std::vector<Binding> m_bindings;
    std::unordered_map<std::string, uint32_t> m_index;
    /// Each built-in a script's own top-level `let`/`const`/`class` masked,
    /// with the value that has to come back when the declaration goes away.
    std::vector<std::pair<std::string, JsValue>> m_masked;
    JsValue m_global_object_value;
};

/// Kept for source compatibility. The interpreter no longer throws this:
/// `return` is a completion value, not a C++ exception.
class ReturnException {
public:
    JsValue value;
    explicit ReturnException(JsValue v) : value(std::move(v)) {}
};

using EnvPtr = std::shared_ptr<JsEnvironment>;

/// Writes the call slots of a pooled function frame in order. When the scope
/// was last the same function's frame, `put` overwrites the slots in place —
/// each write re-checks the name it is about to write, so a stale or reshaped
/// frame cannot be written through the wrong name — and no `std::string` is
/// copied and no binding re-constructed for the call. Otherwise the writes go
/// through the ordinary `define_fresh`, building the frame as before. Either
/// way the slot order is the call's own, and `finish` records the shape the
/// next call of this function will re-check.
class FrameBinder {
public:
    FrameBinder(const EnvPtr& env, const void* owner, bool reused)
        : m_envptr(env), m_env(*env), m_owner(owner), m_reused(reused) {}

    void put(const std::string& name, JsValue value) {
        for (std::size_t i = 0; i < m_written; ++i) {
            JsEnvironment::Binding& slot = m_env.frame_slot(i);
            if (slot.name == name) {
                slot.value = std::move(value);
                slot.is_const = false;
                slot.is_lexical = false;
                slot.is_initialized = true;
                return;
            }
        }
        if (m_reused && m_written < m_env.bindings().size()) {
            JsEnvironment::Binding& slot = m_env.frame_slot(m_written);
            slot.name = name;
            slot.value = std::move(value);
            slot.is_const = false;
            slot.is_lexical = false;
            slot.is_initialized = true;
        } else {
            m_env.define_fresh(name, std::move(value));
        }
        ++m_written;
    }

    bool has_own(const std::string& name) const { return m_env.frame_has_slot(name, m_written); }

    JsEnvironment& env() { return m_env; }
    const EnvPtr& env_ptr() const { return m_envptr; }

    void finish() { m_env.frame_done(m_owner, m_written); }

private:
    const EnvPtr& m_envptr;
    JsEnvironment& m_env;
    const void* m_owner;
    bool m_reused;
    std::size_t m_written{0};
};

class JsInterpreter {
public:
    explicit JsInterpreter(std::shared_ptr<Document> doc = nullptr);
    ~JsInterpreter();

    JsInterpreter(const JsInterpreter&) = delete;
    JsInterpreter& operator=(const JsInterpreter&) = delete;

    /// JS call-depth ceiling, used only where native stack bounds cannot be
    /// queried (see StackLimit.hpp). A JS call costs several native frames in
    /// the AST interpreter and the cost per frame swings ~12x between an -O2
    /// and an AddressSanitizer build, so depth is bounded by the remaining
    /// stack and this value is just a backstop.
    static constexpr int kMaxCallDepth = 20000;

    /// Runs a script. A syntax error or an uncaught exception is reported on
    /// stderr as "Uncaught ..." and the result is undefined; see
    /// last_eval_failed(). The script never runs twice and never runs
    /// partially past a syntax error.
    JsValue eval(std::string_view source);
    /// Same as eval(). Kept because callers and tests use both names.
    JsValue eval_ast(std::string_view source);
    /// Experimental: compiles to bytecode and runs it on the VM. Throws if the
    /// compiler does not support a construct. Not used by eval().
    JsValue eval_bytecode(std::string_view source);
    std::shared_ptr<BytecodeFunction> compile_to_bytecode(std::string_view source);

    /// Runs a script and lets exceptions propagate to the caller as JsThrow.
    JsValue run(std::string_view source);

    /// Parses and instantiates a transformed ES module body that uses top-level
    /// `await` (ECMA-262 §16.2.1.6.4–5). Hoists `var` and `function` bindings,
    /// creates lexical TDZ slots, installs live getter accessors on
    /// `exports_obj`, and returns a zero-argument callable whose invocation runs
    /// the body synchronously up to its first `await` and returns a Promise.
    JsValue instantiate_async_module(
        const std::string& body_source,
        const JsValue& imports_obj,
        const JsValue& exports_obj,
        const std::vector<std::pair<std::string, std::string>>& export_bindings);

    using ScriptOrModuleRecord = JsValue::ScriptOrModuleRecord;
    /// The import attributes of a dynamic `import()` call (namespace-scope
    /// `litebird::ImportAttributes`, declared in JsOps.hpp).
    using ImportAttributes = litebird::ImportAttributes;
    using DynamicImportHandler =
        std::function<JsValue(const std::string& specifier, const ImportAttributes& attributes,
                              const ScriptOrModuleRecord& referrer)>;

    /// Installs or clears the host `HostLoadImportedModule` hook for dynamic
    /// `import(specifier)` (ECMA-262 §13.3.12, HTML §8.1.6.4).
    void set_dynamic_import_handler(DynamicImportHandler handler) {
        m_dynamic_import_handler = std::move(handler);
    }

    /// ECMA-262 §9.4.1 GetActiveScriptOrModule(): walks down the active script
    /// and function execution stack to the nearest non-null ScriptOrModule.
    ScriptOrModuleRecord active_script_or_module() const;
    bool push_script_or_module(const ScriptOrModuleRecord& record);
    void pop_script_or_module();
    JsValue finish_dynamic_import(const std::string& specifier, bool has_options,
                                  const JsValue& options,
                                  const ScriptOrModuleRecord& referrer) const;
    static JsValue finish_dynamic_import_with(const std::string& specifier, bool has_options,
                                              const JsValue& options,
                                              const ScriptOrModuleRecord& referrer,
                                              const DynamicImportHandler& handler);

    /// RAII guard pushing a ScriptOrModuleRecord for the duration of a classic
    /// script, module body, function call, or resumed generator/coroutine step.
    /// Elides the push (and `base_url` string copy) when the top of the stack
    /// already carries the identical record, or when pushing an empty record on
    /// an empty stack — preserving both `active_script_or_module()` and `.back()`.
    class ScriptOrModuleScope {
    public:
        ScriptOrModuleScope(JsInterpreter& interp, const ScriptOrModuleRecord& record)
            : m_interp(interp) {
            auto& stack = m_interp.m_script_or_module_stack;
            if (stack.empty()) {
                if (!record.has_script && record.base_url.empty() &&
                    !record.include_credentials && !record.omit_credentials) {
                    return;
                }
            } else {
                const auto& top = stack.back();
                if (top.has_script == record.has_script &&
                    top.include_credentials == record.include_credentials &&
                    top.omit_credentials == record.omit_credentials &&
                    top.base_url == record.base_url) {
                    return;
                }
            }
            stack.push_back(record);
            m_pushed = true;
        }
        ~ScriptOrModuleScope() {
            if (m_pushed && !m_interp.m_script_or_module_stack.empty()) {
                m_interp.m_script_or_module_stack.pop_back();
            }
        }
        ScriptOrModuleScope(const ScriptOrModuleScope&) = delete;
        ScriptOrModuleScope& operator=(const ScriptOrModuleScope&) = delete;
    private:
        JsInterpreter& m_interp;
        bool m_pushed{false};
    };

    /// `eval(...)`, direct and indirect (ECMA-262 §19.2.1). A direct eval --
    /// one whose callee is the identifier `eval` of the running code -- is
    /// not a script: it is evaluated in the running function's environment
    /// and shares its `this`, `arguments`, `new.target`, `super` and its
    /// strictness, and the `var`s it declares are that function's. An
    /// indirect eval (`(0, eval)(...)`, `window.eval`, an alias) is global
    /// code, which is what `run` does. `eval_call_stack` says which of the
    /// two the evaluation at the top of the stack is; JsEval.cpp pushes and
    /// pops it around every call expression.
    struct EvalFrame {
        const JsEnvironment* environment{nullptr};
        bool direct{false};
        // Grammar permissions captured at the syntactic direct-eval call.
        bool allow_super_property{false};
        bool allow_super_call{false};
        bool allow_new_target{false};
        bool forbid_arguments{false};
    };
    static std::vector<EvalFrame>& eval_call_stack();

    /// The function the realm installed as `eval`, kept from the global
    /// binding: a call is direct when its callee is that function, whether or
    /// not a script has since assigned something else to the global name.
    JsValue m_eval_function;

    /// %GeneratorPrototype%: shared prototype of all sync generator objects
    /// and prototype of every sync generator function's `.prototype`.
    JsValue m_generator_proto;

    /// %AsyncGeneratorPrototype%: shared prototype of all async generator
    /// objects and prototype of every async generator function's `.prototype`.
    JsValue m_async_generator_proto;

    /// Evaluates `source` as `eval` was called: inline when the innermost
    /// frame says the call was direct and its environment is the one the
    /// running function's code sees, global code otherwise.
    JsValue eval_source(const std::string& source);

    JsValue execute(const AstNode* node, std::shared_ptr<JsEnvironment> env);

    std::shared_ptr<JsEnvironment> global_env() const { return m_global_env; }
    const JsValue& global_object() const { return m_global_object; }
    const std::shared_ptr<Document>& document() const { return m_document; }
    JsIntrinsics& intrinsics() { return *m_realm; }
    dom::Realm& dom_realm();
    VM& vm() { return m_vm; }
    void set_document(std::shared_ptr<Document> doc);
    /// Navigates this browsing context to a new `Document` while keeping the
    /// same `WindowProxy` global object identity (`m_global_object`).
    void navigate_document(std::shared_ptr<Document> doc);

    std::shared_ptr<class History> history() const { return m_history; }

    /// True when the most recent eval()/eval_ast() ended with a syntax error or
    /// an uncaught exception.
    bool last_eval_failed() const { return m_last_eval_failed; }

    /// Tells the page it has finished loading. The host calls this once, after
    /// the document's scripts have run: document.readyState becomes
    /// "interactive" and DOMContentLoaded fires (at the document, then the
    /// window), then readyState becomes "complete" and `load` fires at the
    /// window. Later calls do nothing.
    void notify_document_loaded();

    /// The page's markup has all been parsed and its scripts have run:
    /// `document.readyState` becomes "interactive". What comes next is
    /// notify_document_loaded(). Deferred scripts run between the two.
    void notify_document_interactive();
    /// Loads a page: parses `html` into the interpreter's document, which
    /// must be new and empty, and runs its scripts as a browser does. Each
    /// classic <script> without a src runs when the parser reaches its end
    /// tag, as document.currentScript: it sees the page up to itself
    /// (`document.scripts.length` in the first script is 1, an element
    /// further down is not there yet), and what it changes is there for the
    /// rest of the parse. A script that is not connected (inside a
    /// <template>), has a src (nothing is fetched) or is not JavaScript
    /// does not run. Afterwards the document is "interactive"; follow with
    /// notify_document_loaded(). `scripting` is the parser's scripting flag
    /// (<noscript>). `before` is called with each script's text just before
    /// it runs.
    ///
    /// When `source_bytes` is given (with the transport label the caller's
    /// §13.2.3.1 determination used), the load carries HTML §13.2.6.5's one
    /// change-the-encoding restart: a `<meta>` the prescan window never
    /// reached names another encoding, no script element has been reached,
    /// and the parse asked for the change — the document is emptied, the
    /// bytes re-decoded with the asked encoding and the page parsed once
    /// more. The transport label comes first in the restart's own
    /// determination, so a header keeps authority over a late meta.
    void load_page(std::string_view html, bool scripting = true,
                   const std::function<void(const std::string& source)>& before = nullptr,
                   const std::string* source_bytes = nullptr,
                   std::string_view transport_charset = {});

    /// Parses an XML / XHTML / SVG document into `m_document` and, when
    /// `scripting` is true, executes classic `<script>` elements in tree order
    /// (inline CDATA/text and external `src`, honoring `defer`).
    bool load_xml_page(std::string_view xml_bytes, const std::string& content_type,
                       bool scripting = true,
                       const std::function<void(const std::string& source)>& before = nullptr,
                       std::string_view transport_charset = {});

    /// Dispatches a `resize` event on `window`.
    void notify_window_resized();

private:
    using EnvPtr = std::shared_ptr<JsEnvironment>;

    /// How a statement finished.
    enum class Flow : uint8_t { Normal, Break, Continue, Return, TailCall };
    /// The pending proper tail call: what exec_return_stmt recorded when the
    /// returned expression was a call the fast paths answer, and what the
    /// trampoline loop of enter_pending_sync_call_into rebinds and runs at
    /// constant native stack (§10.2.3: the tail call reuses the caller's
    /// frame — a 100,000-deep `return f(n-1)` is no deeper than one level).
    /// Drops the slot's contents: a recorded tail call must not outlive the
    /// moment its callee starts (the trampoline clears before the body runs)
    /// nor the fallback that answered without it — the slot would root the
    /// callee, the receiver and the arguments through every following GC,
    /// and a collector test that asks an object to die would see it held.
    /// True only while a synchronous JS body is being run under the
    /// trampoline: a Return inside it may become a tail call. Generator and
    /// coroutine steps, class-field initialisers and everything else leave it
    /// false, and their returns evaluate exactly as before.
    bool m_tail_context{false};

    /// Per-activation state for statements: one per function call or script.
    struct Frame {
        JsValue return_value;
        const std::string* label{nullptr};   // target of a labelled break/continue in flight
        JsValue completion;                  // value of the last expression statement
        bool track_completion : 1{false};
        // ECMA-262 §8.2: is the value above *empty* (no expression statement
        // has completed in the statement being run) rather than a value some
        // later empty completion must not erase? A block's last statement, an
        // `if`, a loop that never ran and every `try` arm all end in
        // UpdateEmpty(slot, undefined) — 14.2.2, 14.6, 14.7, 14.8, 14.13,
        // 14.15 — and the sticky "last value" this replaces answered for them.
        bool completion_empty : 1{false};
        bool is_async_generator_body : 1{false};
        /// Annex B.3.3 block-function names skipped at runtime because an
        /// intervening lexical scope or global lexical declaration shadowed them.
        const std::vector<std::string>* annex_b_skipped{nullptr};
        /// Proper tail calls (§10.2.3): a Return in this body may record the
        /// call for the trampoline instead of recursing. Set by the sync-call
        /// trampoline, cleared in a try/finally's arms (the finalizer must run
        /// between the call's completion and the return's) and in every other
        /// machinery that walks a Frame without the loop to unwind into.
        bool tail_allowed : 1{false};
        /// Set by exec_return_stmt when this frame's own Return statement
        /// completed with a value in return_value — the trampoline's driver
        /// tells a first body's return from a tail chain's return, whose
        /// value it writes into the out parameter itself.
        bool returned : 1{false};
    };

    /// An evaluated assignment target: a variable, `base[key]`, or `super.x`.
    struct Reference {
        bool is_property{false};
        /// True when resolved to an Object Environment Record created by `with`.
        bool is_with{false};
        /// True when created by SuperProperty (`super.x` or `super[k]`).
        bool is_super{false};
        /// True when an identifier reference resolved to an own property of
        /// `m_global_object` (top-level `var` / `function` or `globalThis.x`).
        bool resolved_global{false};
        /// True when an identifier reference did not resolve in any scope.
        bool is_unresolvable{false};
        /// True when `pending_key` holds the raw computed key. Each GetValue
        /// or PutValue converts it independently; the expression ran only once.
        bool has_pending_key{false};
        std::string name;
        JsValue base;
        JsValue this_value;
        JsValue pending_key;
        /// Non-null when an identifier reference resolved to a specific
        /// declarative environment before evaluating the RHS.
        JsEnvironment* resolved_env{nullptr};
        /// Set with `resolved_env` when the resolution came through a frame
        /// slot hint (or captured one): the binding lives at `slot` of the
        /// frame `slot_owner` shaped. `read_reference` and `write_reference`
        /// honour it instead of walking `find_own` a second time — the
        /// resolution ran once; the flags are read live from the binding,
        /// and a stale hint falls back to that walk without being a fault.
        bool has_slot{false};
        const void* slot_owner{nullptr};
        std::uint32_t slot{0};
        /// `a.#p`: `name` is then the source spelling for error messages and
        /// `private_key` is the slot the declaring class minted. The accessors
        /// throw rather than answer `undefined` when the brand is missing.
        bool is_private{false};
        std::string private_key;
    };

    enum class BindMode { Var, Let, Const, Assign };

    void init_builtins();
    /// The global object's `[[OwnPropertyKeys]]` and `[[Delete]]`: the names it
    /// owns outside its property table, and what removing one of them means.
    void install_global_object_hooks();
    void init_language_builtins();

    /// RAII call-depth guard. Throws JsStackOverflow once the native stack is
    /// within kStackReserveBytes of its budget, and always restores the counter,
    /// including on the unwinding path.
    ///
    /// The depth is counted per thread, because that is what a native stack is:
    /// a generator or async function parked on its own thread must not use up
    /// the budget of the thread that keeps running.
    class CallDepthGuard {
    public:
        explicit CallDepthGuard(JsInterpreter&) {
            if (++depth() > kMaxCallDepth || stack_is_exhausted()) {
                --depth();
                throw JsStackOverflow();
            }
        }
        ~CallDepthGuard() { --depth(); }
        CallDepthGuard(const CallDepthGuard&) = delete;
        CallDepthGuard& operator=(const CallDepthGuard&) = delete;
    private:
        static int& depth() {
            static thread_local int t_depth = 0;
            return t_depth;
        }
    };

    // --- Programs and functions -------------------------------------------
    JsValue run_program(const Program& program);
    /// The same, in `scope` rather than the global one: what a direct eval
    /// does (see eval_source). `direct_eval` says the text is an eval's.
    JsValue run_program(const Program& program, const std::shared_ptr<JsEnvironment>& scope, bool direct_eval,
                        bool is_eval = false);
    /// Renames a function the definition that made it has just finished with.
    /// `make_function`'s hint only reaches a function that has no name of its
    /// own, and the parser gives every method and accessor its key, so the
    /// cases the parser cannot know -- a symbol key's description, an
    /// accessor's `get `/`set ` -- are written down here instead.
    void name_function(JsValue& fn, const std::string& name) const;
    /// §10.2.9 SetFunctionName: `name_function`, and `name` defined with the
    /// language's attributes (not writable, not enumerable, configurable).
    void set_method_name(JsValue& fn, const std::string& name) const;

    JsValue make_function(const std::shared_ptr<FunctionNode>& node, const EnvPtr& env,
                          const std::string& name_hint = std::string());
    /// `new_target` is what `new.target` is inside when that is not the
    /// callee: the function `new` was applied to, further down a chain of
    /// `super(...)` calls or named by Reflect.construct. Null otherwise.
    JsValue invoke_function(const std::shared_ptr<const FunctionNode>& node, const EnvPtr& closure,
                            const JsValue& callee, const JsValue& this_val, bool is_construct,
                            const std::vector<JsValue>& args, const JsValue* new_target);
    /// Synchronous, non-generator function entry point. `eval_call` calls this
    /// directly for functions owned by this interpreter, avoiding the
    /// thread-local `CallContextScope` copy, `std::function` trampoline, and
    /// `shared_from_this()` / `node` refcount churn.
    JsValue invoke_sync_function(const FunctionNode& node, const EnvPtr& closure,
                                 const JsValue& callee, const JsValue& this_val, bool is_construct,
                                 const std::vector<JsValue>& args, const JsValue* new_target);
    bool owns_env(const JsEnvironment* env) const {
        const JsEnvironment* global = m_global_env.get();
        for (int hops = 0; env && hops < 8; ++hops) {
            if (env == global) return true;
            env = env->parent_raw();
        }
        return false;
    }
    /// Out-of-line parameter/var/lexical/function setup for async functions,
    /// non-simple parameters, parameter expressions, lexical body declarations,
    /// or hoisted inner functions. Keeps `invoke_function`'s common frame small.
    [[gnu::noinline]] EnvPtr prepare_function_env(const FunctionNode& node, const EnvPtr& env,
                                                  const std::vector<JsValue>& args);
    [[gnu::noinline]] void bind_non_arrow_special_slots(const FunctionNode& node, FrameBinder& binder,
                                                        const JsValue& callee, const JsValue& this_val,
                                                        bool is_construct, const std::vector<JsValue>& args,
                                                        const JsValue* new_target);
    [[gnu::noinline]] void prepare_sync_call(const std::shared_ptr<const AstNode>& node_holder,
                                             const EnvPtr& closure, const JsValue& callee,
                                             const JsValue& this_val, const std::vector<JsValue>& args);
    [[gnu::noinline]] void enter_pending_sync_call_into(JsValue& out);
    /// The tail branch of a return: stages the callee and its arguments into
    /// the thread-local slot, records the call for the trampoline (Flow::
    /// TailCall) or runs a callee that cannot trampoline the ordinary way.
    /// `noinline` so its locals do not enlarge exec_return_stmt's frame,
    /// which every ordinary return in the engine pays for.
    [[gnu::noinline]] Flow exec_tail_return_stmt(const ReturnStmt* ret, const EnvPtr& env, Frame& frame);
    /// The single-return fast path of enter_pending_sync_call_into: a body
    /// that is one `return`. A return whose expression is a call the
    /// trampoline can unwind runs armed and, if it recorded a call, drives
    /// the trampoline to the chain's end; anything else evaluates the return
    /// the frameless way. `noinline` so neither branch's locals enlarge
    /// enter_pending_sync_call_into's own frame, which every JS call pays.
    [[gnu::noinline]] void run_single_return_body(const ReturnStmt* ret, const FunctionNode& node,
                                                  const EnvPtr& env, JsValue& out);
    /// Drives the proper-tail-call loop once the first body has unwound with
    /// Flow::TailCall in `flow`: rebinds the recorded callee, runs its body,
    /// repeats while the body keeps recording tails, and stops when one
    /// returns — its value written into `out` and `flow` set to Return — or
    /// completes some other way (`flow` then says so). `noinline` on purpose:
    /// its locals must not enlarge enter_pending_sync_call_into's own frame,
    /// which every JS call pays, and only a chain that actually takes tail
    /// calls ever enters it.
    [[gnu::noinline]] void drive_trampoline(JsValue& out, Flow& flow);
    [[gnu::noinline]] JsValue invoke_sync_function_slow(const FunctionNode& node, const EnvPtr& env,
                                                        const JsValue& callee, const JsValue& this_val,
                                                        bool is_construct, const std::vector<JsValue>& args);
    [[gnu::noinline]] JsValue finalize_derived_constructor(const EnvPtr& env, JsValue result);
    EnvPtr acquire_env(EnvPtr parent, bool is_var_scope, bool is_strict, std::size_t reserve_cap);
    /// A call frame from the pool: when the scope there was last this same
    /// function's frame, its binding names stay and only the values are
    /// written anew; otherwise the bindings are rebuilt. `reused` says which
    /// happened, and the caller's writes go through a frame binder either way.
    EnvPtr acquire_function_frame(const void* owner, EnvPtr parent, bool is_var_scope,
                                  bool is_strict, std::size_t reserve_cap, bool& reused);
    void release_env(EnvPtr& env);
    std::vector<JsValue> acquire_args(std::size_t count);
    void release_args(std::vector<JsValue>& args);
    /// The §10.4.4 `arguments` object, out of `invoke_function` so the frame
    /// every ordinary call level pays for stays small: the block it replaces
    /// carried the mapped-arguments vector and the parameter-name copy that
    /// only a function which reads `arguments` needs (Phase 728's precedent
    /// on `eval_call`).
    JsValue make_arguments_object(const FunctionNode& node, const JsValue& callee,
                                  const std::vector<JsValue>& args, const EnvPtr& env);
    JsValue run_function_body(const FunctionNode& node, const EnvPtr& env);
    [[gnu::noinline]] void run_function_body_into(const FunctionNode& node, const EnvPtr& env, JsValue& out);
    JsValue run_async_body(const std::shared_ptr<const FunctionNode>& node, const EnvPtr& env);
    JsValue make_generator(const std::shared_ptr<const FunctionNode>& node, const EnvPtr& env,
                           const JsValue& callee);
    static JsValue generator_next(const std::vector<JsValue>& args);
    static JsValue generator_return(const std::vector<JsValue>& args);
    static JsValue generator_throw(const std::vector<JsValue>& args);
    JsValue async_generator_next(const std::vector<JsValue>& args);
    JsValue async_generator_return(const std::vector<JsValue>& args);
    JsValue async_generator_throw(const std::vector<JsValue>& args);
    JsValue async_generator_enqueue(const JsValue& receiver, AsyncGenReqKind kind, const JsValue& value,
                                    const char* method_name);
    void async_generator_resume_next(const JsValue& gen_obj, const std::shared_ptr<GeneratorData>& frame);
    bool drive_async_generator_step(const JsValue& gen_obj, const std::shared_ptr<GeneratorData>& frame,
                                    JsValue sent);
    std::shared_ptr<struct GeneratorData> spawn_frame(const std::shared_ptr<const FunctionNode>& node,
                                                      const EnvPtr& env, bool is_coroutine);
    void bind_parameters(const FunctionNode& node, const EnvPtr& env, const std::vector<JsValue>& args);
    void hoist_functions(const std::vector<const FunctionDeclStmt*>& functions, const EnvPtr& env);
    void exec_annex_b_function_decl(const FunctionDeclStmt* decl, const EnvPtr& env, const Frame& frame);
    /// `name_hint` is the binding a `ClassExpression` is being evaluated for
    /// (`var A = class {}`), which names an anonymous class the way NamedEvaluation
    /// names an anonymous function; empty when nothing names it.
    /// `name_hint` is what the class is called when it wrote no name; with
    /// `name_from_definition` it is §12.2.6.8's key -- the class was written as
    /// the value of a property, and that name is defined over what the class
    /// has of its own -- where otherwise it is a binding's name and an own
    /// `name` is left alone.
    JsValue define_class(const std::shared_ptr<ClassNode>& cls, const EnvPtr& env,
                         const std::string& name_hint = std::string(),
                         bool name_from_definition = false);
    void initialize_fields(const JsValue& ctor, const JsValue& instance);
    /// The slot a private name stands for in the class that declared it, looked
    /// up the way the language scopes it: from the code that mentions it, out
    /// through the classes it was written in. The keys are made per evaluation
    /// of the class, so two evaluations of one `class {...}` expression make two
    /// names that cannot read each other's fields.
    std::string private_key_for(const std::string& display, const EnvPtr& env) const;
    /// `base.#name`, with the brand check.
    JsValue read_private_member(const JsValue& base, const std::string& display, const EnvPtr& env);
    JsValue call_legacy_function(const JsValue& fn, const std::vector<JsValue>& args, const JsValue* this_val,
                                 const JsValue* new_target = nullptr);

    // --- Statements ---------------------------------------------------------
    /// Serves a collection the heap's stress mode has asked for, if one is
    /// due. Called at the statement boundary, where the statement about to run
    /// has built nothing yet: a value an expression of the *last* statement
    /// left in a C++ local is still held by that local's handle, which the
    /// collector counts, and the one about to be built does not exist. The
    /// half-built values inside a statement -- a partially built array, a
    /// call's arguments -- are what a collection here must never see, and the
    /// only way to be sure it does not is to collect between statements.
    void gc_stress_point();
    Flow exec(const Stmt* stmt, const EnvPtr& env, Frame& frame);
    Flow exec_list(const std::vector<std::unique_ptr<Stmt>>& list, const EnvPtr& env, Frame& frame);
    Flow exec_block(const BlockStmt* block, const EnvPtr& env, Frame& frame);
    /// ECMA-262's UpdateEmpty(C, undefined) at the end of a statement form
    /// that carries one of its own (§14.6, 14.7.4, 14.11.2, 14.12.11,
    /// 14.15.3): the construct's own statements left nothing, so it answers
    /// `undefined` rather than the value the statement before it held.
    void settle_construct_completion(Frame& frame, bool wrote_a_value);
    Flow exec_list_impl(const std::vector<std::unique_ptr<Stmt>>& list, const EnvPtr& env,
                        Frame& frame, bool is_clause);
    [[gnu::noinline]] Flow exec_list_tracked(const std::vector<std::unique_ptr<Stmt>>& list,
                                             const EnvPtr& env, Frame& frame, bool is_clause);
    [[gnu::noinline]] Flow exec_expr_stmt(const ExprStmt* stmt, const EnvPtr& env, Frame& frame);
    [[gnu::noinline]] Flow exec_if_tracked(const IfStmt* stmt, const EnvPtr& env, Frame& frame);
    [[gnu::noinline]] Flow exec_return_stmt(const ReturnStmt* stmt, const EnvPtr& env, Frame& frame);
    [[gnu::noinline]] Flow exec_throw_stmt(const ThrowStmt* stmt, const EnvPtr& env);
    [[gnu::noinline]] Flow exec_labeled_entry(const Stmt* stmt, const EnvPtr& env, Frame& frame);
    [[gnu::noinline]] Flow exec_class_decl(const ClassDeclStmt* stmt, const EnvPtr& env);
    [[gnu::noinline]] void exec_var_decl_with(const std::string& name, const Pattern& target,
                                              const Expr* init, const EnvPtr& env);
    Flow exec_labeled(const Stmt* stmt, const EnvPtr& env, Frame& frame,
                      std::vector<const std::string*>& labels);
    Flow exec_for(const ForStmt* stmt, const EnvPtr& env, Frame& frame,
                  const std::vector<const std::string*>& labels);
    Flow exec_for_each(const ForEachStmt* stmt, const EnvPtr& env, Frame& frame,
                       const std::vector<const std::string*>& labels);
    Flow exec_while(const WhileStmt* stmt, const EnvPtr& env, Frame& frame,
                    const std::vector<const std::string*>& labels);
    Flow exec_do_while(const DoWhileStmt* stmt, const EnvPtr& env, Frame& frame,
                       const std::vector<const std::string*>& labels);
    Flow exec_try(const TryStmt* stmt, const EnvPtr& env, Frame& frame);
    Flow exec_switch(const SwitchStmt* stmt, const EnvPtr& env, Frame& frame);
    Flow exec_with(const WithStmt* stmt, const EnvPtr& env, Frame& frame);
    void exec_var_decl(const VarDeclStmt* stmt, const EnvPtr& env);

    // --- Expressions --------------------------------------------------------
    JsValue evaluate(const Expr* expr, const EnvPtr& env);
    /// Writes the result of `expr` into `out` and returns `void` so the
    /// compiler can emit genuine sibling tail calls (`jmp`) across expression
    /// dispatchers instead of pinning frames behind x86-64 `sret` returns.
    void eval_into(const Expr* expr, const EnvPtr& env, JsValue& out);
    [[gnu::noinline]] void eval_other_into(const Expr* expr, const EnvPtr& env, JsValue& out);
    [[gnu::noinline]] void lookup_identifier_into(const std::string& name, const EnvPtr& env, JsValue& out);
    void lookup_identifier_into(const IdentifierExpr& id, const EnvPtr& env, JsValue& out);
    JsValue evaluate_named(const Expr* expr, const EnvPtr& env, const std::string& name_hint,
                           bool name_from_definition = false);
    // The expression dispatcher is the frame every nested expression pays for,
    // and a JS call chain nests it several times over. Anything that keeps a
    // large local (a `Reference`, a vector) alive lives here, out of line, so
    // that one more local added to a rarely-taken branch cannot make every
    // expression deeper. Phase 88's private-name work cost `evaluate` 96 bytes
    // and 7% of the recursion depth before these were split out.
    JsValue eval_update(const UpdateExpr* expr, const EnvPtr& env);
    JsValue eval_member(const MemberExpr* expr, const EnvPtr& env);
    JsValue eval_index(const IndexExpr* expr, const EnvPtr& env);
    JsValue eval_private_in(const PrivateInExpr* expr, const EnvPtr& env);
    JsValue eval_sequence(const SequenceExpr* expr, const EnvPtr& env);
    JsValue eval_template_literal(const TemplateLiteralExpr* expr, const EnvPtr& env);
    JsValue eval_super_member(const SuperMemberExpr* expr, const EnvPtr& env);
    JsValue eval_array_literal(const ArrayLiteralExpr* expr, const EnvPtr& env);
    JsValue eval_binary_chain(const BinaryExpr* expr, const EnvPtr& env);
    [[gnu::noinline]] void eval_binary_short_circuit_into(const BinaryExpr* expr, const EnvPtr& env,
                                                          JsValue& out);
    [[gnu::noinline]] void eval_binary_expr_into(const BinaryExpr* expr, const EnvPtr& env, JsValue& out);
    [[gnu::noinline]] void eval_binary_num_left_into(JsTokenType op, double left_num,
                                                     const Expr* right_expr, const EnvPtr& env, JsValue& out);
    [[gnu::noinline]] void apply_binary_num_left_in_place(JsTokenType op, double left_num, JsValue& right);
    [[gnu::noinline]] void combine_binary_non_number_into(JsTokenType op, const JsValue& left,
                                                          const Expr* right_expr, const EnvPtr& env,
                                                          JsValue& out);
    [[gnu::noinline]] bool eval_truthy(const Expr* expr, const EnvPtr& env);
    [[gnu::noinline]] void eval_discard(const Expr* expr, const EnvPtr& env);
    [[gnu::noinline]] JsValue eval_optional_chain(const OptionalChainExpr* expr, const EnvPtr& env);
    [[gnu::noinline]] JsValue eval_function_expr(const FunctionExpr* expr, const EnvPtr& env);
    [[gnu::noinline]] JsValue eval_await_expr(const AwaitExpr* expr, const EnvPtr& env);
    [[gnu::noinline]] JsValue eval_regex_expr(const RegexLiteralExpr* expr);
    [[gnu::noinline]] JsValue eval_spread_error();
    JsValue combine_binary(const BinaryExpr* expr, JsValue left, const EnvPtr& env);
    JsValue apply_binary(JsTokenType op, const JsValue& left, const JsValue& right);
    JsValue eval_unary(const UnaryExpr* expr, const EnvPtr& env);
    JsValue eval_assign(const AssignExpr* expr, const EnvPtr& env);
    JsValue eval_call(const CallExpr* expr, const EnvPtr& env);
    [[gnu::noinline]] void eval_call_into(const CallExpr* expr, const EnvPtr& env, JsValue& out);
    [[gnu::noinline]] void eval_call_identifier_into(const CallExpr* expr, const EnvPtr& env, JsValue& out);
    [[gnu::noinline]] void eval_call_member_into(const CallExpr* expr, const EnvPtr& env, JsValue& out);
    [[gnu::noinline]] void eval_call_general_into(const CallExpr* expr, const EnvPtr& env, JsValue& out);
    [[gnu::noinline]] void eval_spread_argument(const SpreadExpr* spread, const EnvPtr& env,
                                                std::vector<JsValue>& values);
    /// The `import()` arm, out of `evaluate` so the frame every expression
    /// level pays for stays small; the arm builds its error and its promise
    /// only when a script writes `import()` at all.
    JsValue eval_import_call(const ImportCallExpr* expr, const EnvPtr& env);
    /// The `super.m()` callee, out of `eval_call` so the frame every
    /// ordinary call level pays for stays small (Phase 728).
    void eval_super_member_callee(const SuperMemberExpr* super_member, const EnvPtr& env,
                                  JsValue& fn, JsValue& this_val, std::string& computed_name);
    JsValue eval_new(const NewExpr* expr, const EnvPtr& env);
    JsValue eval_object_literal(const ObjectLiteralExpr* expr, const EnvPtr& env);
    JsValue eval_super_call(const SuperCallExpr* expr, const EnvPtr& env);
    JsValue eval_yield(const YieldExpr* expr, const EnvPtr& env);
    JsValue eval_await(const JsValue& value);
    [[gnu::noinline]] void await_return_value(Frame& frame);
    JsValue eval_tagged_template(const TaggedTemplateExpr* expr, const EnvPtr& env);
    std::vector<JsValue> eval_arguments(const std::vector<std::unique_ptr<Expr>>& args, const EnvPtr& env);
    void eval_arguments_into(const std::vector<std::unique_ptr<Expr>>& args, const EnvPtr& env,
                             std::vector<JsValue>& values);

    // --- Variables and properties -------------------------------------------
    bool try_lookup_global_property(const std::string& name, JsValue& out_value) const;
    bool try_lookup_identifier(const std::string& name, const EnvPtr& env, JsValue& out_value,
                               JsValue* out_with_base = nullptr);
    /// The same resolution, through an identifier node's frame slot hint:
    /// a hint hit answers by slot (two compares), a miss falls back to the
    /// chain walk and recaptures a depth-0 frame hit's slot into the node.
    bool try_lookup_identifier(const IdentifierExpr& id, const EnvPtr& env, JsValue& out_value,
                               JsValue* out_with_base = nullptr);
    Reference resolve_identifier_reference(const std::string& name, const EnvPtr& env);
    Reference resolve_identifier_reference(const IdentifierExpr& id, const EnvPtr& env);
    JsValue lookup_identifier(const std::string& name, const EnvPtr& env);
    JsValue lookup_identifier(const IdentifierExpr& id, const EnvPtr& env);
    void assign_identifier(const std::string& name, const JsValue& value, const EnvPtr& env);
    JsValue get_member(const JsValue& base, const std::string& key);
    void set_member(const JsValue& base, const std::string& key, const JsValue& value);
    /// Resolves an assignment target to a reference. `throw_on_nullish` is
    /// false for a plain `=`, whose right-hand side must be evaluated before
    /// a null or undefined base is reported (§13.15.2); the caller asks
    /// `check_reference_base` once the value is in hand.
    Reference resolve_reference(const Expr* target, const EnvPtr& env, bool throw_on_nullish = true);
    /// Throws the TypeError a write to a member of null or undefined makes.
    void check_reference_base(const Reference& ref);
    void resolve_reference_key(Reference& ref);
    JsValue read_reference(Reference& ref, const EnvPtr& env);
    void write_reference(Reference& ref, const JsValue& value, const EnvPtr& env);
    void bind_pattern(const Pattern& pattern, const JsValue& value, const EnvPtr& env, BindMode mode);
    JsValue super_base(const EnvPtr& env);

    void fire_window_event(const std::string& type);

    bool m_last_eval_failed{false};
    bool m_chain_short_circuit{false};
    bool m_load_notified{false};
    using WindowListeners = std::unordered_map<std::string, std::vector<JsValue>>;
    std::shared_ptr<WindowListeners> m_window_listeners;

    /// This interpreter's built-ins. Declared first: everything below creates
    /// objects that need its prototypes.
    std::unique_ptr<JsIntrinsics> m_realm;
    /// Cleared by the destructor. Every function value holds a copy, so a
    /// callback that outlives the interpreter (a timer still queued in the
    /// process-wide event loop) becomes a no-op instead of a dangling call.
    std::shared_ptr<std::atomic<bool>> m_alive;

    static constexpr std::size_t kMaxPooledEnvs = 64;
    static constexpr std::size_t kMaxPooledArgs = 64;
    static constexpr std::size_t kMaxPooledCapacity = 16;

    std::shared_ptr<JsEnvironment> m_global_env;
    /// Bounded free lists for small non-escaping call/lexical environments and
    /// call argument vectors. Only sole-owner (`use_count() == 1`) empty scopes
    /// for the current agent reside here, holding zero GC references.
    std::vector<EnvPtr> m_env_pool;
    std::vector<std::vector<JsValue>> m_args_pool;
    JsValue m_global_object;
    /// The page document's script object, held so the collector sees the
    /// wrapper after the `document` binding left the environment record
    /// (see the init tail). C++ storage the collector cannot walk.
    JsValue m_document_object;
    /// Serial number for the private names class evaluations mint. A class
    /// evaluation takes the next one and every private member it declares is
    /// stored under a key built from it, so a name never means the same slot in
    /// two classes, or in two evaluations of one class expression. The counter
    /// is the process's, not one interpreter's: a second realm's first class
    /// evaluation must not re-mint serial 1, or its `#m` would be the same
    /// slot as the first realm's `#m` and the brand check would wave an
    /// instance of one realm's class through another realm's private methods.
    static inline std::atomic<uint64_t> m_next_private_id{0};
    std::shared_ptr<Document> m_document;
    std::shared_ptr<class History> m_history;
    std::vector<std::weak_ptr<struct GeneratorData>> m_generators;
    std::vector<ScriptOrModuleRecord> m_script_or_module_stack;
    DynamicImportHandler m_dynamic_import_handler;
    void release_generator_scripts();
    VM m_vm;
};

} // namespace litebird
