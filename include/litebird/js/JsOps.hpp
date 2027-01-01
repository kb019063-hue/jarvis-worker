#pragma once

// ECMAScript abstract operations shared by the interpreter, the bytecode VM and
// the built-in library: conversions, operators, calls, errors and the
// process-wide intrinsic objects (Object.prototype, Array.prototype, ...).
//
// Keeping one implementation here is what stops the tree-walker and the VM
// from disagreeing about what `==` or `+` means.

#include "litebird/js/EventLoop.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/JsValue.hpp"
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <map>
#include <unordered_map>
#include <utility>
#include <vector>

namespace litebird {

/// Declared here and defined in `wasm/Wasm.hpp`: a clone packet can hold one,
/// and the copy of it is counted, so the type is named without its definition.
namespace wasm {
struct Module;
}

class JsObject;
class JsIntrinsics;
class EventLoop;

/// A module's import attributes in source order — the `with { ... }` clause
/// of a static import or re-export, or the `with` object of a dynamic
/// `import()`. Keys are IdentifierNames and strings as written; values are
/// strings. Lives here so every header that names a module graph can say it.
using ImportAttributes = std::vector<std::pair<std::string, std::string>>;

// ---------------------------------------------------------------------------
// Exceptions
// ---------------------------------------------------------------------------

/// A JavaScript `throw` in flight. `value` is what a `catch` clause receives.
/// Derives from std::exception so host code that only knows about C++
/// exceptions still sees a readable message through what().
class JsThrow : public std::exception {
public:
    explicit JsThrow(JsValue thrown);
    const char* what() const noexcept override { return m_description.c_str(); }
    JsValue value;
    /// The realm whose code raised it. A call's realm guard gives the caller's
    /// realm back as the stack unwinds, so by the time a host boundary reports
    /// an uncaught error the current realm is the caller's and no longer the
    /// one whose code threw — §9.4 leaves this as the record of it, and the
    /// global an uncaught error is reported to is the throwing code's.
    JsIntrinsics* realm = nullptr;
private:
    std::string m_description;
};

enum class JsErrorKind { Error, TypeError, RangeError, SyntaxError, ReferenceError, EvalError, URIError };

/// An error of `kind` with no own `message`.
///
/// §19.5.1.1 defines `message` **only** when the argument is not undefined, so
/// `new Error()` has none: `hasOwnProperty('message')` is false and `.message`
/// is the prototype's. This is that object, and the constructor below adds the
/// property itself when the script gave it one.
/// `realm` picks the prototype: null is the current realm, as it always was;
/// a constructor whose default prototype comes from GetPrototypeFromConstructor
/// passes JsValue::default_proto_realm() so a cross-realm newTarget gets its
/// own realm's intrinsic.
JsValue js_make_bare_error(JsErrorKind kind, JsIntrinsics* realm = nullptr);
/// An error of `kind` carrying `message` as its own property: what the engine
/// throws, since a throw has text and no script-visible argument.
JsValue js_make_error(JsErrorKind kind, const std::string& message, JsIntrinsics* realm = nullptr);
/// The `stack` text an error reports, built from its own `name` and `message`
/// when something reads `stack` for the first time.
std::string js_error_stack_text(const JsValue& error);
/// Installs the `get`/`set` accessor pair `Error.prototype.stack` is made of.
void install_error_stack_accessor(JsIntrinsics& realm);
/// Whether `intrinsics` still names a living realm. A realm's intrinsics
/// are freed with their interpreter, and pointers to them are kept past
/// that in more than one place (a function's recorded realm, a realm a
/// step was handed). The set lives in `JsOps.cpp`, beside the constructor
/// and destructor that maintain it; the pointer is only ever compared,
/// never dereferenced, so asking is safe where reading `error_protos`
/// would not be (Phase 1535, mending the fault #1530's call scopes made
/// reachable in suite 1345).
bool js_intrinsics_alive(const JsIntrinsics* intrinsics);

/// §9.4's current Realm Record, made to follow a call: a call runs in the
/// realm of the function whose code it is (`[[Realm]]`, §10.2.4), and the
/// realm that was current before it is current again when it returns.
///
/// A call is where the realm has to change, and both halves are observable.
/// A built-in's steps run in the built-in's own realm, so
/// `other.Function.prototype.apply` throwing its `TypeError` must throw
/// *other*'s, whatever realm called it. A script function's *body* runs in
/// its realm, but what its `[[Construct]]` does after the body -- refusing a
/// derived constructor that returned something other than an object or
/// undefined, reading a `this` binding nobody initialized -- runs in the
/// caller's realm, because the running execution context is the caller's by
/// then.
///
/// Restoring in the destructor rather than at each `return` is what makes it
/// hold while a throw is in flight: the engine's own errors are made on the
/// way out of the C++ stack, and they belong to the realm that is current at
/// the throw site.
class CallRealmScope {
public:
    explicit CallRealmScope(JsIntrinsics* realm);
    ~CallRealmScope();
    CallRealmScope(const CallRealmScope&) = delete;
    CallRealmScope& operator=(const CallRealmScope&) = delete;

private:
    JsIntrinsics* m_previous;
    JsIntrinsics* m_previous_caller;
};

/// The realm that will be current again when the innermost call returns: the
/// realm of the caller's own steps, and so the realm of an error the engine
/// makes for them. Nullptr outside a call, and inside a call made from
/// nowhere (a page's top level runs in the realm that is current).
JsIntrinsics* js_caller_realm();

[[noreturn]] void js_throw(JsValue value);
[[noreturn]] void js_throw_error(JsErrorKind kind, const std::string& message);
/// The same, in `realm` rather than the current one -- for a step that
/// belongs to the caller's realm while the callee's is current.
[[noreturn]] void js_throw_error_in_realm(JsErrorKind kind, const std::string& message, JsIntrinsics* realm);
[[noreturn]] void js_throw_type_error(const std::string& message);
/// A retained native operation can keep its error prototype as a traced JS
/// capture without retaining/dereferencing its originating interpreter.
[[noreturn]] void js_throw_type_error(const std::string& message, JsObject* prototype);
[[noreturn]] void js_throw_range_error(const std::string& message);

/// The value a `catch` clause should see for a C++ exception that escaped from
/// native code: the thrown value for JsThrow, otherwise a new Error.
JsValue js_value_from_exception(const std::exception& ex);

/// An inert "TypeError: x is not a function" style description for values in
/// contextual diagnostics. Never runs script code; uncaught reports use the
/// value's String conversion instead, with this as a safe fallback.
std::string js_describe_thrown(const JsValue& value);

/// The words an uncaught value is reported with, and the `error` event's
/// `message` falls back to when the thrown object has no `message` of its
/// own: an object's String value (rooted while a user-defined toString
/// runs), the inert description if that conversion throws, and a symbol's
/// own `Symbol(sym)` text (Phase 899, finding 899). The report and the event
/// read the same words, so a page cannot be told nothing where the console
/// says something.
std::string js_describe_uncaught(const JsValue& value);

/// Reports an exception that reached the host with nothing left to catch it.
/// Prints "Uncaught <description>" to stderr and counts it; the CLI uses the
/// count to decide its exit status.
void js_report_uncaught(const JsValue& value);
/// As above, with the realm whose code raised it: the global an uncaught error
/// is reported to is that realm's, and a value on its own does not say which
/// (HTML's "report an exception", whose incumbent settings object is the
/// throwing code's). Null means "the realm that is current".
void js_report_uncaught(const JsValue& value, JsIntrinsics* realm);
/// The realm whose code raised the error `js_report_uncaught` is handling, or
/// null for one that came from somewhere that does not know (host code, an
/// engine-internal exception): the realm to report it to.
JsIntrinsics* js_reported_error_realm();

/// Whether `intrinsics` is still one of the engine's. A realm that is gone
/// leaves pointers to its intrinsics behind — a call's remembered caller, the
/// realm an error was raised in — and a stale one is not a realm: a pointer
/// that outlives its interpreter reads freed memory. Nothing that holds a
/// realm for later needs this check (the collectable realms have `alive`), but
/// a raw `JsIntrinsics*` has no such flag.
bool js_intrinsics_alive(const JsIntrinsics* intrinsics);
void js_report_uncaught(const std::exception& ex);
/// Asked first about every uncaught exception. True when the host dealt with
/// it (a page's `error` listener cancelled the event): it is then neither
/// printed nor counted. Null when no host is listening.
extern bool (*js_uncaught_handler)(const JsValue& value);
/// Every uncaught report: exceptions and unhandled rejections together.
int js_uncaught_error_count();
/// Only the uncaught exceptions. An unhandled rejection is reported and
/// counted above, but the script that rejected ran to completion, so the
/// CLI's exit status follows this count (Phase 1535).
int js_uncaught_exception_count();

/// Reports a promise that was rejected with nothing listening.
void js_report_unhandled_rejection(const JsValue& reason);

/// True for exceptions the engine uses to unwind its own machinery (tearing
/// down a suspended generator). Host code must let these pass.
bool js_is_internal_unwind(const std::exception& ex);

/// Marks a stretch of host code that has called into script. When the
/// outermost one ends the JavaScript stack is empty again, which is the point
/// where HTML drains the microtask queue ("clean up after running script").
/// Without it, promise callbacks queued by an event listener would wait for
/// the next timer.
class JsScriptScope {
public:
    JsScriptScope();
    ~JsScriptScope();
    JsScriptScope(const JsScriptScope&) = delete;
    JsScriptScope& operator=(const JsScriptScope&) = delete;
private:
    EventLoop& m_loop;
};

/// Runs `body` at a boundary where the host calls into script with nothing
/// above it to catch: an event listener, a timer, a lifecycle callback. An
/// exception is reported as uncaught instead of escaping into host code.
template <typename Body>
void js_run_guarded(Body&& body) {
    JsScriptScope scope;
    try {
        body();
    } catch (const std::exception& ex) {
        if (js_is_internal_unwind(ex)) throw;
        js_report_uncaught(ex);
    }
}

/// Calls a script callback from host code; see js_run_guarded.
JsValue js_call_guarded(const JsValue& fn, const JsValue& this_val, const std::vector<JsValue>& args);

/// Runs `body` and turns a JavaScript throw, or an exception from native code,
/// into a value. Returns true when `body` completed normally. Engine-internal
/// unwinds pass through untouched.
template <typename Body>
bool js_capture_throw(Body&& body, JsValue& thrown, JsIntrinsics** realm = nullptr) {
    try {
        body();
        return true;
    } catch (const JsThrow& error) {
        thrown = error.value;
        if (realm) *realm = error.realm;
    } catch (const std::exception& ex) {
        if (js_is_internal_unwind(ex)) throw;
        thrown = js_value_from_exception(ex);
        if (realm) *realm = nullptr;  // not a JavaScript throw: the current realm
    }
    return false;
}

// ---------------------------------------------------------------------------
// Conversions
// ---------------------------------------------------------------------------

/// Number::toString(): the shortest decimal that round-trips, with the
/// ECMAScript rules for when to switch to exponent notation.
std::string js_number_to_string(double value);
std::string js_number_to_string_radix(double value, int radix);
/// StringToNumber: "" is 0, "0x1f" is 31, anything unparsable is NaN.
double js_string_to_number(std::string_view text);
enum class JsPrimitiveHint { Default, Number, String };
/// ToPrimitive: objects are converted through valueOf()/toString(). The hint
/// picks which is tried first; with Default, dates prefer toString().
JsValue js_to_primitive(const JsValue& value, JsPrimitiveHint hint = JsPrimitiveHint::Default);
/// ECMA-262 §6.1.6.3 ToFloat16: the binary16 value nearest to `x`, in binary64, ties
/// to even. `Math.f16round`'s answer, and what a store of a binary16 element
/// keeps before it is split into two bytes. Rounding goes from binary64 to
/// binary16 directly, so a value just off a midpoint cannot be double-rounded.
double js_to_float16(double x);

/// ToNumber. Unlike JsValue::to_number(), undefined and unparsable strings are NaN.
double js_to_number(const JsValue& value);
/// Same ToNumber, selecting the prototype only for errors conversion itself
/// creates. Authored getter/callback exceptions propagate unchanged.
double js_to_number(const JsValue& value, JsObject* type_error_prototype);
/// The primitive held by a wrapper object (`new String("a")`, `Object(5)`), or
/// null when `value` is not one.
const JsValue* js_wrapped_primitive(const JsValue& value);
/// ToObject: wraps a primitive in its wrapper object. Objects pass through;
/// null and undefined throw a TypeError.
/// ToObject. `realm` picks the wrapper prototypes for a primitive: null is
/// the current realm, as it always was; a constructor whose result goes
/// through here (`new Boolean`, `new Number`, `new String`) passes
/// JsValue::default_proto_realm() so the wrapper belongs to the realm
/// §10.1.14 names instead of whichever realm is current.
JsValue js_to_object(const JsValue& value, JsIntrinsics* realm = nullptr);
/// ToIntegerOrInfinity: truncates, NaN becomes 0.
double js_to_integer(double value);
int32_t js_to_int32(double value);
uint32_t js_to_uint32(double value);
/// ToString. Throws TypeError for symbols.
std::string js_to_string(const JsValue& value);
/// ToString, as the text of a string value. A value that is a string already
/// passes through with nothing copied, which is what every String.prototype
/// method wants for `this` and for its string arguments.
JsString js_to_js_string(const JsValue& value);
/// ToPropertyKey: the string a value addresses when used as `object[value]`.
std::string js_to_property_key(const JsValue& value);
const char* js_typeof(const JsValue& value);
/// `typeof value` as a string value. The answers are made once and shared.
JsValue js_typeof_value(const JsValue& value);

// ---------------------------------------------------------------------------
// Operators
// ---------------------------------------------------------------------------

/// `==` (IsLooselyEqual).
bool js_loose_equals(const JsValue& a, const JsValue& b);
/// SameValueZero: like `===` but NaN equals NaN. Used by includes(), Map, Set.
bool js_same_value_zero(const JsValue& a, const JsValue& b);
/// SameValue: Object.is().
bool js_same_value(const JsValue& a, const JsValue& b);
/// `a < b`. Returns 1 for true, 0 for false and -1 when a NaN is involved.
int js_less_than(const JsValue& a, const JsValue& b);
/// `a + b`: concatenation if either operand is a string after ToPrimitive.
JsValue js_add(const JsValue& a, const JsValue& b);
bool js_instance_of(const JsValue& value, const JsValue& constructor);

/// OrdinaryHasInstance: the walk `instanceof` makes when the right-hand side
/// has no method of its own, which is what `Function.prototype[@@hasInstance]`
/// runs. A bound function is asked for its target.
bool js_ordinary_has_instance(const JsValue& function, const JsValue& value);

// ---------------------------------------------------------------------------
// Calls
// ---------------------------------------------------------------------------

/// Calls `fn` with `this`. Throws TypeError when `fn` is not callable.
JsValue js_call(const JsValue& fn, const JsValue& this_val, const std::vector<JsValue>& args);

/// §13.2.8 GetTemplateObject: the frozen strings array with its `raw`, one
/// object per call site per realm. `site` is the address of the tagged
/// template's AST node; the tree-walker and the VM pass the same one, so the
/// two paths hand the tag the same object for the same site.
JsValue js_template_object_for(const void* site_text, uint32_t site_start,
                               const std::vector<JsValue>& cooked,
                               const std::vector<JsValue>& raw,
                               std::shared_ptr<const std::string> keep_text);
/// What `new` can be used on, a class can extend and `super(...)` can call:
/// a function that is not an arrow function, a method, an async or a
/// generator function, and not Function.prototype. Of the built-in functions
/// Function.prototype is the only one known not to be a constructor: nothing
/// tells `Math.max` from `Map`, so `new Math.max()` still passes.
bool js_is_constructor(const JsValue& value);
/// `new ctor(...args)`. Throws TypeError when `ctor` is not a constructor.
/// `new_target` is the third argument of `Reflect.construct`, when there is
/// one: the object that is made gets the `prototype` of that function, not
/// `ctor`'s. (Inside `ctor`, `new.target` is still `ctor`.)
JsValue js_construct(const JsValue& ctor, const std::vector<JsValue>& args, const JsValue* new_target = nullptr);
/// A function that calls `fn` with `this` fixed to `receiver`.
JsValue js_bind_this(const JsValue& fn, const JsValue& receiver);

// ---------------------------------------------------------------------------
// Strings: UTF-16 semantics over UTF-8 storage
// ---------------------------------------------------------------------------

// The text of a string value is a JsString, which knows its length in code
// units and reads one in constant time. These helpers are for text that is
// not in a string value yet: they read all of it on every call.
bool js_is_ascii(std::string_view s);
/// Text on its way out of the engine as bytes: the console, an error report.
/// Half of a surrogate pair standing alone is not a character and has no
/// UTF-8 encoding; it goes out as U+FFFD, as it does from every engine.
std::string js_output_text(std::string text);
std::u16string js_utf8_to_utf16(std::string_view s);
std::string js_utf16_to_utf8(std::u16string_view s);
/// The number of UTF-16 code units in UTF-8 text.
size_t js_string_length(std::string_view s);
/// Appends the UTF-8 encoding of a code point. Lone surrogates are encoded as
/// three bytes so a split surrogate pair survives a round trip.
void js_append_code_point(std::string& out, uint32_t code_point);

// ---------------------------------------------------------------------------
// Iteration
// ---------------------------------------------------------------------------

/// Runs the iteration protocol over `iterable`: asks it for its
/// `Symbol.iterator` method (a TypeError when it has none), calls that, and
/// calls next() until `done`. `visit` returns false to stop early, in which
/// case the iterator's return() method is called; it is called as well when
/// `visit` throws.
///
/// An array and a string are read directly, with no iterator made, for as
/// long as the method they answer with is the one the realm installed: see
/// js_iterates_as_builtin().
void js_iterate(const JsValue& iterable, const std::function<bool(const JsValue&)>& visit);
std::vector<JsValue> js_iterable_to_vector(const JsValue& iterable);
std::vector<std::string> js_for_in_keys(const JsValue& subject);

/// The read a transfer list gets in Node (v22.22.3, measured in Phase 851):
/// `method` is what `iterable[Symbol.iterator]` answered, read once by the
/// caller, and the iterator is walked with a native loop that *stops* where
/// ECMA-262 7.4.3 would throw a TypeError — the method's result is not an
/// object, `next` is not callable, or a step is not an object. False is
/// returned then, and `out` is left as it was: nothing read so far is kept.
/// What the method, `next`, `done` or `value` throws is thrown, and the
/// iterator's `return` is never asked for. True, with the entries in `out`,
/// when a step said `done`; `done` is read before `value`, and `value` is
/// not read when `done` is truthy.
///
/// This is not js_iterable_to_vector(): that one is the language's rule, for
/// `for…of`, spread and `Array.from`, and keeps its TypeErrors.
bool js_transfer_list_of(const JsValue& iterable, const JsValue& method, std::vector<JsValue>& out);

/// What `array[index]` reads, which is what the standard's `Get` gives and
/// what the iterator, `join`, `includes`, `at` and `JSON.stringify` are
/// defined by: the element when there is one, and for a hole whatever the
/// index has otherwise, an accessor that `Object.defineProperty` put on it
/// or a property of the prototype, and `undefined` when it has nothing.
/// (`JsValue::array_element` is the array's own storage and nothing else.)
/// An element costs what array_element costs. A hole can run a getter, so
/// the caller holds nothing of the array across the call.
JsValue js_array_get(const JsValue& array, size_t index);

/// True when every hole of `array` reads `undefined`: its own property map
/// holds no key that begins with a digit (a far place written more than
/// 65,536 past its element vector, or what `Object.defineProperty` put on an
/// index), it has no accessor on an index of its own, and nothing on its
/// prototype chain has an index. Then js_array_get is `array_element` and
/// runs no script, and a loop over many holes asks this once instead of
/// looking each one up by name. The answer holds only as long as no script
/// runs.
bool js_array_holes_read_undefined(const JsValue& array);

/// GetMethod(value, @@iterator) (ECMA-262 7.3.11): the function `value` hands
/// out its iterator with, looked up once, so a getter for it runs once. False,
/// with `method` undefined, when there is none: the property is undefined or
/// null, or the value itself is. A TypeError when it is anything else that is
/// not a function. A primitive is asked through its prototype, so a string
/// has one and a number has one when a script gave `Number.prototype` one.
bool js_iterator_method(const JsValue& value, JsValue& method);
/// The engine's one loop over an iterator, and the direct read of an array or
/// a string that is still the realm's — exported together because a caller
/// that must know whether its source is iterable *before* it builds the result
/// (`Array.from`, and `Array.fromAsync` after it) needs both and used to carry
/// a copy of them. The copy had drifted: it did not tell a generator's abort,
/// where `return` must not run, from an ordinary error, where it must.
void iterate_with_method(const JsValue& iterable, const JsValue& method,
                         const std::function<bool(const JsValue&)>& visit);

/// AsyncIteratorClose (ECMA-262 7.4.15): ask the iterator for `return`, call
/// it, and wait for what it answers. `completion` is the caller's completion
/// value, and `is_throw_completion` records its kind separately: JavaScript
/// may throw `undefined`, so that value cannot double as a normal-completion
/// sentinel. With a throw completion, step 5 preserves it over every close
/// failure; with a normal completion, a throwing/rejecting `return` or a
/// non-object answer is itself abrupt (steps 3, 6 and 7).
///
/// `await_value` is the caller's own blocking await (a built-in has no frame to
/// park, so it runs the event loop until the promise settles); it throws what
/// the promise rejected with.
///
/// This is not `close_iterator_quietly`: that one is IteratorClose (7.4.11) for
/// a synchronous walk that is already leaving with an error, and it does not
/// await, does not turn a non-object into a TypeError, and drops what `return`
/// throws. A sync iterator wrapped by CreateAsyncFromSyncIterator closes
/// through *this* one, because the walk is an async one.
JsValue close_async_iterator(const JsValue& iterator, const JsValue& completion,
                             bool is_throw_completion,
                             const std::function<JsValue(const JsValue&)>& await_value);

/// CreateAsyncFromSyncIterator (§27.1.6), shared with `yield*` in the
/// interpreter. It returns an async wrapper whose `next` and `return` await
/// the sync iterator result's `value`, and whose `next` method is cached once.
JsValue js_create_async_from_sync_iterator(const JsValue& sync_iterator);

/// True when reading `value` directly gives what iterating it would, and
/// finding that out ran no script: `value` is an array, or a string, whose
/// `Symbol.iterator` is, by a plain lookup, still the function this realm put
/// on `Array.prototype`, or on `String.prototype`. False for everything the
/// plain lookup does not settle: a method replaced on the prototype or on the
/// one array, a subclass, a getter, an array of another realm. Then the value
/// is asked: js_iterator_method(), and the method is called.
///
/// Code that walks an array's elements in place of iterating it asks this
/// first. What it may not do is decide by `is_array()` alone.
bool js_iterates_as_builtin(const JsValue& value);
/// The property key used for Symbol.iterator.
extern const char* const kIteratorKey;
extern const char* const kAsyncIteratorKey;

/// Creates a symbol with a fresh unique key and remembers its description so
/// the value can be recovered from the key later.
JsValue js_new_symbol(const std::string& description);
/// A well-known or registered symbol with a fixed key, e.g. "@@iterator".
JsValue js_symbol_for_key(const std::string& key, const std::string& description);
/// The symbol whose property key is `key`, if `key` is a symbol key.
bool js_symbol_from_key(const std::string& key, JsValue& out);
/// Whether `key` is a symbol's key, without making the symbol: the key
/// filters of `Object.keys` and `for…in` ask it of every key, and a JsValue
/// costs a string block.
bool js_is_symbol_key(const std::string& key);

// ---------------------------------------------------------------------------
// Structured clone packets
// ---------------------------------------------------------------------------
//
// A worker owns a different JS agent, so a JsValue cannot cross its thread:
// its cell and function handles belong to the sender's agent. This neutral
// packet holds no JsValues and can safely sit in either event queue. It also
// gives same-agent message delivery the web-platform copy semantics instead of
// accidentally sharing an object graph.
//
// The currently supported clone set is what `structuredClone` clones (Phase
// 252): ECMAScript primitives (except symbols), ordinary objects, arrays, the
// keyed collections, `RegExp`, `Date`, the eight error kinds, `DOMException`,
// `ArrayBuffer` and the views over one. Repeated references and cycles are
// represented by node indexes; a buffer node records fixed/resizable metadata
// and whether the buffer is shared, and views point at the one buffer node
// with their fixed/length-tracking geometry intact, so a message keeps the
// graph's shape. Host/exotic objects, functions, symbols, and transferables
// are deliberately rejected by the writer rather than being JSON-coerced.
struct JsStructuredClone {
    enum class Kind : uint8_t {
        Undefined,
        Null,
        Boolean,
        Number,
        String,
        Object,
        Array,
        Map,
        Set,
        RegExp,
        Date,
        Error,
        DOMException,
        ArrayBuffer,
        TypedArray,
        DataView,
        MessagePort,
        /// A `WebAssembly.Module` (js-api §5.1, `[Serializable]`): the code
        /// is not copied into the packet — `ref` indexes `modules`, and the
        /// receiving realm gets its own object over the same compiled module.
        WasmModule,
    };

