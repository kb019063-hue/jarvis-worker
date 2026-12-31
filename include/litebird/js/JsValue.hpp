#pragma once

#include <string>
#include <string_view>
#include <vector>
#include <list>
#include <deque>
#include <bit>
#include <utility>
#include <unordered_map>
#include <memory>
#include <functional>
#include <iostream>
#include <variant>
#include <tuple>
#include <cstdint>
#include <exception>
#include "litebird/common/StackLimit.hpp"
#include "litebird/js/JsString.hpp"

namespace litebird {

/// Thrown when the engine is about to run out of native stack. Parsing,
/// evaluating and several built-ins recurse once per level of nesting in the
/// script or in its data, so without a limit a deeply nested expression, an
/// ordinary runaway recursion or `String([[[[...]]]])` overflows the stack and
/// the process dies with no error at all. Scripts see it as a RangeError.
class JsStackOverflow : public std::exception {
public:
    const char* what() const noexcept override { return "RangeError: Maximum call stack size exceeded"; }
};

/// For engine code that recurses over something a script controls: call this
/// once per level. It measures the stack that is really left on this thread
/// (see StackLimit.hpp) instead of counting levels.
inline void js_check_stack() {
    if (stack_is_exhausted()) throw JsStackOverflow();
}

class Node;
class Element;
class Document;

enum class JsType {
    Undefined,
    Null,
    Boolean,
    Number,
    String,
    Object,
    Function,
    NativeFunction,
    Symbol,
    BigInt
};

class JsEnvironment;
struct BigIntData;
class AstNode;
class JsObject;
class PropertyMap;
class Heap;
class ArrayElements;
struct JsIntrinsics;

/// Base of every garbage-collected cell.
class HeapObject {
public:
    bool is_marked{false};
    /// How many handles (see CellRef) point at this cell right now.
    uint32_t handle_count{0};
    /// Collector scratch: how many of those handles it found inside the heap.
    uint32_t gc_seen{0};
    /// The agent (page or worker) that created the cell; see Heap::current_agent.
    uint32_t agent{0};
    HeapObject* next_cell{nullptr};

    virtual ~HeapObject() = default;
    /// Reports every value this cell holds to the collector.
    virtual void trace(Heap& heap) = 0;
    /// Drops everything this cell holds. Called on garbage before it is freed.
    virtual void release_contents() = 0;
};

/// A counted reference to a heap cell.
///
/// The collector cannot look inside C++ locals, std::function captures or the
/// containers native code keeps values in. It does not have to: every JsValue
/// that points at a cell holds one of these, so each cell knows how many
/// references exist in total. During a collection the collector counts the
/// references it can see, the ones stored inside other cells. A cell with more
/// references than that is being held by something outside the heap, and is
/// treated as a root. Native code therefore never registers what it holds; a
/// JsValue that exists keeps its object alive.
///
/// It behaves like a `JsObject*`: it converts to one, compares like one and
/// can be assigned from one.
class CellRef {
public:
    CellRef() = default;
    CellRef(JsObject* cell) : m_cell(header(cell)) { retain(); }
    CellRef(const CellRef& other) : m_cell(other.m_cell) { retain(); }
    CellRef(CellRef&& other) noexcept : m_cell(other.m_cell) { other.m_cell = nullptr; }
    ~CellRef() { release(); }

    CellRef& operator=(const CellRef& other) {
        if (m_cell != other.m_cell) {
            release();
            m_cell = other.m_cell;
            retain();
        }
        return *this;
    }
    CellRef& operator=(CellRef&& other) noexcept {
        if (this != &other) {
            release();
            m_cell = other.m_cell;
            other.m_cell = nullptr;
        }
        return *this;
    }
    CellRef& operator=(JsObject* cell) {
        HeapObject* target = header(cell);
        if (m_cell != target) {
            release();
            m_cell = target;
            retain();
        }
        return *this;
    }

    // JsObject is only declared here. HeapObject is its first and only base,
    // so the two share an address; Heap.cpp checks that this holds.
    operator JsObject*() const { return reinterpret_cast<JsObject*>(m_cell); }
    JsObject* operator->() const { return reinterpret_cast<JsObject*>(m_cell); }
    JsObject* get() const { return reinterpret_cast<JsObject*>(m_cell); }

private:
    static HeapObject* header(JsObject* cell) { return reinterpret_cast<HeapObject*>(cell); }
    void retain() const { if (m_cell) ++m_cell->handle_count; }
    void release() const { if (m_cell) --m_cell->handle_count; }

    HeapObject* m_cell{nullptr};
};
struct BytecodeFunction;
class CanvasRenderingContext2D;
class CanvasGradient;
class CanvasPattern;
class Path2D;

class JsValue {
public:
    using NativeFn = std::function<JsValue(const std::vector<JsValue>& args)>;

    JsType type{JsType::Undefined};
    double number_val{0.0};
    bool bool_val{false};
    /// The text of a string. For a symbol, the unique property key it stands
    /// for. A shared handle: copying the value does not copy the text.
    JsString string_val;

    // The heap cell this value refers to, if any. A counted handle: see CellRef.
    CellRef object_val;
    std::shared_ptr<PropertyMap> properties;

    // Cold, type-specific payload. Primitive values and ordinary objects don't
    // carry function/DOM/canvas/promise/generator members inline.
    struct ScriptOrModuleRecord {
        bool has_script{false};
        std::string base_url;
        bool include_credentials{false};
        bool omit_credentials{false};
    };

    struct FunctionData {
        std::vector<std::string> params;
        std::vector<std::shared_ptr<AstNode>> default_values;
        std::shared_ptr<AstNode> body;
        std::shared_ptr<JsEnvironment> closure;
        std::shared_ptr<BytecodeFunction> bytecode_fn;
        NativeFn native_fn;
        bool is_async{false};
        bool is_generator{false};

