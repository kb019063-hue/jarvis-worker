#include "litebird/js/JsValue.hpp"
#include "litebird/js/Bytecode.hpp"
#include "litebird/js/BigInt.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/DomBindings.hpp"
#include "litebird/dom/Node.hpp"
#include "litebird/dom/Element.hpp"
#include "litebird/dom/Text.hpp"
#include "litebird/dom/Event.hpp"
#include "litebird/dom/ShadowRoot.hpp"
#include "litebird/render/Canvas2D.hpp"
#include "litebird/common/ReleaseQueue.hpp"
#include "litebird/common/StackLimit.hpp"
#include <sstream>
#include <cassert>
#include <unordered_map>
#include <mutex>
#include <atomic>
#include <iomanip>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

namespace litebird {

/// How far past the elements an index may be before extending the element
/// vector would be paying for holes it does not need. A place just past the
/// end extends the vector (that is what makes `a[a.length] = x` cheap and
/// dense); a place far past it only moves the length, and the places skipped
/// stay the holes they are. 2^16 places is 5.7 MiB of `JsValue` — the point
/// where "extend it anyway" stops being obviously right.
static constexpr size_t kMaxDenseGap = 1u << 16;

static thread_local JsValue::FunctionCaller s_function_caller = nullptr;

namespace {
/// What a dying function payload hands to the release queue: everything in it
/// that can own another function.
struct ExtraContents {
    std::shared_ptr<PropertyMap> props;
    JsValue::Extra::Payload payload;
    std::shared_ptr<std::vector<JsValue>> captured;
};
}

// A closure owns the scope it was created in, the scope owns its bindings, and
// a binding can be another closure. `f = wrap(f)` in a loop therefore builds a
// chain as long as the loop ran, and letting each payload destroy the next in
// place would use native stack in proportion to it.
JsValue::Extra::~Extra() {
    if (payload.index() == 0 && !props && !captured) return;     // owns nothing
    using Queue = ReleaseQueue<ExtraContents>;
    if (Queue::busy()) {
        Queue::defer(ExtraContents{std::move(props), std::move(payload), std::move(captured)});
        return;
    }
    Queue::Drain drain;
    props.reset();
    captured.reset();
    payload.emplace<std::monostate>();
}

void JsValue::set_function_caller(FunctionCaller caller) {
    s_function_caller = std::move(caller);
}

JsValue::Extra& JsValue::mutable_extra() {
    if (!m_extra) m_extra = std::make_shared<Extra>();
    else if (!m_extra.unique()) m_extra = std::make_shared<Extra>(*m_extra);
    return *m_extra;
}

JsValue::FunctionData& JsValue::mutable_function_data() {
    auto& payload = mutable_extra().payload;
    if (!std::holds_alternative<FunctionData>(payload)) payload = FunctionData{};
    return std::get<FunctionData>(payload);
}

const std::vector<std::string>& JsValue::function_params() const {
    static const std::vector<std::string> empty;
    if (extra()) if (auto f = std::get_if<FunctionData>(&extra()->payload)) return f->params;
    return empty;
}
const std::vector<std::shared_ptr<AstNode>>& JsValue::function_default_values() const {
    static const std::vector<std::shared_ptr<AstNode>> empty;
    if (extra()) if (auto f = std::get_if<FunctionData>(&extra()->payload)) return f->default_values;
    return empty;
}
const std::shared_ptr<AstNode>& JsValue::function_body() const {
    static const std::shared_ptr<AstNode> empty;
    if (extra()) if (auto f = std::get_if<FunctionData>(&extra()->payload)) return f->body;
    return empty;
}
const std::shared_ptr<JsEnvironment>& JsValue::function_closure() const {
    static const std::shared_ptr<JsEnvironment> empty;
    if (extra()) if (auto f = std::get_if<FunctionData>(&extra()->payload)) return f->closure;
    return empty;
}
const std::shared_ptr<BytecodeFunction>& JsValue::function_bytecode() const {
    static const std::shared_ptr<BytecodeFunction> empty;
    if (extra()) if (auto f = std::get_if<FunctionData>(&extra()->payload)) return f->bytecode_fn;
    return empty;
}
bool JsValue::function_is_async() const {
    if (extra()) if (auto f = std::get_if<FunctionData>(&extra()->payload)) return f->is_async;
    return false;
}
bool JsValue::function_is_generator() const {
    if (!extra()) return false;
    if (auto f = std::get_if<FunctionData>(&extra()->payload)) return f->is_generator;
    if (auto g = std::get_if<std::shared_ptr<GeneratorData>>(&extra()->payload)) return static_cast<bool>(*g);
    return false;
}
const JsValue::NativeFn& JsValue::native_function() const {
    static const NativeFn empty;
    if (!extra()) return empty;
    if (auto f = std::get_if<FunctionData>(&extra()->payload)) return f->native_fn;
    if (auto f = std::get_if<NativeFn>(&extra()->payload)) return *f;
    return empty;
}
const std::shared_ptr<Node>& JsValue::dom_node_value() const {
    static const std::shared_ptr<Node> empty;
    // The object of a node is an ordinary object that owns the node.
    if (type == JsType::Object && object_val) return object_val->dom_node;
    return empty;
}
const std::shared_ptr<CanvasRenderingContext2D>& JsValue::canvas_context() const {
    static const std::shared_ptr<CanvasRenderingContext2D> empty;
    if (extra()) if (auto v = std::get_if<std::shared_ptr<CanvasRenderingContext2D>>(&extra()->payload)) return *v;
    return empty;
}
const std::shared_ptr<CanvasGradient>& JsValue::canvas_gradient_value() const {
    static const std::shared_ptr<CanvasGradient> empty;
    if (extra()) if (auto v = std::get_if<std::shared_ptr<CanvasGradient>>(&extra()->payload)) return *v;
    return empty;
}
const std::shared_ptr<CanvasPattern>& JsValue::canvas_pattern_value() const {
    static const std::shared_ptr<CanvasPattern> empty;
    if (extra()) if (auto v = std::get_if<std::shared_ptr<CanvasPattern>>(&extra()->payload)) return *v;
    return empty;
}
const std::shared_ptr<Path2D>& JsValue::path2d_value() const {
    static const std::shared_ptr<Path2D> empty;
    if (extra()) if (auto v = std::get_if<std::shared_ptr<Path2D>>(&extra()->payload)) return *v;
    return empty;
}
const std::shared_ptr<PromiseData>& JsValue::promise_value() const {
    static const std::shared_ptr<PromiseData> empty;
    if (extra()) if (auto v = std::get_if<std::shared_ptr<PromiseData>>(&extra()->payload)) return *v;
    return empty;
}
const std::shared_ptr<GeneratorData>& JsValue::generator_value() const {
    static const std::shared_ptr<GeneratorData> empty;
    if (extra()) if (auto v = std::get_if<std::shared_ptr<GeneratorData>>(&extra()->payload)) return *v;
    return empty;
}

const JsValue& JsValue::bound_target() const {
    static const JsValue kEmpty;
    if (!m_extra || !m_extra->bound_target) return kEmpty;
    return *m_extra->bound_target;
}

bool JsValue::has_bound_target() const { return m_extra && m_extra->bound_target != nullptr; }

void JsValue::set_bound_target(const JsValue& target) { mutable_extra().bound_target = std::make_shared<JsValue>(target); }

void JsValue::set_function_params(std::vector<std::string> v) { mutable_function_data().params = std::move(v); }
void JsValue::add_function_default_value(std::shared_ptr<AstNode> v) { mutable_function_data().default_values.push_back(std::move(v)); }
void JsValue::set_function_default_values(std::vector<std::shared_ptr<AstNode>> v) { mutable_function_data().default_values = std::move(v); }
void JsValue::set_function_body(std::shared_ptr<AstNode> v) { mutable_function_data().body = std::move(v); }
void JsValue::set_function_closure(std::shared_ptr<JsEnvironment> v) { mutable_function_data().closure = std::move(v); }
void JsValue::set_function_bytecode(std::shared_ptr<BytecodeFunction> v) { mutable_function_data().bytecode_fn = std::move(v); }
void JsValue::set_function_async(bool v) { mutable_function_data().is_async = v; }
void JsValue::set_function_generator(bool v) { mutable_function_data().is_generator = v; }
void JsValue::set_native_function(NativeFn v) {
    if (type == JsType::Function) mutable_function_data().native_fn = std::move(v);
    else mutable_extra().payload = std::move(v);
}
void JsValue::set_canvas_context(std::shared_ptr<CanvasRenderingContext2D> v) { mutable_extra().payload = std::move(v); }
void JsValue::set_canvas_gradient_value(std::shared_ptr<CanvasGradient> v) { mutable_extra().payload = std::move(v); }
void JsValue::set_canvas_pattern_value(std::shared_ptr<CanvasPattern> v) { mutable_extra().payload = std::move(v); }
void JsValue::set_path2d_value(std::shared_ptr<Path2D> v) { mutable_extra().payload = std::move(v); }
void JsValue::set_promise_value(std::shared_ptr<PromiseData> v) { mutable_extra().payload = std::move(v); }
void JsValue::set_generator_value(std::shared_ptr<GeneratorData> v) { mutable_extra().payload = std::move(v); }


const JsValue::FunctionData* JsValue::function_data() const {
    if (!extra()) return nullptr;
    return std::get_if<FunctionData>(&extra()->payload);
}

// ---------------------------------------------------------------------------
// PropertyMap
// ---------------------------------------------------------------------------

void PropertyMap::build_index() {
    m_index.clear();
    m_index.reserve(m_entries.size() * 2 + 1);
    for (auto it = m_entries.begin(); it != m_entries.end(); ++it) m_index.emplace(it->first, it);
    m_index_built = true;
}

PropertyMap::iterator PropertyMap::find(const std::string& key) {
    if (m_index_built) {
        auto it = m_index.find(key);
        return it == m_index.end() ? m_entries.end() : it->second;
    }
    for (auto it = m_entries.begin(); it != m_entries.end(); ++it) {
        if (it->first == key) return it;
    }
    return m_entries.end();
}

PropertyMap::const_iterator PropertyMap::find(const std::string& key) const {
    if (m_index_built) {
        auto it = m_index.find(key);
        return it == m_index.end() ? m_entries.end() : it->second;
    }
    for (auto it = m_entries.begin(); it != m_entries.end(); ++it) {
        if (it->first == key) return it;
    }
    return m_entries.end();
}

/// How many times a property whose name begins with a digit has entered a
/// property map, any map. This is the one place a key enters a map, so an
/// object comes to have an index in its map only when this goes up, and what
/// js_array_holes_read_undefined worked out about a prototype chain at one
/// count holds for that chain while the count stands. Atomic because a worker
/// runs on a thread of its own; the answers are remembered per thread.
static std::atomic<uint64_t> g_index_named_keys{0};

PropertyMap::Entry& PropertyMap::entry(const std::string& key) {
    if (auto it = m_index_built ? m_index.find(key) : m_index.end(); it != m_index.end()) return *it->second;
    if (!m_index_built) {
        for (auto it = m_entries.begin(); it != m_entries.end(); ++it) {
            if (it->first == key) return *it;
        }
    }
    if (!key.empty() && key[0] >= '0' && key[0] <= '9') {
        ++m_index_keys;
        g_index_named_keys.fetch_add(1, std::memory_order_relaxed);
    }
    m_entries.emplace_back();
    m_entries.back().first = key;
    // An entry is not a cell: the object that owns this map is one, and its
    // map can be thousands of bytes. Phase 1158 accounts it to the agent's
    // byte budget, as an array's places are accounted (`account_spill`).
    heap_account_spill(sizeof(Entry) + key.size());
    auto back = std::prev(m_entries.end());
    if (m_entries.size() > kIndexThreshold && !m_index_built) build_index();
    else if (m_index_built) m_index.emplace(back->first, back);
    return *back;
}

JsValue& PropertyMap::operator[](const std::string& key) {
    return entry(key).second;
}

bool PropertyMap::erase(const std::string& key) {
    auto node = find(key);
    if (node == m_entries.end()) return false;
    m_entries.erase(node);         // O(1), every other iterator and index entry stays valid
    if (m_index_built) m_index.erase(key);
    if (!key.empty() && key[0] >= '0' && key[0] <= '9') --m_index_keys;
    if (m_entries.size() <= kIndexThreshold / 2) {
        // Drop the bucket array once the map is small again; rebuilding it is
        // bounded by the threshold and avoids keeping a large table alive.
        m_index.clear();
        m_index_built = false;
    }
    return true;
}

void PropertyMap::clear() {
    m_entries.clear();
    m_index.clear();
    m_index_built = false;
    m_index_keys = 0;
}

// ---------------------------------------------------------------------------
// Call context: how `this` reaches a native function
// ---------------------------------------------------------------------------

namespace {

struct CallContext {
    JsValue this_val;
    const JsValue* callee{nullptr};   // the function being called; valid for the call's duration
    const JsValue* derived_this{nullptr};   // see JsValue::construct_as_super
    const JsValue* new_target{nullptr};     // see JsValue::construct; null when it is the callee
    JsValue* derived_slot{nullptr};         // see JsValue::current_derived_this: where an object it chooses is kept
    bool derived_asked{false};              // current_derived_this() has answered for this call
    bool is_construct{false};
    bool fresh{false};      // set by the caller, consumed by a script function on entry
    // What the callee captures (JsValue::Extra::captured). A native entry point
    // reads its arguments out of here, because a capture of its own would be
    // invisible to the collector; see Extra::captured.
    const std::vector<JsValue>* captured{nullptr};
};

thread_local CallContext t_call_context;

struct CallContextScope {
    CallContext saved;
    CallContextScope(const JsValue& this_val, bool is_construct, const JsValue* callee)
        : saved(std::move(t_call_context)) {
        t_call_context.this_val = this_val;
        t_call_context.callee = callee;
        t_call_context.derived_this = nullptr;
        t_call_context.new_target = nullptr;
        t_call_context.derived_slot = nullptr;
        t_call_context.derived_asked = false;
        t_call_context.is_construct = is_construct;
        t_call_context.fresh = true;
        t_call_context.captured = callee ? callee->payload_captured() : nullptr;
    }
    ~CallContextScope() { t_call_context = std::move(saved); }
};

/// Canonical array index: "0", "17", but not "01", "-1" or "1.5".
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

/// Keys that are engine bookkeeping rather than script-visible properties:
/// symbols ("@@..."), internal slots ("%...") and the legacy "__name__" markers.
///
/// A `#` prefix used to be one of these, because a private field was stored as
/// a property called `#p` and hiding it from enumeration was all that could be
/// done for it. Private members have their own table since Phase 88, so a
/// property a script itself names `#p` is an ordinary property again:
/// `Object.keys`, `getOwnPropertyNames` and `JSON.stringify` all see it, as
/// they do in every other engine.
bool is_hidden_key(const std::string& key) {
    // Phase 1726: a `@@` key is hidden when it is a symbol the engine made,
    // not because of how it is spelled — a script's own `@@anything` property
    // enumerates like any other, which is what Node answers and what
    // `iteration.dat` asks for.
    if (key.size() >= 2 && key[0] == '@' && key[1] == '@') return js_is_symbol_key(key);
    // hid a script's own `@@anything` property from `Object.keys` and `for…in`.
    JsValue ignored;
    if (js_symbol_from_key(key, ignored)) return true;
    // `%` slots are in `JsObject::slots`, not in the property table, so a
    // script's own `%` property is ordinary and must enumerate (row 42).
    // `__name__` is the engine's own bookkeeping -- `__get_x__`, `__set_x__`
    // and the rest -- and is not a property a script made. `__proto__` is the
    // exception: it is Annex B.2.2.1's real accessor on `Object.prototype`, so
    // hiding it was why `Object.getOwnPropertyNames(Object.prototype)` left it
    // out after it had been installed, while
    // `Object.getOwnPropertyDescriptor` answered for it.
    if (key == "__proto__") return false;
    return key.size() >= 5 && key[0] == '_' && key[1] == '_' &&
           key[key.size() - 1] == '_' && key[key.size() - 2] == '_';
}

bool is_legacy_getter_key(const std::string& key) {
    return key.size() > 8 && key.compare(0, 6, "__get_") == 0;
}

JsValue read_entry(const PropertyMap::Entry& entry, const JsValue& receiver) {
    if (entry.flags & PropertyMap::Accessor) {
        if (entry.second.is_function()) return entry.second.call_with_this(receiver, {});
        return JsValue::make_undefined();
    }
    return entry.second;
}

/// What a script function has without storing it: `name`, `length`, and for a
/// constructor the `prototype` object, which is made when it is first asked
/// for and kept in `cell` (the function's own cell; null when it has none and
/// only `name` and `length` can be answered).
bool function_implicit_property(const JsValue& fn, JsObject* cell, const std::string& name, JsValue& out) {
    if (fn.type != JsType::Function) return false;
    const JsValue::FunctionData* fd = fn.function_data();
    if (!fd) return false;
    // `name` and `length` used to be answered here, out of the payload. They
    // are own properties now, installed by `make_function` with the attributes
    // §10.2.9/§10.2.5 give them (Phase 146): answering them from here as well
    // made `has_own_property` say no, `Object.getOwnPropertyNames` omit them,
    // a write to a non-writable property go through, and a delete remove
    // nothing. What is still implicit is the one thing that must be — a
    // constructor's `prototype`, made on first read because most functions are
    // never constructors.
    if (cell && name == "prototype" && (fd->node || fd->bytecode_fn) && fd->is_constructor) {
        // Created on first use: most functions are never constructors.
        JsValue proto = JsValue::make_object();
        proto.define_property("constructor", fn, PropertyMap::Hidden);
        auto& slot = cell->properties.entry(name);
        slot.second = proto;
        slot.flags = PropertyMap::Writable;
        out = proto;
        return true;
    }
    return false;
}

/// True when function_implicit_property would answer `name` for `fn`.
bool function_has_implicit_property(const JsValue& fn, const std::string& name) {
    if (fn.type != JsType::Function) return false;
    const JsValue::FunctionData* fd = fn.function_data();
    if (!fd) return false;
    return name == "prototype" && (fd->node || fd->bytecode_fn) && fd->is_constructor;
}

// True when `name` is the index of a character of the string that a String
// object wraps. Those properties exist without being stored, and are read-only.
static bool is_wrapped_string_index(const JsObject* cell, const std::string& name) {
    if (cell->klass != ObjectClass::String || name.empty() || name[0] < '0' || name[0] > '9') return false;
    const auto* wrapped = static_cast<const JsValue*>(cell->internal.get());
    size_t index = 0;
    return wrapped && wrapped->type == JsType::String && parse_array_index(name, index) &&
           index < wrapped->string_val.length();
}

/// Looks `name` up on `start` and then along its prototype chain. A chain
/// can run through a function (`class B extends A` puts A's cell behind B's),
/// and there the properties a function does not store are asked for too.
bool lookup_chain(JsObject* start, const std::string& name, const JsValue& receiver, JsValue& out) {
    int guard = 0;
    for (JsObject* obj = start; obj && guard < kMaxPrototypeChain; obj = obj->prototype, ++guard) {
        if (obj->exotic) {
            // A proxy in the chain answers [[Get]] with the receiver the walk
            // carries: the get trap sees the reading object, not the proxy
            // (§13.3.5's receiver is whoever asked).
            if (js_cell_is_proxy(obj)) {
                out = js_proxy_get_through_cell(obj, name, receiver);
                return true;
            }
            if (obj->exotic->get(obj, name, out)) return true;
            if (obj->exotic->blocks_prototype(obj, name)) return false;
        }
        auto it = obj->properties.find(name);
        if (it != obj->properties.end()) {
            out = read_entry(*it, receiver);
            return true;
        }
        // An array prototype can have an index of its own, and it keeps those
        // in `array_elements` rather than in the property map: without this,
        // `Array.prototype[4] = 5` would not reach `[1, 2, 3][4]`. A hole is
        // not one of them, so the walk goes on past it.
        if (obj->is_array) {
            // `length` is the other thing an array keeps in `array_elements`
            // rather than in the property map, so a read that falls through
            // to an array prototype did not find it: `Object.create([7, 8, 9])
            // .length` was `undefined` where the language has `3` (finding
            // 138). It is not the object's own property and has no descriptor
            // to describe (`Object.getOwnPropertyDescriptor(o, 'length')` is
            // `undefined`), but `HasProperty(o, 'length')` is true through the
            // chain, so a read has to reach it. The walk stops here whichever
            // object asked, because `length` on the array is where the
            // standard's lookup ends.
            if (name == "length" && (obj->klass != ObjectClass::Arguments || obj->properties.find("length") != obj->properties.end())) {
                // The count, not the storage: a length that names places
                // nothing was written to holds no elements at all (see the
                // grow branch in `set_property`), so the entry is the length
                // and `array_elements` is only where the places below it are.
                const auto entry = obj->properties.find("length");
                if (entry != obj->properties.end()) {
                    out = JsValue::make_number(js_to_number(entry->second));
                    return true;
                }
                out = JsValue::make_number(static_cast<double>(obj->array_elements.size()));
                return true;
            }
            size_t index = 0;
            if (parse_array_index(name, index) && index < obj->array_elements.size()
                && !(obj->array_holes && obj->array_holes->empty_slot(index))) {
                out = obj->array_elements[index];
                return true;
            }
        }
        if (const JsValue* function = obj->function_value()) {
            if (function_implicit_property(*function, obj, name, out)) return true;
        }
        // A String object exposes the characters of the string it wraps
        // without storing them (see `is_wrapped_string_index`): a walk that
        // arrives at one from above — a proxy's forward, `Object.create(str)`
        // — still has to find them, as the walk in `get_property` does.
        if (is_wrapped_string_index(obj, name)) {
            out = static_cast<const JsValue*>(obj->internal.get())->get_property(name);
            return true;
        }
    }
    return false;
}

thread_local int t_to_string_depth = 0;

} // namespace

size_t js_sealed_array_shrink_limit(const JsObject& cell, size_t requested, size_t previous) {
    size_t keep = requested;
    // Dense elements have no individual attribute bits, but seal makes each
    // existing one non-configurable. Holes, including descriptor-backed holes,
    // are not dense elements and must not stop the scan.
    for (size_t end = std::min(cell.array_elements.size(), previous); end > requested; --end) {
        const size_t index = end - 1;
        if (!cell.array_holes || !cell.array_holes->empty_slot(index)) {
            keep = end;
            break;
        }
    }
    // Seal applies to mapped and sparse own properties too, even when their
    // stored configurable bit predates the integrity-level change.
    for (const auto& entry : cell.properties) {
        size_t index = 0;
        if (parse_array_index(entry.first, index) && index >= keep && index < previous)
            keep = index + 1;
    }
    return keep;
}

const JsValue& JsValue::current_this() {
    return t_call_context.this_val;
}

bool JsValue::current_is_construct() {
    return t_call_context.is_construct;
}

bool JsValue::current_requires_new() {
    return !t_call_context.is_construct;
}

namespace {
// An empty capture list, so a native entry point written to take one always
// has something to index.
const std::vector<JsValue>& no_captures() {
    static const std::vector<JsValue> empty;
    return empty;
}
}

const std::vector<JsValue>& JsValue::current_captured() {
    return t_call_context.captured ? *t_call_context.captured : no_captures();
}

// ---------------------------------------------------------------------------
// The object a constructor builds on
// ---------------------------------------------------------------------------
//
// A native constructor reached from a class does not always get the object the
// class's `this` is: `super(...)` hands on the object `new` made, and
// `Reflect.construct(HTMLElement, [], new.target)` hands on nothing at all,
// and neither says by itself whether the caller has an object already. So the
// interface asks for it (current_derived_this), and the answer is made here
// from the call context, once per call: the object the class's constructor was
// given, or — when there is none to give, as under construct_for() — a new one
// with the prototype of new.target.
//
// The element an upgrade builds is not that object: the definition owns it, in
// its construction stack (DomObserverBindings.cpp), and the interface hands it
// back with hand_back_constructed_object() so that `super(...)` makes it
// `this`.

const JsValue* JsValue::current_derived_this() {
    CallContext& context = t_call_context;
    if (context.derived_asked) return context.derived_this;
    context.derived_asked = true;
    // super(...): the object the subclass's constructor was given.
    if (context.derived_this) return context.derived_this;
    const JsValue* new_target = context.new_target;
    JsValue* slot = context.derived_slot;
    if (!slot || !new_target) return nullptr;
    // construct_for(), or an interface that may not have the object
    // super(...) came with: the object is made now, with the
    // prototype new.target has at this moment. Reading that can run a getter,
    // which is a call with a context of its own; this one is back when it
    // returns.
    const JsValue proto = new_target->get_property("prototype");
    // Nothing usable there: the native's own prototype is the right one, and
    // it gets that by building its object as if none had been offered. Null
    // in the slot says that the property was read and what was found.
    JsObject* target = proto.is_object_like() ? proto.as_prototype() : nullptr;
    if (!target) {
        *slot = JsValue::make_null();
        return nullptr;
    }
    *slot = JsValue::make_object();
    slot->object_val->prototype = target;
    context.derived_this = slot;
    return slot;
}

void JsValue::hand_back_constructed_object(const JsValue& object) {
    CallContext& context = t_call_context;
    if (context.derived_slot) *context.derived_slot = object;
}

const JsValue* JsValue::current_new_target() {
    return t_call_context.is_construct ? t_call_context.new_target : nullptr;
}

bool JsValue::take_call_context(JsValue& this_out, bool& is_construct_out, JsValue* callee_out,
                                const JsValue** new_target_out) {
    if (!t_call_context.fresh) {
        this_out = JsValue::make_undefined();
        is_construct_out = false;
        if (callee_out) *callee_out = JsValue::make_undefined();
        if (new_target_out) *new_target_out = nullptr;
        return false;
    }
    t_call_context.fresh = false;
    this_out = t_call_context.this_val;
    is_construct_out = t_call_context.is_construct;
    if (callee_out) *callee_out = t_call_context.callee ? *t_call_context.callee : JsValue::make_undefined();
    if (new_target_out) {
        const JsValue* named = t_call_context.is_construct ? t_call_context.new_target : nullptr;
        *new_target_out = named && named->is_function() ? named : nullptr;
    }
    return true;
}

namespace {

/// The %Function.prototype% a function of this shape hangs under: its kind's
/// own prototype for an async or a generator function, the ordinary one for
/// everything else.
JsObject* function_kind_prototype(const JsValue::FunctionData* fd) {
    // The realm that made the function when it recorded one: cell creation
    // can happen long after the call that made the function returned, and
    // the current realm by then is whoever is asking.
    const JsIntrinsics& realm = (fd && fd->realm) ? *fd->realm : JsIntrinsics::get();
    if (fd == nullptr) return realm.function_proto;
    if (fd->is_generator && fd->is_async) return realm.async_generator_function_proto;
    if (fd->is_generator) return realm.generator_function_proto;
    if (fd->is_async) return realm.async_function_proto;
    return realm.function_proto;
}

}   // namespace

JsObject* JsValue::property_cell(bool create) const {
    if (object_val) return object_val;
    if (!is_function() || !m_extra) return nullptr;
    if (m_extra->cell) return m_extra->cell;
    if (!create) return nullptr;
    // Only a script function gets a cell for the asking. A native function
    // keeps its properties in a table until function_cell() is called on it.
    const FunctionData* fd = function_data();
    if (type != JsType::Function || !fd || (!fd->node && !fd->bytecode_fn)) return nullptr;
    m_extra->cell = Heap::default_heap().allocate_object();
    // Which %Function.prototype% this one hangs under (§20.2.3.2,
    // §27.3.3.2): an async function and a generator function each have one of
    // their own, because `typeof` says "function" for all three and only the
    // chain can tell them apart.
    m_extra->cell->prototype = function_kind_prototype(fd);
    m_extra->cell->klass = ObjectClass::Function;
    return m_extra->cell;
}

JsObject* JsValue::function_cell(JsObject* adopt) const {
    if (!is_function()) return nullptr;
    if (JsObject* cell = property_cell(true)) return cell;
    if (!m_extra) return nullptr;

    // A native function. What it had in its table is copied entry by entry:
    // the table can be shared with another payload (a function value that was
    // changed while it was being built), and a PropertyMap's index points
    // into its own list.
    //
    // An adopted cell keeps the prototype it has. Nothing is asked of the
    // realm for it: the realm is what is being built when this happens.
    JsObject* cell = adopt;
    if (!cell) {
        cell = Heap::default_heap().allocate_object();
        // A fresh cell hangs under %Function.prototype% of the realm that
        // made the function, which js_make_native recorded; a native with
        // no record (make_native_function alone) takes the current realm's,
        // as it always did.
        JsIntrinsics* realm = m_extra->realm ? m_extra->realm : &JsIntrinsics::get();
        cell->prototype = realm->function_proto;
    }
    cell->klass = ObjectClass::Function;
    if (m_extra->props) {
        for (const auto& entry : *m_extra->props) {
            auto& slot = cell->properties.entry(entry.first);
            slot.second = entry.second;
            slot.setter = entry.setter;
            slot.flags = entry.flags;
            if (entry.flags & PropertyMap::Accessor) cell->has_accessors = true;
            if (is_legacy_getter_key(entry.first)) cell->has_legacy_getters = true;
        }
        m_extra->props.reset();
    }
    m_extra->cell = cell;
    return cell;
}

JsIntrinsics* JsValue::function_realm() const {
    if (type == JsType::Function) {
        const FunctionData* fd = function_data();
        return fd ? fd->realm : nullptr;
    }
    if (type == JsType::NativeFunction) {
        if (!m_extra) return nullptr;
        // A bound function has no realm of its own: §10.2.4 takes the
        // target's.
        if (m_extra->bound_target && m_extra->bound_target->is_function())
            return m_extra->bound_target->function_realm();
        // GetFunctionRealm's proxy rule (§7.3.36 step 4): a callable proxy's
        // realm is its target's, however deep the wrapping goes — the proxy
        // is interposition, not a realm of its own. Step 4.a reads the
        // handler slot first: a revoked one is the `null` the standard reads,
        // and that is a TypeError (the `new f()` of a proxy revoked in its
        // own get trap throws before the target is asked for anything — Node
        // v22.22.3 words it with the nameless slot of this path, 'undefined').
        const std::shared_ptr<ProxyData>& proxy_state = js_proxy_data_of(*this);
        if (proxy_state) {
            if (proxy_state->revoked) {
                js_throw_type_error("Cannot perform 'undefined' on a proxy that has been revoked");
            }
            return proxy_state->target.function_realm();
        }
        return m_extra->realm;
    }
    return nullptr;
}

void JsValue::record_realm(JsIntrinsics* realm) {
    if (!is_function()) return;
    mutable_extra().realm = realm;
}

namespace {
/// §10.2.4 `[[Realm]]`, asked for the length of a call.
///
/// `function_realm()` is GetFunctionRealm, and §7.3.36 step 4.a makes *that*
/// throw for a proxy whose handler slot is null. That is the right answer
/// where the standard asks what a proxy's realm is, and the wrong one on the
/// way into a call: a revoked proxy's refusal carries the operation's own
/// words ("Cannot perform 'apply' ..."), decided a moment later by the call
/// itself. So a revoked proxy answers no realm here, and the call refuses in
/// its own sentence.
JsIntrinsics* call_realm(const JsValue& callee) {
    if (callee.type == JsType::NativeFunction) {
        const std::shared_ptr<ProxyData>& state = js_proxy_data_of(callee);
        if (state && state->revoked) return nullptr;
    }
    return callee.function_realm();
}
}  // namespace

JsIntrinsics* JsValue::default_proto_realm() {
    // §10.1.14 step 4.a: the realm GetFunctionRealm answers for the
    // newTarget. The context's newTarget is null when it is the callee, so
    // the callee is the next question, and the current realm is what is
    // left: a top-level pick with nothing running.
    if (t_call_context.new_target && t_call_context.new_target->is_function())
        if (JsIntrinsics* realm = t_call_context.new_target->function_realm())
            return realm;
    if (t_call_context.callee)
        if (JsIntrinsics* realm = t_call_context.callee->function_realm())
            return realm;
    return &JsIntrinsics::get();
}

JsObject* JsValue::as_prototype() const {
    if (object_val) return object_val;
    if (!is_function()) return nullptr;
    JsObject* cell = function_cell();
    if (cell && !cell->function_value()) cell->set_function_value(*this);
    return cell;
}

PropertyMap* JsValue::loose_properties(bool create) const {
    if (properties) return properties.get();
    if (is_function() && m_extra) {
        if (!m_extra->props && create) m_extra->props = std::make_shared<PropertyMap>();
        return m_extra->props.get();
    }
    return nullptr;
}

JsValue JsValue::call(const std::vector<JsValue>& args) const {
    static const JsValue undefined_this;
    return call_with_this(undefined_this, args);
}

JsValue JsValue::call_with_this(const JsValue& this_val, const std::vector<JsValue>& args) const {
    // Every call goes through here or construct(), including the ones built-in
    // functions make to each other: [[[...]]].toString() is join calling
    // toString calling join, with no script function in between for the
    // evaluator's own guard to see.
    if (stack_is_exhausted()) throw JsStackOverflow();
    CallRealmScope realm_scope(call_realm(*this));
    const NativeFn& fn = native_function();
    if (fn) {
        CallContextScope scope(this_val, false, this);
        return fn(args);
    }
    // Functions compiled by the bytecode compiler carry no native entry point.
    if (type == JsType::Function && s_function_caller) {
        return s_function_caller(*this, args, &this_val, nullptr);
    }
    return JsValue::make_undefined();
}

JsValue JsValue::construct(const std::vector<JsValue>& args, const JsValue* this_val,
                           const JsValue* new_target) const {
    static const JsValue undefined_this;
    if (stack_is_exhausted()) throw JsStackOverflow();
    CallRealmScope realm_scope(call_realm(*this));
    const NativeFn& fn = native_function();
    if (fn) {
        CallContextScope scope(this_val ? *this_val : undefined_this, true, this);
        t_call_context.new_target = new_target;
        return fn(args);
    }
    if (type == JsType::Function && s_function_caller) {
        return s_function_caller(*this, args, this_val, new_target ? new_target : this);
    }
    return JsValue::make_undefined();
}

JsValue JsValue::construct_as_super(const std::vector<JsValue>& args, const JsValue& derived_this,
                                    const JsValue* new_target, JsValue* in_place) const {
    static const JsValue undefined_this;
    if (stack_is_exhausted()) throw JsStackOverflow();
    CallRealmScope realm_scope(call_realm(*this));
    const NativeFn& fn = native_function();
    if (fn) {
        JsValue taken;      // what the native built on, when that was not derived_this
        CallContextScope scope(undefined_this, true, this);
        t_call_context.derived_this = &derived_this;
        t_call_context.new_target = new_target;
        t_call_context.derived_slot = &taken;
        JsValue result = fn(args);
        if (in_place && taken.is_object()) *in_place = taken;
        return result;
    }
    return construct(args, &derived_this, new_target);
}

JsValue JsValue::construct_for(const std::vector<JsValue>& args, const JsValue& new_target, JsValue& made) const {
    static const JsValue undefined_this;
    if (stack_is_exhausted()) throw JsStackOverflow();
    CallRealmScope realm_scope(call_realm(*this));
    const NativeFn& fn = native_function();
    if (!fn) return construct(args, nullptr, &new_target);
    CallContextScope scope(undefined_this, true, this);
    t_call_context.new_target = &new_target;
    t_call_context.derived_slot = &made;
    return fn(args);
}

JsValue JsValue::make_object(JsObject* obj) {
    JsValue v;
    v.type = JsType::Object;
    if (obj) {
        // A function's cell, reached through a prototype link: the function.
        if (const JsValue* function = obj->function_value()) return *function;
        v.object_val = obj;
    } else {
        v.object_val = Heap::default_heap().allocate_object();
        v.object_val->prototype = JsIntrinsics::get().object_proto;
    }
    return v;
}

JsValue JsValue::make_symbol(std::string key, std::string description) {
    JsValue v;
    v.type = JsType::Symbol;
    v.string_val = JsString(key);
    // In the extra block, not the property table: a description stored as a
    // property would be an own property of the symbol, and the standard's is
    // not — `hasOwnProperty(Symbol('x'), 'description')` is false in a
    // browser. Nothing in the table is invisible to `ownKeys`. The empty
    // string is a real description (`Symbol('')`), so it is stored like any
    // other; `mark_symbol_without_description` is what says "there is none".
    v.set_symbol_description(std::move(description));
    return v;
}

JsValue JsValue::make_bigint(std::shared_ptr<const BigIntData> data) {
    JsValue v;
    v.type = JsType::BigInt;
    v.mutable_extra().payload = std::move(data);
    return v;
}

const BigIntData* JsValue::big_int_value() const {
    if (!m_extra) return nullptr;
    if (auto digits = std::get_if<std::shared_ptr<const BigIntData>>(&m_extra->payload)) {
        return digits->get();
    }
    return nullptr;
}

const void* JsValue::identity() const {
    if (type == JsType::Function || type == JsType::NativeFunction) {
        // The payload is shared by every copy of a function value and is never
        // replaced after creation, so its address identifies the function.
        if (m_extra) return m_extra.get();
        return object_val;
    }
    return object_val;
}

// ECMAScript Strict Equality Comparison (7.2.16).
// No type coercion happens here, which is the entire point of `===`.
bool strict_equals(const JsValue& a, const JsValue& b) {
    // Different types are never strictly equal, with no coercion.
    if (a.type != b.type) {
        // A function is a function whether it is native or script.
        return a.is_function() && b.is_function() && a.identity() == b.identity();
    }

    switch (a.type) {
        case JsType::Undefined:
        case JsType::Null:
            return true;              // undefined === undefined, null === null
        case JsType::Boolean:
            return a.bool_val == b.bool_val;
        case JsType::Number:
            return a.number_val == b.number_val;   // NaN !== NaN, as required
        case JsType::String:
            return a.string_val == b.string_val;
        case JsType::Symbol:
            return a.string_val == b.string_val;   // the unique key is the identity
        case JsType::BigInt: {
            // Mathematical equality, never identity: 1000n === 10n ** 3n.
            const BigIntData* lhs = a.big_int_value();
            const BigIntData* rhs = b.big_int_value();
            return lhs && rhs && bigint_equal(*lhs, *rhs);
        }
        case JsType::Object:
            // Reference identity, never structural equality.
            return a.object_val == b.object_val;
        case JsType::Function:
        case JsType::NativeFunction:
            return a.identity() == b.identity();
        default:
            return false;
    }
}

bool JsValue::is_truthy() const {
    // The [[IsHTMLDDA]] exotic object is falsy though callable:
    // `if (document.all)` never runs its block (HTML Standard).
    if (is_html_dda()) return false;
    switch (type) {
        case JsType::Undefined:
        case JsType::Null:
            return false;
        case JsType::Boolean:
            return bool_val;
        case JsType::Number:
            return number_val != 0.0 && !std::isnan(number_val);
        case JsType::String:
            return !string_val.empty();
        case JsType::BigInt:
            // Truthy exactly when non-zero, like any other number.
            return big_int_value() && !big_int_value()->is_zero();
        case JsType::Object:
        case JsType::Function:
        case JsType::NativeFunction:
        case JsType::Symbol:
            return true;
    }
    return false;
}

bool JsValue::is_array() const {
    return type == JsType::Object && object_val && object_val->is_array;
}

ArrayElements& JsValue::array_elements() {
    if (!object_val) {
        object_val = Heap::default_heap().allocate_object();
        object_val->is_array = true;
        object_val->klass = ObjectClass::Array;
        object_val->prototype = JsIntrinsics::get().array_proto;
    }
    return object_val->array_elements;
}

const ArrayElements& JsValue::array_elements() const {
    static const ArrayElements s_empty;
    return (object_val && object_val->is_array) ? object_val->array_elements : s_empty;
}

// --- Array holes -----------------------------------------------------------
//
// The bits are kept to the right of the elements: `Holes::shift` moves them
// with the elements when an insert or an erase moves those.

void JsObject::Holes::shift(size_t from, std::ptrdiff_t delta) {
    if (!any() || delta == 0) return;
    // Rebuilt from the bits that are set: an insert or an erase of an array
    // with a hole is rare, and this is linear in the words that exist.
    std::vector<uint64_t> moved;
    const size_t total = bits.size() * 64;
    auto bit = [&](size_t i) { return i < total && ((bits[i >> 6] >> (i & 63)) & 1u); };
    auto put = [&](size_t i) {
        if (i >= moved.size() * 64) moved.resize((i >> 6) + 1, 0);
        moved[i >> 6] |= uint64_t(1) << (i & 63);
    };
    for (size_t i = 0; i < from; ++i) {
        if (bit(i)) put(i);
    }
    for (size_t i = from; i < total; ++i) {
        if (!bit(i)) continue;
        // Nothing at or after `from` can move below zero: an erase only takes
        // away places that were there.
        const std::ptrdiff_t target = static_cast<std::ptrdiff_t>(i) + delta;
        if (target >= 0) put(static_cast<size_t>(target));
    }
    bits = std::move(moved);
}

void JsObject::account_array_hole_growth(size_t old_words) {
    if (!array_holes) return;
    const size_t old_estimate = std::bit_floor(old_words);
    const size_t estimate = std::bit_floor(array_holes->bits.size());
    if (estimate <= old_estimate) return;
    const size_t added_words = estimate - old_estimate;
    const size_t bytes = added_words > std::numeric_limits<size_t>::max() / sizeof(uint64_t)
        ? std::numeric_limits<size_t>::max() : added_words * sizeof(uint64_t);
    array_elements.account_aux_growth(bytes);
}

void JsObject::set_array_hole_bit(size_t index) {
    if (!array_holes) {
        array_holes = std::make_unique<Holes>();
        array_elements.account_aux_growth(sizeof(Holes));
    }
    const size_t old_words = array_holes->bits.size();
    array_holes->set(index);
    account_array_hole_growth(old_words);
}

bool JsValue::is_array_hole(size_t index) const {
    if (!object_val || !object_val->is_array || !object_val->array_holes) return false;
    return object_val->array_holes->empty_slot(index);
}

/// The elements of `cell` moved by `delta` places from `from` onwards (`delta`
/// negative for an erase): the hole bits move with them, and the places that
/// were inserted are elements, not holes.
static void move_holes(JsObject* cell, size_t from, std::ptrdiff_t delta) {
    if (!cell || !cell->array_holes || delta == 0) return;
    const size_t old_words = cell->array_holes->bits.size();
    cell->array_holes->shift(from, delta);
    cell->account_array_hole_growth(old_words);
}

void JsValue::set_array_hole(size_t index) {
    JsObject* cell = object_val.get();
    if (!cell || !cell->is_array) return;
    if (index >= cell->array_elements.size()) cell->array_elements.resize(index + 1, JsValue::make_undefined());
    cell->array_elements[index] = JsValue::make_undefined();
    cell->set_array_hole_bit(index);
}

void JsValue::clear_array_hole(size_t index) {
    if (!object_val || !object_val->array_holes) return;
    object_val->array_holes->clear(index);
}

JsValue JsValue::array_element(size_t index) const {
    if (!object_val || !object_val->is_array) return JsValue::make_undefined();
    if (index >= object_val->array_elements.size()) return JsValue::make_undefined();
    if (is_array_hole(index)) return JsValue::make_undefined();
    return object_val->array_elements[index];
}

JsValue js_array_get(const JsValue& array, size_t index) {
    const JsObject* cell = array.object_val.get();
    if (!cell || !cell->is_array) return JsValue::make_undefined();
    if (index < cell->array_elements.size() && !(cell->array_holes && cell->array_holes->empty_slot(index))) {
        return cell->array_elements[index];
    }
    // A hole, or a place past the end. Nearly always nothing answers for it,
    // and that is known without looking the index up by name; otherwise the
    // long way, which finds what the property map holds for the index — a far
    // place written more than 65,536 past the elements, or what
    // `Object.defineProperty` made of the index — and what the prototype has.
    if (js_array_holes_read_undefined(array)) return JsValue::make_undefined();
    return array.get_property(std::to_string(index));
}

bool js_array_holes_read_undefined(const JsValue& array) {
    const JsObject* cell = array.object_val.get();
    if (!cell || !cell->is_array) return true;
    // Its own: an index is in the property map when a place was written more
    // than kMaxDenseGap past the element vector (`a[70000] = 1` on `[1, 2, 3]`),
    // which is a data property like any other, and when `Object.defineProperty`
    // put one there. The map counts the keys that begin with a digit, so the
    // question costs one load; until Phase 1078 the answer was taken to be no
    // unless an accessor was on the object, and every reader that asks
    // `js_array_get` — `for…of`, spread, `JSON.stringify`, `pop`, `shift`,
    // `reverse` — lost a far place.
    if (cell->properties.index_keys() != 0) return false;
    if (cell->has_accessors || cell->exotic || cell->has_legacy_getters || cell->lookup_fallback) return false;
    // The chain: an array with elements, or a property whose name is a
    // number. What an object is and whether an array has elements is looked
    // at every time, and costs nothing. The names are the long part
    // (Array.prototype and Object.prototype have some sixty between them, and
    // none begins with a digit), so the chain whose names were last found
    // clean is remembered with the count of g_index_named_keys it was found
    // at: the same objects at the same count have the same answer. An object
    // that takes the address of one that is gone starts with no names, and
    // gets every one of them through PropertyMap::entry, which counts.
    struct Clean {
        uint64_t count = 0;
        int length = -1;
        const JsObject* chain[4] = {nullptr, nullptr, nullptr, nullptr};
    };
    static thread_local Clean clean;
    const uint64_t count = g_index_named_keys.load(std::memory_order_relaxed);
    const int remembered = clean.count == count ? clean.length : -1;
    bool same = remembered >= 0;
    const JsObject* chain[4] = {nullptr, nullptr, nullptr, nullptr};
    int length = 0;
    for (const JsObject* proto = cell->prototype; proto; proto = proto->prototype, ++length) {
        if (length >= kMaxPrototypeChain) return false;
        if (proto->exotic || proto->has_legacy_getters || proto->lookup_fallback) return false;
        if (proto->is_array && !proto->array_elements.empty()) return false;
        if (length < 4) {
            chain[length] = proto;
            if (same && (length >= remembered || clean.chain[length] != proto)) same = false;
        } else {
            same = false;
        }
    }
    if (same && length == remembered) return true;
    for (const JsObject* proto = cell->prototype; proto; proto = proto->prototype) {
        for (const auto& entry : proto->properties) {
            if (!entry.first.empty() && entry.first[0] >= '0' && entry.first[0] <= '9') return false;
        }
    }
    if (length <= 4) {
        clean.count = count;
        clean.length = length;
        for (int i = 0; i < 4; ++i) clean.chain[i] = chain[i];
    }
    return true;
}

std::vector<JsValue> JsValue::array_snapshot() const {
    std::vector<JsValue> out;
    if (!object_val || !object_val->is_array) return out;
    out.reserve(object_val->array_elements.size());
    // The iterator reads each place as `a[i]` reads it. When no hole can
    // read as anything, nothing runs between the first place and the last
    // and the storage is the answer; otherwise each place is read in turn,
    // and the length is looked at again each time, because a getter can
    // change it.
    // The length, not the storage: a length that names places nothing was
    // written to holds no elements (Phase 288), and those places are still
    // places the iterator produces -- `[...a]` on five holes is five
    // `undefined`, not an empty array.
    // ToLength of the length: a negative or NaN one (an arguments object's
    // `length` can be set to -1, and deleted, §10.4.4.1) is no place at all.
    const double declared_length = js_to_number(get_property("length"));
    const size_t length = declared_length > 0
        ? static_cast<size_t>(std::min(declared_length, 9007199254740991.0)) : 0;
    out.reserve(length);
    if (js_array_holes_read_undefined(*this)) {
        for (size_t i = 0; i < length; ++i) out.push_back(array_element(i));
    } else {
        for (size_t i = 0; i < length; ++i) out.push_back(js_array_get(*this, i));
    }
    return out;
}

// ECMAScript ToString, except that it never throws for a missing toString():
// host code calls this on arbitrary values and expects a string back.
std::string JsValue::to_string() const {
    switch (type) {
        case JsType::Undefined: return "undefined";
        case JsType::Null: return "null";
        case JsType::Boolean: return bool_val ? "true" : "false";
        case JsType::Number: return js_number_to_string(number_val);
        case JsType::String: return string_val.str();
        case JsType::BigInt: {
            const BigIntData* digits = big_int_value();
            return digits ? bigint_to_string(*digits) : "0";
        }
        case JsType::Symbol: {
            return "Symbol(" + symbol_description_text() + ")";
        }
        case JsType::Object: {
            if (object_val && object_val->is_array) {
                // Array.prototype.toString is join(","); null and undefined are empty.
                if (t_to_string_depth > 64) return "";
                struct Depth { Depth() { ++t_to_string_depth; } ~Depth() { --t_to_string_depth; } } depth;
                std::string res;
                const auto& elements = object_val->array_elements;
                for (size_t i = 0; i < elements.size(); ++i) {
                    if (i) res += ',';
                    // A hole joins as the empty string, like undefined and null.
                    if (is_array_hole(i)) continue;
                    if (!elements[i].is_nullish()) res += elements[i].to_string();
                }
                return res;
            }
            if (t_to_string_depth > 64) return "[object Object]";
            struct Depth { Depth() { ++t_to_string_depth; } ~Depth() { --t_to_string_depth; } } depth;
            for (const char* method : {"toString", "valueOf"}) {
                JsValue fn = get_property(method);
                if (!fn.is_function()) continue;
                JsValue result = fn.call_with_this(*this, {});
                if (!result.is_object_like()) return result.to_string();
            }
            return "[object Object]";
        }
        case JsType::Function:
        case JsType::NativeFunction: {
            std::string name;
            if (const FunctionData* fd = function_data()) {
                // A script function prints as its own source text. Code that
                // tests for built-ins with /native code/ depends on that.
                std::string text;
                if (fd->node || fd->class_node) {
                    text = js_function_source_text(fd->class_node ? fd->class_node.get() : fd->node.get());
                } else if (fd->bytecode_fn && fd->bytecode_fn->source &&
                           fd->bytecode_fn->source_start < fd->bytecode_fn->source_end &&
                           fd->bytecode_fn->source_end <= fd->bytecode_fn->source->size()) {
                    text = fd->bytecode_fn->source->substr(
                        fd->bytecode_fn->source_start,
                        fd->bytecode_fn->source_end - fd->bytecode_fn->source_start);
                }
                if (!text.empty()) return text;
                name = fd->name;
            }
            else {
                // In the function's cell once it has one, in its table before.
                const JsObject* cell = property_cell();
                const PropertyMap* map = cell ? &cell->properties : loose_properties();
                if (map) {
                    auto it = map->find("name");
                    if (it != map->end()) name = it->second.string_val.str();
                }
            }
            // Bound functions print without a name, as V8 prints them.
            if (name.compare(0, 6, "bound ") == 0) name.clear();
            return "function " + name + "() { [native code] }";
        }
    }
    return "undefined";
}

std::string JsValue::inspect() const {
    if (type == JsType::Number && number_val == 0.0 && std::signbit(number_val)) return "-0";
    if (type == JsType::BigInt) {
        // Node's console prints a BigInt with the literal's `n` suffix.
        const BigIntData* digits = big_int_value();
        if (digits) return bigint_to_string(*digits) + "n";
    }
    if (type == JsType::Object && object_val && object_val->is_array) {
        if (t_to_string_depth > 64) return "[...]";
        struct Depth { Depth() { ++t_to_string_depth; } ~Depth() { --t_to_string_depth; } } depth;
        std::string res = "[";
        const auto& elements = object_val->array_elements;
        for (size_t i = 0; i < elements.size(); ++i) {
            if (i) res += ", ";
            res += elements[i].inspect();
        }
        return res + "]";
    }
    return to_string();
}

// Lenient host conversion: never NaN. Bindings use this for coordinates and
// sizes, where a missing argument should behave like 0. Script arithmetic uses
// js_to_number(), which follows ECMAScript.
double JsValue::to_number() const {
    switch (type) {
        case JsType::Undefined: return 0.0;
        case JsType::Null: return 0.0;
        case JsType::Boolean: return bool_val ? 1.0 : 0.0;
        case JsType::Number: return number_val;
        case JsType::String: {
            try { return std::stod(string_val.str()); } catch (...) { return 0.0; }
        }
        case JsType::BigInt: {
            // The nearest double, the way Number() converts one — host code
            // never wants this to be NaN, and script arithmetic has its own
            // js_to_number that throws for a BigInt.
            const BigIntData* digits = big_int_value();
            return digits ? bigint_to_double(*digits) : 0.0;
        }
        default: return 0.0;
    }
}

JsObject* JsValue::prototype_object() const {
    // A proxy's [[GetPrototypeOf]] is its getPrototypeOf trap (or its
    // target's): the cell's own link is null, because §10.5.14 ProxyCreate
    // leaves it that way and everything the proxy inherits comes through the
    // traps or the forwards.
    if (js_cell_is_proxy(property_cell())) return js_proxy_prototype_object(*this);
    if (JsObject* cell = property_cell()) return cell->prototype;
    if (is_function()) return JsIntrinsics::get().function_proto;
    return nullptr;
}

JsValue js_get_from_chain(JsObject* start, const std::string& name, const JsValue& receiver) {
    JsValue found;
    if (lookup_chain(start, name, receiver, found)) return found;
    return JsValue::make_undefined();
}

bool js_set_prototype(JsObject* cell, JsObject* proto) {
    if (!cell) return true;
    // A proxy's [[SetPrototypeOf]] is its setPrototypeOf trap (or its
    // target's); the bits below are the ordinary object's to read.
    if (js_cell_is_proxy(cell)) return js_proxy_set_prototype(js_proxy_value_of_cell(cell), proto);
    if (cell->prototype == proto) return true;       // nothing changes, so nothing can refuse it
    // 9.4.7.1 immutable prototype exotic: Object.prototype's [[SetPrototypeOf]] only
    // succeeds when V == current (null). Otherwise false even though extensible.
    if (cell == JsIntrinsics::get().object_proto) return false;
    if (!cell->extensible) return false;             // Object.preventExtensions, seal, freeze
    for (JsObject* p = proto; p; p = p->prototype) {
        if (p == cell) return false;
    }
    cell->prototype = proto;
    return true;
}

bool js_set_with_receiver(JsObject* start, const std::string& name, const JsValue& value, const JsValue& receiver) {
    JsObject* receiver_cell = receiver.is_object_like() ? receiver.property_cell(false) : nullptr;
    int guard = 0;
    for (JsObject* obj = start; obj && guard < kMaxPrototypeChain; obj = obj->prototype, ++guard) {
        if (obj->exotic && obj->exotic->blocks_prototype(obj, name)) {
            if (obj == receiver_cell) {
                switch (obj->exotic->set(obj, name, value)) {
                    case JsExotic::SetResult::Handled: return true;
                    case JsExotic::SetResult::Refused: return false;
                    case JsExotic::SetResult::NotHandled: break;
                }
            } else {
                // A proxy in the chain runs its set trap with the receiver the
                // walk carries (the receiver is who OrdinarySetWithOwnDescriptor
                // hands on), and its answer is the walk's answer.
                if (js_cell_is_proxy(obj)) {
                    return js_proxy_set_through_cell(obj, name, value, receiver);
                }
                if (!obj->exotic->has(obj, name)) return true;
                bool enumerable = true, writable = true;
                if (obj->exotic->computed_property(obj, name, enumerable, writable) && !writable) {
                    return false;
                }
                break;
            }
        }
        auto it = obj->properties.find(name);
        if (it != obj->properties.end()) {
            if (it->flags & PropertyMap::Accessor) {
                const std::shared_ptr<JsValue> setter = it->setter;
                if (!setter || !setter->is_function()) return false;
                setter->call_with_this(receiver, {value});
                return true;
            }
            // A frozen object keeps its property map's `writable` bits as
            // they were and answers `writable: false` from the bit on the
            // object, so the walk asks that bit too: without it a frozen
            // property on the prototype let the receiver grow an own one,
            // where §10.1.9.1 step 2.b.i refuses the write (Phase 1268).
            if (!(it->flags & PropertyMap::Writable) || obj->frozen) return false;
            break;
        }
        if (obj->exotic && obj->exotic->has(obj, name)) {
            bool enumerable = true;
            bool writable = false;
            if (obj->exotic->computed_property(obj, name, enumerable, writable)) {
                if (!writable) return false;
                break;
            }
        }
        if (obj->is_array) {
            if (name == "length") {
                if (obj->frozen) return false;
                break;
            }
            size_t index = 0;
            if (parse_array_index(name, index) && index < obj->array_elements.size() &&
                !(obj->array_holes && obj->array_holes->empty_slot(index))) {
                if (obj->frozen) return false;
                break;
            }
        }
        if (is_wrapped_string_index(obj, name)) return false;
        if (obj->function_value() && (name == "name" || name == "length")) return false;
    }

    if (!receiver.is_object_like()) return false;
    JsValue target = receiver;
    JsObject* cell = target.property_cell(true);
    if (!cell) return false;

    if (cell->exotic) {
        bool exotic_result = false;
        if (cell->exotic->define_own_property(
                cell, name, false,
                true, true,
                true, true,
                true, true,
                true, value, exotic_result)) {
            return exotic_result;
        }
    }

    if (auto existing = cell->properties.find(name); existing != cell->properties.end()) {
        if (existing->flags & PropertyMap::Accessor) return false;
        if (!(existing->flags & PropertyMap::Writable) || cell->frozen) return false;
        existing->second = value;
        return true;
    }
    if (cell->exotic) {
        switch (cell->exotic->set(cell, name, value)) {
            case JsExotic::SetResult::Handled: return true;
            case JsExotic::SetResult::Refused: return false;
            case JsExotic::SetResult::NotHandled: break;
        }
    }
    if (cell->is_array) {
        if (name == "length") return target.set_property(name, value);
        size_t index = 0;
        if (parse_array_index(name, index) && index < cell->array_elements.size() && !target.is_array_hole(index)) {
            if (cell->frozen) return false;
            cell->array_elements[index] = value;
            return true;
        }
    }
    if (is_wrapped_string_index(cell, name)) return false;
    if (cell->function_value() && (name == "name" || name == "length")) return false;
    if (name == "prototype" && target.is_function()) {
        // Materialize an ordinary function's implicit `prototype` before updating it.
        (void)target.get_property(name);
        if (auto existing = cell->properties.find(name); existing != cell->properties.end()) {
            if (existing->flags & PropertyMap::Accessor) return false;
            if (!(existing->flags & PropertyMap::Writable) || cell->frozen) return false;
            existing->second = value;
            return true;
        }
    }
    return target.create_data_property(name, value);
}

bool JsValue::has_own_property(const std::string& name) const {
    size_t index = 0;
    if (type == JsType::String) {
        if (name == "length") return true;
        return parse_array_index(name, index) && index < string_val.length();
    }
    // A proxy owns what its getOwnPropertyDescriptor trap reports (or what its
    // target owns, on a forward): the cell below is one it keeps nothing in,
    // so the ordinary table answers would all be no. The trap's invariants
    // throw from here, as §19.2.3.2 step 4 asks them to.
    if (js_value_is_proxy(*this)) {
        return !js_proxy_get_own_property_descriptor(*this, name).is_undefined();
    }
    if (JsObject* cell = property_cell()) {
        if (cell->exotic && cell->exotic->has(cell, name)) return true;
        // A cross-origin Window or Location owns exactly its exposed table
        // (§7.2.3.5): the members it holds as own properties — an interface's
        // [LegacyUnforgeable] accessors among them — are not its cross-origin
        // own properties, and `hasOwnProperty` says so. The exotic's `has`
        // above answered the spec's cross-origin set first; what this guard
        // adds is the refusal of the same-origin map below, where an own
        // `document` or `top` would otherwise answer as if the caller had
        // the origin to reach it.
        std::vector<std::string> exposed;
        if (dom::cross_origin_own_keys(*this, true, exposed)) {
            if (name == "then") return true;
            size_t at = 0;
            if (parse_array_index(name, at)) {
                const size_t frames = std::count_if(exposed.begin(), exposed.end(),
                                                    [](const std::string& key) {
                                                        size_t value = 0;
                                                        return parse_array_index(key, value);
                                                    });
                return at < frames;
            }
            return std::find(exposed.begin(), exposed.end(), name) != exposed.end();
        }
        if (cell->is_array) {
            if (name == "length" && (cell->klass != ObjectClass::Arguments || cell->properties.find("length") != cell->properties.end())) return true;
            if (parse_array_index(name, index)) {
                // Dense elements carry no attributes. A place in the vector
                // is own unless it is a hole; properties with explicit
                // descriptors (and very sparse elements, which live only in
                // the map) are found there instead.
                if (index < cell->array_elements.size() && !is_array_hole(index)) return true;
                return cell->properties.find(name) != cell->properties.end();
            }
        }
        if (is_wrapped_string_index(cell, name)) return true;
        if (cell->properties.find(name) != cell->properties.end()) return true;
        // A name this object owns outside the table -- the global object's
        // declarations. The same hook `[[Delete]]` asks below, so the two
        // agree about what is owned. A cross-origin Window reports only its
        // exposed table (§7.2.3.5), so the environment is not asked for it.
        if (cell->own_property_hook) {
            std::vector<std::string> exposed;
            const bool cross_origin = dom::cross_origin_own_keys(*this, true, exposed);
            if (!cross_origin) {
                bool owned = false;
                if ((*cell->own_property_hook)(name, /*remove=*/false, owned) && owned) return true;
            }
        }
    }
    if (const PropertyMap* map = loose_properties()) {
        if (map->find(name) != map->end()) return true;
    }
    // What a script function has without storing it, the `prototype` of a
    // constructor included: it is there before it is first read.
    return function_has_implicit_property(*this, name);
}

bool JsValue::has_property(const std::string& name) const {
    // §13.3.10 [[HasProperty]]: the has trap (or the target's walk). The
    // gopd question below answers "is it an *own* property" and must not
    // stand in for this one — a handler that only has a `has` trap would be
    // asked the wrong question.
    if (js_value_is_proxy(*this)) return js_proxy_has(*this, name);
    if (has_own_property(name)) return true;
    if (object_val && object_val->exotic && object_val->exotic->blocks_prototype(object_val, name)) {
        return false;
    }
    if (object_val && object_val->is_array && name == kIteratorKey) return true;
    JsObject* proto = nullptr;
    const auto& intrinsics = JsIntrinsics::get();
    switch (type) {
        case JsType::String: proto = intrinsics.string_proto; break;
        case JsType::Number: proto = intrinsics.number_proto; break;
        case JsType::Boolean: proto = intrinsics.boolean_proto; break;
        case JsType::Symbol: proto = intrinsics.symbol_proto; break;
        case JsType::BigInt: proto = intrinsics.bigint_proto; break;
        default: proto = prototype_object(); break;
    }
    int guard = 0;
    // `caller` and `arguments` answer `true` for every function that does not
    // store them itself because %Function.prototype% carries the pair as real
    // accessors (Phase 269), not because of anything here.
    for (JsObject* obj = proto; obj && guard < kMaxPrototypeChain; obj = obj->prototype, ++guard) {
        if (obj->exotic) {
            if (obj->exotic->has(obj, name)) return true;
            if (obj->exotic->blocks_prototype(obj, name)) return false;
        }
        if (obj->properties.find(name) != obj->properties.end()) return true;
        if (obj->is_array) {
            // `length` and the indices are both kept in `array_elements` and
            // not in the property map, so `HasProperty` has to answer for
            // both — the same two answers `lookup_chain` gives a read
            // (finding 138).
            if (name == "length" && (obj->klass != ObjectClass::Arguments || obj->properties.find("length") != obj->properties.end())) return true;
            size_t index = 0;
            if (parse_array_index(name, index) && index < obj->array_elements.size()
                && !(obj->array_holes && obj->array_holes->empty_slot(index))) return true;
        }
        if (const JsValue* function = obj->function_value()) {
            if (function_has_implicit_property(*function, name)) return true;
        }
    }
    if (object_val && object_val->lookup_fallback) {
        JsValue ignored;
        if ((*object_val->lookup_fallback)(name, ignored)) return true;
    }
    return false;
}

bool JsValue::delete_property(const std::string& name) {
    // A constructor's `prototype` cannot be deleted, whether it has been made yet or not.
    if (name == "prototype" && function_has_implicit_property(*this, name)) return false;
    // A *primitive* string has characters that are not configurable, and no
    // cell to hold them: `delete 'ab'[0]` under `'use strict'` is V8's
    // "Cannot delete property '0' of [object String]" (Node v22.22.3). This
    // engine answered `true` — the characters were refused for a *write* by
    // `is_wrapped_string_index` below, but a primitive never reaches it,
    // because there is no cell. `length` is not configurable either.
    if (type == JsType::String) {
        if (name == "length") return false;
        size_t index = 0;
        if (parse_array_index(name, index) && index < string_val.length()) return false;
        return true;
    }
    if (JsObject* cell = property_cell()) {
        if (cell->exotic) {
            bool result = true;
            if (cell->exotic->remove(cell, name, result)) return result;
        }
        if (cell->frozen || cell->sealed) {
            return !has_own_property(name);
        }
        if (is_wrapped_string_index(cell, name)) return false;
        // `length` of an array is not an element and not in the property map:
        // it is computed, and it is not configurable, so [[Delete]] answers
        // false and a strict-mode delete is a TypeError.
        // An arguments object's `length` is configurable (§10.4.4.1), so it is
        // an entry that a delete removes like any other.
        if (cell->is_array && name == "length" && cell->klass != ObjectClass::Arguments) return false;
        size_t index = 0;
        if (cell->is_array && parse_array_index(name, index)) {
            // An index can also be in the property map: `Object.defineProperty`
            // puts an accessor there, and a data property defined over one
            // stays there too. Both are the index's own property, so both have
            // to go; and erasing one that was never an element must not mark a
            // hole, or `0 in [, ]` stays true after `delete Array.prototype[0]`.
            auto mapped = cell->properties.find(name);
            if (mapped != cell->properties.end()) {
                if (!(mapped->flags & PropertyMap::Configurable)) return false;
                cell->properties.erase(name);
            }
            // A delete of an element leaves a hole: the index stops being an
            // own property, and stays one of the array's places (its `length`
            // does not move).
            auto& elements = cell->array_elements;
            if (index < elements.size()) set_array_hole(index);
            return true;
        }
        auto it = cell->properties.find(name);
        if (it == cell->properties.end()) {
            // Not in the table, but this object may own the name anyway: the
            // global object's declarations live in the global environment.
            // Answering `true` without asking is what made
            // `delete globalThis.Error` report a removal it never made.
            bool result = true;
            if (cell->own_property_hook) {
                std::vector<std::string> exposed;
                const bool cross_origin = dom::cross_origin_own_keys(*this, true, exposed);
                if (!cross_origin && (*cell->own_property_hook)(name, /*remove=*/true, result)) {
                    return result;
                }
            }
            return true;
        }
        if (!(it->flags & PropertyMap::Configurable)) return false;
        cell->properties.erase(name);
        return true;
    }
    if (PropertyMap* map = loose_properties()) {
        auto it = map->find(name);
        if (it == map->end()) return true;
        if (!(it->flags & PropertyMap::Configurable)) return false;
        map->erase(name);
    }
    return true;
}

std::vector<std::string> JsValue::own_keys(bool include_non_enumerable) const {
    std::vector<std::string> keys;
    if (type == JsType::String) {
        size_t length = string_val.length();
        for (size_t i = 0; i < length; ++i) keys.push_back(std::to_string(i));
        if (include_non_enumerable) keys.emplace_back("length");
        return keys;
    }

    JsObject* cell = property_cell();
    if (cell && cell->exotic) {
        if (include_non_enumerable) cell->exotic->own_keys(cell, keys);
        else cell->exotic->keys(cell, keys);
    }
    // Names this object owns outside the property table -- the global object's
    // declarations. Collected here and merged below, so a name that is in both
    // is reported once.
    //
    // Not for a cross-origin Window or Location: HTML §7.2.3.5 says such an
    // object reports exactly the exposed table and nothing else, and the
    // environment's declarations are not in it. `reflected_own_keys` filters
    // before calling here, but `has_own_property` and `[[Delete]]` ask the
    // hook direct, so the test has to be here as well.
    std::vector<std::string> hooked_keys;
    bool cross_origin = false;
    if (cell && cell->own_keys_hook) {
        std::vector<std::string> exposed;
        cross_origin = dom::cross_origin_own_keys(*this, true, exposed);
    }
    const bool has_hooked_keys = cell && cell->own_keys_hook && !cross_origin &&
        (*cell->own_keys_hook)(!include_non_enumerable, hooked_keys);
    // The keys of the property map: the ones that are an index in ascending
    // order, then the rest in the order they were made.
    const PropertyMap* map = cell ? &cell->properties : loose_properties();
    std::vector<std::pair<size_t, const std::string*>> index_keys;
    std::vector<const std::string*> named_keys;
    if (map) {
        for (const auto& entry : *map) {
            if (is_hidden_key(entry.first)) continue;
            if (!include_non_enumerable && !(entry.flags & PropertyMap::Enumerable)) continue;
            size_t index = 0;
            if (parse_array_index(entry.first, index)) index_keys.emplace_back(index, &entry.first);
            else named_keys.push_back(&entry.first);
        }
        std::sort(index_keys.begin(), index_keys.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
    }

    if (cell && cell->is_array) {
        // A hole is not a key, unless the map has the index (has_own_property
        // says how it comes to): then it is a key where its number puts it,
        // among the elements, and is not listed a second time below. An
        // index the map has where an element is is not listed at all: the
        // element is the property.
        const size_t length = cell->array_elements.size();
        size_t mapped = 0;
        for (size_t i = 0; i < length; ++i) {
            if (!is_array_hole(i)) {
                keys.push_back(std::to_string(i));
                continue;
            }
            while (mapped < index_keys.size() && index_keys[mapped].first < i) ++mapped;
            if (mapped < index_keys.size() && index_keys[mapped].first == i) keys.push_back(*index_keys[mapped].second);
        }
        index_keys.erase(std::remove_if(index_keys.begin(), index_keys.end(),
                                        [&](const auto& key) { return key.first < length; }),
                         index_keys.end());
        if (include_non_enumerable) keys.emplace_back("length");
    }
    if (cell && cell->klass == ObjectClass::String) {
        // The characters come first; `length` is in the property map already.
        const auto* wrapped = static_cast<const JsValue*>(cell->internal.get());
        if (wrapped && wrapped->type == JsType::String) {
            size_t length = wrapped->string_val.length();
            for (size_t i = 0; i < length; ++i) keys.push_back(std::to_string(i));
        }
    }

    for (const auto& [index, key] : index_keys) { (void)index; keys.push_back(*key); }
    for (const auto* key : named_keys) {
        // An array's `length` is listed in the array's own order above, and
        // an entry for it is only where the length names places nothing was
        // written to: listing it twice is what test262's
        // `order-after-define-property` catches.
        if (cell && cell->is_array && include_non_enumerable && *key == "length") continue;
        keys.push_back(*key);
    }
    if (has_hooked_keys) {
        for (const std::string& name : hooked_keys) {
            if (is_hidden_key(name)) continue;
            bool already = false;
            for (const std::string& have : keys) {
                if (have == name) { already = true; break; }
            }
            if (!already) keys.push_back(name);
        }
    }
    return keys;
}

void JsValue::define_property(const std::string& name, JsValue value, uint8_t flags) {
    PropertyMap* map = nullptr;
    if (JsObject* cell = property_cell(true)) {
        map = &cell->properties;
        if (is_legacy_getter_key(name)) cell->has_legacy_getters = true;
        if (cell->exotic) {
            JsExotic::PropertyDefinition definition;
            definition.value = &value;
            definition.unwritable = !(flags & PropertyMap::Writable);
            definition.enumerable = (flags & PropertyMap::Enumerable) != 0;
            definition.configurable = (flags & PropertyMap::Configurable) != 0;
            // The host keeps the name: the value and the attributes stay where
            // the host holds them (an arguments place is its parameter's
            // binding, and the flags the host narrowed are its own), so
            // nothing is written into the dense elements or beside them.
            const JsExotic::Definition outcome = cell->exotic->defining(cell, name, definition);
            if (outcome == JsExotic::Definition::Given) {
                // It has given the name up and left the value it held in the
                // table for it, over a hole: the table is what answers now, so
                // it must be asked before the elements (JsValue::get_property,
                // has_own_property) and the descriptor must come from it.
                cell->has_accessors = true;
                uint8_t kept_flags = static_cast<uint8_t>(flags & ~PropertyMap::Accessor);
                // `entry` answers a mutable reference to the entry for the
                // name — null-iterator aside, the map is never indexed by a
                // temporary, so this is the entry the table now holds.
                PropertyMap::Entry& fresh = map->entry(name);
                if (definition.value != nullptr) fresh.second = value;
                fresh.setter.reset();
                fresh.flags = kept_flags;
                return;
            }
            if (outcome == JsExotic::Definition::Kept) {
                // The host object keeps the name and has applied the whole
                // descriptor itself — the value into its place and the
                // attributes into a table entry of its own making — so nothing
                // here is written for it.
                return;
            }
        }
    } else {
        map = loose_properties(true);
        if (!map) {
            properties = std::make_shared<PropertyMap>();
            map = properties.get();
        }
    }
    auto& entry = map->entry(name);
    entry.second = std::move(value);
    entry.setter.reset();
    entry.flags = static_cast<uint8_t>(flags & ~PropertyMap::Accessor);
}

void JsValue::define_accessor(const std::string& name, const JsValue& getter, const JsValue& setter, uint8_t flags) {
    PropertyMap* map = nullptr;
    if (JsObject* cell = property_cell(true)) {
        map = &cell->properties;
        // A host object is asked first: it may answer for the place, and for an
        // arguments place an accessor descriptor unmaps it (§10.6
        // [[DefineOwnProperty]] step 5.a.i) and leaves the accessor to be
        // stored below like any other. Asking after storing it would let the
        // mapping's own bookkeeping write over the accessor.
        if (cell->exotic) {
            JsExotic::PropertyDefinition definition;
            definition.accessor = true;
            definition.unwritable = !(flags & PropertyMap::Writable);
            definition.enumerable = (flags & PropertyMap::Enumerable) != 0;
            definition.configurable = (flags & PropertyMap::Configurable) != 0;
            if (cell->exotic->defining(cell, name, definition) == JsExotic::Definition::Kept) return;
        }
        cell->has_accessors = true;
        size_t index = 0;
        if (cell->is_array && parse_array_index(name, index)) {
            // An accessor on an index of an array. The elements hold values
            // and nothing else, so the accessor goes into the property map
            // like any other, and the place is made a hole: every read of an
            // index answers with the element when there is one and goes on
            // to the map when there is a hole (has_own_property,
            // get_property, set_property), so the hole is what makes the
            // accessor the index's property. Before this the element stayed
            // and was the answer, and the accessor was never called.
            //
            // An index at or past the end makes the array that long, as
            // defining any index does; the places in between are holes.
            auto& elements = cell->array_elements;
            if (index > elements.size() + (1u << 24)) {
                js_throw_range_error("Array index too far past the end of the array");
            }
            const size_t previous = elements.size();
            if (index >= previous) elements.resize(index + 1, JsValue::make_undefined());
            else elements[index] = JsValue::make_undefined();
            for (size_t i = std::min(previous, index); i <= index; ++i) cell->set_array_hole_bit(i);
        }
    } else {
        map = loose_properties(true);
        if (!map) {
            properties = std::make_shared<PropertyMap>();
            map = properties.get();
        }
    }
    auto& entry = map->entry(name);
    entry.second = getter;
    entry.setter = setter.is_function() ? std::make_shared<JsValue>(setter) : nullptr;
    entry.flags = static_cast<uint8_t>((flags | PropertyMap::Accessor) & ~PropertyMap::Writable);
}

// ---------------------------------------------------------------------------
// Private fields, methods and accessors
// ---------------------------------------------------------------------------
//
// The brand check is the whole difference between these and get_property: a
// private slot belongs to the object, not to a chain, and an object that the
// declaring class did not make carries nothing under the name. Reading such a
// name is an error rather than `undefined`, which is what makes a private field
// private: outside code cannot even tell whether the object has one.

namespace {
/// The own private slot for `key`, or null: the brand check, and the only way
/// into the private table.
PropertyMap::Entry* private_entry_of(const JsValue& value, const std::string& key) {
    JsObject* cell = value.property_cell();
    PropertyMap* map = cell ? cell->private_map() : nullptr;
    if (!map) return nullptr;
    auto found = map->find(key);
    return found == map->end() ? nullptr : &*found;
}
}   // namespace

bool JsValue::has_private(const std::string& key) const {
    return private_entry_of(*this, key) != nullptr;
}

void JsValue::private_accessor(const std::string& key, JsValue& getter, JsValue& setter) const {
    const PropertyMap::Entry* entry = private_entry_of(*this, key);
    if (!entry || !(entry->flags & PropertyMap::Accessor)) return;
    getter = entry->second;
    if (entry->setter) setter = *entry->setter;
}

JsValue JsValue::get_private(const std::string& key, const std::string& display) const {
    const PropertyMap::Entry* entry = private_entry_of(*this, key);
    if (!entry) {
        js_throw_type_error("Cannot read private member " + display +
                            " from an object whose class did not declare it");
    }
    if (entry->flags & PropertyMap::Accessor) {
        if (!entry->second.is_function()) {
            js_throw_type_error("'" + display + "' was defined without a getter");
        }
        return entry->second.call_with_this(*this, {});
    }
    return entry->second;
}

void JsValue::set_private(const std::string& key, const JsValue& value, const std::string& display) {
    PropertyMap::Entry* entry = private_entry_of(*this, key);
    if (!entry) {
        js_throw_type_error("Cannot write private member " + display +
                            " to an object whose class did not declare it");
    }
    if (entry->flags & PropertyMap::Accessor) {
        // An accessor pair with no setter refuses the write, as it does in
        // strict code, which every class body is.
        if (!entry->setter) {
            js_throw_type_error("Cannot set private accessor " + display + " which has only a getter");
        }
        entry->setter->call_with_this(*this, {value});
        return;
    }
    if (!(entry->flags & PropertyMap::Writable)) {
        js_throw_type_error("Cannot assign to read only private member " + display);
    }
    entry->second = value;
}

void JsValue::define_private(const std::string& key, JsValue value, uint8_t flags, bool reinstall) {
    JsObject* cell = property_cell(true);
    PropertyMap* map = cell ? cell->private_map(true) : nullptr;
    if (!map) js_throw_type_error("Cannot define a private member on this value");
    // §7.3.14 PrivateFieldAdd, step 1: "If O.[[PrivateElements]] contains an
    // element whose [[PrivateName]] is privateName, throw a TypeError". The
    // slots are the object's [[PrivateElements]], not its properties, so step
    // 2 appends without asking whether the object is extensible — a base class
    // that closes the object in its constructor leaves the subclass's field
    // perfectly installable, and Node v22.22.3 agrees. What is refused is the
    // same name twice: an object a parent gave back (`return o`) is branded
    // once, and a second `new C(o)` with it is a TypeError, which is what
    // test262's `privatefieldadd-typeerror` and the
    // `private-method-double-initialisation` cases measure.
    //
    // §7.3.16 PrivateMethodAdd is the same step 1 and nothing else, so the two
    // are one check here; `flags` only decides which error says what.
    if (!reinstall && map->find(key) != map->end()) {
        const bool field = (flags & (PropertyMap::Writable | PropertyMap::Enumerable | PropertyMap::Configurable)) ==
                           PropertyMap::Default;
        js_throw_type_error(field ? "Cannot initialise the same private field twice"
                                  : "Cannot initialise the same private member twice");
    }
    auto& entry = map->entry(key);
    entry.second = std::move(value);
    entry.setter.reset();
    entry.flags = static_cast<uint8_t>(flags & ~PropertyMap::Accessor);
}

void JsValue::define_private_accessor(const std::string& key, const JsValue& getter, const JsValue& setter,
                                      uint8_t flags, bool reinstall) {
    JsObject* cell = property_cell(true);
    PropertyMap* map = cell ? cell->private_map(true) : nullptr;
    if (!map) js_throw_type_error("Cannot define a private member on this value");
    // PrivateMethodAdd's step 2 again: `get #a` and `set #a` are one member
    // written in two halves, and the second half is a reinstall, not a second
    // declaration. A declaration of a name the object already carries — a
    // constructor entered twice with the same object — is a TypeError.
    if (!reinstall && map->find(key) != map->end()) {
        js_throw_type_error("Cannot initialise the same private accessor twice");
    }
    auto& entry = map->entry(key);
    entry.second = getter;
    entry.setter = setter.is_function() ? std::make_shared<JsValue>(setter) : nullptr;
    entry.flags = static_cast<uint8_t>((flags | PropertyMap::Accessor) & ~PropertyMap::Writable);
}

// The EventTarget methods, for any node: elements, text nodes and the document.
namespace {

/// True when `Object.prototype`'s own `__proto__` entry is no longer the
/// accessor `install_object_builtins` put there -- a script replaced it, and
/// the replacement is what a read must call.
bool object_proto_has_replaced_accessor() {
    const JsObject* op = JsIntrinsics::get().object_proto;
    if (!op) return false;
    const auto it = op->properties.find("__proto__");
    if (it == op->properties.end()) return true;      // removed: nothing to stand in for
    if (!(it->flags & PropertyMap::Accessor)) return true;
    const JsValue& getter = it->second;
    // The installed getter is a native whose name is "get __proto__".
    if (!getter.is_function() || !getter.function_data()) return true;
    return getter.function_data()->name != "get __proto__";
}

/// True when `start` reaches `Object.prototype`, which is where the `__proto__`
/// accessor lives. An object that replaced that prototype with `null` (or with
/// anything else not ending there) has no `__proto__` to answer with.
bool prototype_chain_has_object_proto(JsObject* start) {
    JsObject* proto = start;
    for (int depth = 0; proto && depth < 1000; ++depth) {
        if (proto == JsIntrinsics::get().object_proto) return true;
        proto = proto->prototype;
    }
    return false;
}

} // namespace

JsValue JsValue::get_property(const std::string& name) const {
    // Primitives have no properties of their own; they borrow the methods of
    // their wrapper prototype (String.prototype and friends).
    if (type == JsType::String) {
        // `s.length` and `s[i]` run once per character in any loop over a
        // string, so neither may read the text: the length is a field of the
        // handle and a code unit is one array read. See JsString.
        if (name == "length") return JsValue::make_number(static_cast<double>(string_val.length()));
        size_t index = 0;
        if (parse_array_index(name, index)) {
            if (index < string_val.length()) return JsValue::make_string(JsString::from_unit(string_val.unit_at(index)));
            return JsValue::make_undefined();
        }
        JsValue found;
        if (lookup_chain(JsIntrinsics::get().string_proto, name, *this, found)) return found;
        return JsValue::make_undefined();
    }
    if (type == JsType::Number || type == JsType::Boolean || type == JsType::Symbol ||
        type == JsType::BigInt) {
        const auto& intrinsics = JsIntrinsics::get();
        JsObject* proto = type == JsType::Number ? intrinsics.number_proto
                        : type == JsType::Boolean ? intrinsics.boolean_proto
                        : type == JsType::Symbol ? intrinsics.symbol_proto
                                                 : intrinsics.bigint_proto;
        JsValue found;
        if (lookup_chain(proto, name, *this, found)) return found;
        return JsValue::make_undefined();
    }
    if (type == JsType::Undefined || type == JsType::Null) return JsValue::make_undefined();

    // Script functions keep their properties in a cell created on demand; the
    // `prototype` of a constructor is what usually forces it into existence.
    JsObject* obj = property_cell();
    if (!obj && type == JsType::Function && name == "prototype") {
        const FunctionData* fd = function_data();
        if (fd && (fd->node || fd->bytecode_fn) && fd->is_constructor) obj = property_cell(true);
    }
    if (obj) {
        // `__proto__` is an accessor on `Object.prototype` (Annex B.2.2.1,
        // installed by `install_object_builtins`). This synthesis is the answer
        // for a receiver that has no such own accessor -- which is every object
        // whose prototype is not `Object.prototype`, since the accessor is
        // inherited through the chain and found there before this runs.
        //
        // It stays because it is what makes `obj.__proto__` work for a receiver
        // built before that accessor existed, and because it is faster than a
        // chain walk; it must not run when the object has its own `__proto__`
        // entry, or `Object.defineProperty(o, "__proto__", ...)` would be
        // invisible to reads.
        // The answer for `__proto__` here is the receiver's [[Prototype]] -- but
        // only when the receiver would have reached the accessor on
        // `Object.prototype`. A receiver whose chain does not include it has no
        // `__proto__` at all: after `o.__proto__ = null`, Node answers
        // `undefined`, not `null`, because the accessor went with the prototype.
        // The synthesis answers only while the accessor it stands in for is
        // still there. `Object.defineProperty(Object.prototype, "__proto__",
        // {...})` replaces it, and from then on the replacement must be what
        // reads: Node answers the script's getter, and a synthesis that ran
        // first would answer the internal slot and hide it.
        if (name == "__proto__" && obj->properties.find("__proto__") == obj->properties.end() &&
            !object_proto_has_replaced_accessor() &&
            prototype_chain_has_object_proto(obj->prototype)) {
            if (obj->prototype) return JsValue::make_object(obj->prototype);
            return JsValue::make_null();
        }

        // Host objects first: what they compute comes before what is stored.
        if (obj->exotic) {
            JsValue computed;
            if (obj->exotic->get(obj, name, computed)) return computed;
        }

        if (obj->is_array) {
            if (name == "length" && (obj->klass != ObjectClass::Arguments || obj->properties.find("length") != obj->properties.end())) {
                // `length` is the element count until a descriptor says
                // otherwise: `Object.defineProperty(a, "length",
                // { writable: false })` keeps the count and its attributes in
                // the property map, with the value the count still is
                // (finding 253).
                auto length_entry = obj->properties.find("length");
                if (length_entry != obj->properties.end()) return read_entry(*length_entry, *this);
                return JsValue::make_number(static_cast<double>(obj->array_elements.size()));
            }
            size_t index = 0;
            if (parse_array_index(name, index)) {
                // An index that is an element is the answer. A hole is not an
                // own property at all (`1 in a` is false), so the read goes on
                // and may find one on the prototype, as `HasProperty` does;
                // and when nothing does, it is `undefined`.
                if (index < obj->array_elements.size() && !is_array_hole(index)) {
                    return obj->array_elements[index];
                }
                // What `Object.defineProperty` made of a hole (an accessor,
                // see define_accessor) is in the property map, and is read
                // below with the other own properties.
            }
        }

        // A String object exposes the characters of the string it wraps.
        if (is_wrapped_string_index(obj, name)) {
            return static_cast<const JsValue*>(obj->internal.get())->get_property(name);
        }

        // Legacy host getters: a native stored under "__get_<name>__" is run on
        // every read of <name>. Only objects that have one pay for the lookup.
        if (obj->has_legacy_getters) {
            auto it_getter = obj->properties.find("__get_" + name + "__");
            if (it_getter != obj->properties.end() && it_getter->second.native_function()) {
                return it_getter->second.native_function()({});
            }
        }

        // Own properties
        auto it = obj->properties.find(name);
        if (it != obj->properties.end()) return read_entry(*it, *this);

        // Prototype chain delegation. For a class with a parent the chain
        // starts at the parent's cell, which is how static members are
        // inherited, with this function as the receiver of a static getter.
        JsValue found;
        if (type == JsType::Function && function_implicit_property(*this, obj, name, found)) return found;
        if (lookup_chain(obj->prototype, name, *this, found)) return found;

        if (obj->lookup_fallback && (*obj->lookup_fallback)(name, found)) return found;
        if (obj->exotic && obj->exotic->get_last(obj, name, found)) return found;
    }

    // HTML's four legacy fast-path attributes are prototype accessors now.
    // Looking them up here would bypass an own or authored prototype property.
    if (canvas_context() && !dom::slot(*this, "html2dCanvas")) {
        if (name == "fillStyle") {
            // The object that was set, not a description of it: §4.12.5.1's
            // getter answers what the setter took, and `ctx.fillStyle === g`
            // has to hold for a gradient and a pattern as it does for a colour.
            if (canvas_context()->fill_paint.type != JsType::Undefined) return canvas_context()->fill_paint;
            return JsValue::make_string(canvas_context()->fill_style.to_hex());
        }
        if (name == "strokeStyle") {
            if (canvas_context()->stroke_paint.type != JsType::Undefined) return canvas_context()->stroke_paint;
            return JsValue::make_string(canvas_context()->stroke_style.to_hex());
        }
        if (name == "lineWidth") return JsValue::make_number(canvas_context()->line_width);
        if (name == "globalCompositeOperation") return JsValue::make_string(canvas_context()->global_composite_operation);
    }

    if (const PropertyMap* map = loose_properties()) {
        auto it_prop_getter = map->find("__get_" + name + "__");
        if (it_prop_getter != map->end() && it_prop_getter->second.native_function()) {
            return it_prop_getter->second.native_function()({});
        }
        auto it = map->find(name);
        if (it != map->end()) return read_entry(*it, *this);
    }

    if (is_function() && !obj) {
        // No cell: nothing has set this function's prototype, so it is
        // Function.prototype.
        JsValue found;
        if (name == "__proto__") return JsValue::make_object(JsIntrinsics::get().function_proto);
        if (function_implicit_property(*this, nullptr, name, found)) return found;
        if (lookup_chain(JsIntrinsics::get().function_proto, name, *this, found)) return found;
    }
    return JsValue::make_undefined();
}

namespace {

/// What an array element write has to ask the prototype chain, and the one
/// question the element path used to skip (ECMAScript §10.1.9.2,
/// OrdinarySetWithOwnDescriptor).
///
/// A key the array does not have of its own — a hole, or a place past the end
/// — is a key the chain may have something to say about, and an index is a
/// key. Three answers are possible, and each is one line of the standard:
///
/// * an accessor with a setter: the setter runs with the array as `this` and
///   the place stays a hole (the element is *not* written);
/// * an accessor with no setter, or a **non-writable** data property: the
///   write is refused, which is `false` here and a TypeError in strict code;
/// * a **writable** data property, or nothing at all: the ordinary element
///   write happens and shadows the prototype, which is `false` returned with
///   `handled` still false.
///
/// The bug this replaces set `handled` as soon as a map had the key, so a
/// *data* property on the prototype refused a write that should have shadowed
/// it — `Object.defineProperty(Array.prototype, '0', { value: 'p', writable:
/// true })` then `[][0] = 5` left the array empty where a browser fills it.
/// A data property is therefore never `handled` here: the element write below
/// already shadows it, and only an accessor can redirect the write to code.
///
/// Worth a walk only when some accessor whose name is an index exists
/// anywhere, so an ordinary program pays one relaxed load per element write.
bool set_through_prototype(const JsValue& receiver, const std::string& name, const JsValue& val,
                           bool& handled) {
    handled = false;
    // Any property whose name is an index, anywhere: an accessor *or* a data
    // property that was given attributes. Both can answer a write, and the
    // count of them is the same one the hole-read question keeps (above), so
    // an ordinary program — whose maps hold no index at all — pays one
    // relaxed load per element write and no walk.
    const JsObject* cell = receiver.object_val.get();
    if (cell == nullptr || cell->prototype == nullptr) return false;
    const auto& intrinsics = JsIntrinsics::get();
    if (g_index_named_keys.load(std::memory_order_relaxed) == 0 &&
        cell->prototype == intrinsics.array_proto &&
        intrinsics.array_proto &&
        intrinsics.array_proto->prototype == intrinsics.object_proto) {
        return false;
    }
    int guard = 0;
    for (JsObject* proto = cell->prototype; proto && guard < kMaxPrototypeChain;
         proto = proto->prototype, ++guard) {
        if (proto->exotic && proto->exotic->blocks_prototype(proto, name)) {
            // A proxy in the chain runs its set trap with the receiver the
            // assignment carries, and its answer is the walk's answer.
            if (js_cell_is_proxy(proto)) {
                handled = true;
                return js_proxy_set_through_cell(proto, name, val, receiver);
            }
            if (!proto->exotic->has(proto, name)) {
                handled = true;
                return true;
            }
            bool enumerable = true, writable = true;
            if (proto->exotic->computed_property(proto, name, enumerable, writable) && !writable) {
                handled = true;
                return false;
            }
            return false;
        }
        const auto found = proto->properties.find(name);
        if (found == proto->properties.end()) continue;
        if (found->flags & PropertyMap::Accessor) {
            handled = true;
            if (found->setter && found->setter->is_function()) {
                found->setter->call_with_this(receiver, {val});
                return true;
            }
            return false;      // an accessor with no setter: refused
        }
        // A data property the prototype keeps in its map — an index it was
        // given attributes for, since an ordinary element has none (Phase
        // 249). Non-writable refuses the write; writable is left to the
        // element write, which shadows it.
        if (!(found->flags & PropertyMap::Writable)) {
            handled = true;
            return false;
        }
        return false;
    }
    return false;
}

}   // namespace

namespace {

// -- Naming an object for a thrown message, as V8 names it --------------------
//
// V8 builds these sentences in two halves: a template from message-template.h
// ("Cannot assign to read only property '%' of % '%'", kStrictReadOnlyProperty)
// and, for the receiver, Object::NoSideEffectsToString. The second half is the
// one that surprises: an ordinary object is "object '#<Map>'" when its
// `constructor` is a named function and "[object Array]" when it is not — a
// class instance names its class, an array names its builtin tag, and a
// plain `{}` names Object. This is measured, not guessed: the module comment
// in docs/phases/1073-*.md has the matrix (finding 1073).

/// The `[[Class]]`-style tag Object.prototype.toString falls back to: the
/// builtin's name, which a `@@toStringTag` may replace. Read without running a
/// getter, because naming a cause runs inside a throw.
std::string builtin_class_tag(const JsValue& value) {
    if (value.is_function()) return "Function";
    const JsObject* o = value.object_val.get();
    if (o == nullptr) return "Object";
    if (o->is_array) return "Array";
    switch (o->klass) {
        case ObjectClass::Error: return "Error";
        case ObjectClass::DOMException: return "DOMException";
        case ObjectClass::Date: return "Date";
        case ObjectClass::RegExp: return "RegExp";
        case ObjectClass::Boolean: return "Boolean";
        case ObjectClass::Number: return "Number";
        case ObjectClass::String: return "String";
        case ObjectClass::Arguments: return "Arguments";
        default: return "Object";
    }
}

/// `@@toStringTag` off the chain, getters not run (`GetDataProperty`: a data
/// property's value, and an accessor is passed over as though absent).
bool data_to_string_tag(const JsValue& value, std::string& out) {
    const JsObject* o = value.object_val.get();
    int guard = 0;
    for (const JsObject* p = o; p != nullptr && guard < 1000; p = p->prototype, ++guard) {
        const auto it = p->properties.find("@@\x01toStringTag");
        if (it == p->properties.end()) continue;
        if (it->flags & PropertyMap::Accessor) continue;
        if (it->second.type == JsType::String) {
            out = it->second.string_val.str();
            return true;
        }
        return false;
    }
    return false;
}

/// `constructor` off the chain as a *data* property, getters not run.
bool data_constructor(const JsValue& value, JsValue& out) {
    const JsObject* o = value.object_val.get();
    int guard = 0;
    for (const JsObject* p = o; p != nullptr && guard < 1000; p = p->prototype, ++guard) {
        const auto it = p->properties.find("constructor");
        if (it == p->properties.end()) continue;
        if (it->flags & PropertyMap::Accessor) continue;
        out = it->second;
        return true;
    }
    return false;
}

/// Is this the very function V8 calls `Object.prototype.toString`? The engine
/// keeps built-in methods as `NativeFunction` values with no object cell, so
/// identity is the callable inside them. `std::function::target` cannot carry
/// the engine's capturing lambdas (they are trivially copyable, so it answers
/// null), and `target_type` names every one of them the same — so what is
/// compared is the *value* at the prototype's own key, which is the function
/// V8 would be comparing, by identity.
bool is_object_proto_to_string(const JsValue& candidate) {
    if (!candidate.is_function()) return false;
    const JsIntrinsics& intrinsics = JsIntrinsics::get();
    if (intrinsics.object_proto == nullptr) return false;
    const auto it = intrinsics.object_proto->properties.find("toString");
    if (it == intrinsics.object_proto->properties.end()) return false;
    const JsValue& builtin = it->second;
    if (!builtin.is_function()) return false;
    // `identity()` is what `===` compares, so a script's `o.toString ===
    // Object.prototype.toString` and this answer agree — including for two
    // cell-less natives, which `object_val` cannot tell apart.
    return candidate.identity() == builtin.identity();
}

/// What V8's `NoSideEffectsToString` answers for this receiver — the third slot
/// of every refusal sentence. Never runs a getter, never calls a `toString`: a
/// message about a refusal must not have effects of its own.
std::string set_refusal_object_name(const JsValue& value) {
    if (value.is_function()) {
        // V8 prints the function's source, and caps it at 128 characters with
        // the middle elided. A native function has no source text and prints
        // as `function name() { [native code] }`, which is what to_string
        // already answers for one.
        const JsValue::FunctionData* fd = value.function_data();
        std::string source;
        if (fd && (fd->node || fd->class_node)) {
            source = js_function_source_text(fd->class_node ? fd->class_node.get() : fd->node.get());
        } else if (fd && fd->bytecode_fn && fd->bytecode_fn->source &&
                   fd->bytecode_fn->source_start < fd->bytecode_fn->source_end &&
                   fd->bytecode_fn->source_end <= fd->bytecode_fn->source->size()) {
            source = fd->bytecode_fn->source->substr(
                fd->bytecode_fn->source_start,
                fd->bytecode_fn->source_end - fd->bytecode_fn->source_start);
        }
        if (source.empty()) return value.to_string();
        if (source.size() > 128) return source.substr(0, 111) + "...<omitted>..." + source.substr(source.size() - 2);
        return source;
    }
    const JsObject* o = value.object_val.get();
    if (o == nullptr) {
        // A primitive has no cell, and V8 still names it by its wrapper's tag:
        // `delete 'ab'[0]` says "[object String]" (Node v22.22.3, finding
        // 1094). A number and a boolean are the same rule; `null` and
        // `undefined` have no cell and no tag, and a sentence about one of
        // them is not written by this engine.
        // A primitive names itself by a tag in a `delete` sentence —
        // `delete 'ab'[0]` is "of [object String]" — and the [[Set]] sentences
        // that quote a primitive's text are worded separately, because V8's
        // `kStrictReadOnlyProperty` writes "of string 'ab'" where this writes a
        // tag. Both are measured (Node v22.22.3, finding 1094).
        switch (value.type) {
            case JsType::String: return "[object String]";
            case JsType::Number: return "[object Number]";
            case JsType::Boolean: return "[object Boolean]";
            case JsType::Symbol: return "[object Symbol]";
            case JsType::BigInt: return "[object BigInt]";
            default: return "[object Object]";
        }
    }
    // An error is described by its own toString, side-effect free: `Error: e`.
    // V8's `ErrorUtils::ToString` reads `name` and `message` with GetDataProperty
    // and *up the prototype chain*, invoking no getter: a sentence written
    // while a throw is in flight may not run page code. The chain matters more
    // than it looks — `new TypeError('t')` has no own `name` at all, and
    // `class E extends Error {}` has none either, so an own-property-only read
    // answers "Error" for every kind but the plain one (finding 1094).
    // V8's `ErrorUtils::ToString`, measured rather than guessed (Node
    // v22.22.3, finding 1094). Five rules, and every one of them is a case
    // Junco's `errors` page found wrong here:
    //
    //   1. `name` and `message` are read with `GetDataProperty`, up the
    //      prototype chain, and **no getter runs** — a refusal is worded while
    //      a throw is in flight, so page code may not be called.
    //   2. An accessor is a *barrier*: V8 stops there rather than reading an
    //      inherited data property behind it. `get name(){...}` alone leaves
    //      the name empty, so the sentence is the message alone: "of m".
    //   3. Only a string counts. `e.name = 7`, `= undefined`, `= null` and an
    //      object contribute nothing — no value in this whole sentence is
    //      converted.
    //   4. An **empty** name contributes nothing, and then the message stands
    //      alone; an empty message likewise. Both empty and the sentence ends
    //      with "of " and nothing after it, which is V8's answer and not a
    //      bug: `new Error("m")` with `name = ""` and `message = ""`.
    //   5. "Error" is the name only when the chain has no `name` at all.
    const bool is_error = o->klass == ObjectClass::Error || o->klass == ObjectClass::DOMException;
    const JsObject* error_cell = is_error ? o : nullptr;
    if (!is_error) {
        // `Object.create(new Error('m'))` and `Object.create(Error.prototype)`
        // are errors to `toString` because the chain reaches one.
        // A chain reaches an error either through an error *object* or through
        // one of the seven error prototypes, which this engine keeps as plain
        // objects — so the intrinsic comparison is what finds them, and it also
        // finds a subclass prototype such as a `class MyErr extends Error`'s.
        int guard = 0;
        for (const JsObject* p = o->prototype; p != nullptr && guard < 1000; p = p->prototype, ++guard) {
            bool intrinsic = false;
            for (int kind = 0; kind < 7 && !intrinsic; ++kind) {
                intrinsic = JsIntrinsics::get().error_protos[kind] == p;
            }
            if (intrinsic || p->klass == ObjectClass::Error || p->klass == ObjectClass::DOMException) {
                error_cell = p;
                break;
            }
        }
    }
    if (error_cell != nullptr) {   // an error, or an object whose chain reaches one
        struct Found {
            bool seen = false;      ///< a property of this name is on the chain
            bool barrier = false;   ///< an accessor is, and nothing after it counts
            std::string text;       ///< the string a data property holds
        };
        const auto read = [](const JsObject* cell, const char* which) {
            Found out;
            int guard = 0;
            for (const JsObject* p = cell; p != nullptr && guard < 1000; p = p->prototype, ++guard) {
                const auto it = p->properties.find(which);
                if (it == p->properties.end()) continue;
                out.seen = true;
                if (it->flags & PropertyMap::Accessor) {
                    out.barrier = true;   // rule 2: a getter is not called, and not passed over
                    return out;
                }
                if (it->second.type == JsType::String) out.text = it->second.string_val.str();
                return out;
            }
            return out;
        };
        // Read from the object the sentence is about, not from the error on its
        // chain: `Object.create(new Error('parent'))` with `e.name = 'Mine'`
        // says "Mine: parent", so the child's own properties win and the
        // ancestor supplies only what the child does not have.
        const Found name = read(o, "name");
        const Found message = read(o, "message");
        // Rules 3 and 5: an unknown `name` is "Error"; a `name` that is known
        // but not a string is empty, and contributes nothing.
        const std::string shown_name = !name.seen ? std::string("Error") : name.text;
        const std::string shown_message = message.text;
        if (shown_name.empty() && shown_message.empty()) {
            // Rule 4's hard case: the sentence ends after "of ".
            return name.seen || message.seen ? std::string() : std::string("Error");
        }
        if (shown_message.empty()) return shown_name;
        if (shown_name.empty()) return shown_message;
        return shown_name + ": " + shown_message;
    }
    // The `#<Ctor>` route: an own "toString" that still is
    // Object.prototype.toString, and a named function for `constructor`.
    bool plain_to_string = false;
    for (const JsObject* p = o; p != nullptr; p = p->prototype) {
        const auto it = p->properties.find("toString");
        if (it == p->properties.end()) continue;
        // `GetDataProperty`: a data property that is the native
        // Object.prototype.toString. V8 compares the function; an accessor, or
        // any other function, means a page has taken over how `toString`
        // answers, and then no `#<Ctor>` is used.
        plain_to_string = !(it->flags & PropertyMap::Accessor) && it->second.is_function() &&
                          is_object_proto_to_string(it->second);
        break;
    }
    if (plain_to_string) {
        JsValue ctor;
        if (data_constructor(value, ctor) && ctor.is_function()) {
            // A script function keeps its name in its function data; a native
            // one keeps it as the own `name` property `js_make_native` defines
            // on it. V8's `JSFunction::GetName` reads the same two places.
            std::string ctor_name;
            if (const JsValue::FunctionData* fd = ctor.function_data()) {
                ctor_name = fd->name;
            } else {
                // A native's own `name`: `define_property` puts a native's
                // properties in the function's cell, not the cell the raw map
                // of `object_val` is.
                const JsObject* cc = ctor.function_cell();
                if (cc != nullptr) {
                    const auto name_it = cc->properties.find("name");
                    if (name_it != cc->properties.end() && name_it->second.type == JsType::String) {
                        ctor_name = name_it->second.string_val.str();
                    }
                }
            }
            if (!ctor_name.empty()) return "#<" + ctor_name + ">";
        }
    }
    std::string tag;
    if (!data_to_string_tag(value, tag)) tag = builtin_class_tag(value);
    return "[object " + tag + "]";
}

}   // namespace

namespace {

/// V8's `Object::TypeOf`, which is the middle slot of every refusal sentence:
/// "of object", "of function", "of number".
std::string set_refusal_type_name(const JsValue& value) {
    switch (value.type) {
        case JsType::Number: return "number";
        case JsType::String: return "string";
        case JsType::Boolean: return "boolean";
        case JsType::Symbol: return "symbol";
        case JsType::BigInt: return "bigint";
        case JsType::Undefined: return "undefined";
        case JsType::Null: return "object";
        default: return value.is_function() ? "function" : "object";
    }
}

/// Where a refusal comes from, and what it was: the cause, and the object V8
/// names in the sentence. For a non-writable property that is the *holder* of
/// the descriptor, not the receiver — a getter on `A.prototype` says "#<A>"
/// even when the instance written to is a `B` — and for the other two causes
/// there is no holder and the receiver is the one named. Measured against Node
/// v22.22.3 (finding 1073).
struct SetRefusal {
    JsValue::SetFailure why = JsValue::SetFailure::None;
    JsValue named;    ///< the object the sentence names; empty means the receiver
};

/// Read off the chain after the fact, as V8 reads it off its `LookupIterator`:
/// the own descriptor first, then the first prototype that has one. Reads
/// only — a getter is never run and a proxy is never asked — so naming the
/// cause cannot have effects the failed write did not have.
SetRefusal refusal_of(const JsValue& receiver, const std::string& name) {
    SetRefusal out;
    out.named = receiver;
    // A function in this engine keeps its properties in a cell of its own,
    // not in `object_val` — `property_cell()` is the map everything else
    // writes to, and the one a refusal was decided in.
    const JsObject* o = receiver.is_function() ? receiver.function_cell() : receiver.object_val.get();
    if (o == nullptr) {
        // A primitive or `null`: there is no chain, and V8 words the refusal
        // as `#<Object>` (a strict `undefined = 1`).
        out.named = JsValue();
        if (receiver.type == JsType::String || receiver.type == JsType::Number ||
            receiver.type == JsType::Boolean || receiver.type == JsType::Symbol ||
            receiver.type == JsType::BigInt) {
            // V8's kCreateOnPrimitive, and the two halves of it are different
            // sentences. A character or a `length` a primitive string already
            // has stays "Cannot assign to read only property '0' of string
            // 'ab'"; a name it does *not* have cannot be created on it at all,
            // and is "Cannot create property 'x' on string 'ab'". Neither is
            // `[object String]`: a primitive is named by its own text (Node
            // v22.22.3, finding 1094 — Lander's `dl` had both wrong).
            bool already_there = false;
            if (receiver.type == JsType::String) {
                if (name == "length") {
                    already_there = true;
                } else {
                    size_t index = 0;
                    already_there = parse_array_index(name, index) && index < receiver.string_val.length();
                }
            }
            out.why = already_there ? JsValue::SetFailure::NotWritable
                                    : JsValue::SetFailure::CreateOnPrimitive;
            return out;
        }
        out.why = JsValue::SetFailure::NotWritable;
        return out;
    }
    const auto own = o->properties.find(name);
    if ((own != o->properties.end() && (own->flags & PropertyMap::Accessor)) || is_wrapped_string_index(o, name)) {
        // An accessor with no setter, or a string object's character, which V8
        // holds as a read-only accessor on the wrapper itself (kStrictReadOnlyProperty:
        // "of object '[object String]'").
        out.named = receiver;
        out.why = is_wrapped_string_index(o, name) ? JsValue::SetFailure::NotWritable
                                                  : JsValue::SetFailure::GetterOnly;
        return out;
    }
    if (own != o->properties.end()) {
        // An own descriptor that is writable data does not refuse a write —
        // so this is one that does, and the order below is the write path's
        // own: extensibility is asked before the map (a function's own `name`
        // is a non-writable entry, yet V8 says "not extensible" for a write to
        // a non-extensible function, because nothing can be added to it).
        // The property it is about exists, so the refusal is about that
        // property: read-only. Extensibility is only the answer for a name the
        // object does not have (next branch down and the walk below).
        out.named = receiver;
        out.why = JsValue::SetFailure::NotWritable;
        return out;
    }
    // An array's own index: a dense element it has, or a length that would
    // have to move for a place past the end. The length case names `length`
    // and the array, never the index.
    if (o->is_array) {
        const auto length_entry = o->properties.find("length");
        const bool length_writable = !o->frozen && (length_entry == o->properties.end() ||
                                                    (length_entry->flags & PropertyMap::Writable));
        size_t index = 0;
        if (parse_array_index(name, index)) {
            const bool is_hole = o->array_holes != nullptr && o->array_holes->empty_slot(index);
            if (index < o->array_elements.size() && !is_hole) {
                out.named = receiver;
                out.why = JsValue::SetFailure::NotWritable;
                return out;
            }
            const double length_now = length_entry != o->properties.end()
                                          ? js_to_number(length_entry->second)
                                          : static_cast<double>(o->array_elements.size());
            if (!length_writable && static_cast<double>(index) >= length_now && o->klass != ObjectClass::Arguments) {
                out.named = receiver;
                out.why = JsValue::SetFailure::ReadOnlyLength;
                return out;
            }
        }
        if (name == "length" && !length_writable) {
            out.named = receiver;
            out.why = JsValue::SetFailure::ReadOnlyLength;
            return out;
        }
    }
    int guard = 0;
    for (const JsObject* p = o->prototype; p != nullptr && guard < kMaxPrototypeChain; p = p->prototype, ++guard) {
        const auto it = p->properties.find(name);
        if (it == p->properties.end()) continue;
        out.named = JsValue::make_object(const_cast<JsObject*>(p));
        if (it->flags & PropertyMap::Accessor) {
            out.why = JsValue::SetFailure::GetterOnly;
        } else if (!(it->flags & PropertyMap::Writable)) {
            out.why = JsValue::SetFailure::NotWritable;
        } else {
            out.why = JsValue::SetFailure::None;
        }
        return out;
    }
    // Nothing in the chain, so the refusal is extensibility: a frozen object
    // is sealed too, and a name it lacks is refused by the same sentence
    // whatever the chain says.
    out.why = JsValue::SetFailure::NotExtensible;
    return out;
}

}   // namespace

std::string JsValue::set_refusal_text(const std::string& name, const std::string& key) const {
    // `name` is the key as the language spells it only when the caller had the
    // symbol in hand. `Object.assign` walks the engine's key list, so a
    // `@@sym:` key is turned back into the symbol here rather than printed as
    // the internal number; `js_symbol_from_key` is an exact inverse of the
    // minting, so this only ever fails for a key no symbol made.
    //
    // Both strings are copied before anything else runs. `key` can be a
    // reference into a property map or into the symbol registry, and
    // `js_symbol_from_key` takes that registry's lock and may grow it — a
    // rehash would leave the reference pointing at a moved-from node, and the
    // comparisons below would then be reading freed memory. (Found the hard
    // way: a `@@sym:1` key compared unequal to itself.)
    const std::string property_name = name;
    const std::string property_key = key;
    std::string shown = property_name;
    if (property_key.compare(0, 6, "@@sym:") == 0) {
        JsValue symbol;
        if (js_symbol_from_key(property_key, symbol)) {
            shown = symbol.to_string();
        } else if (property_key.size() > 6) {
            // The registry is permanent, so this is a key no symbol minted;
            // there is no description to print.
            shown = "Symbol()";
        }
    }
    // A proxy's refusal is its set trap's, worded with the property as the
    // language spells it. The chain below cannot show it (the proxy holds no
    // properties of its own), and V8 words a trap's refusal apart from one the
    // target made on its own — the forward keeps the ordinary sentence.
    if (js_value_is_proxy(*this)) {
        if (js_proxy_has_working_trap(*this, "set")) {
            return js_proxy_trap_refusal_text(*this, "set", shown);
        }
        // A forward: the target's own chain answers for the sentence, with the
        // one proxy-shaped variant for a place nothing can add (both measured
        // against Node v22.22.3), and the proxy is the object the sentence
        // names.
        const SetRefusal refusal = refusal_of(js_proxy_data_of(*this)->target, property_key);
        if (refusal.why == SetFailure::NotExtensible) {
            return "Cannot define property " + shown + ", object is not extensible";
        }
        const JsValue& named = refusal.named.type == JsType::Undefined && refusal.named.object_val == nullptr
                                   ? *this
                                   : refusal.named;
        return set_failure_message(named, shown, refusal.why);
    }
    SetRefusal refusal = refusal_of(*this, property_key);

    // A host object's refusal is the one the chain cannot show: its set hook
    // answers for a property that is not in any map.
    if (refusal.why == SetFailure::None && m_set_failure == SetFailure::Exotic) {
        refusal.why = SetFailure::Exotic;
        refusal.named = *this;
    }
    const JsValue& named = refusal.named.type == JsType::Undefined && refusal.named.object_val == nullptr
                               ? *this
                               : refusal.named;
    return set_failure_message(named, shown, refusal.why);
}

std::string JsValue::describe_for_refusal() const {
    // A proxy is a JSProxy to V8, and its NoSideEffectsToString rule names one
    // "#<Object>" whatever the target is — the engine's tag-based name below
    // would read the target's class instead.
    if (js_value_is_proxy(*this)) return "#<Object>";
    return set_refusal_object_name(*this);
}

std::string JsValue::set_failure_message(const JsValue& named, const std::string& name, SetFailure why) {
    switch (why) {
        case SetFailure::GetterOnly:
            // kNoSetterInCallback: no quotes around the name, and the object
            // that holds the accessor named after it.
            return "Cannot set property " + name + " of " + set_refusal_object_name(named) +
                   " which has only a getter";
        case SetFailure::ReadOnlyLength:
            return "Cannot assign to read only property 'length' of " + set_refusal_type_name(named) + " '" +
                   set_refusal_object_name(named) + "'";
        case SetFailure::CreateOnPrimitive:
            // kCreateOnPrimitive: a primitive is named by its own text, not by
            // a tag, and the value is quoted — `on string 'ab'`, `on number
            // '5'`, `on symbol 'Symbol(s)'`. The name is quoted once, around
            // the property, and once around the value.
            return "Cannot create property '" + name + "' on " + set_refusal_type_name(named) + " '" +
                   named.to_string() + "'";
        case SetFailure::NotExtensible:
            // kObjectNotExtensible. (V8 words it "Cannot define property" when
            // defining rather than setting — that is Object.defineProperty's
            // message, not this one.)
            return "Cannot add property " + name + ", object is not extensible";
        case SetFailure::NotWritable:
        case SetFailure::Exotic:
        case SetFailure::None:
            break;
    }
    // kStrictReadOnlyProperty: "of object '[object Array]'" for an array and
    // "of object '#<Map>'" for a Map are one sentence with the object named
    // differently, so the word after "of " is the type and the quoting is V8's.
    // A *primitive* receiver is the exception: V8 writes "of string 'ab'",
    // quoting the primitive's own text rather than a tag, because there is no
    // wrapper in the sentence (Node v22.22.3, finding 1094).
    if (named.type == JsType::String || named.type == JsType::Number ||
        named.type == JsType::Boolean || named.type == JsType::Symbol) {
        return "Cannot assign to read only property '" + name + "' of " + set_refusal_type_name(named) + " '" +
               named.to_string() + "'";
    }
    return "Cannot assign to read only property '" + name + "' of " + set_refusal_type_name(named) + " '" +
           set_refusal_object_name(named) + "'";
}

// Apply the native part of a Canvas 2D state assignment. True is the legacy
// early-return case for an invalid value; false lets ordinary [[Set]] continue.
bool JsValue::set_canvas_state_property(const std::string& name, JsValue& val) {
    auto context = canvas_context();
    if (!context) return false;
    const auto colour_parses = [](const std::string& text) {
        CssColor parsed;
        return CssColor::parse(text, parsed);
    };
    bool line_width_is_author_shadow = false;
    if (name == "lineWidth") {
        if (JsObject* object = property_cell(); object && object->exotic)
            line_width_is_author_shadow = object->exotic->is_author_defined_property(object, name);
    }
    // An explicitly defined own lineWidth is ordinary JavaScript state. The
    // legacy fast path used to skip its native update in this one case.
    if (name == "lineWidth" && line_width_is_author_shadow) return false;

    JsValue mirror;
    if (name == "fillStyle") {
        if (val.canvas_gradient_value()) {
            context->fill_gradient = val.canvas_gradient_value();
            context->fill_pattern = nullptr;
            context->fill_paint = val;
            mirror = val;
        } else if (val.canvas_pattern_value()) {
            context->fill_pattern = val.canvas_pattern_value();
            context->fill_gradient = nullptr;
            context->fill_paint = val;
            mirror = val;
        } else {
            const std::string text = val.to_string();
            if (!colour_parses(text)) return true;
            context->fill_gradient = nullptr;
            context->fill_pattern = nullptr;
            context->fill_paint = JsValue();
            context->fill_style = Color::parse(text);
            mirror = JsValue::make_string(text);
        }
    } else if (name == "strokeStyle") {
        if (val.canvas_gradient_value()) {
            context->stroke_gradient = val.canvas_gradient_value();
            context->stroke_pattern = nullptr;
            context->stroke_paint = val;
            mirror = val;
        } else if (val.canvas_pattern_value()) {
            context->stroke_pattern = val.canvas_pattern_value();
            context->stroke_gradient = nullptr;
            context->stroke_paint = val;
            mirror = val;
        } else {
            const std::string text = val.to_string();
            if (!colour_parses(text)) return true;
            context->stroke_pattern = nullptr;
            context->stroke_gradient = nullptr;
            context->stroke_paint = JsValue();
            context->stroke_style = Color::parse(text);
            mirror = JsValue::make_string(text);
        }
    } else if (name == "lineWidth") {
        const double width = js_to_number(val);
        if (!std::isfinite(width) || width <= 0) return true;
        const double max_width = static_cast<double>(std::numeric_limits<float>::max());
        const float native_width = static_cast<float>(std::min(width, max_width));
        context->line_width = native_width;
        val = JsValue::make_number(native_width);
        mirror = val;
    } else if (name == "globalCompositeOperation") {
        const std::string operation = val.to_string();
        if (!CanvasRenderingContext2D::is_composite_operation_name(operation)) return true;
        context->set_global_composite_operation(operation);
        mirror = JsValue::make_string(operation);
    } else {
        return false;
    }

    // HTML's Web IDL attributes are prototype accessors. Their legacy
    // readback values are internal state, never own JavaScript properties.
    if (dom::slot(*this, "html2dCanvas"))
        dom::set_slot(*this, dom::html_canvas_mirror_slot(name), mirror);
    // A valid legacy assignment falls through to ordinary own-property
    // storage; an invalid one returned above. The HTML accessor ignores this
    // result because it is already the selected native setter.
    return false;
}

bool JsValue::set_property(const std::string& name, JsValue val) {
    // HTML canvas state attributes live on the interface prototype. Let
    // ordinary [[Set]] select an own or authored prototype descriptor before
    // touching native state; the prototype accessor calls the helper above.
    // A canvas context lives only in a value's extra block, and plain
    // writes land on values without one: asking for the block inline first
    // keeps the two out-of-line reads (and the guarded static they return)
    // off every ordinary write, with the answer unchanged.
    if (m_extra) {
        const bool html_canvas_context = canvas_context() && dom::slot(*this, "html2dCanvas");
        if (canvas_context() && !html_canvas_context && set_canvas_state_property(name, val)) return true;
    }

    if (type == JsType::String || type == JsType::Number || type == JsType::Boolean || type == JsType::Symbol) {
        return false;     // assigning to a primitive's property is refused
    }

    // `fn.__proto__ = x` needs the function to have a cell, whatever kind of
    // function it is: a native one would otherwise store a property by that name.
    const bool sets_prototype = name == "__proto__";
    if (JsObject* obj = (sets_prototype && is_function()) ? function_cell() : property_cell(true)) {
        if (obj->exotic) {
            switch (obj->exotic->set(obj, name, val)) {
                case JsExotic::SetResult::Handled: return true;
                case JsExotic::SetResult::Refused: return false;
                case JsExotic::SetResult::NotHandled: break;
            }
        }
        if (obj->assign_hook && (*obj->assign_hook)(name, val)) return true;
        // The same rule as the read side: this stands in for the accessor on
        // `Object.prototype` and must not run when it has been replaced or when
        // the receiver has an entry of its own -- otherwise a script's setter
        // would be silently skipped, and `o.__proto__ = v` would move the
        // prototype instead of calling it.
        const bool own_proto_entry = sets_prototype &&
            obj->properties.find("__proto__") != obj->properties.end();
        const bool proto_still_ours = sets_prototype &&
            !own_proto_entry && !object_proto_has_replaced_accessor();
        if (proto_still_ours) {
            // Anything but an object or null is ignored, as the setter on
            // Object.prototype does. A change that is refused throws.
            if (!val.is_object_like() && val.type != JsType::Null) return false;
            JsObject* target = val.type == JsType::Null ? nullptr : val.as_prototype();
            if (!js_set_prototype(obj, target)) {
                // A proxy's refusal is its setPrototypeOf trap's, and V8 words
                // it without a property name here (the dunder setter's path).
                js_throw_type_error(js_cell_is_proxy(obj)
                    ? std::string("'setPrototypeOf' on proxy: trap returned falsish")
                    : (obj->extensible ? "Cyclic __proto__ value" : "Object is not extensible"));
            }
            return true;
        }
        if (is_wrapped_string_index(obj, name)) return false;      // the characters are read-only

        if (obj->is_array) {
            if (name == "length") {
                // A length that is not writable takes no value through
                // `[[Set]]` — not a grow, and not a shrink, and not even the
                // value it already has. That last one is what separates this
                // path from the descriptor one: OrdinarySet looks at the own
                // descriptor and gives up at the writable bit before
                // ArraySetLength is entered, so `'use strict'; a.length =
                // a.length` on a read-only length is a TypeError, while
                // `Object.defineProperty(a, 'length', { value: a.length })`
                // is allowed by §10.4.2.4 step 3's SameValue test. Node
                // v22.22.3 answers both ways (Phase 428).
                // `freeze` makes the length read-only, `{ writable: false }`
                // does, and `seal` does not.
                if (obj->frozen) return false;
                if (const auto entry = obj->properties.find("length"); entry != obj->properties.end()) {
                    if (!(entry->flags & PropertyMap::Writable)) return false;
                }
                // An arguments object's `length` is an ordinary data property
                // (§10.4.4.1): the write stores the value, as given, and moves
                // no place.
                if (obj->klass == ObjectClass::Arguments) {
                    auto& arguments_length = obj->properties.entry("length");
                    arguments_length.second = val;
                    arguments_length.flags = PropertyMap::Writable | PropertyMap::Configurable;
                    return true;
                }
                // ArraySetLength requires two conversions of the original
                // value, even when the first numeric result is not a length.
                const uint32_t uint_length = js_to_uint32(js_to_number(val));
                const double requested = js_to_number(val);
                if (requested != static_cast<double>(uint_length)) {
                    js_throw_range_error("Invalid array length");
                }
                // The length this array has now, which is the count in the
                // entry when a grow stopped materialising places: the elements
                // can be fewer than the length, never more.
                size_t previous = obj->array_elements.size();
                if (const auto entry = obj->properties.find("length"); entry != obj->properties.end()) {
                    previous = std::max(previous, static_cast<size_t>(js_to_number(entry->second)));
                }
                size_t next = static_cast<size_t>(uint_length);
                // Conversion can make length read-only. ArraySetLength reads
                // the current descriptor only after both conversions; a same-
                // value definition still succeeds without discarding its bits.
                bool length_writable = !obj->frozen;
                if (const auto entry = obj->properties.find("length"); entry != obj->properties.end()) {
                    if (!(entry->flags & PropertyMap::Writable)) length_writable = false;
                }
                if (!length_writable) return next == previous;
                // Seal makes existing indices non-configurable, not the
                // holes above them. Stop just after the highest own index;
                // deleting absent tail indices may still shorten the length.
                bool refused = false;
                if (obj->sealed && next < previous) {
                    const size_t keep = js_sealed_array_shrink_limit(*obj, next, previous);
                    if (keep != next) { next = keep; refused = true; }
                }
                // What `Object.defineProperty` made of an index is in the
                // property map (has_own_property), and so is a plain data
                // index written past the dense storage (`a[4294967294] = 1`):
                // the sparse ones are the map's whether or not any accessor or
                // attribute is there. A shorter array has lost the indices past
                // its new end, those included; and one of them that is not
                // configurable cannot be lost, so the array ends just after the
                // last such one and the write is refused, as the standard's
                // ArraySetLength has it. Phase 680: this sweep used to run only
                // when `has_accessors` was set, and skipped every non-hole entry,
                // so a plain sparse index survived the shrink. Node deletes it.
                if (next < previous) {
                    std::vector<std::string> lost;
                    for (const auto& entry : obj->properties) {
                        size_t at = 0;
                        if (!parse_array_index(entry.first, at) || at < next || at >= previous) continue;
                        if (entry.flags & PropertyMap::Configurable) continue;
                        next = at + 1;
                        refused = true;
                    }
                    for (const auto& entry : obj->properties) {
                        size_t at = 0;
                        if (parse_array_index(entry.first, at) && at >= next && at < previous) lost.push_back(entry.first);
                    }
                    for (const auto& key : lost) obj->properties.erase(key);
                }
                // Growing an array adds places that are not properties: holes.
                // A hole is not storage — it is the *absence* of it — and the
                // places a growing length names are all holes, so materialising
                // one `JsValue` each is the engine paying 88 bytes for "there
                // is nothing here". At length 2^32-1 that was 377 GiB: the
                // allocation either threw `std::bad_alloc` (an exception no
                // script can catch) or the process was killed, where Node
                // answers the same assignment instantly because a hole costs
                // it nothing. So a grow past the places that exist only
                // remembers the length: the entry written above is what
                // `length` reads back, and every read, `in`, `Object.keys`,
                // and index write already treats a place past the end of
                // `array_elements` as the hole it is.
                const size_t from_elements = obj->array_elements.size();
                if (next <= from_elements) {
                    // Shrinking loses the dense places past the new length.
                    obj->array_elements.resize(next, JsValue::make_undefined());
                }
                if (next < previous && obj->array_holes) obj->array_holes->clear_from(next);
                // The entry is the length now, whichever way it moved. Its
                // attributes are an array's `length`: writable, not
                // enumerable, not configurable — so a later length write comes
                // back through this branch, and `Object.getOwnPropertyDescriptor`
                // answers what it answered when the element count was the length.
                // And when the length agrees with the elements again, the
                // entry goes: the element count *is* the length then, and a
                // stale entry beside it is a second source of truth. That is
                // not hypothetical — `log.length = 0; log.push('a')` left the
                // entry at 0 while the elements had one place, and `push`
                // answered 0 with the element at index 0.
                auto existing = obj->properties.find("length");
                if (next == obj->array_elements.size()) {
                    if (existing != obj->properties.end()) obj->properties.erase("length");
                    return !refused;
                }
                if (existing != obj->properties.end()) {
                    existing->second = JsValue::make_number(static_cast<double>(next));
                } else {
                    PropertyMap::Entry& entry = obj->properties.entry("length");
                    entry.second = JsValue::make_number(static_cast<double>(next));
                    entry.flags = PropertyMap::Writable;
                }
                return !refused;
            }
            size_t index = 0;
            if (parse_array_index(name, index)) {
                // A hole that `Object.defineProperty` has made something of
                // (has_own_property): the write goes to that, a setter or a
                // data property with attributes of its own, and the place
                // stays a hole. Writing the element here would hide it.
                // Sparse explicit descriptors live past the dense vector:
                // their setters and writable bits are just as binding.
                if (index >= obj->array_elements.size() || (obj->has_accessors && is_array_hole(index))) {
                    auto mapped = obj->properties.find(name);
                    if (mapped != obj->properties.end()) {
                        if (mapped->flags & PropertyMap::Accessor) {
                            // Held here: the setter may delete the property it is.
                            const std::shared_ptr<JsValue> setter = mapped->setter;
                            if (!setter || !setter->is_function()) return false;
                            setter->call_with_this(*this, {val});
                            return true;
                        }
                        if (obj->frozen || !(mapped->flags & PropertyMap::Writable)) return false;
                        mapped->second = std::move(val);
                        return true;
                    }
                }
                // Frozen dense data properties are non-writable, but freezing
                // does not remove setters, including ones on the prototype.
                if (obj->frozen && index < obj->array_elements.size() && !is_array_hole(index)) return false;
                // A place the array does not own — a hole, or past the end —
                // is a key the prototype chain may answer for, and an index is
                // a key (§10.1.9.2). A setter there runs instead of the write,
                // a non-writable data property or a getter with no setter
                // refuses it, and a writable data property is shadowed by the
                // element write below, as the standard has it. An element the
                // array already has is its own property and the chain has no
                // say, so this is asked only for a place it does not own.
                if (index >= obj->array_elements.size() ||
                    (obj->array_holes && obj->array_holes->empty_slot(index))) {
                    bool handled = false;
                    const bool answer = set_through_prototype(*this, name, val, handled);
                    if (handled) return answer;
                }
                // A dense hole, just like an index past the vector, is the
                // absence of an own property. Creating it requires an
                // extensible receiver. Ask this after the prototype walk:
                // an inherited setter may handle the write without adding a
                // property, even on a non-extensible array.
                if (!obj->extensible &&
                    (index >= obj->array_elements.size() || is_array_hole(index))) return false;
                if (index >= obj->array_elements.size()) {
                    // Growing the length to reach a new place: §10.4.2.4 step
                    // 4.a asks whether the length may be written, and a
                    // read-only one refuses the place rather than moving
                    // (Phase 428). Sloppy mode stays silent, strict mode throws
                    // — that is the caller's business, not this function's.
                    {
                        size_t length_now = obj->array_elements.size();
                        bool length_writable = !obj->frozen;
                        if (const auto entry = obj->properties.find("length"); entry != obj->properties.end()) {
                            length_now = std::max(length_now, static_cast<size_t>(js_to_number(entry->second)));
                            if (!(entry->flags & PropertyMap::Writable)) length_writable = false;
                        }
                        // An arguments object's length is not an array's: a read-only
                        // one does not refuse a place past it (§10.4.4.1).
                        if (index >= length_now && !length_writable && obj->klass != ObjectClass::Arguments) return false;
                    }
                    // The places it skips over are holes, and a hole is not
                    // storage (Phase 288). Writing just past the elements
                    // extends the vector by a little; writing far past them —
                    // `a[99999999] = 1` — grows the length and stores nothing,
                    // because Node answers that with a length of 100000000 and
                    // no allocation. This used to throw a RangeError invented
                    // here at 2^24, and before that it allocated everything in
                    // between.
                    const size_t previous = obj->array_elements.size();
                    if (index > previous + kMaxDenseGap) {
                        for (size_t i = previous; i < previous + kMaxDenseGap && i < index; ++i) {
                            obj->set_array_hole_bit(i);
                        }
                    } else {
                        obj->array_elements.resize(index + 1, JsValue::make_undefined());
                        for (size_t i = previous; i < index; ++i) obj->set_array_hole_bit(i);
                    }
                }
                if (index < obj->array_elements.size()) {
                    obj->array_elements[index] = std::move(val);
                    clear_array_hole(index);   // writing a hole makes it an element again
                } else {
                    // Past the elements: a place of its own, and the length
                    // follows it.
                    obj->properties.entry(name).second = val;
                }
                // The length has to reach past the place just written. When an
                // entry holds it (any array whose length named places nothing
                // was written to has one, Phase 288) that entry is raised;
                // without one the element count *is* the length, and extending
                // the vector already raised it. An entry that agrees with the
                // count goes, so there is only ever one answer.
                {
                    // An arguments object's count is not raised by a place (§10.4.4.1).
                    const double wanted = static_cast<double>(index + 1);
                    auto entry = obj->properties.find("length");
                    if (obj->klass == ObjectClass::Arguments) {
                        // the count stays: no entry is raised, and none made
                    } else if (entry != obj->properties.end()) {
                        if (js_to_number(entry->second) < wanted) {
                            entry->second = JsValue::make_number(wanted);
                        }
                    } else if (wanted > static_cast<double>(obj->array_elements.size())) {
                        // A place past the elements with no entry: the count
                        // would be the length, but the count does not include
                        // a place that went to the map, so the length is
                        // written down.
                        PropertyMap::Entry& made = obj->properties.entry("length");
                        made.second = JsValue::make_number(wanted);
                        made.flags = PropertyMap::Writable;
                    }
                    // Not erased here even when it agrees with the count: the
                    // place just written may live in the map rather than the
                    // elements, and then the count is not the length at all.
                    // The length assignment is where the entry goes, and it
                    // knows both numbers.
                }
                return true;
            }
        }

        auto it = obj->properties.find(name);
        if (it != obj->properties.end()) {
            if (it->flags & PropertyMap::Accessor) {
                if (it->setter && it->setter->is_function()) { it->setter->call_with_this(*this, {val}); return true; }
                return false;
            }
            if (obj->frozen || !(it->flags & PropertyMap::Writable)) return false;
            it->second = std::move(val);
            return true;
        }

        // `F.prototype = {...}` before anything has read F.prototype. The
        // property is there already as far as a script can tell (see
        // function_implicit_property), writable and nothing else, so the
        // assignment must not make an enumerable, deletable one: a loop that
        // copies the static members of F would copy `prototype` with them.
        if (name == "prototype" && function_has_implicit_property(*this, name)) {
            if (obj->frozen) return false;
            auto& slot = obj->properties.entry(name);
            slot.second = std::move(val);
            slot.flags = PropertyMap::Writable;
            return true;
        }

        // A setter inherited from a prototype (a class `set x(v)`) runs instead
        // of creating an own property, and a non-writable data property refuses
        // the write (the prototypes.dat case: `o = Object.create(p)` where
        // `p` has `ro` as `{value:1}` should not create `o.ro`). A frozen
        // prototype is non-writable too, and keeps its `writable` bits as they
        // were: `Object.freeze({ x: 1 })` leaves the map's bit set and answers
        // `writable: false` from the object, so the walk asks both bits
        // (Phase 1268).
        int guard = 0;
        for (JsObject* proto = obj->prototype; proto && guard < kMaxPrototypeChain; proto = proto->prototype, ++guard) {
            if (proto->exotic && proto->exotic->blocks_prototype(proto, name)) {
                // A proxy in the chain runs its set trap with the receiver the
                // assignment carries, and its answer is the walk's answer.
                if (js_cell_is_proxy(proto)) {
                    return js_proxy_set_through_cell(proto, name, val, *this);
                }
                if (!proto->exotic->has(proto, name)) return true;
                bool enumerable = true, writable = true;
                if (proto->exotic->computed_property(proto, name, enumerable, writable) && !writable) {
                    return false;
                }
                break;
            }
            auto pit = proto->properties.find(name);
            if (pit == proto->properties.end()) {
                // An array keeps its elements beside the property map, and the
                // `length` of a frozen one may not be in the map either: the
                // walk has to see both, or a frozen array on the prototype lets
                // the receiver grow an own index or `length` (Phase 1268). A
                // hole is no property, and a writable element or length lets
                // the receiver shadow it, as a plain data property does.
                if (proto->is_array) {
                    std::size_t index = 0;
                    const bool element =
                        parse_array_index(name, index) && index < proto->array_elements.size() &&
                        !(proto->array_holes && proto->array_holes->empty_slot(index));
                    if (element || name == "length") {
                        if (proto->frozen) return false;
                        break;
                    }
                }
                continue;
            }
            if (pit->flags & PropertyMap::Accessor) {
                if (pit->setter && pit->setter->is_function()) { pit->setter->call_with_this(*this, {val}); return true; }
                return false;
            }
            if (!(pit->flags & PropertyMap::Writable) || proto->frozen) return false;
            break;
        }

        if (!obj->extensible || obj->frozen) return false;
        if (is_legacy_getter_key(name)) obj->has_legacy_getters = true;
        obj->properties[name] = std::move(val);
        return true;
    }

    PropertyMap* map = loose_properties(true);
    if (!map) {
        properties = std::make_shared<PropertyMap>();
        map = properties.get();
    }
    auto it = map->find(name);
    if (it != map->end()) {
        if (it->flags & PropertyMap::Accessor) {
            if (it->setter && it->setter->is_function()) { it->setter->call_with_this(*this, {val}); return true; }
            return false;
        }
        if (!(it->flags & PropertyMap::Writable)) return false;
        it->second = std::move(val);
        return true;
    }
    // A native function keeps its few own properties in the side table, not
    // in a cell, so the prototype walk above is not reached. An inherited
    // accessor (the poison pill on %Function.prototype% for `caller` and
    // `arguments`) still has to run, and a non-writable data property still
    // refuses the write — the same question OrdinarySet asks the chain.
    {
        // `prototype_object()` is Function.prototype for every native
        // function that has not been given a cell (the ordinary case for
        // `bind`); a bound class that was given a different prototype has a
        // cell and took the path above, so this is never wrong.
        JsObject* proto = prototype_object();
        int guard = 0;
        for (; proto && guard < kMaxPrototypeChain; proto = proto->prototype, ++guard) {
            auto pit = proto->properties.find(name);
            if (pit == proto->properties.end()) continue;
            if (pit->flags & PropertyMap::Accessor) {
                if (pit->setter && pit->setter->is_function()) { pit->setter->call_with_this(*this, {val}); return true; }
                return false;
            }
            if (!(pit->flags & PropertyMap::Writable) || proto->frozen) return false;
            break;
        }
    }
    (*map)[name] = std::move(val);
    return true;
}

bool JsValue::create_data_property(const std::string& name, JsValue val) {
    // This is CreateDataProperty, not [[Set]]: an inherited setter on this
    // object must not run, and an inherited non-writable property does not
    // prevent the new own property from shadowing it. The ordinary caller has
    // already asked [[GetOwnProperty]] and found no descriptor.
    if (!is_object_like()) return false;

    JsObject* cell = property_cell(true);
    if (cell && (!cell->extensible || cell->frozen)) return false;

    // Array indices are stored in the dense vector when close enough, and in
    // the map for a very sparse write. Both paths also advance the logical
    // length, but neither walks Array.prototype: this operation is a define,
    // not an assignment that may be intercepted by an inherited setter.
    size_t index = 0;
    if (cell && cell->is_array && parse_array_index(name, index)) {
        const auto mapped = cell->properties.find(name);
        if (index < cell->array_elements.size()) {
            if (!is_array_hole(index) || mapped != cell->properties.end()) return false;
        } else if (mapped != cell->properties.end()) {
            // A sparse index already in the map is an own property even though
            // the dense element vector does not reach it.
            return false;
        }

        size_t length_now = cell->array_elements.size();
        bool length_writable = !cell->frozen;
        const auto length_entry = cell->properties.find("length");
        if (length_entry != cell->properties.end()) {
            length_now = std::max(length_now, static_cast<size_t>(js_to_number(length_entry->second)));
            if (!(length_entry->flags & PropertyMap::Writable)) length_writable = false;
        }
        if (index >= length_now && !length_writable && cell->klass != ObjectClass::Arguments) return false;

        if (cell->exotic && cell->exotic->owns_place(cell, name)) {
            define_property(name, std::move(val), PropertyMap::Default);
            return true;
        }

        const size_t previous = cell->array_elements.size();
        if (index >= previous) {
            if (index > previous + kMaxDenseGap) {
                    for (size_t i = previous; i < previous + kMaxDenseGap && i < index; ++i) {
                    cell->set_array_hole_bit(i);
                }
            } else {
                cell->array_elements.resize(index + 1, JsValue::make_undefined());
                    for (size_t i = previous; i < index; ++i) cell->set_array_hole_bit(i);
            }
        }

        if (index < cell->array_elements.size()) {
            cell->array_elements[index] = std::move(val);
            if (cell->array_holes) cell->array_holes->clear(index);
        } else {
            PropertyMap::Entry& entry = cell->properties.entry(name);
            entry.second = std::move(val);
            entry.setter.reset();
            entry.flags = PropertyMap::Default;
        }

        // An arguments object's length is the count of arguments (§10.4.4.1),
        // and nothing in §10.4.4 raises it: a place written past it is a
        // place of its own, and the count stays where it is.
        if (cell->klass == ObjectClass::Arguments) return true;
        const double wanted = static_cast<double>(index + 1);
        auto current_length = cell->properties.find("length");
        if (current_length != cell->properties.end()) {
            if (js_to_number(current_length->second) < wanted) {
                current_length->second = JsValue::make_number(wanted);
            }
        } else if (wanted > static_cast<double>(cell->array_elements.size())) {
            PropertyMap::Entry& made = cell->properties.entry("length");
            made.second = JsValue::make_number(wanted);
            made.flags = PropertyMap::Writable;
        }
        return true;
    }

    define_property(name, std::move(val), PropertyMap::Default);
    return true;
}

JsValue JsValue::make_array(const std::vector<JsValue>& elements) {
    JsObject* obj = Heap::default_heap().allocate_object();
    obj->is_array = true;
    obj->klass = ObjectClass::Array;
    obj->array_elements.assign(elements.begin(), elements.end());
    // Methods live on Array.prototype. They used to be six closures installed
    // on every single array, which also made them show up as own properties.
    obj->prototype = JsIntrinsics::get().array_proto;
    return JsValue::make_object(obj);
}

// The script object of a node: the same one every time, for as long as a
// script can reach the node. See DomBindings.hpp.
JsValue JsValue::make_dom_node(std::shared_ptr<Node> node) {
    return dom::wrap(dom::current_realm(), node);
}

} // namespace litebird