    struct Node {
        Kind kind{Kind::Undefined};
        bool boolean{false};
        double number{0.0};            // Number, Date (the time value)
        std::string string;            // String; RegExp source; ArrayBuffer
                                       // bytes; DOMException name
        std::string string2;           // RegExp flags; DOMException message
        std::size_t max_byte_length{0}; // ArrayBuffer
        int aux{0};                    // Error kind (JsErrorKind, or 7 for
                                       // AggregateError); TypedArray element
                                       // type
        std::size_t ref{0};            // TypedArray/DataView: the buffer node
        std::size_t aux2{0};           // Array length; TypedArray/DataView byte offset
        std::size_t aux3{0};           // TypedArray/DataView byte length
        bool resizable{false};         // ArrayBuffer
        bool shared{false};            // ArrayBuffer: a SharedArrayBuffer
        bool length_tracking{false};   // TypedArray/DataView
        std::vector<std::pair<std::string, std::size_t>> properties;  // Object, Error
        std::vector<std::pair<std::size_t, std::size_t>> entries;     // Map
        std::vector<std::size_t> values;                              // Set
    };

    std::vector<Node> nodes;
    std::size_t root{0};
    /// The MessagePorts this packet moves (HTML §2.7.5): each `Kind::MessagePort`
    /// node's `ref` indexes here. The states ride the packet itself, so a
    /// port crosses agents on the same ownership handoff as the bytes — no
    /// process-wide registry, and a second read of the same packet finds the
    /// slot spent and fails, which is what fires `messageerror`.
    std::vector<std::shared_ptr<JsExotic>> transferred_ports;
    /// The compiled WebAssembly modules this packet carries (Phase 1658),
    /// shared rather than copied: a `Kind::WasmModule` node's `ref` indexes
    /// here. The module is realm-independent code, so two realms in one
    /// process can run it, which is what posting one to a worker means.
    std::vector<std::shared_ptr<const wasm::Module>> modules;
};

/// A port is an EventTarget with one peer. Its queue uses the same neutral
/// packet form as worker messages, so the recipient observes an independent
/// structured clone rather than the sender's object identity. The struct
/// lives here because the clone reader materializes it: a transferred port's
/// state rides in `JsStructuredClone::transferred_ports` and is re-homed to
/// the receiving realm when the packet is read.
struct MessagePortState : JsExotic {
    uint64_t realm_id{0};
    std::weak_ptr<MessagePortState> peer;
    JsValue object;
    std::deque<std::shared_ptr<JsStructuredClone>> pending;
    bool started{false};
    bool closed{false};
    bool delivery_queued{false};
    /// The agent that owns this endpoint — its event loop, and a poster that
    /// wakes that loop. Set at construction and again when a transfer re-homes
    /// the state, always from the owning thread. A delivery scheduled from
    /// another agent posts a neutral pump here; the rooted message task is
    /// only ever posted from the owning thread itself, so a JsValue root
    /// never crosses agents.
    EventLoop* agent_loop{nullptr};
    std::function<bool(std::function<void()>)> post_to_agent;
    /// Guards `pending` and the flags a peer on another agent reads or
    /// writes: the queue crosses threads the moment a port does.
    mutable std::mutex pending_mutex;