        // Functions created by the tree-walking interpreter. `node` is the
        // FunctionNode; class constructors also keep their ClassNode alive
        // because instance field initialisers live there.
        std::shared_ptr<const AstNode> node;
        std::shared_ptr<const AstNode> class_node;
        std::string name;
        int length{0};
        bool is_arrow{false};
        bool is_class_constructor{false};
        bool is_constructor{true};     // false for arrows, methods and async/generator functions
        // Whether the body is strict code. §10.2.4 hangs the own `caller` and
        // `arguments` of an ordinary function on this: a sloppy one has them as
        // `null`, a strict one must have neither, and a read of either throws.
        bool is_strict{false};
        /// ECMA-262 §10.2.3 [[ScriptOrModule]] captured via GetActiveScriptOrModule()
        /// when the function was created, used as the referrer by dynamic `import()`.
        ScriptOrModuleRecord script_or_module;
        /// §10.2.4 the function's [[Realm]]: the realm whose code created it.
        /// GetPrototypeFromConstructor asks it (through JsValue::function_realm)
        /// for the intrinsic a default prototype comes from, so a cross-realm
        /// `newTarget` whose `prototype` is not an object does not borrow the
        /// current realm's. Null where nothing has recorded one.
        JsIntrinsics* realm{nullptr};
    };
    struct Extra {
        Extra() = default;
        Extra(const Extra&) = default;
        Extra& operator=(const Extra&) = default;
        /// Releases the payload without one destructor running inside the
        /// next along a chain of closures; see common/ReleaseQueue.hpp.
        ~Extra();

        /// Own properties of a function value that has no heap cell (native
        /// functions). Lives here, not in the value, so every copy of the
        /// function sees a property set through any other copy.
        std::shared_ptr<PropertyMap> props;
        /// A symbol's description (§20.4.1.1). It is *not* an own property:
        /// `Object.prototype.hasOwnProperty.call(Symbol('x'), 'description')`
        /// has to be false, and a key in the property table would make it true.
        std::string symbol_description;
        /// Set on a symbol made with no description, which is not the same as
        /// one described by the empty string — both print as `Symbol()`.
        bool symbol_has_no_description{false};
        /// The heap cell of a function, once it has one: its own properties
        /// (`prototype`, statics, expandos) and its prototype link. A script
        /// function gets it when a property is first set on it. A native
        /// function gets it only when something needs it to be an object in
        /// its own right: when its prototype is set, or when it becomes the
        /// prototype of something else (see JsValue::function_cell). Most
        /// functions never have one, and a cell is only reclaimed by the
        /// collector.
        CellRef cell;
        /// A built-in function that `new` refuses (js_is_constructor): the
        /// number globals and accessor functions have no [[Construct]]. The
        /// mark sits on the payload rather than on a cell: a native function
        /// has no cell until something needs one, and asking for one to set
        /// the flag would allocate it (see JsValue::function_cell).
        bool not_constructor{false};
        /// The [[IsHTMLDDA]] exotic object (`document.all`): callable, but
        /// `typeof` answers "undefined", it is falsy, and `==` equates it
        /// only with null, undefined and itself. On the payload rather
        /// than a cell, like `not_constructor`: the exotic is a native
        /// function with no cell until something needs one.
        bool html_dda{false};
        /// A native function that, constructed, constructs another function
        /// in its place and hands new.target on to it: a bound function. What
        /// comes back is finished, whichever object it is: js_construct() and
        /// `super(...)` give it neither a prototype nor a state to take over.
        bool forwards_construct{false};
        /// The function a bound function was made from. A bound function has
        /// no `prototype`, so `instanceof` has nothing to walk to; the
        /// language asks the target instead (OrdinaryHasInstance, step 3).
        /// A shared reference, because this class is declared inside JsValue
        /// itself.
        std::shared_ptr<JsValue> bound_target;
        /// §10.2.4 [[Realm]] of a native function: the realm that was current
        /// when js_make_native made it — its install realm for a built-in.
        /// The pair of FunctionData::realm; a native's payload is the
        /// std::function itself, so this lives here. Null where nothing has
        /// recorded one (a function made by make_native_function directly).
        JsIntrinsics* realm{nullptr};
        using Payload = std::variant<std::monostate, FunctionData, NativeFn,
                                     std::shared_ptr<Node>,
                                     std::shared_ptr<CanvasRenderingContext2D>,
                                     std::shared_ptr<CanvasGradient>,
                                     std::shared_ptr<CanvasPattern>,
                                     std::shared_ptr<Path2D>,
                                     std::shared_ptr<struct PromiseData>,
                                     std::shared_ptr<struct GeneratorData>,
                                     std::shared_ptr<const BigIntData>>;
        Payload payload;
        /// JsValues the entry point `native_fn` refers to, kept out of the
        /// callable itself. A std::function's captures are invisible to the
        /// collector: a value that lived only inside one made every copy of the
        /// function look like the payload's one owner, so the payload became a
        /// root and the value -- a bound function's target, say -- was never
        /// collected. Here they are a member like any other, and the payload's
        /// trace finds them.
        std::shared_ptr<std::vector<JsValue>> captured;
    };

    JsValue() : type(JsType::Undefined) {}

    /// The function payload, or null when this value is not a script function.
    const FunctionData* function_data() const;
    /// Creates the payload if needed. Call only while building a function value,
    /// before it is copied: the payload is copy-on-write.
    FunctionData& ensure_function_data() { return mutable_function_data(); }

