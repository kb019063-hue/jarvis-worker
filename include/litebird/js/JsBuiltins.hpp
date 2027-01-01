#pragma once

// Installers for the built-in library. Each one populates the prototypes of a
// realm and registers its global bindings; they run once per realm.

#include "litebird/js/JsOps.hpp"

namespace litebird {

void install_object_builtins(JsIntrinsics& realm);      // Object, Function.prototype, Boolean, Symbol, Reflect, globals
/// CreateDataProperty on an object: define an own data property with all
/// three attributes true, without invoking a setter. Ordinary rejection is
/// false; abrupt completions from an exotic definition still propagate.
bool js_create_data_property(JsValue object, const std::string& key, const JsValue& value);
/// CreateDataPropertyOrThrow on an object: the same define with Throw on —
/// an ordinary refusal (a proxy trap that answers falsish among them) throws
/// the refusal's own sentence instead of returning false.
void js_create_data_property_or_throw(JsValue object, const std::string& key, const JsValue& value);
/// The array-index storage path shared with Array methods. `array` must be
/// an array; ordinary refusals return false rather than throwing.
bool js_create_array_data_property(JsValue array, size_t index, const JsValue& value);
/// `object.[[OwnPropertyKeys]]()`: every own key — the string keys in
/// [[OwnPropertyKeys]] order (indices ascending, then creation order) and
/// after them the symbol keys in creation order, each as the internal text
/// `js_symbol_from_key` reads back. A cross-origin Window or Location
/// answers with what it exposes and nothing else (HTML §7.2.3.5). The list
/// is a snapshot: a caller that reads the keys one at a time asks for each
/// descriptor when it reaches it.
std::vector<std::string> js_own_property_keys(const JsValue& object);
/// `object.[[GetOwnProperty]](key)` reduced to the one attribute a walk over
/// the keys needs: false when `object` has no own property under `key`, and
/// otherwise whether that property is enumerable. `key` is a key of
/// `js_own_property_keys`.
bool js_own_property_is_enumerable(const JsValue& object, const std::string& key);
void install_error_builtins(JsIntrinsics& realm);       // Error and its subclasses
void install_array_builtins(JsIntrinsics& realm);       // Array, Array.prototype, array iterators
void install_iterator_builtins(JsIntrinsics& realm);    // Iterator, Iterator.from, %IteratorPrototype% helpers
void install_string_builtins(JsIntrinsics& realm);      // String, String.prototype
void install_number_builtins(JsIntrinsics& realm);      // Number, Math, parseInt and friends
void install_bigint_builtins(JsIntrinsics& realm);      // BigInt, BigInt.prototype, asIntN/asUintN
void install_collection_builtins(JsIntrinsics& realm);  // Map, Set, WeakMap, WeakSet

/// What a `Map` or a `Set` holds, in insertion order, for a structured clone:
/// `entries` is true for a Map. False, with `out` empty, for anything else —
/// a WeakMap is not cloneable and a clone has no business reading one.
bool collection_entries(const JsValue& value, bool& entries,
                        std::vector<std::pair<JsValue, JsValue>>& out);
/// A new `Map` or `Set` in the current realm holding what a clone read. The
/// values are the clone's own, not shared with the source.
JsValue make_collection_copy(bool entries, const std::vector<std::pair<JsValue, JsValue>>& items);
/// Add one entry to a copy `make_collection_copy` made: what a clone needs to
/// build a collection in place, so an identity already handed out stays the
/// object the entries end up in.
void add_collection_copy_entry(const JsValue& collection, const JsValue& key, const JsValue& value);
/// A `Map` is true and a `Set` false, for an object that is one of the two.
bool is_keyed_collection(const JsValue& value, bool& entries);
void install_regexp_builtins(JsIntrinsics& realm);      // RegExp
void install_date_builtins(JsIntrinsics& realm);        // Date
void install_json_builtins(JsIntrinsics& realm);        // JSON
void install_promise_builtins(JsIntrinsics& realm);     // Promise
void install_proxy_builtins(JsIntrinsics& realm);       // Proxy

/// Milliseconds since the Unix epoch on the clock scripts see: wall-clock time
/// plus whatever the current event loop has skipped (EventLoop::clock_skew).
double js_current_time_ms();

/// Creates an iterator object of the kind `proto` stands for, whose state is
/// `step`: it fills `value` and returns true, or returns false when the
/// sequence is exhausted. `roots` keeps the JavaScript values needed by the
/// step alive. The step receives that store instead of capturing copies the
/// collector cannot see. The object's own properties are none: `next` is on
/// `proto`, where a script can replace it, and `proto` must have had
/// js_install_iterator_prototype() called on it.
JsValue js_make_iterator(
    std::function<bool(const std::vector<JsValue>& roots, JsValue& value)> step,
    std::vector<JsValue> roots = {}, JsObject* proto = nullptr);

/// Gives an iterator prototype its `next` — the one function every iterator of
/// that kind uses, which reads the state from `this` — and, when `tag` is not
/// null, a `Symbol.toStringTag` naming the kind, so that
/// `Object.prototype.toString.call(it)` is `[object Array Iterator]`.
void js_install_iterator_prototype(JsObject* proto, const char* tag);

/// A date and time as `Date.parse` reads it: milliseconds since the epoch,
/// NaN for text that is not a date.
double js_parse_date_string(const std::string& text);

// --- RegExp entry points used by String.prototype methods -----------------
// The subject is passed as the string value's own text, so that a pattern
// applied again and again to one long string (an exec() loop) does not copy
// or convert the string on every call.
//
// Each well-known symbol's key carries a byte after the `@@` that no script's
// string carries, as `kIteratorKey` does since Phase 1726: a symbol's property
// key must not be a string a script can spell, or a script's own
// `{'@@species': 1}` is read as the symbol's slot and hidden from every
// enumeration. The registry maps a key back to its symbol, and the two key
// filters ask the registry rather than the spelling.
inline constexpr const char* kSymbolMatchKey    = "@@\x01match";
inline constexpr const char* kSymbolMatchAllKey = "@@\x01matchAll";
inline constexpr const char* kSymbolReplaceKey  = "@@\x01replace";
inline constexpr const char* kSymbolSearchKey   = "@@\x01search";
inline constexpr const char* kSymbolSplitKey              = "@@\x01split";
inline constexpr const char* kSymbolSpeciesKey            = "@@\x01species";
inline constexpr const char* kSymbolIsConcatSpreadableKey = "@@\x01isConcatSpreadable";

/// `SpeciesConstructor(O, defaultConstructor)` — ECMA-262 §7.3.21: the
/// constructor an object names through `Symbol.species`, or the default when
/// it names none. What `Array.prototype.map` and `RegExp.prototype[@@split]`
/// both need, so that a subclass of either makes instances of itself.
JsValue species_constructor(const JsValue& obj, const JsValue& default_ctor);

bool js_is_regexp(const JsValue& value);
/// The pattern and flags a clone rebuilds a RegExp from: the compiled source
/// as the engine holds it, and the canonical `dgimsuvy` order. False for
/// anything that is not a RegExp.
bool js_regexp_source_and_flags(const JsValue& value, std::string& source, std::string& flags);
/// Validates a RegExp pattern and flags at parse time (no JS heap allocation).
/// Validates a RegExp pattern and flags at parse time (no JS heap allocation).
/// Returns true if valid; otherwise writes the SyntaxError reason into `error_out`.
bool js_regexp_validate(const std::string& pattern, const std::string& flags, std::string& error_out);
JsValue js_regexp_create(const std::string& pattern, const std::string& flags);
/// String.prototype.replace / replaceAll with a regular expression.
JsValue js_regexp_replace(const JsValue& regex, const JsString& subject, const JsValue& replacement);
/// String.prototype.match.
JsValue js_regexp_match(const JsValue& regex, const JsString& subject);
/// String.prototype.matchAll: an iterator of match arrays.
JsValue js_regexp_match_all(const JsValue& regex, const JsString& subject);
/// String.prototype.search: index of the first match in UTF-16 units, or -1.
double js_regexp_search(const JsValue& regex, const JsString& subject);
/// String.prototype.split with a regular expression separator.
JsValue js_regexp_split(const JsValue& regex, const JsString& subject, double limit);

/// A `WebAssembly.Module` for the structured clone algorithm: `true` with
/// `out` set to a fresh object in the current realm over the same compiled
/// module, or `false` when the value is not one. The JavaScript API marks
/// `Module` `[Serializable]`, so a clone of it is a module and not a refusal:
/// the code is not copied, and both objects run it (Phase 1658). `Instance`,
/// `Memory`, `Table` and `Global` are not serializable and stay refused.
bool js_wasm_module_clone(const JsValue& value, JsValue& out);
/// The compiled module behind a `WebAssembly.Module` object, or null for
/// anything else: what the structured-clone packet writes down instead of
/// copying the code (Phase 1658).
std::shared_ptr<const wasm::Module> js_wasm_module_of(const JsValue& value);
/// A `WebAssembly.Module` object in the current realm over `module`, over
/// code it shares rather than copies.
JsValue js_wasm_module_object(const std::shared_ptr<const wasm::Module>& module);

/// Expands `$&`, `$1`, `$<name>`, "$`", `$'` and `$$` in a replacement template.
/// `captures[0]` is the whole match; an unmatched group is marked absent.
struct JsReplaceCapture {
    bool matched{false};
    std::u16string text;
};
std::u16string js_expand_replacement(const std::u16string& replacement, const Utf16View& subject,
                                     size_t position, const std::vector<JsReplaceCapture>& captures,
                                     const std::vector<std::pair<std::string, size_t>>& named_groups);

} // namespace litebird