    void trace(Heap& heap) override;
};

/// Writes `value` into a thread-neutral structured-clone packet. Returns false
/// for an unsupported value and fills `error`; a getter invoked while reading
/// an enumerable own property may still throw its ordinary script exception.
bool js_write_structured_clone(const JsValue& value, JsStructuredClone& out, std::string& error);

/// The same packet, sent with a transfer list (HTML §2.7.5): every entry is
/// a live `ArrayBuffer` or a live `MessagePort`, each listed once, `error`
/// carrying the DataCloneError reason in Node v22.22.3's own words. `source_port`
/// is the port postMessage was called on, if any: it may not list itself
/// ("Transfer list contains source port"). The list is validated before the
/// value is read — in scan order, so an invalid entry ahead of the source
/// answers first — and the sources detach, and the transferred ports go inert,
/// only once the packet is whole: a failed write leaves them whole, as
/// Node v22.22.3 answers a failed `postMessage`.
bool js_write_structured_clone(const JsValue& value, const std::vector<JsValue>& transfer,
                               JsStructuredClone& out, std::string& error,
                               const JsValue* source_port = nullptr);

/// Materializes a packet in the current agent/realm. Returns false when the
/// packet is malformed — a bad node index, a MessagePort node whose slot in
/// `transferred_ports` is absent or already spent — leaving `out` undefined;
/// the caller fires `messageerror` where HTML queues one instead of `message`.
/// A spent slot is what makes a second read of one packet fail.
bool js_read_structured_clone(JsStructuredClone& clone, JsValue& out);

/// The port delivery queue of `queue_message_port_delivery` (defined with the
/// MessagePort bindings): schedules one message event per task at the port's
/// realm, or nothing when the realm is gone. Suites reach it to inject a
/// packet the writer cannot produce.
void queue_message_port_delivery(const std::shared_ptr<MessagePortState>& state);

// ---------------------------------------------------------------------------
// Intrinsics
// ---------------------------------------------------------------------------

/// A realm: one complete set of built-in prototypes and constructors.
///
/// Every interpreter owns a realm, so a page that patches Array.prototype does
/// not change it for the next page, and a worker thread never shares mutable
/// built-ins with the page that started it. Code with no interpreter at hand
/// (host bindings, unit tests) asks for the realm that is current on its
/// thread, or falls back to a process-wide default.
struct JsIntrinsics {
    JsObject* object_proto{nullptr};
    JsObject* function_proto{nullptr};
    /// §20.2.3.2 / §27.3.3.2: an async or a generator function is not an
    /// ordinary one — it has a prototype of its own between it and
    /// %Function.prototype%, carrying the kind's `@@toStringTag` and its
    /// `constructor`. Both exist for the same reason: `typeof` is "function"
    /// either way, and only the prototype chain can tell the three kinds
    /// apart.
    JsObject* async_function_proto{nullptr};
    JsObject* generator_function_proto{nullptr};
    JsObject* async_generator_function_proto{nullptr};
    JsObject* array_proto{nullptr};
    JsObject* string_proto{nullptr};
    JsObject* number_proto{nullptr};
    JsObject* boolean_proto{nullptr};
    JsObject* symbol_proto{nullptr};
    /// §32.6.4: `Object(1n)`'s prototype, and what a BigInt wrapper's
    /// `@@toStringTag` and `valueOf` hang off.
    JsObject* bigint_proto{nullptr};
    JsObject* iterator_proto{nullptr};
    JsObject* async_iterator_proto{nullptr};
    /// One prototype for each kind of iterator object, between the iterator
    /// and %IteratorPrototype%. `next` is a property of these, so a script can
    /// replace it and every iterator of that kind takes the replacement; an
    /// iterator object has nothing of its own but its state.
    JsObject* array_iterator_proto{nullptr};
    JsObject* map_iterator_proto{nullptr};
    JsObject* set_iterator_proto{nullptr};
    JsObject* string_iterator_proto{nullptr};
    JsObject* regexp_string_iterator_proto{nullptr};
    JsObject* url_search_params_iterator_proto{nullptr};
    JsObject* form_data_iterator_proto{nullptr};
    JsObject* regexp_proto{nullptr};
    JsObject* date_proto{nullptr};
    JsObject* map_proto{nullptr};
    JsObject* set_proto{nullptr};
    JsObject* weakmap_proto{nullptr};
    JsObject* weakset_proto{nullptr};
    JsObject* weakref_proto{nullptr};
    JsObject* finalization_registry_proto{nullptr};
    JsObject* promise_proto{nullptr};
    /// `TextDecoder.prototype` and `TextEncoder.prototype` (TextCodec.cpp).
    JsObject* text_decoder_proto{nullptr};
    JsObject* text_encoder_proto{nullptr};
    JsObject* error_protos[7]{};          // indexed by JsErrorKind