    const std::vector<std::string>& function_params() const;
    const std::vector<std::shared_ptr<AstNode>>& function_default_values() const;
    const std::shared_ptr<AstNode>& function_body() const;
    const std::shared_ptr<JsEnvironment>& function_closure() const;
    const std::shared_ptr<BytecodeFunction>& function_bytecode() const;
    bool function_is_async() const;
    bool function_is_generator() const;
    const NativeFn& native_function() const;
    /// See Extra::forwards_construct. Set it while building the function,
    /// before the value is copied.
    bool forwards_construct() const { return m_extra && m_extra->forwards_construct; }
    void set_forwards_construct() { mutable_extra().forwards_construct = true; }
    /// See Extra::not_constructor: a built-in function that `new` refuses.
    /// Set it while building the function, before the value is copied, like
    /// the rest of the payload.
    bool is_non_constructor() const { return m_extra && m_extra->not_constructor; }
    void mark_not_constructor() { mutable_extra().not_constructor = true; }
    /// See Extra::html_dda: this value is the [[IsHTMLDDA]] exotic object.
    bool is_html_dda() const { return m_extra && m_extra->html_dda; }
    void mark_html_dda() { mutable_extra().html_dda = true; }
    /// The [[IsHTMLDDA]] exotic callable: not a constructor, calling it
    /// returns null under any this/arguments, and `typeof`, truthiness and
    /// `==` disguise it as described on Extra::html_dda. Made fresh each
    /// call; `document.all` caches one per document.
    static JsValue make_html_dda();
    /// §20.4.1.1: `Symbol()` with no description makes a symbol whose
    /// `description` is `undefined`, which is not the same thing as
    /// `Symbol("")` — that one's description is the empty string, and both
    /// print as `Symbol()`. The flag lives in the value's extra block, not in
    /// its property table: a key in the table would be an own property, and
    /// `Object.prototype.hasOwnProperty.call(Symbol(), "description")` has to
    /// stay false.
    void mark_symbol_without_description() { mutable_extra().symbol_has_no_description = true; }
    bool symbol_without_description() const { return m_extra && m_extra->symbol_has_no_description; }
    void set_symbol_description(std::string description) {
        mutable_extra().symbol_description = std::move(description);
    }
    /// `undefined` when there is none (§20.4.3.2).
    JsValue symbol_description() const {
        if (!m_extra || m_extra->symbol_has_no_description) return JsValue::make_undefined();
        return JsValue::make_string(m_extra->symbol_description);
    }
    /// The text a symbol prints with, and the one a hint uses: `Symbol()` for
    /// both kinds of no-name, `Symbol(x)` for a named one.
    std::string symbol_description_text() const {
        return (m_extra && !m_extra->symbol_has_no_description) ? m_extra->symbol_description : std::string();
    }
    /// The function a bound function was made from; empty for anything else.
    const JsValue& bound_target() const;
    /// True when this is a bound function: `bind` kept the target here for
    /// `instanceof`, and it is also what `IsConstructor` has to ask (§10.2.3).
    bool has_bound_target() const;
    void set_bound_target(const JsValue& target);
    /// The node this value is the script object of; empty for anything else.
    const std::shared_ptr<Node>& dom_node_value() const;
    const std::shared_ptr<CanvasRenderingContext2D>& canvas_context() const;
    const std::shared_ptr<CanvasGradient>& canvas_gradient_value() const;
    /// §4.12.5.1's `CanvasPattern`, when this value is one. A `fillStyle` is
    /// three things: a colour, a gradient or a pattern, and this is the third.
    const std::shared_ptr<CanvasPattern>& canvas_pattern_value() const;
    /// §4.12.5.1.7's `Path2D`, when this value is one. Carried here rather than
    /// looked up in a registry, the same way `CanvasPattern` is, so a path is
    /// released when the last value holding it is.
    const std::shared_ptr<Path2D>& path2d_value() const;
    const std::shared_ptr<struct PromiseData>& promise_value() const;
    const std::shared_ptr<struct GeneratorData>& generator_value() const;

    void set_function_params(std::vector<std::string> value);
    void add_function_default_value(std::shared_ptr<AstNode> value);
    void set_function_default_values(std::vector<std::shared_ptr<AstNode>> value);
    void set_function_body(std::shared_ptr<AstNode> value);
    void set_function_closure(std::shared_ptr<JsEnvironment> value);
    void set_function_bytecode(std::shared_ptr<BytecodeFunction> value);
    void set_function_async(bool value);
    void set_function_generator(bool value);
    void set_native_function(NativeFn value);
    void set_canvas_context(std::shared_ptr<CanvasRenderingContext2D> value);
    void set_canvas_gradient_value(std::shared_ptr<CanvasGradient> value);
    void set_canvas_pattern_value(std::shared_ptr<CanvasPattern> value);
    void set_path2d_value(std::shared_ptr<Path2D> value);
    void set_promise_value(std::shared_ptr<struct PromiseData> value);
    void set_generator_value(std::shared_ptr<struct GeneratorData> value);

    static JsValue make_undefined() { return JsValue(); }
    static JsValue make_null() {
        JsValue v;
        v.type = JsType::Null;
        return v;
    }
    static JsValue make_boolean(bool b) {
        JsValue v;
        v.type = JsType::Boolean;
        v.bool_val = b;
        return v;
    }
    static JsValue make_number(double n) {
        JsValue v;
        v.type = JsType::Number;
        v.number_val = n;
        return v;
    }
    /// A string holding a copy of `s` (UTF-8; anything malformed is repaired).
    static JsValue make_string(std::string_view s) {
        JsValue v;
        v.type = JsType::String;
        v.string_val = JsString(s);
        return v;
    }
    /// A string that shares `s`: nothing is copied.
    static JsValue make_string(JsString s) {
        JsValue v;
        v.type = JsType::String;
        v.string_val = std::move(s);
        return v;
    }
    /// A new empty object, or the value of the cell `obj`. A cell that
    /// stands for a function in a prototype chain gives the function back:
    /// see as_prototype().
    static JsValue make_object(JsObject* obj = nullptr);
    static JsValue make_array(const std::vector<JsValue>& elements = {});
    static JsValue make_native_function(NativeFn fn) {
        JsValue v;
        v.type = JsType::NativeFunction;
        v.set_native_function(std::move(fn));
        return v;
    }
    /// The script object of `node`: see DomBindings.hpp. The same object every
    /// time, so `===` on two of them compares the nodes.
    static JsValue make_dom_node(std::shared_ptr<Node> node);
    /// A symbol. `key` is the unique property key it stands for; `description`
    /// is what `Symbol(...)` was called with.
    static JsValue make_symbol(std::string key, std::string description);
    /// A BigInt (§32): the digits shared, never mutated — a copy of the value
    /// holds the same cell.
    static JsValue make_bigint(std::shared_ptr<const BigIntData> data);