    /// `Intl.NumberFormat.prototype`, `Intl.ListFormat.prototype` and
    /// `Intl.PluralRules.prototype`
    /// (BuiltinsIntl.cpp). Not filled by this class's constructor: Intl
    /// installs per interpreter, beside the global it hangs off, so the
    /// install records them here for GetPrototypeFromConstructor's fallback.
    JsObject* intl_numberformat_proto{nullptr};
    JsObject* intl_listformat_proto{nullptr};
    JsObject* intl_pluralrules_proto{nullptr};
    JsObject* intl_collator_proto{nullptr};
    JsObject* intl_displaynames_proto{nullptr};
    /// Intl objects that native closures reach by raw pointer and nothing in
    /// the script heap points to (the Segmenter prototypes). Traced with the
    /// realm, so the collector keeps them for as long as it exists.
    std::vector<JsValue> intl_roots;

    /// §13.2.8 GetTemplateObject: the tagged template's object, one per call
    /// site for as long as the realm exists. The key is the site's source
    /// text and its offset in it, so one script's loop shares its object and
    /// a re-parse of the same text is a new location (what
    /// cache-eval-inner-function grades). The entry keeps the text alive, so
    /// no later parse can land on a dead site's key; the values are rooted
    /// with the realm below.
    struct TemplateCacheEntry {
        JsValue object;
        std::shared_ptr<const std::string> keep;
    };
    std::map<std::pair<const void*, uint32_t>, TemplateCacheEntry> template_cache;

    /// `AggregateError.prototype`, made the first time one is needed: the
    /// error types above are made in the constructor of this class, and this
    /// one belongs to BuiltinsObject.cpp, which installs the built-in library.
    /// It is a root for as long as the realm exists, and its `[[Prototype]]`
    /// is `Error.prototype`, like the seven.
    JsObject* aggregate_error_proto{nullptr};
    /// Made on first use (BuiltinsObject.cpp), and rooted from then on.
    JsObject* aggregate_error_prototype();

    /// `Array.prototype[Symbol.iterator]` and `String.prototype[Symbol.iterator]`
    /// as install() left them. Not where a script's replacement goes: these
    /// are what js_iterates_as_builtin() compares the current method with.
    JsValue array_iterator_method;
    JsValue string_iterator_method;
    /// The `next` those kinds' prototypes had when install() wrote it. A
    /// replacement is script, and a loop that reads the elements directly
    /// would never call it, so the direct read is only allowed while these
    /// are still there.
    JsValue array_iterator_next;
    JsValue string_iterator_next;

    /// `Function.prototype[Symbol.hasInstance]` as install() left it. Every
    /// function inherits it, and it is what `instanceof` runs for the ones
    /// that do not define one of their own; the operator compares identity so
    /// that the common case does not have to call through script.
    JsValue function_has_instance_method;