    bool is_truthy() const;
    bool is_array() const;
    bool is_object() const { return type == JsType::Object; }
    bool is_undefined() const { return type == JsType::Undefined; }
    bool is_function() const { return type == JsType::Function || type == JsType::NativeFunction; }
    bool is_callable() const { return is_function(); }
    bool is_symbol() const { return type == JsType::Symbol; }
    bool is_bigint() const { return type == JsType::BigInt; }
    /// The digits of a BigInt; null for any other type.
    const BigIntData* big_int_value() const;
    bool is_nullish() const { return type == JsType::Undefined || type == JsType::Null; }
    /// Objects, arrays and functions: anything with identity.
    bool is_object_like() const {
        return type == JsType::Object || type == JsType::Function || type == JsType::NativeFunction;
    }
    /// Address that is equal for two values exactly when they are the same
    /// object or function. Null for primitives.
    const void* identity() const;

    /// `name in value`: own property or anywhere on the prototype chain.
    bool has_property(const std::string& name) const;
    bool has_own_property(const std::string& name) const;
    /// Returns false when the property exists and cannot be deleted.
    bool delete_property(const std::string& name);
    /// Own property keys in ECMAScript order: integer keys ascending, then the
    /// rest in insertion order. Symbol keys are never included.
    std::vector<std::string> own_keys(bool include_non_enumerable = false) const;
    /// Defines a data property with explicit PropertyMap flags.
    void define_property(const std::string& name, JsValue value, uint8_t flags);
    /// Defines a getter/setter pair. Either may be undefined.
    void define_accessor(const std::string& name, const JsValue& getter, const JsValue& setter, uint8_t flags);
    /// The [[Prototype]] of an object-like value, or null.
    JsObject* prototype_object() const;
    /// Human-oriented rendering used by console.log.
    std::string inspect() const;
    ArrayElements& array_elements();
    const ArrayElements& array_elements() const;

    // --- Array holes ---------------------------------------------------------
    //
    // An index of an array is either an element or a hole. A hole is an index
    // that is not an own property at all: `delete a[1]`, `new Array(3)`, and
    // growing `length` make them. Reading one gives `undefined`, and every
    // method that walks the own indices (`forEach`, `map`, `join`, `sort`, the
    // iterators, `JSON.stringify` as `null`) leaves a hole out or fills it in,
    // as the standard has it. The elements vector holds a dead `undefined` in
    // the slot, so the index still costs what it did; the bits are separate
    // and only allocated by an array that has one.
    /// True when `index` is a hole of this array (false for anything that is
    /// not an array, and for an index that is not there at all).
    bool is_array_hole(size_t index) const;
    /// Marks `index` as a hole. Grows the elements to cover it. (Not `const`:
    /// it may allocate the bits. `JsValue` is a handle, so the callers that
    /// hold one by value use the handle's own copy and change the same array.)
    void set_array_hole(size_t index);
    /// Marks `index` as an element again (writing one is how a hole is filled).
    void clear_array_hole(size_t index);
    /// The element at `index`, `undefined` when it is a hole or not there.
    JsValue array_element(size_t index) const;
    /// The elements, holes included as `undefined`: what spread, `Array.from`
    /// and the iterator see.
    std::vector<JsValue> array_snapshot() const;
    std::string to_string() const;
    double to_number() const;

    using FunctionCaller = std::function<JsValue(const JsValue& fn, const std::vector<JsValue>& args,
                                                 const JsValue* this_val, const JsValue* new_target)>;
    static void set_function_caller(FunctionCaller caller);

    JsValue call(const std::vector<JsValue>& args = {}) const;
    JsValue call_with_this(const JsValue& this_val, const std::vector<JsValue>& args = {}) const;
    /// Invokes the function as a constructor (`new f(...)`). `this_val` is the
    /// freshly created instance for script functions; natives build their own.
    ///
    /// `new_target` is what `new.target` is inside the function: the function
    /// `new` was applied to. Null means this function itself, which is every
    /// case but two: `super(...)` hands on the new.target of the constructor
    /// it stands in, and `Reflect.construct(F, args, NewTarget)` names one.
    /// It has to stay alive for the duration of the call.
    ///
    /// `this_val` is the object the constructor is given: the object `new`
    /// made, or — from the standard's upgrade of a custom element — an object
    /// of its own, which is not the element (DomObserverBindings.cpp,
    /// run_upgrade).
    JsValue construct(const std::vector<JsValue>& args, const JsValue* this_val = nullptr,
                      const JsValue* new_target = nullptr) const;
    /// `super(...args)` in a class whose parent is a native constructor.
    /// `derived_this` is the object the `new` expression created, with the
    /// subclass's prototype. A native that can turn an existing object into
    /// what it constructs (see current_derived_this) does so, and then the
    /// subclass instance and the native object are one; the others build
    /// their own and the caller takes over its state.
    ///
    /// The native may also hand back an object of its own, and then that is
    /// what this construction makes: `in_place` is left with it. An element's
    /// interface does, while an upgrade is building the element — the element
    /// is the object, not `derived_this` (see hand_back_constructed_object).
    JsValue construct_as_super(const std::vector<JsValue>& args, const JsValue& derived_this,
                               const JsValue* new_target = nullptr, JsValue* in_place = nullptr) const;
    /// `Reflect.construct(Native, args, NewTarget)`: a native constructor,
    /// another function as new.target, and no object to hand it yet. A native
    /// that asks for current_derived_this() gets one with the prototype
    /// `new_target` has at that moment. Either is left in `made`; when
    /// `new_target` has no object for a prototype the native gets none and
    /// `made` is null. A native that never asks builds its own, `made` stays
    /// undefined, and nothing was read from `new_target`. Both have to
    /// outlive the call.
    JsValue construct_for(const std::vector<JsValue>& args, const JsValue& new_target, JsValue& made) const;

    // --- Call context ---------------------------------------------------------
    //
    // Native functions have the signature `JsValue(const std::vector<JsValue>&)`,
    // which has no room for `this`. The receiver travels in a thread-local slot
    // that call_with_this()/construct() set for the duration of the call.
    /// `this` for the native function currently executing.
    static const JsValue& current_this();
    /// True when the native function currently executing was invoked with `new`.
    static bool current_is_construct();
    /// True when the native function running now was reached by a *call* --
    /// `Map(…)`, `Uint8Array(4)` -- rather than by any `[[Construct]]`. Every
    /// construction sets `current_is_construct()`: a plain `new`, a derived
    /// `class X extends Map`, `Reflect.construct` and a super() alike. So this
    /// is the question a built-in constructor asks to refuse being called
    /// without `new` (§10.2.1.1), and it is not the same question as
    /// `!current_is_construct()`, which is what makes it worth having a name:
    /// a native that has to build a `new.target` object under
    /// `Reflect.construct` cannot use its absence to mean "no new".
    static bool current_requires_new();
    /// What the function being called captures (see Extra::captured). Empty
    /// when it captures nothing. Valid only for the duration of the call.
    static const std::vector<JsValue>& current_captured();
    /// For a native constructor reached through `super()`: the subclass's
    /// object, which should become the thing constructed. Null otherwise.
    /// Under construct_for() the object is made by this call, the first time,
    /// which can run a getter of the script's. It is one object per call,
    /// however often the interface asks: the answer is kept in the context and
    /// given again.
    static const JsValue* current_derived_this();
    /// For a native function invoked with `new`: the function `new` was
    /// applied to, when that is not the native itself (it was reached through
    /// `super(...)` or named by `Reflect.construct`). Null otherwise. Read it
    /// before calling anything: the next call has a context of its own.
    static const JsValue* current_new_target();

    /// §10.1.14 GetPrototypeFromConstructor's realm, in one answer: the
    /// newTarget's own realm when it is a function that knows one, else the
    /// realm of the function running (the callee), else the current realm.
    /// Every built-in that picks a default prototype asks this instead of
    /// JsIntrinsics::get(), so the pick does not drift with whichever realm's
    /// code ran last.
    static JsIntrinsics* default_proto_realm();
    /// Hands `super(...)` an object of its own to make `this`: the element an
    /// upgrade is building, which is not the object `new` made and is not to be
    /// copied into it. The interface has to have been asked for it already
    /// (current_derived_this). Called by construct_custom_element; does nothing
    /// when the parent was reached without `super(...)`.
    static void hand_back_constructed_object(const JsValue& object);
    /// For script functions: consumes the pending call context. Returns false
    /// (and leaves `this_out` undefined) when the function was entered without
    /// going through call_with_this()/construct(). `new_target_out` gets the
    /// function `new` was applied to when that is not the callee (see
    /// construct()), and null otherwise: in a plain call, and when it is the
    /// callee. It points at what the caller of construct() holds, which
    /// stays for as long as the call runs.
    static bool take_call_context(JsValue& this_out, bool& is_construct_out, JsValue* callee_out = nullptr,
                                  const JsValue** new_target_out = nullptr);

    JsValue get_property(const std::string& name) const;

    // --- Private fields, methods and accessors -----------------------------
    //
    // A private name is an identity, not a string: `key` is what the class that
    // declared it minted when it was evaluated (see JsInterpreter::define_class)
    // and `display` is the source spelling (`"#x"`) for error messages. These
    // four are the only way in, and they check the brand first: an object that
    // the declaring class did not construct has no such slot, and reading,
    // writing or asking `in` about a name it does not carry is not "undefined"
    // but a TypeError (except `in`, which answers false).
    bool has_private(const std::string& key) const;
    JsValue get_private(const std::string& key, const std::string& display) const;
    void set_private(const std::string& key, const JsValue& value, const std::string& display);
    /// Installs an own private slot. Used for fields, methods and accessors.
    /// A field goes through §7.3.14 PrivateFieldAdd, which refuses a name the
    /// receiver already has and a receiver that is not extensible; a method
    /// and an accessor go through PrivateMethodAdd, whose step 2 refuses only
    /// a name that is there already. `reinstall` is true where the engine is
    /// *pairing* a getter with its setter (the two are one member and are
    /// written in either order), which is no second declaration.
    void define_private(const std::string& key, JsValue value, uint8_t flags,
                        bool reinstall = false);
    void define_private_accessor(const std::string& key, const JsValue& getter, const JsValue& setter,
                                 uint8_t flags, bool reinstall = false);
    /// The getter and setter already installed under `key`, so a class can pair
    /// `get #x` with `set #x` in either order. Either may be undefined.
    void private_accessor(const std::string& key, JsValue& getter, JsValue& setter) const;
    /// False when the write was refused; see the definition for what that
    /// means for strict-mode assignments.
    bool set_property(const std::string& name, JsValue val);

    /// Apply one of the four legacy Canvas 2D state setters to the native
    /// context. The HTML prototype accessor calls this after ordinary
    /// JavaScript descriptor lookup has selected the native setter; the
    /// standalone/offscreen fast path calls it directly. `val` is normalized
    /// for lineWidth, as the legacy mirror did. True means an invalid value
    /// was handled and ordinary property handling must stop; false means that
    /// ordinary handling continues (including a valid assignment or an
    /// author-owned lineWidth).
    bool set_canvas_state_property(const std::string& name, JsValue& val);