    /// Name/value pairs the interpreter defines in its global scope.
    std::vector<std::pair<std::string, JsValue>> globals;

    /// The DOM side of the realm (a dom::Realm), made the first time a DOM
    /// object is needed; see DomBindings.hpp. Null until then.
    void* dom_realm{nullptr};

    /// Annex B.2.5's legacy `RegExp` statics — `RegExp.input`/`$_`,
    /// `lastMatch`/`$&`, `lastParen`/`$+`, `leftContext`/``$` ``,
    /// `rightContext`/`$'` and `$1`–`$9`.
    ///
    /// The standard keeps them in internal slots of the `%RegExp%` constructor
    /// (B.2.5.1's `[[RegExpInput]]` and the rest), one per realm: that is what
    /// makes `desc.get.call(otherRegExp)` a TypeError, and why a second realm
    /// starts with the empty strings again. Here they live beside the realm
    /// rather than on a `Program`, because a match updates them whether or not
    /// the expression that made it has a cell a collector reaches.
    ///
    /// `legacy_match` is the whole `Exec` result's `[[RegExpMatcher]]` data:
    /// the subject the last successful match ran on, the index it ended at,
    /// and every capture's span. §22.2.7.2's `UpdateLegacyStaticProperties`
    /// is the writer (BuiltinsRegExp.cpp) and B.2.5.2 the readers.
    struct LegacyRegExpStatics {
        /// `[[RegExpInput]]`: the subject of the last match that *succeeded*.
        /// A failed attempt leaves it alone, as Node v22.22.3 does.
        JsString input;