    /// Why the last `set_property` on this value that was *refused* (`false`)
    /// was refused. `[[Set]]` has five ways to say no, and the language's
    /// exception for each is a different sentence: a non-writable property, an
    /// accessor with no setter, an object that is not extensible, an array
    /// whose `length` may not move, and an exotic object (a string's
    /// characters, a typed array's refusal) that answers on its own. A caller
    /// that must throw asks this, so that `Object.assign`, a strict
    /// assignment, and `Array.prototype.push` all say the same thing about the
    /// same cause — and so that a message is never invented where the reason
    /// was never observed. It is the value's own last answer, not a per-thread
    /// fact: a write that succeeded leaves the previous reason standing, which
    /// is why a caller reads it only after `false`.
    ///
    /// Chrome and Node word these for a page's error log; the strings below are
    /// theirs, measured against Node v22.22.3 (finding 1073).
    enum class SetFailure {
        None,           ///< no refusal seen: a write that failed for a reason not listed here
        NotWritable,    ///< 'x' is a data property whose [[Writable]] is false
        GetterOnly,     ///< 'x' is an accessor, or an inherited one, with no setter
        NotExtensible,  ///< 'x' is not an own property and the object is not extensible
        ReadOnlyLength, ///< an array's own `length` may not move
        Exotic,         ///< an exotic object refused (a string's characters, a typed array)
        CreateOnPrimitive, ///< a new property on a primitive: V8's kCreateOnPrimitive
    };
    SetFailure set_failure() const { return m_set_failure; }
    void set_failure(SetFailure why) { m_set_failure = why; }
    /// The sentence for a refused `[[Set]]` of `name` on `receiver`, as V8
    /// words it. `why` is `set_failure()`. `receiver_name` is how the object is
    /// named inside it (`#<Object>`, `#<C>`, `[object Array]`).
    static std::string set_failure_message(const JsValue& named, const std::string& name, SetFailure why);
    /// How V8 names this value inside a thrown sentence — `#<Map>`, `[object
    /// Array]`, `function f() {}` — the `NoSideEffectsToString` rule that
    /// `set_failure_message` uses. Public because `[[Delete]]`'s refusal is
    /// worded from the same rule and is not a `[[Set]]` failure: an array
    /// method that deletes a non-configurable place throws, and the sentence
    /// names the array it could not change, not "object".
    std::string describe_for_refusal() const;
    /// What a strict assignment to `name` on this value throws when `[[Set]]`
    /// answered false, worded as Chrome and Node word it. The reason is read
    /// off this value's own property chain *after* the refusal, the way V8's
    /// `Object::SetProperty` reads it off its `LookupIterator`: the chain is
    /// inspected, never run, so naming the cause cannot execute a getter the
    /// write itself would not have. `name` is the property as the language
    /// spells it (`Symbol(s)` for a symbol key), `key` the same name as the
    /// engine spells it (`@@sym:s`), which only a symbol key makes different.
    ///
    /// This stands in for a reason carried out of `set_property` because the
    /// answer is visible afterwards either way — the chain is what refused.
    /// What it cannot see is a host object whose `SetResult::Refused` is about
    /// something the chain does not hold (a collection's index, a `DOMTokenList`
    /// entry); for those `set_property` leaves `set_failure()` saying so, and
    /// that answer wins.
    std::string set_refusal_text(const std::string& name, const std::string& key) const;
    /// Create a new own data property with the default writable, enumerable
    /// and configurable attributes, without consulting the prototype chain.
    /// Used by OrdinarySetWithOwnDescriptor when the receiver has no own key.
    bool create_data_property(const std::string& name, JsValue val);

    /// The heap cell that stores this value's own properties: `object_val` for
    /// objects, the lazily created cell for script functions. Null when there
    /// is none and `create` is false. A native function is never given one
    /// here (it keeps its few properties in a table, see loose_properties);
    /// function_cell() gives it one.
    JsObject* property_cell(bool create = false) const;
    /// The cell of a function of either kind, made if it has none. For a
    /// native function this moves its property table into the cell, and from
    /// then on it is stored the way a script function is. Null for anything
    /// that is not a function. This is what a function needs before its
    /// prototype can be anything but Function.prototype.
    ///
    /// Given `adopt`, a native function that has no cell yet takes that
    /// existing cell for its own instead of a new one. That is for
    /// Function.prototype alone: its cell is there before any function is,
    /// and it is a function itself.
    JsObject* function_cell(JsObject* adopt = nullptr) const;
    /// §10.2.4 GetFunctionRealm for this value: the realm recorded when the
    /// function was made (FunctionData::realm for a script function,
    /// Extra::realm for a native), the target's realm for a bound function.
    /// Null when nothing recorded one — a raw make_native_function — and
    /// null for anything that is not a function.
    JsIntrinsics* function_realm() const;
    /// Records `realm` as this function's [[Realm]]: the point of creation,
    /// so a later GetFunctionRealm answers with it. Does nothing when the
    /// value is not a function.
    void record_realm(JsIntrinsics* realm);
    /// The cell that stands for this value in a prototype chain, for
    /// `Object.create(value)`, `Object.setPrototypeOf(x, value)`, `class X
    /// extends value`. For an object, its cell. For a function, its cell,
    /// which from now on knows the function it belongs to: a chain is made of
    /// cells, and `Object.getPrototypeOf` has to give back the function, not
    /// an object with the function's properties (see JsObject::function_value
    /// and make_object). Null for primitives.
    JsObject* as_prototype() const;
    /// The property table of a value that has no cell: native functions and
    /// the few legacy values that carry `properties` directly.
    PropertyMap* loose_properties(bool create = false) const;

    // --- For the collector ------------------------------------------------------
    //
    // Copies of a function, promise or DOM value share one payload. The
    // collector compares how many copies exist with how many it can find.
    const void* payload_identity() const { return m_extra.get(); }
    long payload_owners() const { return m_extra.use_count(); }
    /// The cell a function's payload holds a handle to, if it has one.
    JsObject* payload_cell() const { return m_extra ? m_extra->cell.get() : nullptr; }
    /// The JsValues this value's entry point captures, or null when it
    /// captures none.
    const std::vector<JsValue>* payload_captured() const {
        return (m_extra && m_extra->captured) ? m_extra->captured.get() : nullptr;
    }
    /// The function a bound function was made from, if this is one: a payload
    /// member like `captured`, and counted the same way.
    const JsValue* payload_bound_target() const {
        return (m_extra && m_extra->bound_target) ? m_extra->bound_target.get() : nullptr;
    }
    /// Keeps `values` as the payload's captures. Call only while building the
    /// function value, before it is copied, like the rest of the payload.
    void set_payload_captured(std::vector<JsValue> values) {
        mutable_extra().captured = std::make_shared<std::vector<JsValue>>(std::move(values));
    }

    /// The payload's own property table when this payload is its only owner.
    const PropertyMap* payload_properties() const {
        return (m_extra && m_extra->props && m_extra->props.use_count() == 1) ? m_extra->props.get() : nullptr;
    }

private:
    std::shared_ptr<Extra> m_extra;
    Extra& mutable_extra();
    FunctionData& mutable_function_data();
    const Extra* extra() const { return m_extra.get(); }
    /// @see SetFailure above. This is the one reason the chain cannot show —
    /// a host object's refusal — so it is the only one carried; everything
    /// else is read back off the chain at the throw, which costs nothing on
    /// the writes that succeed.
    SetFailure m_set_failure = SetFailure::None;
};

// The deque is the array's backing store. Charge places and estimated block-map
// pointers at powers of two: at least half of every nonempty store is counted,
// while a long push loop acquires the heap lock only logarithmically often.
// Shrinking never subtracts allocation traffic. Requests are served only at
// safe points; auxiliary array storage such as hole bitmaps uses the same owner.
class ArrayElements : public std::deque<JsValue> {
    using Base = std::deque<JsValue>;
    Heap* m_heap;
    uint32_t m_agent;
    void report_growth(size_t before);
    void report_aux_growth(size_t bytes);
    void note_growth(size_t before) {
        if (std::bit_floor(size()) > std::bit_floor(before)) report_growth(before);
    }
public:
    explicit ArrayElements(Heap* heap = nullptr, uint32_t agent = 0) : m_heap(heap), m_agent(agent) {}
    /// Account auxiliary storage owned by this array (for example its hole bitmap).
    void account_aux_growth(size_t bytes) { report_aux_growth(bytes); }
    // A C++ copy is an independent temporary, not a heap-owned array. It may
    // outlive the originating heap, so it must not retain that heap's pointer.
    ArrayElements(const ArrayElements& other) : Base(other), m_heap(nullptr), m_agent(0) {}
    ArrayElements(ArrayElements&& other) : Base(std::move(other)), m_heap(nullptr), m_agent(0) {}
    ArrayElements& operator=(const ArrayElements& other) {
        const size_t before = size();
        Base::operator=(static_cast<const Base&>(other));
        note_growth(before);
        return *this;
    }
    void resize(size_t n) {
        const size_t before = size(); Base::resize(n); note_growth(before);
    }
    void resize(size_t n, const JsValue& value) {
        const size_t before = size(); Base::resize(n, value); note_growth(before);
    }
    template<class Input> void assign(Input first, Input last) {
        const size_t before = size(); Base::assign(first, last); note_growth(before);
    }
    void assign(size_t n, const JsValue& value) {
        const size_t before = size(); Base::assign(n, value); note_growth(before);
    }
    void push_back(const JsValue& value) {
        const size_t before = size(); Base::push_back(value); note_growth(before);
    }
    void push_back(JsValue&& value) {
        const size_t before = size(); Base::push_back(std::move(value)); note_growth(before);
    }
    void push_front(const JsValue& value) {
        const size_t before = size(); Base::push_front(value); note_growth(before);
    }
    void push_front(JsValue&& value) {
        const size_t before = size(); Base::push_front(std::move(value)); note_growth(before);
    }
    template<class... Args> reference emplace_back(Args&&... args) {
        const size_t before = size();
        auto& result = Base::emplace_back(std::forward<Args>(args)...);
        note_growth(before); return result;
    }
    template<class... Args> reference emplace_front(Args&&... args) {
        const size_t before = size();
        auto& result = Base::emplace_front(std::forward<Args>(args)...);
        note_growth(before); return result;
    }
    template<class... Args> iterator emplace(const_iterator pos, Args&&... args) {
        const size_t before = size();
        auto result = Base::emplace(pos, std::forward<Args>(args)...);
        note_growth(before); return result;
    }
    iterator insert(const_iterator pos, const JsValue& value) {
        const size_t before = size(); auto result = Base::insert(pos, value); note_growth(before); return result;
    }
    iterator insert(const_iterator pos, JsValue&& value) {
        const size_t before = size(); auto result = Base::insert(pos, std::move(value)); note_growth(before); return result;
    }
    iterator insert(const_iterator pos, size_t count, const JsValue& value) {
        const size_t before = size(); auto result = Base::insert(pos, count, value); note_growth(before); return result;
    }
    template<class Input> iterator insert(const_iterator pos, Input first, Input last) {
        const size_t before = size(); auto result = Base::insert(pos, first, last); note_growth(before); return result;
    }
};

/// An insertion-ordered property table.
///
/// ECMAScript requires property enumeration to follow insertion order, which a
/// hash map cannot provide; `Object.keys`, `for...in` and `JSON.stringify` all
/// depend on it. A list holds the entries in insertion order; the index is an
/// insertion-ordered map from key to list iterator and is maintained eagerly.
class PropertyMap {
public:
    enum Flag : uint8_t {
        Enumerable = 1,
        Writable = 2,
        Configurable = 4,
        Accessor = 8,       // `second` is the getter, `setter` the setter
        /// The entry came from the attached Window interface's members, which
        /// Web IDL §3.6.3 makes own properties of the global object. A script
        /// `var` of the same name takes the name over — the engine's global
        /// vars are Node-shaped (suites 404/431/436), where no such member
        /// stood in front of the declaration — so the hoist replaces an entry
        /// carrying this bit where it would keep any other accessor.
        FromGlobalInterface = 16,
        Default = Enumerable | Writable | Configurable,
        Hidden = Writable | Configurable
    };