        bool matched{false};
        /// The subject of the last successful match, and its `[[Match]]` ends.
        /// Kept apart from `input` because B.2.5.2.5/2.6 slice the subject of
        /// the match itself, and the two are the same string unless a script
        /// has written `input` by hand since.
        JsString subject;
        size_t match_start{0};
        size_t match_end{0};
        /// `[start, end)` per group, group 0 first; a negative start is a group
        /// that did not participate, which reads back as `""`.
        std::vector<std::pair<long, long>> captures;
    };
    /// Shared with every `Program` this realm's `%RegExp%` compiles, so that a
    /// pattern that outlives its realm (a worker's cell read after teardown)
    /// finds the state gone rather than dangling.
    std::shared_ptr<LegacyRegExpStatics> legacy{std::make_shared<LegacyRegExpStatics>()};

    /// Allocates the prototype objects. The library itself is added by install().
    JsIntrinsics();
    ~JsIntrinsics();
    JsIntrinsics(const JsIntrinsics&) = delete;
    JsIntrinsics& operator=(const JsIntrinsics&) = delete;

    void add_global(const std::string& name, JsValue value);
    const JsValue* find_global(const std::string& name) const;

    /// Installs the built-in library. Safe to call more than once.
    void install();

    /// The realm objects created on this thread belong to right now.
    static JsIntrinsics& get();
    /// The realm selected for this thread, or nullptr when none is: the same
    /// answer `get()` gives without making (and installing) the default realm,
    /// which a call has to be able to ask before there is one.
    static JsIntrinsics* current();
    /// Selects the realm for this thread; nullptr selects the default realm.
    static void set_current(JsIntrinsics* realm);

private:
    std::atomic<bool> m_ready{false};
    bool m_installing{false};
    std::recursive_mutex m_install_mutex;
    std::vector<JsValue> m_roots;         // keeps the prototype cells alive across collections
};

// ---------------------------------------------------------------------------
// Helpers for defining built-ins
// ---------------------------------------------------------------------------

/// A native function carrying `name` and `length` like a script function does.
JsValue js_make_native(const char* name, int length, JsValue::NativeFn fn);
/// The same, but the function refuses `new` -- a method or an accessor, not a
/// constructor. A MethodDefinition in the standard is an ordinary function with
/// no [[Construct]], so every built-in method is made here and not with
/// js_make_native: `isConstructor(Object.keys)` is false and `new
/// Object.keys()` is a TypeError.
JsValue js_make_method(const char* name, int length, JsValue::NativeFn fn);
/// The same for a function value that is already made (Math's methods are
/// built by a helper that keeps their `length`): refuse `new` from now on.
void js_mark_as_method(JsValue& function);
/// Defines a non-enumerable method, as built-in methods are.
void js_define_method(JsObject* object, const char* name, int length, JsValue::NativeFn fn);
void js_define_method(JsValue& object, const char* name, int length, JsValue::NativeFn fn);
/// Defines a non-enumerable data property.
void js_define_hidden(JsObject* object, const std::string& name, JsValue value);
/// Defines a non-enumerable accessor.
void js_define_getter(JsObject* object, const char* name, JsValue::NativeFn getter);
/// An object value wrapping an existing heap cell.
JsValue js_object_value(JsObject* object);
/// Argument `index`, or undefined when the call supplied fewer.
inline const JsValue& js_arg(const std::vector<JsValue>& args, size_t index) {
    static const JsValue undefined_value;
    return index < args.size() ? args[index] : undefined_value;
}

// ---------------------------------------------------------------------------
// Proxy (ECMA-262 §26.2): a proxy object answers for the internal methods of
// the target it was given, through the handler's traps. The state lives here
// because the dispatch helpers below are what every internal-method site
// calls; the JsExotic subclass that carries it and the algorithms themselves
// live in BuiltinsProxy.cpp.
//
// The one shared_ptr is owned by the proxy cell's exotic, which the collector
// traces, so the target and the handler stay alive for exactly as long as any
// proxy value is.
// ---------------------------------------------------------------------------
struct ProxyData {
    JsValue target;
    JsValue handler;
    bool revoked{false};
    /// The cell the exotic that holds this state hangs on: the way the
    /// callable proxy's entry point — which carries nothing the collector
    /// would miss — gets back to the proxy value it answers for.
    JsObject* owner_cell{nullptr};
};

/// `new Proxy(target, handler)` and the one `Proxy.revocable` shares. Each
/// returns a fresh value (a plain object's cell, or a function value over a
/// callable target) whose cell carries the ProxyExotic. A callable target
/// makes a callable proxy: `typeof` says "function" and a call runs the apply
/// trap through the value's own entry point, the way a bound function answers
/// for its target's.
JsValue js_make_proxy(const JsValue& target, const JsValue& handler);

/// True when `value` is a proxy of either kind. The cell is made with the
/// proxy, so the answer never depends on whether a property was touched.
bool js_value_is_proxy(const JsValue& value);

/// The state behind `value`, or null. This is the one way the internal-method
/// sites reach a proxy's data.
const std::shared_ptr<ProxyData>& js_proxy_data_of(const JsValue& value);

/// The same, for a cell in hand (the chain walks that ask an exotic hook
/// mid-walk have the cell, not the value).
const std::shared_ptr<ProxyData>& js_cell_proxy_data(JsObject* cell);
bool js_cell_is_proxy(JsObject* cell);
/// The proxy value a proxy cell is the object of (the function, for a
/// callable proxy's cell).
JsValue js_proxy_value_of_cell(JsObject* cell);

/// Array.isArray's proxy rule: the answer is the target's, and a target that
/// is itself a proxy is asked again (BuiltinsProxy.cpp).
bool js_is_proxy_target_array(const std::shared_ptr<ProxyData>& state);

/// §7.2.2 IsArray for a script value: a proxy unwraps to its target (revoked
/// at any level throws), and only a genuine array answers true.
bool js_is_array_argument(const JsValue& value);

/// [[Get]] (§13.3.5) with the receiver the read carries: the proxy for a
/// direct read, the reading object when the proxy is up a chain. The cell
/// forms are what the chain walks call; the value form is Reflect.get's.
JsValue js_proxy_get_with_receiver(const JsValue& proxy, const std::string& key,
                                   const JsValue& receiver);
JsValue js_proxy_get_through_cell(JsObject* cell, const std::string& key, const JsValue& receiver);

/// [[Set]] (§13.3.8), the same two ways in. False is the trap's refusal (the
/// strict-refusal sentences word it); an invariant against the target throws
/// from inside.
bool js_proxy_set(const JsValue& proxy, const std::string& key, const JsValue& value,
                  const JsValue& receiver);
bool js_proxy_set_through_cell(JsObject* cell, const std::string& key, const JsValue& value,
                               const JsValue& receiver);

/// [[HasProperty]] (§13.4.9) and [[Delete]] (§13.3.6).
bool js_proxy_has(const JsValue& proxy, const std::string& key);
bool js_proxy_delete(const JsValue& proxy, const std::string& key);

/// [[Construct]] for a callable proxy: the construct trap, or the target's
/// construction when there is none. `js_construct` dispatches here before its
/// ordinary instance bookkeeping, because a construct trap answers for the
/// whole construction and nothing may be made or read ahead of it.
JsValue js_proxy_construct(const JsValue& proxy, const std::vector<JsValue>& args,
                           const JsValue* new_target);

/// [[GetPrototypeOf]] (§13.3.11) as an object, or null for the language's
/// null. The one JsValue::prototype_object() consults before it reads the
/// cell's link, so Object.getPrototypeOf, Reflect.getPrototypeOf and the
/// instanceof walk all ask the trap.
JsObject* js_proxy_prototype_object(const JsValue& proxy);

/// [[SetPrototypeOf]] (§13.3.13). False is the trap's refusal (the caller
/// words it); an invariant against a non-extensible target throws from inside.
bool js_proxy_set_prototype(const JsValue& proxy, JsObject* proto);

/// [[IsExtensible]] (§13.3.14). An invariant against the target throws from
/// inside.
bool js_proxy_is_extensible(const JsValue& proxy);

/// [[PreventExtensions]] (§13.3.15). False is the trap's refusal; the
/// target's bit is set when it succeeds.
bool js_proxy_prevent_extensions(const JsValue& proxy);

/// [[OwnPropertyKeys]] (§13.3.10), in the order the trap (or the target)
/// gives, as the engine spells the keys (a symbol key arrives as its `@@sym:`
/// key). The trap's key values are converted; the target's own list is asked
/// directly.
std::vector<std::string> js_proxy_own_keys(const JsValue& proxy);

/// [[GetOwnProperty]] (§13.3.12): the descriptor object, or undefined.
JsValue js_proxy_get_own_property_descriptor(const JsValue& proxy, const std::string& key);

/// [[DefineOwnProperty]] (§13.3.7) from the descriptor object the definition
/// paths carry. `should_throw` is the Object.defineProperty (throw) against
/// the Reflect.defineProperty (report) split; an invariant throws either way.
bool js_proxy_define_descriptor(JsValue proxy, const std::string& key,
                                const JsValue& descriptor, bool should_throw);

/// Whether the trap named by `trap_name` ("get", "set", …) is a function the
/// handler answers with. The strict-refusal sentences tell a trap's refusal
/// from the target's own, and this is the question that distinguishes them.
bool js_proxy_has_working_trap(const JsValue& proxy, const char* trap_name);

/// The sentence for a refused strict write or delete: `'set' on proxy: trap
/// returned falsish for property 'x'` — the wording a trap's refusal gets,
/// where a refusal the target made on its own keeps the ordinary sentence.
std::string js_proxy_trap_refusal_text(const JsValue& proxy, const char* trap_name,
                                       const std::string& shown_key);

/// The target-asking accounts the trap algorithms use (defined in
/// BuiltinsObject.cpp): the file-local descriptor answer and key list, under
/// external names because the anonymous namespace keeps the originals in, and
/// the definition path the forward hands a descriptor whole to.
JsValue js_target_descriptor(const JsValue& object, const std::string& key);
std::vector<std::string> js_own_keys_for_forward(const JsValue& object, bool enumerable_only);

/// Ordinary [[Set]] with a receiver (BuiltinsObject.cpp): the receiver-aware
/// steps the Proxy set forward asks of its target.
bool js_ordinary_set_with_receiver(const JsValue& target, const std::string& key,
                                   const JsValue& value, const JsValue& receiver);
bool define_from_descriptor(JsValue object, const std::string& key, const JsValue& descriptor,
                            bool should_throw);

} // namespace litebird