    struct Entry {
        std::string first;                  // key
        JsValue second;                     // value, or the getter for accessors
        std::shared_ptr<JsValue> setter;    // accessors only
        uint8_t flags{Default};

        // Lets `for (const auto& [key, value] : map)` keep working: an entry
        // destructures as its key and value.
        template <std::size_t I> auto& get() & {
            if constexpr (I == 0) return first; else return second;
        }
        template <std::size_t I> const auto& get() const& {
            if constexpr (I == 0) return first; else return second;
        }
    };

    using iterator = std::list<Entry>::iterator;
    using const_iterator = std::list<Entry>::const_iterator;

    iterator begin() { return m_entries.begin(); }
    iterator end() { return m_entries.end(); }
    const_iterator begin() const { return m_entries.begin(); }
    const_iterator end() const { return m_entries.end(); }

    iterator find(const std::string& key);
    const_iterator find(const std::string& key) const;
    /// Returns the value slot for `key`, inserting a default data property.
    JsValue& operator[](const std::string& key);
    /// Returns the entry for `key`, inserting a default data property.
    Entry& entry(const std::string& key);
    bool erase(const std::string& key);
    size_t count(const std::string& key) const { return find(key) == end() ? 0 : 1; }
    size_t size() const { return m_entries.size(); }
    bool empty() const { return m_entries.empty(); }
    void clear();

    /// How many keys of this map begin with a digit — an array index, or a
    /// name so like one that it is taken for one. Kept exact as keys enter
    /// (`entry`, the one place a key enters a map) and leave (`erase`,
    /// `clear`), so that the question "may an index read find something in
    /// this map?" costs one load and no walk of the keys. An array's far
    /// place — an index written more than 65,536 past its element vector —
    /// is such a key, and so is what `Object.defineProperty` puts on an
    /// index. Phase 1078: `js_array_get` answered `undefined` for a far place
    /// because nothing asked this.
    size_t index_keys() const { return m_index_keys; }

private:
    // `delete` was quadratic: entries lived in a vector and the index was
    // discarded and rebuilt on every erase. A list keeps insertion order for
    // enumeration and makes erase O(1) without invalidating any other
    // iterator; the hash index points into the list and is erased in O(1).
    // Small tables stay linear and pay no hash-map cost until they grow.
    static constexpr size_t kIndexThreshold = 12;
    void build_index();
    std::list<Entry> m_entries;
    std::unordered_map<std::string, std::list<Entry>::iterator> m_index;
    bool m_index_built{false};
    size_t m_index_keys{0};
};

/// Upper bound on a walk up a prototype chain. Chains cannot be circular (see
/// js_set_prototype), so this is never reached by a correct engine; it only
/// keeps a bug from becoming an endless loop. It is far beyond what fits in
/// memory, so it does not cut real chains short the way the old limit of
/// 10,000 did (lookups past it silently answered "not found").
inline constexpr int kMaxPrototypeChain = 1 << 30;

/// Sets the prototype of `cell`. Returns false, changing nothing, when that
/// would make the prototype chain circular, and when the object is no longer
/// extensible (setting the prototype it already has is always allowed). Every
/// walk up a chain relies on the first: chains are finite because nothing
/// else lets script close a loop.
bool js_set_prototype(JsObject* cell, JsObject* proto);

/// Reads `name` from `start` or the first cell behind it that has it, running
/// a getter with `receiver` as `this`. Undefined when no cell has it. This is
/// the lookup `super.name` does: it starts one step up from where the method
/// lives. Where the chain runs through a function it finds the function's
/// `name`, `length` and `prototype` as well, which are not stored.
JsValue js_get_from_chain(JsObject* start, const std::string& name, const JsValue& receiver);

/// ECMA-262 §10.1.9.1 OrdinarySet(start, name, value, receiver): walks `start`
/// and its prototype chain to dispatch an inherited setter with `this = receiver`
/// or refuse a non-writable data property, then writes or creates the own
/// property directly on `receiver` without re-walking `receiver`'s prototype.
bool js_set_with_receiver(JsObject* start, const std::string& name, const JsValue& value, const JsValue& receiver);

/// The source text of a script function or class (a FunctionNode or ClassNode),
/// or an empty string when the node has none. Defined in JsParser.cpp.
std::string js_function_source_text(const AstNode* node);

/// ECMAScript `===` (Strict Equality Comparison, 7.2.16).
///
/// Unlike `==`, this never coerces: values of different types are simply not
/// equal, and objects compare by identity. The old engine had no strict
/// comparison at all -- the lexer folded `===` into `==`, so `1 === "1"`
/// evaluated true and bugs like it were invisible.
bool strict_equals(const JsValue& a, const JsValue& b);

} // namespace litebird

namespace std {
template <> struct tuple_size<litebird::PropertyMap::Entry> : integral_constant<size_t, 2> {};
template <> struct tuple_element<0, litebird::PropertyMap::Entry> { using type = std::string; };
template <> struct tuple_element<1, litebird::PropertyMap::Entry> { using type = litebird::JsValue; };
} // namespace std
