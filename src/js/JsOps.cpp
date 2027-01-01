#include "litebird/js/DomBindings.hpp"
#include "litebird/js/BigInt.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/JsBuiltins.hpp"
#include "litebird/js/TypedArray.hpp"
#include "litebird/js/EventLoop.hpp"
#include "litebird/js/Generator.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/JsLexer.hpp"
#include "litebird/js/Worker.hpp"
#include "litebird/js/Promise.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <iostream>
#include <limits>
#include <atomic>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

namespace litebird {

// A symbol's property key is a string, and until Phase 1726 it was the
// string a script spells when it writes the well-known name: `"@@iterator"`
// found `Symbol.iterator`'s slot, so `'@@iterator' in []` was true and
// `[]['@@iterator']` was a function where Node answers false and undefined.
// A well-known symbol's key now carries a byte after the `@@` that no script
// string carries in practice (`@@\x01iterator`), so the two can never name
// the same property. The registry still maps the key back to the symbol
// (`js_symbol_from_key`), which is what `Object.getOwnPropertySymbols` and
// the messages read.
const char* const kIteratorKey = "@@\x01iterator";
const char* const kAsyncIteratorKey = "@@\x01asyncIterator";

/// SpeciesConstructor(O, defaultConstructor) — ECMA-262 §7.3.21. Shared by
/// every built-in that makes an instance of the receiver's kind: an array's
/// `map` and a RegExp's `[Symbol.split]` ask the same three questions, in the
/// same order, and the standard says so by naming this one operation.
JsValue species_constructor(const JsValue& obj, const JsValue& default_ctor) {
    JsValue c = obj.get_property("constructor");
    if (c.is_undefined()) return default_ctor;
    if (!c.is_object_like()) {
        js_throw_type_error("constructor property is not an object");
    }
    JsValue s = c.get_property(kSymbolSpeciesKey);
    if (s.is_nullish()) return default_ctor;
    if (!js_is_constructor(s)) js_throw_type_error("Symbol.species is not a constructor");
    return s;
}

// ---------------------------------------------------------------------------
// Exceptions
// ---------------------------------------------------------------------------

namespace {

std::atomic<int> g_uncaught_errors{0};
/// The uncaught *exceptions* among them. An unhandled rejection is
/// reported (`js_report_unhandled_rejection`) and counted in the total
/// above — suite 522 reads that count — but the script that rejected
/// the promise ran to completion: it is a host report about a value,
/// not an abrupt completion of the script, so `--run-js`/`--run-script`
/// exit on this count alone (Phase 1535).
std::atomic<int> g_uncaught_exceptions{0};

// Diagnostics may contain script-controlled bytes. Like the shell and worker
// diagnostic boundaries, retain printable ASCII and replace every other byte;
// do not alter the value delivered to an error handler or promise reaction.
std::string terminal_diagnostic(std::string text) {
    for (char& byte : text) {
        const auto c = static_cast<unsigned char>(byte);
        if (c < 0x20 || c > 0x7e) byte = '?';
    }
    return text;
}

const char* error_kind_name(JsErrorKind kind) {
    switch (kind) {
        case JsErrorKind::Error: return "Error";
        case JsErrorKind::TypeError: return "TypeError";
        case JsErrorKind::RangeError: return "RangeError";
        case JsErrorKind::SyntaxError: return "SyntaxError";
        case JsErrorKind::ReferenceError: return "ReferenceError";
        case JsErrorKind::EvalError: return "EvalError";
        case JsErrorKind::URIError: return "URIError";
    }
    return "Error";
}

/// Reads a data property along the prototype chain without running getters.
bool raw_lookup(const JsValue& value, const std::string& name, JsValue& out) {
    int guard = 0;
    for (JsObject* obj = value.object_val; obj && guard < kMaxPrototypeChain; obj = obj->prototype, ++guard) {
        auto it = obj->properties.find(name);
        if (it != obj->properties.end()) {
            if (it->flags & PropertyMap::Accessor) return false;
            out = it->second;
            return true;
        }
    }
    return false;
}

std::string primitive_text(const JsValue& value) {
    switch (value.type) {
        case JsType::Undefined: return "undefined";
        case JsType::Null: return "null";
        case JsType::Boolean: return value.bool_val ? "true" : "false";
        case JsType::Number: return js_number_to_string(value.number_val);
        case JsType::String: return value.string_val.str();
        case JsType::BigInt: return bigint_to_string(*value.big_int_value());
        default: return "";
    }
}

} // namespace

std::string js_describe_thrown(const JsValue& value) {
    if (!value.is_object_like()) {
        // A symbol keeps its description, as `String(symbol)` does:
        // `Symbol(sym)`, and `Symbol()` for one with none (Phase 899,
        // finding 899). The inert "Symbol()" hid what was thrown.
        if (value.type == JsType::Symbol) return value.to_string();
        return primitive_text(value);
    }
    if (value.type == JsType::Object && value.object_val) {
        JsValue name;
        JsValue message;
        bool has_name = raw_lookup(value, "name", name);
        bool has_message = raw_lookup(value, "message", message);
        if (has_name || has_message) {
            std::string n = has_name && !name.is_object_like() ? primitive_text(name) : "Error";
            std::string m = has_message && !message.is_object_like() ? primitive_text(message) : "";
            if (n.empty()) return m;
            if (m.empty()) return n;
            return n + ": " + m;
        }
        if (value.object_val->is_array) return "[object Array]";
        return "[object Object]";
    }
    if (value.is_function()) return "[object Function]";
    return "[object Object]";
}

std::string js_describe_uncaught(const JsValue& value) {
    if (!value.is_object_like() || value.type == JsType::Symbol) return js_describe_thrown(value);

    JsValue rooted = value;
    struct Root {
        JsValue& value;
        explicit Root(JsValue& v) : value(v) {
            Heap::default_heap().add_root_provider(this, [this](std::vector<JsValue*>& roots) {
                roots.push_back(&value);
            });
        }
        ~Root() { Heap::default_heap().remove_root_provider(this); }
    } root(rooted);

    try {
        return js_to_string(rooted);
    } catch (...) {
        return js_describe_thrown(rooted);
    }
}

namespace {

/// What a native walk holds while it can run script beside it (finding 897).
/// The addresses are taken when the collector asks, so a vector that grew
/// since the registration is rooted as it stands then; nothing reallocates it
/// during a collection. An iterator, its `next` and the entries read so far
/// live only in the walk's own locals, and a collection at a statement inside
/// `next()` frees them: the walk then walks on over freed values, ends with
/// no list, and a transfer over it leaves its ArrayBuffer whole — the defect
/// row 34 was filed for. `js_describe_uncaught`'s Root is this for one
/// value; this is the same for a walk's few values and its lists.
struct WalkRoots {
    WalkRoots(std::initializer_list<const JsValue*> values,
              std::initializer_list<std::vector<JsValue>*> lists = {})
        : m_values(values), m_lists(lists) {
        Heap::default_heap().add_root_provider(this, [this](std::vector<JsValue*>& roots) {
            for (const JsValue* value : m_values) {
                if (value) roots.push_back(const_cast<JsValue*>(value));
            }
            for (std::vector<JsValue>* list : m_lists) {
                if (!list) continue;
                for (JsValue& value : *list) roots.push_back(&value);
            }
        });
    }
    ~WalkRoots() { Heap::default_heap().remove_root_provider(this); }
    WalkRoots(const WalkRoots&) = delete;
    WalkRoots& operator=(const WalkRoots&) = delete;

private:
    std::vector<const JsValue*> m_values;
    std::vector<std::vector<JsValue>*> m_lists;
};

} // namespace

JsThrow::JsThrow(JsValue thrown)
    : value(std::move(thrown)), realm(&JsIntrinsics::get()), m_description(js_describe_thrown(value)) {}

JsValue js_make_bare_error(JsErrorKind kind, JsIntrinsics* realm) {
    JsObject* cell = Heap::default_heap().allocate_object();
    // The prototype is a realm's intrinsic: the one the constructor asked
    // for (JsValue::default_proto_realm) when it makes an error as a value,
    // the current realm when the engine itself throws one. A realm that is
    // gone cannot answer — its intrinsics were freed with its interpreter and
    // the pointer to them outlived it (a remembered caller, the realm an
    // error was raised in, a half-built derived object's `[[Construct]]`) —
    // so the current one does, which is what a null asks for. (Phase 1535
    // mended the same read from the current-realm side in `get()`; the two
    // arrived in one lot and were resolved into this one guard.)
    if (realm && !js_intrinsics_alive(realm)) realm = nullptr;
    JsIntrinsics* intrinsics = realm ? realm : &JsIntrinsics::get();
    cell->prototype = intrinsics->error_protos[static_cast<int>(kind)];
    cell->klass = ObjectClass::Error;
    return JsValue::make_object(cell);
}

JsValue js_make_error(JsErrorKind kind, const std::string& message, JsIntrinsics* realm) {
    JsValue error = js_make_bare_error(kind, realm);
    error.define_property("message", JsValue::make_string(message), PropertyMap::Hidden);
    // No own `stack`. `ObjectClass::Error` is the [[ErrorData]] slot, and the
    // accessor `Error.prototype.stack` (install_error_stack_accessor) reports
    // the text from that slot whenever something reads it. An own `stack`
    // here would shadow the accessor: `hasOwnProperty("stack")` would be true
    // and `Object.keys` would list it, and neither is how an error behaves.
    return error;
}

std::string js_error_stack_text(const JsValue& error) {
    // V8's shape: "<toString()>\n    at <anonymous>". Read through the
    // properties, so an error whose `name` or `message` was replaced reports
    // the replaced ones, as an engine that formats lazily does.
    JsValue name_value = error.get_property("name");
    JsValue message_value = error.get_property("message");
    std::string name = name_value.is_undefined() ? "Error" : js_to_string(name_value);
    std::string message = message_value.is_undefined() ? std::string() : js_to_string(message_value);
    if (name.empty()) return message;
    if (message.empty()) return name + "\n    at <anonymous>";
    return name + ": " + message + "\n    at <anonymous>";
}

void js_throw(JsValue value) {
    throw JsThrow(std::move(value));
}

void js_throw_error(JsErrorKind kind, const std::string& message) {
    throw JsThrow(js_make_error(kind, message));
}

void js_throw_error_in_realm(JsErrorKind kind, const std::string& message, JsIntrinsics* realm) {
    throw JsThrow(js_make_error(kind, message, realm));
}

void js_throw_type_error(const std::string& message) {
    js_throw_error(JsErrorKind::TypeError, message);
}

void js_throw_type_error(const std::string& message, JsObject* prototype) {
    JsValue error = js_make_error(JsErrorKind::TypeError, message);
    if (prototype) error.property_cell()->prototype = prototype;
    js_throw(std::move(error));
}

void js_throw_range_error(const std::string& message) {
    js_throw_error(JsErrorKind::RangeError, message);
}

JsValue js_value_from_exception(const std::exception& ex) {
    if (auto thrown = dynamic_cast<const JsThrow*>(&ex)) return thrown->value;
    if (dynamic_cast<const JsSyntaxError*>(&ex)) return js_make_error(JsErrorKind::SyntaxError, ex.what());
    std::string text = ex.what();
    // Engine-internal errors arrive as "RangeError: ..." style strings.
    static const std::pair<const char*, JsErrorKind> prefixes[] = {
        {"RangeError: ", JsErrorKind::RangeError},
        {"TypeError: ", JsErrorKind::TypeError},
        {"SyntaxError: ", JsErrorKind::SyntaxError},
        {"ReferenceError: ", JsErrorKind::ReferenceError},
    };
    for (const auto& [prefix, kind] : prefixes) {
        size_t n = std::strlen(prefix);
        if (text.compare(0, n, prefix) == 0) return js_make_error(kind, text.substr(n));
    }
    return js_make_error(JsErrorKind::Error, text);
}

bool (*js_uncaught_handler)(const JsValue& value) = nullptr;

namespace {
// The realm whose code raised the error being reported, for the handler that
// picks the global to report it to. `JsThrow` knows it; anything else is
// reported to whatever realm is current, as it was before.
JsIntrinsics* t_thrown_realm = nullptr;
JsIntrinsics*& reported_realm_slot() { return t_thrown_realm; }
}  // namespace

JsIntrinsics* js_reported_error_realm() { return t_thrown_realm; }

namespace {
// Every realm the engine still holds. A slot per realm, and the answer is
// asked on every call — `CallRealmScope` will not make a realm that is gone
// current — so reading is a scan of plain atomics and takes no lock. Past the
// slots (a page with more frames than any measurement has seen) a set behind a
// mutex holds the rest, and readers consult it only when it has ever been used.
constexpr std::size_t kLiveIntrinsicsSlots = 64;
std::atomic<const JsIntrinsics*> g_live_slots[kLiveIntrinsicsSlots];
std::atomic<bool> g_live_slots_overflowed{false};
std::mutex g_live_overflow_mutex;
std::unordered_set<const JsIntrinsics*> g_live_overflow;

void note_intrinsics_alive(const JsIntrinsics* intrinsics) {
    for (auto& slot : g_live_slots) {
        const JsIntrinsics* empty = nullptr;
        if (slot.compare_exchange_strong(empty, intrinsics)) return;
    }
    std::lock_guard<std::mutex> lock(g_live_overflow_mutex);
    g_live_overflow.insert(intrinsics);
    g_live_slots_overflowed.store(true, std::memory_order_release);
}

void note_intrinsics_gone(const JsIntrinsics* intrinsics) {
    for (auto& slot : g_live_slots) {
        const JsIntrinsics* expected = intrinsics;
        slot.compare_exchange_strong(expected, nullptr);
    }
    if (!g_live_slots_overflowed.load(std::memory_order_acquire)) return;
    std::lock_guard<std::mutex> lock(g_live_overflow_mutex);
    g_live_overflow.erase(intrinsics);
}
}  // namespace

bool js_intrinsics_alive(const JsIntrinsics* intrinsics) {
    if (!intrinsics) return false;
    for (auto& slot : g_live_slots) {
        if (slot.load(std::memory_order_acquire) == intrinsics) return true;
    }
    if (!g_live_slots_overflowed.load(std::memory_order_acquire)) return false;
    std::lock_guard<std::mutex> lock(g_live_overflow_mutex);
    return g_live_overflow.count(intrinsics) != 0;
}

void js_report_uncaught(const JsValue& value) {
    js_report_uncaught(value, nullptr);
}

void js_report_uncaught(const JsValue& value, JsIntrinsics* realm) {
    JsIntrinsics* outer = reported_realm_slot();
    reported_realm_slot() = realm;
    struct Restore { JsIntrinsics* p; ~Restore() { reported_realm_slot() = p; } } restore{outer};
    if (js_uncaught_handler && js_uncaught_handler(value)) return;
    g_uncaught_errors.fetch_add(1);
    g_uncaught_exceptions.fetch_add(1);
    std::cerr << "Uncaught " << terminal_diagnostic(js_output_text(js_describe_uncaught(value))) << std::endl;
}

void js_report_uncaught(const std::exception& ex) {
    if (auto thrown = dynamic_cast<const JsThrow*>(&ex)) {
        js_report_uncaught(thrown->value, thrown->realm);
        return;
    }
    if (dynamic_cast<const JsSyntaxError*>(&ex)) {
        if (js_uncaught_handler && js_uncaught_handler(js_make_error(JsErrorKind::SyntaxError, ex.what()))) return;
        g_uncaught_errors.fetch_add(1);
        g_uncaught_exceptions.fetch_add(1);
        std::cerr << "Uncaught SyntaxError: " << terminal_diagnostic(ex.what()) << std::endl;
        return;
    }
    g_uncaught_errors.fetch_add(1);
    g_uncaught_exceptions.fetch_add(1);
    std::cerr << "Uncaught " << terminal_diagnostic(ex.what()) << std::endl;
}

void js_report_unhandled_rejection(const JsValue& reason) {
    // Counted in the total (suite 522 reads it) but not in the exception
    // count: the script completed; this is a report, not a failure of it.
    g_uncaught_errors.fetch_add(1);
    std::cerr << "Uncaught (in promise) " << terminal_diagnostic(js_output_text(js_describe_uncaught(reason))) << std::endl;
}

JsScriptScope::JsScriptScope() : m_loop(EventLoop::default_loop()) {
    // Counted per agent, not per thread: a suspended function's thread
    // continues the JavaScript stack of whichever thread resumed it.
    m_loop.enter_script();
}

JsScriptScope::~JsScriptScope() {
    if (m_loop.leave_script() != 0) return;
    // The JavaScript stack is empty: microtask checkpoint. Not while an
    // exception is unwinding through here, which only happens when the engine
    // is discarding a frame.
    if (std::uncaught_exceptions() > 0) return;
    m_loop.run_microtasks();
}

int js_uncaught_error_count() {
    return g_uncaught_errors.load();
}

int js_uncaught_exception_count() {
    return g_uncaught_exceptions.load();
}

bool js_is_internal_unwind(const std::exception& ex) {
    return dynamic_cast<const GeneratorAbortException*>(&ex) != nullptr ||
           dynamic_cast<const GeneratorReturnException*>(&ex) != nullptr;
}

JsValue js_call_guarded(const JsValue& fn, const JsValue& this_val, const std::vector<JsValue>& args) {
    JsValue result;
    js_run_guarded([&] { result = fn.call_with_this(this_val, args); });
    return result;
}

// ---------------------------------------------------------------------------
// Number <-> string
// ---------------------------------------------------------------------------

std::string js_number_to_string(double value) {
    if (std::isnan(value)) return "NaN";
    if (value == 0.0) return "0";
    if (std::isinf(value)) return value < 0 ? "-Infinity" : "Infinity";

    // Integers are by far the common case.
    if (value == std::floor(value) && std::fabs(value) < 9007199254740992.0) {
        char buffer[32];
        auto res = std::to_chars(buffer, buffer + sizeof(buffer), static_cast<long long>(value));
        return std::string(buffer, res.ptr);
    }

    // Shortest digits that round-trip, as "d.ddddde±xx".
    char buffer[64];
    auto res = std::to_chars(buffer, buffer + sizeof(buffer), std::fabs(value), std::chars_format::scientific);
    std::string sci(buffer, res.ptr);
    size_t e_pos = sci.find('e');
    std::string digits;
    for (size_t i = 0; i < e_pos; ++i) {
        if (sci[i] != '.') digits += sci[i];
    }
    int exponent = std::atoi(sci.c_str() + e_pos + 1);
    const int k = static_cast<int>(digits.size());
    const int n = exponent + 1;         // position of the decimal point

    std::string out;
    if (value < 0) out += '-';
    if (k <= n && n <= 21) {
        out += digits;
        out.append(static_cast<size_t>(n - k), '0');
    } else if (0 < n && n <= 21) {
        out.append(digits, 0, static_cast<size_t>(n));
        out += '.';
        out.append(digits, static_cast<size_t>(n), std::string::npos);
    } else if (-6 < n && n <= 0) {
        out += "0.";
        out.append(static_cast<size_t>(-n), '0');
        out += digits;
    } else {
        out += digits[0];
        if (k > 1) {
            out += '.';
            out.append(digits, 1, std::string::npos);
        }
        out += 'e';
        out += (n - 1 < 0) ? '-' : '+';
        out += std::to_string(std::abs(n - 1));
    }
    return out;
}

std::string js_number_to_string_radix(double value, int radix) {
    if (radix == 10) return js_number_to_string(value);
    if (std::isnan(value)) return "NaN";
    if (std::isinf(value)) return value < 0 ? "-Infinity" : "Infinity";
    if (value == 0.0) return "0";

    static const char* digit_chars = "0123456789abcdefghijklmnopqrstuvwxyz";
    bool negative = value < 0;
    double magnitude = std::fabs(value);
    double integer_part = std::floor(magnitude);
    double fraction = magnitude - integer_part;

    std::string integer_digits;
    if (integer_part == 0.0) {
        integer_digits = "0";
    } else {
        while (integer_part >= 1.0) {
            double digit = std::fmod(integer_part, radix);
            integer_digits += digit_chars[static_cast<int>(digit)];
            integer_part = std::floor(integer_part / radix);
        }
        std::reverse(integer_digits.begin(), integer_digits.end());
    }

    std::string out = negative ? "-" : "";
    out += integer_digits;
    if (fraction > 0.0) {
        out += '.';
        // Emit digits until the remaining fraction is below what a double can
        // distinguish at this magnitude.
        double delta = std::max(0.5 * (std::nextafter(magnitude, std::numeric_limits<double>::infinity()) - magnitude),
                                std::numeric_limits<double>::denorm_min());
        int emitted = 0;
        do {
            fraction *= radix;
            delta *= radix;
            int digit = static_cast<int>(fraction);
            out += digit_chars[digit];
            fraction -= digit;
            if (fraction > 0.5 || (fraction == 0.5 && (digit & 1))) {
                if (fraction + delta > 1.0) {
                    // Round up, propagating the carry.
                    size_t i = out.size();
                    while (true) {
                        --i;
                        if (out[i] == '.') continue;
                        const char* pos = std::strchr(digit_chars, out[i]);
                        int d = static_cast<int>(pos - digit_chars) + 1;
                        if (d < radix) { out[i] = digit_chars[d]; break; }
                        out[i] = '0';
                        if (i == 0 || out[i - 1] == '-') { out.insert(i, 1, '1'); break; }
                    }
                    break;
                }
            }
        } while (fraction >= delta && ++emitted < 1100);
        // Trailing zeros after a carry are not significant.
        while (out.back() == '0') out.pop_back();
        if (out.back() == '.') out.pop_back();
    }
    return out;
}

namespace {

/// §12.2 `WhiteSpace`: TAB, VT, FF, SP, NBSP, ZWNBSP, and every code point in
/// Unicode's `Zs` category. `Zs` is U+0020, U+00A0, U+1680, U+2000–U+200A,
/// U+202F, U+205F and U+3000, and `WhiteSpace` adds U+0009–U+000D, U+FEFF.
///
/// This is the fourth copy of that table in the engine, and the only one that
/// had gone stale: `JsLexer.cpp`'s `is_unicode_whitespace` and
/// `BuiltinsString.cpp`'s `is_space_unit` decode by code point and always had
/// U+1680 and U+205F, and `BuiltinsNumber.cpp`'s literal reader spells the
/// three "remaining" sequences out with a comment. This copy decodes UTF-8 by
/// byte prefix, and the two code points that share no prefix with anything in
/// U+2000's block — OGHAM SPACE MARK (E1 9A 80) and MEDIUM MATHEMATICAL SPACE
/// (E2 81 9F) — were left out, so `Number("\u1680")` was NaN and
/// `Number("12\u205F")` with it. `StringToNumber` is what `Number(x)`, `+x`,
/// the relational operators and `==` all go through, so the damage was not
/// confined to one builtin.
bool is_js_space(std::string_view s, size_t i, size_t& width) {
    unsigned char c = static_cast<unsigned char>(s[i]);
    if (c == ' ' || (c >= 0x09 && c <= 0x0D)) { width = 1; return true; }
    if (c == 0xC2 && i + 1 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0xA0) { width = 2; return true; }
    if (c == 0xEF && i + 2 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0xBB &&
        static_cast<unsigned char>(s[i + 2]) == 0xBF) { width = 3; return true; }
    if (c == 0xE2 && i + 2 < s.size()) {
        const unsigned char b1 = static_cast<unsigned char>(s[i + 1]);
        const unsigned char b2 = static_cast<unsigned char>(s[i + 2]);
        // U+2000–U+200A (E2 80 80–8A), U+2028/U+2029 (E2 80 A8/A9), U+202F (E2 80 AF).
        if (b1 == 0x80 && ((b2 >= 0x80 && b2 <= 0x8A) || b2 == 0xA8 || b2 == 0xA9 || b2 == 0xAF)) {
            width = 3; return true;
        }
        // U+205F MEDIUM MATHEMATICAL SPACE (E2 81 9F).
        if (b1 == 0x81 && b2 == 0x9F) { width = 3; return true; }
    }
    // U+1680 OGHAM SPACE MARK (E1 9A 80).
    if (c == 0xE1 && i + 2 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0x9A &&
        static_cast<unsigned char>(s[i + 2]) == 0x80) { width = 3; return true; }
    // U+3000 IDEOGRAPHIC SPACE (E3 80 80).
    if (c == 0xE3 && i + 2 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0x80 &&
        static_cast<unsigned char>(s[i + 2]) == 0x80) { width = 3; return true; }
    return false;
}

} // namespace

double js_string_to_number(std::string_view text) {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    size_t begin = 0;
    size_t end = text.size();
    size_t width = 0;
    while (begin < end && is_js_space(text, begin, width)) begin += width;
    while (end > begin) {
        // Step back over one trailing space (ASCII or a multi-byte one).
        size_t back = end - 1;
        while (back > begin && (static_cast<unsigned char>(text[back]) & 0xC0) == 0x80) --back;
        if (is_js_space(text, back, width) && back + width == end) end = back;
        else break;
    }
    if (begin == end) return 0.0;
    const std::string s(text.substr(begin, end - begin));

    if (s.size() > 2 && s[0] == '0') {
        int radix = 0;
        if (s[1] == 'x' || s[1] == 'X') radix = 16;
        else if (s[1] == 'o' || s[1] == 'O') radix = 8;
        else if (s[1] == 'b' || s[1] == 'B') radix = 2;
        if (radix) {
            double value = 0.0;
            for (size_t i = 2; i < s.size(); ++i) {
                char c = s[i];
                int d = (c >= '0' && c <= '9') ? c - '0'
                      : (c >= 'a' && c <= 'f') ? c - 'a' + 10
                      : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : 99;
                if (d >= radix) return nan;
                value = value * radix + d;
            }
            return value;
        }
    }

    size_t i = 0;
    bool negative = false;
    if (s[i] == '+' || s[i] == '-') { negative = s[i] == '-'; ++i; }
    if (s.compare(i, std::string::npos, "Infinity") == 0) {
        return negative ? -std::numeric_limits<double>::infinity() : std::numeric_limits<double>::infinity();
    }
    // Validate against StrDecimalLiteral before handing it to strtod, which
    // accepts things JavaScript does not ("nan", "0x1p3", "inf").
    size_t j = i;
    size_t int_digits = 0, frac_digits = 0;
    while (j < s.size() && s[j] >= '0' && s[j] <= '9') { ++j; ++int_digits; }
    if (j < s.size() && s[j] == '.') {
        ++j;
        while (j < s.size() && s[j] >= '0' && s[j] <= '9') { ++j; ++frac_digits; }
    }
    if (int_digits + frac_digits == 0) return nan;
    if (j < s.size() && (s[j] == 'e' || s[j] == 'E')) {
        ++j;
        if (j < s.size() && (s[j] == '+' || s[j] == '-')) ++j;
        size_t exp_digits = 0;
        while (j < s.size() && s[j] >= '0' && s[j] <= '9') { ++j; ++exp_digits; }
        if (exp_digits == 0) return nan;
    }
    if (j != s.size()) return nan;
    return std::strtod(s.c_str(), nullptr);
}

// ---------------------------------------------------------------------------
// Conversions
// ---------------------------------------------------------------------------

const JsValue* js_wrapped_primitive(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val) return nullptr;
    switch (value.object_val->klass) {
        case ObjectClass::String:
        case ObjectClass::Number:
        case ObjectClass::Boolean:
        case ObjectClass::Symbol:
        case ObjectClass::BigInt:
            return static_cast<const JsValue*>(value.object_val->internal.get());
        default:
            return nullptr;
    }
}

JsValue js_to_object(const JsValue& value, JsIntrinsics* realm_arg) {
    if (value.is_nullish()) js_throw_type_error("Cannot convert undefined or null to object");
    if (value.is_object_like()) return value;

    JsIntrinsics& realm = realm_arg ? *realm_arg : JsIntrinsics::get();
    JsObject* cell = Heap::default_heap().allocate_object();
    switch (value.type) {
        case JsType::String:
            cell->prototype = realm.string_proto;
            cell->klass = ObjectClass::String;
            // `length` is an own property of a String object, fixed at creation.
            {
                auto& length = cell->properties.entry("length");
                length.second = JsValue::make_number(static_cast<double>(value.string_val.length()));
                length.flags = 0;
            }
            break;
        case JsType::Number:
            cell->prototype = realm.number_proto;
            cell->klass = ObjectClass::Number;
            break;
        case JsType::Boolean:
            cell->prototype = realm.boolean_proto;
            cell->klass = ObjectClass::Boolean;
            break;
        case JsType::BigInt:
            cell->prototype = realm.bigint_proto;
            cell->klass = ObjectClass::BigInt;
            break;
        default:
            cell->prototype = realm.symbol_proto;
            cell->klass = ObjectClass::Symbol;
            break;
    }
    cell->internal = std::make_shared<JsValue>(value);
    return JsValue::make_object(cell);
}

static JsValue to_primitive(const JsValue& value, JsPrimitiveHint hint, JsObject* error_prototype) {
    if (!value.is_object_like()) return value;

    // An object can take over its own conversion with Symbol.toPrimitive.
    JsValue exotic = value.get_property("@@\x01toPrimitive");
    // GetMethod permits ordinary fallback only when the hook is nullish.
    if (!exotic.is_nullish() && !exotic.is_function()) {
        js_throw_type_error("Symbol.toPrimitive is not callable", error_prototype);
    }
    if (exotic.is_function()) {
        const char* hint_name = hint == JsPrimitiveHint::String ? "string"
                              : hint == JsPrimitiveHint::Number ? "number" : "default";
        JsValue result = exotic.call_with_this(value, {JsValue::make_string(hint_name)});
        if (result.is_object_like()) js_throw_type_error("Cannot convert object to primitive value", error_prototype);
        return result;
    }

    bool string_first = hint == JsPrimitiveHint::String;
    const char* order[2] = {string_first ? "toString" : "valueOf", string_first ? "valueOf" : "toString"};
    for (const char* name : order) {
        JsValue method = value.get_property(name);
        if (!method.is_function()) continue;
        JsValue result = method.call_with_this(value, {});
        if (!result.is_object_like()) return result;
    }
    js_throw_type_error("Cannot convert object to primitive value", error_prototype);
}

JsValue js_to_primitive(const JsValue& value, JsPrimitiveHint hint) {
    return to_primitive(value, hint, nullptr);
}

double js_to_number(const JsValue& value) {
    return js_to_number(value, nullptr);
}

double js_to_number(const JsValue& value, JsObject* error_prototype) {
    switch (value.type) {
        case JsType::Undefined: return std::numeric_limits<double>::quiet_NaN();
        case JsType::Null: return 0.0;
        case JsType::Boolean: return value.bool_val ? 1.0 : 0.0;
        case JsType::Number: return value.number_val;
        case JsType::String: return js_string_to_number(value.string_val.view());
        case JsType::Symbol: js_throw_type_error("Cannot convert a Symbol value to a number", error_prototype);
        case JsType::BigInt:
            // Number(bigint) is not this function's caller — it narrows the
            // exact digits itself; arithmetic and the unary `+` refuse.
            js_throw_type_error("Cannot convert a BigInt value to a number", error_prototype);
        default: return js_to_number(to_primitive(value, JsPrimitiveHint::Number, error_prototype), error_prototype);
    }
}

double js_to_integer(double value) {
    if (std::isnan(value)) return 0.0;
    if (std::isinf(value)) return value;
    return std::trunc(value);
}

uint32_t js_to_uint32(double value) {
    if (!std::isfinite(value)) return 0;
    double truncated = std::trunc(value);
    double modulo = std::fmod(truncated, 4294967296.0);
    if (modulo < 0) modulo += 4294967296.0;
    return static_cast<uint32_t>(modulo);
}

int32_t js_to_int32(double value) {
    return static_cast<int32_t>(js_to_uint32(value));
}

std::string js_to_string(const JsValue& value) {
    switch (value.type) {
        case JsType::Undefined: return "undefined";
        case JsType::Null: return "null";
        case JsType::Boolean: return value.bool_val ? "true" : "false";
        case JsType::Number: return js_number_to_string(value.number_val);
        case JsType::String: return value.string_val.str();
        case JsType::BigInt: return bigint_to_string(*value.big_int_value());
        case JsType::Symbol: js_throw_type_error("Cannot convert a Symbol value to a string");
        default: return js_to_string(js_to_primitive(value, JsPrimitiveHint::String));
    }
}

std::string js_output_text(std::string text) {
    if (JsString::find_lone_half(text) == std::string::npos) return text;
    // Rare. `text` may be several values written side by side, so a high half
    // from one can stand next to a low half from the next; a string value
    // joins those into the character they spell before the rest is replaced.
    return JsString(text).to_well_formed().str();
}

JsString js_to_js_string(const JsValue& value) {
    if (value.type == JsType::String) return value.string_val;
    if (value.is_object_like()) {
        JsValue primitive = js_to_primitive(value, JsPrimitiveHint::String);
        if (primitive.type == JsType::String) return primitive.string_val;
        return JsString(js_to_string(primitive));
    }
    return JsString(js_to_string(value));
}

std::string js_to_property_key(const JsValue& value) {
    switch (value.type) {
        case JsType::String: return value.string_val.str();
        case JsType::Symbol: return value.string_val.str();     // the symbol's unique key
        case JsType::Number: {
            double n = value.number_val;
            if (n >= 0 && n < 4294967295.0 && n == std::floor(n)) {
                char buffer[16];
                auto res = std::to_chars(buffer, buffer + sizeof(buffer), static_cast<uint64_t>(n));
                return std::string(buffer, res.ptr);
            }
            return js_number_to_string(n);
        }
        default: {
            JsValue prim = js_to_primitive(value, JsPrimitiveHint::String);
            if (prim.type == JsType::Symbol) return prim.string_val.str();
            return js_to_string(prim);
        }
    }
}

const char* js_typeof(const JsValue& value) {
    // TypeofMasquerade: the [[IsHTMLDDA]] object is callable yet answers
    // "undefined" (HTML Standard, `document.all`).
    if (value.is_html_dda()) return "undefined";
    switch (value.type) {
        case JsType::Undefined: return "undefined";
        case JsType::Null: return "object";
        case JsType::Boolean: return "boolean";
        case JsType::Number: return "number";
        case JsType::String: return "string";
        case JsType::Symbol: return "symbol";
        case JsType::BigInt: return "bigint";
        case JsType::Function:
        case JsType::NativeFunction: return "function";
        case JsType::Object: return "object";
    }
    return "undefined";
}

JsValue js_typeof_value(const JsValue& value) {
    // `typeof x === "string"` runs in every hot loop of real script. The
    // answers are made once; handing one out copies a handle, not text.
    struct Answers {
        JsValue undefined_{JsValue::make_string("undefined")};
        JsValue object_{JsValue::make_string("object")};
        JsValue boolean_{JsValue::make_string("boolean")};
        JsValue number_{JsValue::make_string("number")};
        JsValue string_{JsValue::make_string("string")};
        JsValue symbol_{JsValue::make_string("symbol")};
        JsValue bigint_{JsValue::make_string("bigint")};
        JsValue function_{JsValue::make_string("function")};
    };
    // Never destroyed: a value can ask for its type during static destruction.
    static const Answers* const answers = new Answers;
    if (value.is_html_dda()) return answers->undefined_;   // TypeofMasquerade
    switch (value.type) {
        case JsType::Undefined: return answers->undefined_;
        case JsType::Boolean: return answers->boolean_;
        case JsType::Number: return answers->number_;
        case JsType::String: return answers->string_;
        case JsType::Symbol: return answers->symbol_;
        case JsType::BigInt: return answers->bigint_;
        case JsType::Function:
        case JsType::NativeFunction: return answers->function_;
        case JsType::Null:
        case JsType::Object: return answers->object_;
    }
    return answers->undefined_;
}

// ---------------------------------------------------------------------------
// Operators
// ---------------------------------------------------------------------------

bool js_loose_equals(const JsValue& a, const JsValue& b) {
    // §7.2.15 step 3: beside an [[IsHTMLDDA]] object this comparison is
    // already decided -- equal only to null, undefined or another such
    // object, never converted (so `document.all == false` is false though
    // the object is falsy). Before the same-type fast path below, so two
    // realms' exotic objects still compare equal.
    if (a.is_html_dda() || b.is_html_dda()) {
        return (a.is_html_dda() && (b.is_html_dda() || b.is_nullish())) ||
               (b.is_html_dda() && a.is_nullish());
    }
    if (a.type == b.type || (a.is_function() && b.is_function())) return strict_equals(a, b);
    if (a.is_nullish() && b.is_nullish()) return true;
    if (a.is_nullish() || b.is_nullish()) return false;

    if (a.type == JsType::Number && b.type == JsType::String) return a.number_val == js_string_to_number(b.string_val.view());
    if (a.type == JsType::String && b.type == JsType::Number) return js_string_to_number(a.string_val.view()) == b.number_val;
    // A BigInt beside a String goes through StringToBigInt: a string that is
    // not a StrIntegerLiteral is equal to no BigInt (`'1e0' == 1n` is false).
    if (a.type == JsType::BigInt && b.type == JsType::String) {
        BigIntData parsed;
        return bigint_try_parse(b.string_val.view(), &parsed) && bigint_equal(*a.big_int_value(), parsed);
    }
    if (a.type == JsType::String && b.type == JsType::BigInt) {
        BigIntData parsed;
        return bigint_try_parse(a.string_val.view(), &parsed) && bigint_equal(*b.big_int_value(), parsed);
    }
    // Beside a Number the mathematics decide, never a rounded double:
    // 9007199254740993n == 9007199254740992 is false.
    if (a.type == JsType::BigInt && b.type == JsType::Number) {
        if (std::isnan(b.number_val)) return false;
        return bigint_compare_double(*a.big_int_value(), b.number_val) == 0;
    }
    if (a.type == JsType::Number && b.type == JsType::BigInt) {
        if (std::isnan(a.number_val)) return false;
        return bigint_compare_double(*b.big_int_value(), a.number_val) == 0;
    }
    if (a.type == JsType::Boolean) return js_loose_equals(JsValue::make_number(a.bool_val ? 1 : 0), b);
    if (b.type == JsType::Boolean) return js_loose_equals(a, JsValue::make_number(b.bool_val ? 1 : 0));

    const bool a_primitive = !a.is_object_like();
    const bool b_primitive = !b.is_object_like();
    if (a_primitive && !b_primitive) return js_loose_equals(a, js_to_primitive(b));
    if (!a_primitive && b_primitive) return js_loose_equals(js_to_primitive(a), b);
    return false;
}

bool js_same_value_zero(const JsValue& a, const JsValue& b) {
    if (a.type == JsType::Number && b.type == JsType::Number) {
        if (std::isnan(a.number_val) && std::isnan(b.number_val)) return true;
        return a.number_val == b.number_val;
    }
    return strict_equals(a, b);
}

bool js_same_value(const JsValue& a, const JsValue& b) {
    if (a.type == JsType::Number && b.type == JsType::Number) {
        if (std::isnan(a.number_val) && std::isnan(b.number_val)) return true;
        if (a.number_val == 0.0 && b.number_val == 0.0) return std::signbit(a.number_val) == std::signbit(b.number_val);
        return a.number_val == b.number_val;
    }
    return strict_equals(a, b);
}

int js_less_than(const JsValue& a, const JsValue& b) {
    if (a.type == JsType::Number && b.type == JsType::Number) {
        if (std::isnan(a.number_val) || std::isnan(b.number_val)) return -1;
        return a.number_val < b.number_val ? 1 : 0;
    }
    JsValue pa = js_to_primitive(a, JsPrimitiveHint::Number);
    JsValue pb = js_to_primitive(b, JsPrimitiveHint::Number);
    if (pa.type == JsType::String && pb.type == JsType::String) {
        // By UTF-16 code unit, which is not the order of the UTF-8 bytes.
        return JsString::compare(pa.string_val.view(), pb.string_val.view()) < 0 ? 1 : 0;
    }
    // Abstract Relational's BigInt clauses: beside a String the other side
    // parses through StringToBigInt — and a string that will not parse makes
    // the relation indeterminate (NaN-like), never a rounded number compare.
    if (pa.type == JsType::BigInt || pb.type == JsType::BigInt) {
        if (pa.type == JsType::String || pb.type == JsType::String) {
            const JsValue& s = pa.type == JsType::String ? pa : pb;
            const JsValue& big = pa.type == JsType::String ? pb : pa;
            BigIntData parsed;
            if (!bigint_try_parse(s.string_val.view(), &parsed)) return -1;
            int cmp = big.type == JsType::BigInt
                          ? bigint_compare(parsed, *big.big_int_value())
                          : -1;
            // s is a String, so `big` must be the BigInt: px < py asks the
            // parsed string against it, with px first.
            if (pa.type == JsType::String) return cmp < 0 ? 1 : 0;
            return cmp > 0 ? 1 : 0;
        }
        if (pa.type == JsType::BigInt && pb.type == JsType::BigInt) {
            return bigint_compare(*pa.big_int_value(), *pb.big_int_value()) < 0 ? 1 : 0;
        }
        // BigInt beside Number, Boolean, null or undefined: the other side
        // converts to a number (these primitives never throw), and the
        // comparison stays exact — 9007199254740993n > 9007199254740992.
        if (pa.type == JsType::BigInt) {
            double other = js_to_number(pb);
            if (std::isnan(other)) return -1;
            return bigint_compare_double(*pa.big_int_value(), other) < 0 ? 1 : 0;
        }
        double other = js_to_number(pa);
        if (std::isnan(other)) return -1;
        // pa is the number: pa < pb exactly when the BigInt is greater.
        return bigint_compare_double(*pb.big_int_value(), other) > 0 ? 1 : 0;
    }
    double na = js_to_number(pa);
    double nb = js_to_number(pb);
    if (std::isnan(na) || std::isnan(nb)) return -1;
    return na < nb ? 1 : 0;
}

JsValue js_add(const JsValue& a, const JsValue& b) {
    if (a.type == JsType::Number && b.type == JsType::Number) {
        return JsValue::make_number(a.number_val + b.number_val);
    }
    // JsString::concat is what keeps `s += x` in a loop linear: when `a` is
    // the newest text in its block, `b` is written after it and nothing of `a`
    // is copied.
    if (a.type == JsType::String && b.type == JsType::String) {
        return JsValue::make_string(JsString::concat(a.string_val, b.string_val));
    }
    // A string and a number, as in `'item' + i`: nothing here can run script,
    // so the general path's conversions (and the copies they make) are skipped.
    if (a.type == JsType::String && b.type == JsType::Number) {
        return JsValue::make_string(JsString::concat(a.string_val, std::string_view(js_number_to_string(b.number_val))));
    }
    if (a.type == JsType::Number && b.type == JsType::String) {
        return JsValue::make_string(JsString::concat(std::string_view(js_number_to_string(a.number_val)), b.string_val));
    }
    JsValue pa = js_to_primitive(a);
    JsValue pb = js_to_primitive(b);
    if (pa.type == JsType::String && pb.type == JsType::String) {
        return JsValue::make_string(JsString::concat(pa.string_val, pb.string_val));
    }
    if (pa.type == JsType::String) {
        return JsValue::make_string(JsString::concat(pa.string_val, std::string_view(js_to_string(pb))));
    }
    if (pb.type == JsType::String) {
        return JsValue::make_string(JsString::concat(std::string_view(js_to_string(pa)), pb.string_val));
    }
    // Strings first (as `'a' + 1n` shows), then BigInt: two of them add over
    // the mathematics, and one beside anything else is the standard's refusal
    // — never a silent Number conversion.
    bool a_big = pa.type == JsType::BigInt;
    bool b_big = pb.type == JsType::BigInt;
    if (a_big || b_big) {
        if (a_big && b_big) return bigint_add(*pa.big_int_value(), *pb.big_int_value());
        js_throw_type_error("Cannot mix BigInt and other types, use explicit conversions");
    }
    return JsValue::make_number(js_to_number(pa) + js_to_number(pb));
}

bool js_ordinary_has_instance(const JsValue& function, const JsValue& value) {
    if (!function.is_function()) return false;
    // A bound function has no `prototype`: the language asks what it was bound
    // from, and the walk goes on from the target's.
    const JsValue& target = function.bound_target();
    if (target.is_function()) return js_ordinary_has_instance(target, value);
    if (!value.is_object_like()) return false;
    {
        // A cross-origin WindowProxy or Location has no prototype (HTML
        // §7.2.3.1), so it can never be `instanceof` anything.
        std::vector<std::string> exposed;
        if (litebird::dom::cross_origin_own_keys(value, true, exposed)) return false;
    }
    JsValue proto = function.get_property("prototype");
    // A `prototype` that is there and is not an object is a TypeError, as the
    // language has it — and one that is not there at all is the same
    // TypeError, for a native as for a script function: `delete Boolean
    // .prototype` leaves `({} instanceof Boolean)` a throw in Node v22.22.3
    // (Phase 1379 measured the whole matrix), and the escape hatch that let
    // a native answer `false` instead existed only because three of the
    // host's constructors were installed without a `prototype` at all. They
    // have one now (Worker, IntersectionObserver, ResizeObserver, Phase
    // 1379; Headers, Response, Request since Phase 173; WebSocket since
    // Phase 756), so nothing needs the hatch: every function whose
    // `prototype` is not an object throws here, and the operators' own
    // earlier return for a primitive left-hand side is what keeps
    // `1 instanceof Math.max` at `false` on both engines.
    if (!proto.is_object_like()) {
        js_throw_type_error("Function has non-object prototype '" + js_describe_thrown(proto) +
                            "' in instanceof check");
    }
    // The cell of an object, or of a function (`C.prototype = someFunction`).
    // A function with no cell is in nobody's chain.
    const JsObject* target_cell = proto.property_cell();
    if (!target_cell) return false;
    // OrdinaryHasInstance walks [[GetPrototypeOf]] step by step (§7.3.21's
    // Repeat): a proxy anywhere in the chain answers from its getPrototypeOf
    // trap, an error the trap throws is the walk's result, and a revoked one
    // refuses with the ordinary revoked-proxy wording.
    int guard = 0;
    for (JsValue step = value; guard < kMaxPrototypeChain; ++guard) {
        // prototype_object is [[GetPrototypeOf]]: a proxy step answers from
        // its getPrototypeOf trap, and what its error throws propagates.
        JsObject* obj = step.prototype_object();
        if (!obj) return false;
        if (obj == target_cell) return true;
        step = JsValue::make_object(obj);
    }
    return false;
}

namespace {

/// Whether `function` still has, and only has, the `@@hasInstance` that
/// `Function.prototype` installs. That is every function in the language, so
/// the common `instanceof` never has to call through a property.
bool holds_installed_has_instance(const JsValue& function) {
    // Only a function inherits Function.prototype's; a plain object has no
    // method of its own, and `1 instanceof {}` is a TypeError.
    if (!function.is_function()) return false;
    const JsIntrinsics& realm = JsIntrinsics::get();
    if (!realm.function_has_instance_method.is_function()) return false;
    // Anything between the function and Function.prototype — a class's own
    // `static [Symbol.hasInstance]`, a subclass that inherits it — may answer
    // instead, so the ordinary case is only the function whose prototype is
    // Function.prototype itself.
    if (!realm.function_proto || function.prototype_object() != realm.function_proto) return false;
    const JsObject* cell = function.property_cell();
    if (cell) {
        if (cell->exotic || cell->has_legacy_getters) return false;
        if (cell->properties.find("@@\x01hasInstance") != cell->properties.end()) return false;
    }
    auto it = realm.function_proto->properties.find("@@\x01hasInstance");
    return it != realm.function_proto->properties.end() && !(it->flags & PropertyMap::Accessor) &&
           it->second.is_function() && it->second.identity() == realm.function_has_instance_method.identity();
}

} // namespace

bool js_instance_of(const JsValue& value, const JsValue& constructor) {
    // `instanceof` is GetMethod(rhs, @@hasInstance) and a call: an object may
    // answer for itself, and a class may define the answer for its instances.
    if (!constructor.is_object_like()) {
        js_throw_type_error("Right-hand side of 'instanceof' is not an object");
    }
    // A bound function is the whole operator delegated to what it was bound
    // from: `7 instanceof A.bind(null)` asks A's own `[Symbol.hasInstance]`,
    // where OrdinaryHasInstance would only have asked for A.prototype.
    if (constructor.is_function() && constructor.bound_target().is_function()) {
        return js_instance_of(value, constructor.bound_target());
    }
    if (holds_installed_has_instance(constructor)) return js_ordinary_has_instance(constructor, value);
    JsValue method = constructor.get_property("@@\x01hasInstance");
    if (method.is_nullish()) {
        // No method anywhere: an object that is not a function cannot be the
        // right-hand side of `instanceof`.
        if (!constructor.is_function()) {
            js_throw_type_error("Right-hand side of 'instanceof' is not callable");
        }
        return js_ordinary_has_instance(constructor, value);
    }
    if (!method.is_function()) {
        js_throw_type_error("Right-hand side of 'instanceof' is not callable");
    }
    return method.call_with_this(constructor, {value}).is_truthy();
}

// ---------------------------------------------------------------------------
// Calls
// ---------------------------------------------------------------------------

JsValue js_call(const JsValue& fn, const JsValue& this_val, const std::vector<JsValue>& args) {
    if (!fn.is_function()) js_throw_type_error(js_describe_thrown(fn) + " is not a function");
    return fn.call_with_this(this_val, args);
}

/// §13.2.8 GetTemplateObject. The engine built the strings array fresh on
/// every evaluation and left it open: `raw` took writes, the strings took
/// writes, and two evaluations of one call site handed the tag two objects
/// (test262 template-object.js, template-object-frozen-*, template-map and
/// the three cache-* files all read this one paragraph). The object is built
/// once per call site per realm: the strings array is an array (frozen), its
/// `raw` is {writable: false, enumerable: false, configurable: false} and
/// frozen as an array of its own, and the cache hands the same object back
/// for the same site for as long as the realm exists.
JsValue js_template_object_for(const void* site_text, uint32_t site_start,
                               const std::vector<JsValue>& cooked,
                               const std::vector<JsValue>& raw,
                               std::shared_ptr<const std::string> keep_text) {
    JsIntrinsics& realm = JsIntrinsics::get();
    const std::pair<const void*, uint32_t> key{site_text, site_start};
    if (auto it = realm.template_cache.find(key); it != realm.template_cache.end()) {
        return it->second.object;
    }
    JsValue strings = JsValue::make_array(cooked);
    JsValue raw_array = JsValue::make_array(raw);
    // The freeze each array gets is SetIntegrityLevel's: every index keeps
    // its enumerability and loses writable and configurable, and the cell
    // takes the integrity bits. The indexes go through the descriptor path —
    // define_array_index_descriptor — because a dense slot carries no
    // attribute bits (the map entry is where the bits live; the read prefers
    // the dense element, so the define marks the slot a hole). `raw` itself
    // is defined hidden before the strings are frozen, so its descriptor is
    // the one template-object.js reads back.
    auto freeze_array = [](JsValue& array) {
        const size_t count = array.object_val->array_elements.size();
        for (size_t i = 0; i < count; ++i) {
            JsValue descriptor = JsValue::make_object();
            descriptor.define_property("value", array.object_val->array_elements[i], PropertyMap::Default);
            descriptor.define_property("writable", JsValue::make_boolean(false), PropertyMap::Default);
            descriptor.define_property("enumerable", JsValue::make_boolean(true), PropertyMap::Default);
            descriptor.define_property("configurable", JsValue::make_boolean(false), PropertyMap::Default);
            (void)define_from_descriptor(array, std::to_string(i), descriptor, /*should_throw=*/false);
        }
        if (JsObject* cell = array.property_cell(true)) {
            cell->frozen = true;
            cell->sealed = true;
            cell->extensible = false;
        }
    };
    strings.define_property("raw", raw_array, PropertyMap::Hidden);
    freeze_array(raw_array);
    freeze_array(strings);
    realm.template_cache.emplace(key,
                                 JsIntrinsics::TemplateCacheEntry{strings, std::move(keep_text)});
    return strings;
}

bool js_is_constructor(const JsValue& value) {
    if (!value.is_function()) return false;
    // §10.2.3: a bound function is a constructor exactly when its target is
    // one, and it is the only function whose answer is another function's.
    // Asked here first, because the payload below answers for the bound
    // wrapper itself -- a native function -- and would say yes to a bound
    // arrow, which has no [[Construct]] at all. `bind` keeps the target for
    // `instanceof` (Extra::bound_target), so it is there to ask.
    if (value.has_bound_target()) {
        return js_is_constructor(value.bound_target());
    }
    const JsValue::FunctionData* fd = value.function_data();
    if (fd && (fd->node || fd->bytecode_fn)) return fd->is_constructor;
    // A built-in is taken to be a constructor unless it is marked otherwise.
    // The mark is on the payload, or on the cell once it has one: not a
    // property (a script could read a property, and every function would
    // inherit it) and not a comparison with this realm's Function.prototype
    // (the function may be another realm's).
    if (value.is_non_constructor()) return false;
    if (const JsObject* cell = value.property_cell()) return !cell->not_constructor;
    return true;
}

JsValue js_construct(const JsValue& ctor, const std::vector<JsValue>& args, const JsValue* new_target) {
    if (!ctor.is_function()) js_throw_type_error(js_describe_thrown(ctor) + " is not a constructor");
    const JsValue::FunctionData* fd = ctor.function_data();
    if (!js_is_constructor(ctor)) {
        js_throw_type_error((!fd || fd->name.empty() ? std::string("function") : fd->name) + " is not a constructor");
    }
    // A proxy answers for its own construction: the construct trap (or the
    // target's, when there is none) is the whole of [[Construct]], and none of
    // the instance bookkeeping below may run ahead of it — a prototype read
    // through the proxy would be a get trap the language never asks here.
    if (js_value_is_proxy(ctor)) return js_proxy_construct(ctor, args, new_target);
    if (new_target) {
        // It has to be something `new` could be used on as well.
        if (!js_is_constructor(*new_target)) {
            js_throw_type_error(js_describe_thrown(*new_target) + " is not a constructor");
        }
        if (new_target->identity() == ctor.identity()) new_target = nullptr;     // the ordinary case
    }
    if (fd && (fd->node || fd->bytecode_fn)) {
        // A script function is given the object: it has the `prototype` of
        // new.target, and inside the function new.target is that function.
        // §10.1.14: before that property answers, the object hangs under the
        // default intrinsic of the realm the newTarget — or, with none named,
        // the constructor — belongs to. The question is asked here, before
        // construct() rescopes the call, so it is the realms' own records
        // (function_realm) and not the realm of whoever invoked this.
        JsValue instance = JsValue::make_object();
        // §10.1.14: `prototype` is asked of new.target (through its traps when
        // it is a proxy) first; only a `prototype` that is not an object
        // brings the realm question — GetFunctionRealm of the newTarget, which
        // a revoked proxy answers with a TypeError after the get has run.
        JsValue proto = (new_target ? *new_target : ctor).get_property("prototype");
        if (!proto.is_object_like()) {
            JsIntrinsics* proto_realm = new_target ? new_target->function_realm() : nullptr;
            if (!proto_realm) proto_realm = ctor.function_realm();
            if (!proto_realm) proto_realm = JsValue::default_proto_realm();
            instance.object_val->prototype = proto_realm->object_proto;
        } else if (JsObject* target = proto.as_prototype()) {
            instance.object_val->prototype = target;
        }
        JsValue result = ctor.construct(args, &instance, new_target);
        return result.is_object_like() ? result : instance;
    }
    // A built-in constructor makes its own object; a native called through
    // `new` whose body answers a primitive gets the ordinary base (§10.2.3.4
    // step 12: the primitive a [[Construct]] call returns is not the answer,
    // the object is — `new clearTimeout()` is an object here as it is in
    // Node, not the `undefined` its body answers). The base takes
    // `prototype` when the function carries one, as the script path above
    // takes new.target's.
    if (!new_target) {
        // As the script path above: the object starts at §10.1.14's default
        // for this construct — the constructor's own realm, since no other
        // new.target was named — and takes `prototype` when it is an object.
        JsValue instance = JsValue::make_object();
        JsIntrinsics* proto_realm = ctor.function_realm();
        if (!proto_realm) proto_realm = JsValue::default_proto_realm();
        instance.object_val->prototype = proto_realm->object_proto;
        JsValue proto = ctor.get_property("prototype");
        if (proto.is_object_like()) {
            if (JsObject* target = proto.as_prototype()) instance.object_val->prototype = target;
        }
        JsValue result = ctor.construct(args, &instance);
        return result.is_object_like() ? result : instance;
    }
    // A bound function constructs its target with this new.target, and what
    // that makes or returns is the answer as it stands.
    if (ctor.forwards_construct()) return ctor.construct(args, nullptr, new_target);
    // Any other built-in, with another function as new.target. A host
    // constructor asks for the object it is to construct on, the way it does
    // under `super(...)`, and is given one that has new.target's prototype:
    // this is how `Reflect.construct(HTMLElement, [], Derived)` makes an
    // element. The others build their own (an array, an error), and that
    // gets the prototype afterwards: after the built-in has looked at its
    // arguments, which is the order the language has
    // (`Reflect.construct(Promise, [], NewTarget)` complains about the
    // executor before `NewTarget.prototype` is read).
    // Either way `NewTarget.prototype` is read once, and where it is not an
    // object the built-in's own prototype stays.
    JsValue asked_for;
    JsValue result = ctor.construct_for(args, *new_target, asked_for);
    if (!result.is_object_like()) return result;
    JsObject* target = nullptr;
    if (asked_for.is_object()) {
        if (result.identity() == asked_for.identity()) return result;
        target = asked_for.object_val->prototype;       // asked for and then not used: what was read then
    } else if (asked_for.is_undefined()) {
        JsValue proto = new_target->get_property("prototype");
        if (proto.is_object_like()) target = proto.as_prototype();
    }
    if (target) {
        JsObject* cell = result.is_function() ? result.function_cell() : result.object_val.get();
        if (cell) js_set_prototype(cell, target);
    }
    return result;
}

JsValue js_bind_this(const JsValue& fn, const JsValue& receiver) {
    // The target and the receiver travel through the payload, never through
    // the lambda: a JsValue inside the std::function is a handle the
    // collector cannot count, so the receiver — which the VM's OpGetProperty
    // wraps on *every* function-valued property read, and which stores the
    // wrapper back at `o.g = o.f` — would be rooted for ever (finding 792).
    JsValue bound = JsValue::make_native_function([](const std::vector<JsValue>& args) {
        const std::vector<JsValue>& kept = JsValue::current_captured();
        return kept[0].call_with_this(kept[1], args);
    });
    bound.set_payload_captured({fn, receiver});
    return bound;
}

// ---------------------------------------------------------------------------
// Strings
// ---------------------------------------------------------------------------

bool js_is_ascii(std::string_view s) {
    for (unsigned char c : s) {
        if (c >= 0x80) return false;
    }
    return true;
}

void js_append_code_point(std::string& out, uint32_t cp) {
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

std::u16string js_utf8_to_utf16(std::string_view s) {
    std::u16string out;
    out.reserve(s.size());
    size_t i = 0;
    const size_t n = s.size();
    while (i < n) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        uint32_t cp = 0xFFFD;
        size_t len = 1;
        auto cont = [&](size_t k) {
            return i + k < n && (static_cast<unsigned char>(s[i + k]) & 0xC0) == 0x80;
        };
        if (c < 0x80) {
            cp = c;
        } else if ((c & 0xE0) == 0xC0 && cont(1)) {
            cp = (static_cast<uint32_t>(c & 0x1F) << 6) | (static_cast<unsigned char>(s[i + 1]) & 0x3F);
            len = 2;
        } else if ((c & 0xF0) == 0xE0 && cont(1) && cont(2)) {
            cp = (static_cast<uint32_t>(c & 0x0F) << 12) |
                 (static_cast<uint32_t>(static_cast<unsigned char>(s[i + 1]) & 0x3F) << 6) |
                 (static_cast<unsigned char>(s[i + 2]) & 0x3F);
            len = 3;
        } else if ((c & 0xF8) == 0xF0 && cont(1) && cont(2) && cont(3)) {
            cp = (static_cast<uint32_t>(c & 0x07) << 18) |
                 (static_cast<uint32_t>(static_cast<unsigned char>(s[i + 1]) & 0x3F) << 12) |
                 (static_cast<uint32_t>(static_cast<unsigned char>(s[i + 2]) & 0x3F) << 6) |
                 (static_cast<unsigned char>(s[i + 3]) & 0x3F);
            len = 4;
        }
        if (cp >= 0x10000 && cp <= 0x10FFFF) {
            cp -= 0x10000;
            out += static_cast<char16_t>(0xD800 + (cp >> 10));
            out += static_cast<char16_t>(0xDC00 + (cp & 0x3FF));
        } else {
            out += static_cast<char16_t>(cp > 0xFFFF ? 0xFFFD : cp);
        }
        i += len;
    }
    return out;
}

std::string js_utf16_to_utf8(std::u16string_view s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        uint32_t cp = s[i];
        if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < s.size() && s[i + 1] >= 0xDC00 && s[i + 1] <= 0xDFFF) {
            cp = 0x10000 + ((cp - 0xD800) << 10) + (s[i + 1] - 0xDC00);
            ++i;
        }
        js_append_code_point(out, cp);
    }
    return out;
}

size_t js_string_length(std::string_view s) {
    size_t units = 0;
    for (unsigned char c : s) {
        if ((c & 0xC0) == 0x80) continue;      // continuation byte
        units += (c >= 0xF0) ? 2 : 1;          // astral code points are a surrogate pair
    }
    return units;
}

// ---------------------------------------------------------------------------
// Symbols
// ---------------------------------------------------------------------------

namespace {
std::mutex g_symbol_mutex;
std::unordered_map<std::string, std::string>& symbol_registry() {
    // Workers can still be unwinding at process exit. Keep the registry alive
    // like Heap::default_heap() rather than relying on static-destruction order
    // between an atexit worker join and an unordered_map destructor.
    static auto* registry = new std::unordered_map<std::string, std::string>();
    return *registry;
}
std::atomic<uint64_t> g_symbol_counter{0};
}

JsValue js_symbol_for_key(const std::string& key, const std::string& description) {
    {
        std::lock_guard<std::mutex> lock(g_symbol_mutex);
        symbol_registry().emplace(key, description);
    }
    return JsValue::make_symbol(key, description);
}

JsValue js_new_symbol(const std::string& description) {
    std::string key = "@@sym:" + std::to_string(g_symbol_counter.fetch_add(1) + 1);
    return js_symbol_for_key(key, description);
}

bool js_is_symbol_key(const std::string& key) {
    // The same question as `js_symbol_from_key`, for a caller that only wants
    // the answer: making the JsValue allocates a string block, and the key
    // filters of `Object.keys` and `for…in` ask this of every key they walk.
    if (key.size() < 2 || key[0] != '@' || key[1] != '@') return false;
    std::lock_guard<std::mutex> lock(g_symbol_mutex);
    return symbol_registry().find(key) != symbol_registry().end();
}

bool js_symbol_from_key(const std::string& key, JsValue& out) {
    if (key.size() < 2 || key[0] != '@' || key[1] != '@') return false;
    std::lock_guard<std::mutex> lock(g_symbol_mutex);
    auto it = symbol_registry().find(key);
    if (it == symbol_registry().end()) return false;
    out = JsValue::make_symbol(key, it->second);
    return true;
}

// ---------------------------------------------------------------------------
// Structured clone packets
// ---------------------------------------------------------------------------

namespace {

// A message should fail rather than turn an accidental graph into unbounded
// native memory. This counts every primitive and object node in the neutral
// packet, not just the objects a script allocated.
constexpr std::size_t kMaxStructuredCloneNodes = 1'000'000;

const char* unsupported_clone_kind(const JsValue& value) {
    if (value.is_function()) return "function";
    if (value.is_symbol()) return "symbol";
    if (value.dom_node_value()) return "DOM node";
    if (value.type != JsType::Object || !value.object_val) return "value";
    const JsObject* cell = value.object_val;
    if (cell->exotic) return "host object";
    switch (cell->klass) {
        case ObjectClass::Date: return "Date";
        case ObjectClass::RegExp: return "RegExp";
        case ObjectClass::Map: return "Map";
        case ObjectClass::Set: return "Set";
        case ObjectClass::WeakMap: return "WeakMap";
        case ObjectClass::WeakSet: return "WeakSet";
        case ObjectClass::WeakRef: return "WeakRef";
        case ObjectClass::FinalizationRegistry: return "FinalizationRegistry";
        case ObjectClass::Error: return "Error";
        case ObjectClass::DOMException: return "DOMException";
        case ObjectClass::Promise: return "Promise";
        case ObjectClass::Generator: return "Generator";
        case ObjectClass::Iterator: return "iterator";
        default: return "object";
    }
}

class StructuredCloneWriter {
public:
    StructuredCloneWriter(JsStructuredClone& out, std::string& error,
                          const std::unordered_map<const void*, std::size_t>* listed_ports = nullptr)
        : m_out(out), m_error(error), m_listed_ports(listed_ports) {}

    bool write(const JsValue& value, std::size_t& index) {
        js_check_stack();
        switch (value.type) {
            case JsType::Undefined: return append_primitive(JsStructuredClone::Kind::Undefined, value, index);
            case JsType::Null: return append_primitive(JsStructuredClone::Kind::Null, value, index);
            case JsType::Boolean: return append_primitive(JsStructuredClone::Kind::Boolean, value, index);
            case JsType::Number: return append_primitive(JsStructuredClone::Kind::Number, value, index);
            case JsType::String: return append_primitive(JsStructuredClone::Kind::String, value, index);
            case JsType::Symbol:
            case JsType::Function:
            case JsType::NativeFunction:
                return unsupported(value);
            case JsType::Object:
                return write_object(value, index);
        }
        return unsupported(value);
    }

private:
    bool reserve_node(std::size_t& index) {
        if (m_out.nodes.size() >= kMaxStructuredCloneNodes) {
            m_error = "The message graph exceeds the 1000000-node structured-clone limit.";
            return false;
        }
        index = m_out.nodes.size();
        m_out.nodes.emplace_back();
        return true;
    }

    bool append_primitive(JsStructuredClone::Kind kind, const JsValue& value, std::size_t& index) {
        if (!reserve_node(index)) return false;
        auto& node = m_out.nodes[index];
        node.kind = kind;
        if (kind == JsStructuredClone::Kind::Boolean) node.boolean = value.bool_val;
        if (kind == JsStructuredClone::Kind::Number) node.number = value.number_val;
        if (kind == JsStructuredClone::Kind::String) node.string = value.string_val.str();
        return true;
    }

    bool unsupported(const JsValue& value) {
        // The refusal names the value, in the words the value gives about
        // itself, and only falls back to "A <kind>" for a value that has no
        // words of its own (finding 813, Phase 695's other half).
        if (value.is_function()) {
            const std::string description = value.to_string();
            m_error = (description.empty() ? "a function" : description) +
                      std::string(" could not be cloned.");
        } else if (value.is_symbol()) {
            // V8 and Node print `Symbol(s) could not be cloned.`: the symbol's
            // own description, not "A symbol".
            const std::string description = value.to_string();
            m_error = (description.empty() ? "Symbol()" : description) + std::string(" could not be cloned.");
        } else if (value.type == JsType::Object && value.object_val &&
                   (value.object_val->klass == ObjectClass::WeakMap ||
                    value.object_val->klass == ObjectClass::WeakSet ||
                    value.object_val->klass == ObjectClass::WeakRef ||
                    value.object_val->klass == ObjectClass::FinalizationRegistry ||
                    value.object_val->klass == ObjectClass::Promise)) {
            // Node prints the engine's inspection form for these -- `#<WeakMap>`,
            // `#<Promise>` -- where the plain words would say "A WeakMap".
            m_error = std::string("#<") + unsupported_clone_kind(value) + "> could not be cloned.";
        } else {
            m_error = std::string("A ") + unsupported_clone_kind(value) + " could not be cloned.";
        }
        return false;
    }

    bool write_object(const JsValue& value, std::size_t& index) {
        JsObject* cell = value.object_val;
        if (!cell) return unsupported(value);
        if (const auto found = m_seen.find(value.identity()); found != m_seen.end()) {
            index = found->second;
            return true;
        }

        const bool array = cell->is_array;

        // --- the keyed collections (a WeakMap and a WeakSet are not here:
        // is_keyed_collection deliberately leaves them out) ----------------
        bool entries = false;
        if (!array && is_keyed_collection(value, entries)) {
            if (!reserve_node(index)) return false;
            m_seen.emplace(value.identity(), index);
            m_out.nodes[index].kind = entries ? JsStructuredClone::Kind::Map
                                              : JsStructuredClone::Kind::Set;
            // The node is registered before its entries are written, so a
            // collection that holds itself clones like anything else.
            std::vector<std::pair<JsValue, JsValue>> items;
            collection_entries(value, entries, items);
            for (const auto& [key, item] : items) {
                std::size_t key_index = 0, item_index = 0;
                if (!write(key, key_index) || !write(item, item_index)) return false;
                if (entries) m_out.nodes[index].entries.emplace_back(key_index, item_index);
                else m_out.nodes[index].values.push_back(item_index);
            }
            return true;
        }

        // --- a regular expression: source and canonical flags; the clone's
        // `lastIndex` is 0, as HTML §2.7.6.9 makes it ----------------------
        if (!array && cell->klass == ObjectClass::RegExp) {
            std::string source, flags;
            if (!js_regexp_source_and_flags(value, source, flags)) {
                m_error = "A RegExp could not be cloned.";
                return false;
            }
            if (!reserve_node(index)) return false;
            m_seen.emplace(value.identity(), index);
            m_out.nodes[index].kind = JsStructuredClone::Kind::RegExp;
            m_out.nodes[index].string = std::move(source);
            m_out.nodes[index].string2 = std::move(flags);
            return true;
        }

        // --- a Date: the time value; the clone is of this realm -----------
        if (!array && cell->klass == ObjectClass::Date) {
            if (!cell->internal) {
                m_error = "A Date could not be cloned.";
                return false;
            }
            if (!reserve_node(index)) return false;
            m_seen.emplace(value.identity(), index);
            m_out.nodes[index].kind = JsStructuredClone::Kind::Date;
            m_out.nodes[index].number = *std::static_pointer_cast<double>(cell->internal);
            return true;
        }

        // --- an Error -------------------------------------------------------
        // §2.7.4 step 18: the kind is the name `Get` reads, and only the
        // seven standard names select a prototype — an own `name` of
        // "RangeError" on a plain Error clones as a RangeError, and an
        // AggregateError, whose name is none of the seven, clones as an
        // Error. The record carries the own `message` (when there is one)
        // and, as accompanying data, an own `cause`: everything else an
        // error owns — an own `name`, a script's extra, AggregateError's
        // `errors` list, which the spec only asks a user agent to attach and
        // Node v22.22.3 does not — stays behind.
        if (!array && cell->klass == ObjectClass::Error) {
            // In JsErrorKind's own order, which is what `error_protos` is
            // indexed by on the reading side.
            static const char* const kErrorNames[] = {
                "Error", "TypeError", "RangeError", "SyntaxError",
                "ReferenceError", "EvalError", "URIError",
            };
            int kind = 0;
            const JsValue name_value = value.get_property("name");
            if (name_value.type == JsType::String) {
                const std::string& name = name_value.string_val.str();
                for (int i = 0; i < 7; ++i) {
                    if (name == kErrorNames[i]) {
                        kind = i;
                        break;
                    }
                }
            }
            if (!reserve_node(index)) return false;
            m_seen.emplace(value.identity(), index);
            m_out.nodes[index].kind = JsStructuredClone::Kind::Error;
            m_out.nodes[index].aux = kind;
            for (const std::string& key : value.own_keys(/*include_non_enumerable=*/true)) {
                if (key != "message" && key != "cause") continue;
                if (key == "message") {
                    // The step reads a data descriptor: an own accessor named
                    // `message` is not one, and stays behind.
                    const auto entry = cell->properties.find("message");
                    if (entry != cell->properties.end() && (entry->flags & PropertyMap::Accessor)) continue;
                    const JsValue property = value.get_property("message");
                    std::size_t child = 0;
                    if (!write(JsValue::make_string(js_to_string(property)), child)) return false;
                    m_out.nodes[index].properties.emplace_back(key, child);
                    continue;
                }
                const JsValue property = value.get_property(key);
                std::size_t child = 0;
                if (!write(property, child)) return false;
                m_out.nodes[index].properties.emplace_back(key, child);
            }
            return true;
        }
        if (!array && cell->klass == ObjectClass::DOMException) {
            const JsValue name = value.get_property("name");
            const JsValue message = value.get_property("message");
            if (!reserve_node(index)) return false;
            m_seen.emplace(value.identity(), index);
            m_out.nodes[index].kind = JsStructuredClone::Kind::DOMException;
            m_out.nodes[index].string = name.type == JsType::String ? name.string_val.str() : std::string();
            m_out.nodes[index].string2 = message.type == JsType::String ? message.string_val.str() : std::string();
            return true;
        }

        // --- the byte-carrying types --------------------------------------
        // A view is written with the node its buffer writes to, so two views
        // over one buffer arrive over the one cloned buffer (Phase 252's
        // shape). A detached buffer has no bytes to copy and is refused, as
        // the standard's structured clone refuses it.
        if (!array) {
            BufferViewInfo info;
            if (buffer_view_info(value, info)) {
                if (info.kind == 1) {
                    std::string bytes;
                    if (!typed_array_bytes(value, bytes)) {
                        m_error = "a detached ArrayBuffer could not be cloned.";
                        return false;
                    }
                    if (!reserve_node(index)) return false;
                    m_seen.emplace(value.identity(), index);
                    m_out.nodes[index].kind = JsStructuredClone::Kind::ArrayBuffer;
                    m_out.nodes[index].string = std::move(bytes);
                    m_out.nodes[index].resizable = info.resizable;
                    m_out.nodes[index].max_byte_length = info.max_byte_length;
                    // A shared buffer keeps its brand across the crossing: the
                    // reader builds a `SharedArrayBuffer` for this node, not an
                    // ordinary one (HTML §2.7.7's "SharedArrayBuffer").
                    m_out.nodes[index].shared = info.shared;
                    return true;
                }
                if (!reserve_node(index)) return false;
                m_seen.emplace(value.identity(), index);
                const JsValue source_buffer = info.buffer;
                std::size_t buffer_index = 0;
                if (!write(source_buffer, buffer_index)) return false;
                m_out.nodes[index].ref = buffer_index;
                if (info.kind == 2) {
                    m_out.nodes[index].kind = JsStructuredClone::Kind::TypedArray;
                    m_out.nodes[index].aux = info.element_type;
                } else {
                    m_out.nodes[index].kind = JsStructuredClone::Kind::DataView;
                }
                m_out.nodes[index].length_tracking = info.length_tracking;
                m_out.nodes[index].aux2 = info.byte_offset;
                m_out.nodes[index].aux3 = info.byte_length;
                return true;
            }
        }

        // A `WebAssembly.Module` is `[Serializable]` (js-api §5.1): the code
        // is not copied, and the packet carries the compiled module so the
        // receiving realm builds its own object over it. (Phase 1658.)
        if (!array) {
            if (const auto module = js_wasm_module_of(value)) {
                std::size_t slot = 0;
                while (slot < m_out.modules.size() && m_out.modules[slot].get() != module.get()) ++slot;
                if (slot == m_out.modules.size()) m_out.modules.push_back(module);
                if (!reserve_node(index)) return false;
                m_seen.emplace(value.identity(), index);
                m_out.nodes[index].kind = JsStructuredClone::Kind::WasmModule;
                m_out.nodes[index].ref = slot;
                return true;
            }
        }

        // A MessagePort moves only with a transfer list that names it: a
        // port in the value and not in the list is Node v22.22.3's
        // "Object that needs transfer was found in message but not listed in
        // transferList". The listed one writes as a port node whose `ref`
        // indexes the packet's transferred_ports slot the list built.
        if (!array && cell->exotic) {
            if (dynamic_cast<MessagePortState*>(cell->exotic.get())) {
                const std::size_t* slot = nullptr;
                if (m_listed_ports) {
                    const auto found = m_listed_ports->find(value.identity());
                    if (found != m_listed_ports->end()) slot = &found->second;
                }
                if (!slot) {
                    m_error = "Object that needs transfer was found in message but not listed in transferList";
                    return false;
                }
                if (!reserve_node(index)) return false;
                m_seen.emplace(value.identity(), index);
                m_out.nodes[index].kind = JsStructuredClone::Kind::MessagePort;
                m_out.nodes[index].ref = *slot;
                return true;
            }
        }

        // Only ordinary data objects and arrays are safe to materialize in a
        // different agent beyond the kinds above. A DOM wrapper, an exotic,
        // or a native internal payload would otherwise retain source-agent
        // state behind the packet.
        if ((!array && cell->klass != ObjectClass::Plain) || cell->exotic || cell->dom_node ||
            cell->internal || cell->trace_extra || cell->lookup_fallback || cell->assign_hook) {
            return unsupported(value);
        }

        if (!reserve_node(index)) return false;
        m_seen.emplace(value.identity(), index);
        m_out.nodes[index].kind = array ? JsStructuredClone::Kind::Array : JsStructuredClone::Kind::Object;

        // Array length is independent of the dense element vector. A hole is
        // an absent own key, not an undefined value (and must not consult the
        // prototype). Record only enumerable own properties, in key order.
        if (array) {
            m_out.nodes[index].aux2 = static_cast<std::size_t>(value.get_property("length").to_number());
        }
        const std::vector<std::string> keys = value.own_keys(/*include_non_enumerable=*/false);
        for (const std::string& key : keys) {
            // Enumerable keys were snapshotted above. An earlier getter may
            // delete a later key, but changing its enumerability does not
            // remove it from that snapshot (as Node's serializer shows).
            if (array && !value.has_own_property(key)) continue;
            const JsValue property = value.get_property(key);
            std::size_t child = 0;
            if (!write(property, child)) return false;
            m_out.nodes[index].properties.emplace_back(key, child);
        }
        return true;
    }

    JsStructuredClone& m_out;
    std::string& m_error;
    const std::unordered_map<const void*, std::size_t>* m_listed_ports;
    std::unordered_map<const void*, std::size_t> m_seen;
};

bool clone_index_valid(const JsStructuredClone& clone, std::size_t index) {
    return index < clone.nodes.size();
}

} // namespace

void MessagePortState::trace(Heap& heap) {
    heap.mark_value(object);
    // The pair keeps the pair (finding 897): a script that holds one
    // endpoint still has the other end of the line, even though the channel
    // object that made them two is a temporary and collectible. Without this
    // a collection beside a transfer walk frees the peer, the peer check
    // finds no endpoint, and postMessage sends nothing — its transfer list
    // undetached, which is what row 34 was filed for.
    if (auto other = peer.lock()) heap.mark_value(other->object);
}

bool js_write_structured_clone(const JsValue& value, JsStructuredClone& out, std::string& error) {
    out.nodes.clear();
    out.root = 0;
    out.transferred_ports.clear();
    out.modules.clear();
    error.clear();
    StructuredCloneWriter writer(out, error);
    if (!writer.write(value, out.root)) {
        out.nodes.clear();
        out.root = 0;
        return false;
    }
    return true;
}

bool js_write_structured_clone(const JsValue& value, const std::vector<JsValue>& transfer,
                               JsStructuredClone& out, std::string& error,
                               const JsValue* source_port) {
    out.nodes.clear();
    out.root = 0;
    out.transferred_ports.clear();
    out.modules.clear();
    error.clear();
    // The list is validated before the value is read (§2.7.5's order: Node
    // v22.22.3 answers `postMessage(Symbol(), [{}])` with the transfer-list
    // error, not the Symbol error). Both paths answer in Node v22.22.3's own
    // words (finding 670). A port entry is checked in scan position — the
    // source-port refusal at its own index, so an invalid entry ahead of it
    // answers first — and, within one entry: source, then detached (closed or
    // already moved), then duplicate (probes p6/p7, Node v22.22.3).
    std::vector<const void*> listed;
    std::vector<JsValue> sources;
    std::vector<JsValue> port_sources;
    std::unordered_map<const void*, std::size_t> listed_ports;
    for (const JsValue& item : transfer) {
        std::shared_ptr<MessagePortState> port;
        if (item.type == JsType::Object && item.object_val && item.object_val->exotic) {
            port = std::dynamic_pointer_cast<MessagePortState>(item.object_val->exotic);
        }
        if (port) {
            if (source_port && source_port->type == JsType::Object &&
                source_port->object_val && source_port->identity() == item.identity()) {
                error = "Transfer list contains source port";
                return false;
            }
            // Detached means the object is not the state's live endpoint:
            // closed, already moved (the state's object was emptied), or the
            // stale object from before a re-home — Node v22.22.3 answers each
            // "MessagePort in transfer list is already detached".
            if (port->closed || !port->object.is_object() ||
                port->object.identity() != item.identity()) {
                error = "MessagePort in transfer list is already detached";
                return false;
            }
            if (std::find(listed.begin(), listed.end(), item.identity()) != listed.end()) {
                error = "Transfer list contains duplicate MessagePort";
                return false;
            }
            listed.push_back(item.identity());
            listed_ports.emplace(item.identity(), out.transferred_ports.size());
            out.transferred_ports.push_back(std::move(port));
            port_sources.push_back(item);
            continue;
        }
        // The kind question first, liveness second: `buffer_view_info` says
        // nothing about a detached buffer, so the kind comes from the
        // buffer-holder test and a detached buffer's refusal says
        // "a detached ArrayBuffer" instead of "not an ArrayBuffer".
        if (!value_is_array_buffer(item) || array_buffer_is_shared(item)) {
            error = "Found invalid value in transferList.";
            return false;
        }
        if (std::find(listed.begin(), listed.end(), item.identity()) != listed.end()) {
            error = "Transfer list contains duplicate ArrayBuffer";
            return false;
        }
        listed.push_back(item.identity());
        if (!array_buffer_is_transferable(item)) {
            error = "Cannot transfer object of unsupported type.";
            return false;
        }
        sources.push_back(item);
    }
    // The writer reads the value through its getters, and those run script:
    // a collection between two of them must still see the value, the sources
    // and the ports the loops below walk. `array_buffer_transfer` over
    // sources whose objects only these locals held resolves to nothing, and
    // the transfer leaves its ArrayBuffer whole (finding 897, row 34).
    WalkRoots walk_roots({&value}, {&sources, &port_sources});
    StructuredCloneWriter writer(out, error, &listed_ports);
    if (!writer.write(value, out.root)) {
        // The value refused: nothing has detached, and the sources stay
        // whole (Node answers a failed `postMessage` with `ab.byteLength`
        // still 4). The transfer list is simply not honoured.
        out.nodes.clear();
        out.root = 0;
        return false;
    }
    // The packet is whole; the sources leave detached (§2.7.5's last step).
    // Their bytes are already in the packet — the writer read them from the
    // live buffers — and a view over a transferred buffer points at the one
    // buffer node, so the receiver's view and buffer stay together.
    for (const JsValue& source : sources) {
        JsValue moved;
        (void)array_buffer_transfer(source, moved);
    }
    // The transferred ports go inert with the buffers: the state waits in the
    // packet, and the sender's own object — whose identity no longer matches
    // the state's — answers postMessage with nothing, as Node v22.22.3 does.
    for (const JsValue& source : port_sources) {
        auto port = std::dynamic_pointer_cast<MessagePortState>(source.object_val->exotic);
        if (!port) continue;
        std::lock_guard<std::mutex> lock(port->pending_mutex);
        port->object = JsValue();
    }
    return true;
}

bool js_read_structured_clone(JsStructuredClone& clone, JsValue& out) {
    if (clone.nodes.empty() || !clone_index_valid(clone, clone.root)) {
        out = JsValue::make_undefined();
        return false;
    }

    std::vector<JsValue> values(clone.nodes.size());
    for (std::size_t i = 0; i < clone.nodes.size(); ++i) {
        const auto& node = clone.nodes[i];
        switch (node.kind) {
            case JsStructuredClone::Kind::Undefined: values[i] = JsValue::make_undefined(); break;
            case JsStructuredClone::Kind::Null: values[i] = JsValue::make_null(); break;
            case JsStructuredClone::Kind::Boolean: values[i] = JsValue::make_boolean(node.boolean); break;
            case JsStructuredClone::Kind::Number: values[i] = JsValue::make_number(node.number); break;
            case JsStructuredClone::Kind::String: values[i] = JsValue::make_string(node.string); break;
            case JsStructuredClone::Kind::Object: values[i] = JsValue::make_object(); break;
            case JsStructuredClone::Kind::Array: values[i] = JsValue::make_array(); break;
            case JsStructuredClone::Kind::Map: values[i] = make_collection_copy(true, {}); break;
            case JsStructuredClone::Kind::Set: values[i] = make_collection_copy(false, {}); break;
            case JsStructuredClone::Kind::RegExp: values[i] = js_regexp_create(node.string, node.string2); break;
            case JsStructuredClone::Kind::Date: {
                JsObject* cell = Heap::default_heap().allocate_object();
                cell->prototype = JsIntrinsics::get().date_proto;
                cell->klass = ObjectClass::Date;
                cell->internal = std::make_shared<double>(node.number);
                values[i] = JsValue::make_object(cell);
                break;
            }
            case JsStructuredClone::Kind::Error: {
                // Made the way the constructor makes it: the prototype of the
                // kind, the [[ErrorData]] slot, and nothing own — the
                // properties arrive in the second pass, `message` and `cause`
                // as non-enumerable as the constructor defines them. The
                // writer has already folded every name the seven kinds do not
                // carry (an AggregateError among them) to Error, so `aux` is
                // always one of the seven here.
                if (node.aux < 0 || node.aux > 6) { out = JsValue::make_undefined(); return false; }
                JsObject* cell = Heap::default_heap().allocate_object();
                cell->prototype = JsIntrinsics::get().error_protos[node.aux];
                cell->klass = ObjectClass::Error;
                values[i] = JsValue::make_object(cell);
                break;
            }
            case JsStructuredClone::Kind::DOMException:
                values[i] = dom::make_dom_exception(dom::current_realm(), node.string, node.string2);
                break;
            case JsStructuredClone::Kind::ArrayBuffer:
                if (node.resizable && node.max_byte_length < node.string.size())
                    { out = JsValue::make_undefined(); return false; }
                // A node that was written from a shared buffer is read back as
                // one: the type is part of what crossed, and a `SharedArrayBuffer`
                // that arrives as an `ArrayBuffer` is the wrong type.
                values[i] = node.shared
                    ? shared_array_buffer_from_bytes(node.string, node.resizable,
                                                     node.max_byte_length)
                    : array_buffer_from_bytes(node.string, node.resizable,
                                              node.max_byte_length);
                break;
            // A view is built over its buffer in the second pass, because the
            // writer registers the view's node before the buffer's: the
            // buffer may sit at any index after this one.
            case JsStructuredClone::Kind::TypedArray:
            case JsStructuredClone::Kind::DataView:
                break;
            case JsStructuredClone::Kind::WasmModule: {
                if (node.ref >= clone.modules.size() || !clone.modules[node.ref]) {
                    out = JsValue::make_undefined();
                    return false;
                }
                values[i] = js_wasm_module_object(clone.modules[node.ref]);
                break;
            }
            case JsStructuredClone::Kind::MessagePort: {
                // Spend the slot before materializing: a second read of this
                // packet finds it gone and fails, which is how a duplicated
                // delivery becomes `messageerror` rather than a second port.
                if (node.ref >= clone.transferred_ports.size()) {
                    out = JsValue::make_undefined();
                    return false;
                }
                auto state =
                    std::dynamic_pointer_cast<MessagePortState>(clone.transferred_ports[node.ref]);
                if (!state) {
                    out = JsValue::make_undefined();
                    return false;
                }
                clone.transferred_ports[node.ref].reset();
                dom::Realm& realm = dom::current_realm();
                JsValue port_obj = realm.make("MessagePort", state);
                {
                    // The sender's peer may be posting into this state from
                    // another agent at this moment.
                    std::lock_guard<std::mutex> lock(state->pending_mutex);
                    state->realm_id = realm.id;
                    state->agent_loop = &EventLoop::default_loop();
                    state->post_to_agent = post_to_current_agent();
                    state->object = port_obj;
                }
                values[i] = port_obj;
                break;
            }
        }
    }

    // Views first: a node that holds one — an object's property, an array's
    // element, a Map's entry — reads the view's value, and the writer
    // registers the view's node before the buffer's, so the buffer may sit
    // at any index after it. Nothing a view needs sits after this loop, so
    // one pass is enough.
    for (std::size_t i = 0; i < clone.nodes.size(); ++i) {
        const auto& node = clone.nodes[i];
        if (node.kind != JsStructuredClone::Kind::TypedArray &&
            node.kind != JsStructuredClone::Kind::DataView) continue;
        // The node the view points at must be the buffer the writer wrote
        // for it; the buffer itself is always a live one, made from the
        // bytes the packet carries, so a detached buffer cannot arrive.
        if (!clone_index_valid(clone, node.ref) ||
            clone.nodes[node.ref].kind != JsStructuredClone::Kind::ArrayBuffer) {
            { out = JsValue::make_undefined(); return false; }
        }
        const JsValue& buffer = values[node.ref];
        if (!buffer.is_object_like() || !buffer.object_val ||
            node.aux < 0 || node.aux >= kTypedArrayElementTypeCount) {
            { out = JsValue::make_undefined(); return false; }
        }
        values[i] = node.kind == JsStructuredClone::Kind::TypedArray
            ? typed_array_view_over(node.aux, buffer, node.aux2, node.aux3, node.length_tracking)
            : data_view_over(buffer, node.aux2, node.aux3, node.length_tracking);
    }

    for (std::size_t i = 0; i < clone.nodes.size(); ++i) {
        const auto& node = clone.nodes[i];
        if (node.kind == JsStructuredClone::Kind::Object || node.kind == JsStructuredClone::Kind::Array) {
            JsObject* destination = values[i].object_val;
            if (!destination) { out = JsValue::make_undefined(); return false; }
            if (node.kind == JsStructuredClone::Kind::Array) {
                if (node.aux2 > 0xffffffffULL ||
                    !values[i].set_property("length", JsValue::make_number(static_cast<double>(node.aux2))))
                    { out = JsValue::make_undefined(); return false; }
            }
            for (const auto& [key, child] : node.properties) {
                if (!clone_index_valid(clone, child)) { out = JsValue::make_undefined(); return false; }
                // CreateDataProperty bypasses inherited setters and makes
                // array indices dense or sparse as appropriate, unlike Set.
                if (node.kind == JsStructuredClone::Kind::Array) {
                    if (!values[i].create_data_property(key, values[child])) { out = JsValue::make_undefined(); return false; }
                } else {
                    values[i].define_property(key, values[child], PropertyMap::Default);
                }
            }
            continue;
        }
        if (node.kind == JsStructuredClone::Kind::Map || node.kind == JsStructuredClone::Kind::Set) {
            for (const auto& [key_index, value_index] : node.entries) {
                if (!clone_index_valid(clone, key_index) || !clone_index_valid(clone, value_index))
                    { out = JsValue::make_undefined(); return false; }
                add_collection_copy_entry(values[i], values[key_index], values[value_index]);
            }
            for (std::size_t child : node.values) {
                if (!clone_index_valid(clone, child)) { out = JsValue::make_undefined(); return false; }
                // A Set's entry is its key: add_collection_copy_entry stores
                // the key when the collection has no values.
                add_collection_copy_entry(values[i], values[child], values[child]);
            }
            continue;
        }
        if (node.kind == JsStructuredClone::Kind::Error) {
            for (const auto& [key, child] : node.properties) {
                if (!clone_index_valid(clone, child)) { out = JsValue::make_undefined(); return false; }
                // The constructor's own non-enumerables stay non-enumerable:
                // `message` and `cause` (§2.7.7 step 22's messageDesc, and
                // the accompanying data V8 attaches the same way). Nothing
                // else is carried.
                const bool constructor_own = key == "message" || key == "cause";
                values[i].define_property(key, values[child],
                                          constructor_own ? PropertyMap::Hidden : PropertyMap::Default);
            }
            continue;
        }
    }
    out = values[clone.root];
    return true;
}

// ---------------------------------------------------------------------------
// Iteration
// ---------------------------------------------------------------------------

namespace {

/// The property key of `Symbol.iterator`, as the std::string that property
/// lookups take. Made on first use, not when the program is loaded, so that
/// it is there whatever asks first.
const std::string& iterator_name() {
    static const std::string name = kIteratorKey;
    return name;
}

/// An array's elements, in order. Read by index each time round, because
/// `visit` runs script and the array may grow or shrink under it; the array
/// iterator reads it the same way.
void visit_elements(const JsValue& array, const std::function<bool(const JsValue&)>& visit) {
    // The length, not the storage: a length that names places nothing was
    // written to holds no elements (Phase 288) and still yields them. It is
    // asked again each step, because `visit` runs script and the array can
    // grow underneath it -- `for (x of a) a.push(4)` sees the 4.
    // ToLength of the length, asked each step (see above): a negative or NaN
    // length, which an arguments object can hold, is no place at all.
    const auto length_now = [&array]() -> size_t {
        const double declared = js_to_number(array.get_property("length"));
        return declared > 0 ? static_cast<size_t>(std::min(declared, 9007199254740991.0)) : 0;
    };
    for (size_t i = 0; i < length_now(); ++i) {
        // The array iterator reads every place, so a hole is yielded too:
        // `[...a]` and `for (x of a)` see a value there. It is what `a[i]`
        // reads, which is `undefined` unless the index has an accessor of
        // its own or the prototype has the index.
        JsValue item = js_array_get(array, i);
        if (!visit(item)) return;
    }
}

/// A string's code points, in order, which is what the string iterator
/// yields. The text is well-formed UTF-8, so a code point is one sequence of
/// bytes. The handle is held here because `visit` runs script, which may drop
/// the last other reference to the text.
void visit_code_points(const JsValue& string, const std::function<bool(const JsValue&)>& visit) {
    const JsString text = string.string_val;
    const std::string_view s = text.view();
    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        size_t len = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 1;
        if (i + len > s.size()) len = s.size() - i;
        JsValue item = len == 1 ? JsValue::make_string(JsString::from_unit(c)) : JsValue::make_string(s.substr(i, len));
        if (!visit(item)) return;
        i += len;
    }
}

/// IteratorClose (ECMA-262 7.4.11) for a loop that stops early and has no
/// error of its own: what `return` is and what it gives back are checked, and
/// what it throws is thrown.
void close_iterator(const JsValue& iterator) {
    JsValue method = iterator.get_property("return");
    if (method.is_nullish()) return;
    if (!method.is_function()) js_throw_type_error(js_describe_thrown(method) + " is not a function");
    JsValue result = method.call_with_this(iterator, {});
    if (!result.is_object_like()) {
        js_throw_type_error("Iterator result " + js_describe_thrown(result) + " is not an object");
    }
}

/// The same for a loop that an error is ending. That error is the one the
/// script sees: whatever `return` is, does or throws is dropped.
void close_iterator_quietly(const JsValue& iterator) {
    try {
        JsValue method = iterator.get_property("return");
        if (method.is_function()) method.call_with_this(iterator, {});
    } catch (...) {
    }
}

/// GetIterator and the loop over IteratorStep (ECMA-262 7.4.3, 7.4.8), with
/// the method already looked up. `next` is read once. An iterator is closed
/// when the loop leaves it unfinished, and not when it failed itself: an
/// error out of next(), `done` or `value` leaves `return` alone.
void iterate_with(const JsValue& iterable, const JsValue& method, const std::function<bool(const JsValue&)>& visit) {
    // The one loop over an iterator this engine has. It was two: this one and
    // a copy in BuiltinsArray.cpp that `Array.from` used, which had drifted —
    // it did not tell a generator's abort (where `return` must *not* run) from
    // an ordinary error (where it must), and every `close_iterator` rule was
    // written out again by hand. The caller that has to know whether the source
    // is iterable before it builds the result goes through the same function
    // now.
    // The method's body, every `next()` and `visit` can run script, and a
    // collection at a statement inside one of them must still see the
    // iterator and `next`: they live only in these locals (finding 897).
    JsValue iterator = JsValue::make_undefined();
    JsValue next = JsValue::make_undefined();
    WalkRoots roots({&iterable, &method, &iterator, &next});
    iterator = method.call_with_this(iterable, {});
    if (!iterator.is_object_like()) js_throw_type_error("Result of the Symbol.iterator method is not an object");
    next = iterator.get_property("next");

    while (true) {
        JsValue step = js_call(next, iterator, {});
        if (!step.is_object_like()) {
            js_throw_type_error("Iterator result " + js_describe_thrown(step) + " is not an object");
        }
        if (step.get_property("done").is_truthy()) return;
        JsValue value = step.get_property("value");
        bool keep_going;
        try {
            keep_going = visit(value);
        } catch (const GeneratorAbortException& abort) {
            if (abort.run_finalizers) close_iterator_quietly(iterator);
            throw;
        } catch (...) {
            close_iterator_quietly(iterator);
            throw;
        }
        if (!keep_going) {
            close_iterator(iterator);
            return;
        }
    }
}

/// Whether `proto` still holds, as a plain data property, the method the
/// realm installed under @@iterator.
bool holds_installed_method(const JsObject* proto, const JsValue& installed) {
    if (proto->exotic || proto->has_legacy_getters || !installed.is_function()) return false;
    auto it = proto->properties.find(iterator_name());
    return it != proto->properties.end() && !(it->flags & PropertyMap::Accessor) &&
           it->second.is_function() && it->second.identity() == installed.identity();
}

/// Whether `proto` still holds the `next` install() put there. An iterator's
/// `next` is a property of its prototype now, so a script can replace it; a
/// replaced `next` is a function that has to be called once for each step, and
/// never is by a loop that reads the elements directly.
bool holds_installed_next(const JsObject* proto, const JsValue& installed) {
    if (proto->exotic || proto->has_legacy_getters || !installed.is_function()) return false;
    auto it = proto->properties.find("next");
    return it != proto->properties.end() && !(it->flags & PropertyMap::Accessor) &&
           it->second.is_function() && it->second.identity() == installed.identity();
}

/// Whether a value whose `Symbol.iterator` is the installed one may be walked
/// by reading its places directly.
///
/// Every array may; a **mapped** `arguments` object may not. It is an Array
/// exotic with dense elements (`make_arguments_object` builds it with
/// `make_array`) and it carries the installed `@@iterator`, so both tests below
/// pass for it — but a place that is mapped onto a parameter is not the
/// element, it is the environment binding (Phase 950), and the dense copy is a
/// snapshot taken when the call was entered. A loop that reads the snapshot
/// answers the parameter's first value however often the body writes it:
///
///     (function (a, b) { for (var v of arguments) { if (v === 1) b = 9;
///                         log(v) } })(1, 2)      Node v22.22.3: 1, 9; here: 1, 2
///
/// The installed `next` reads the place by name (`receiver.get_property`), and
/// a name read goes through `MappedArguments::get`, so the protocol is what
/// asks the binding. test262's `for-of/arguments-mapped-*` are that shape.
bool reads_places_directly(const JsValue& value) {
    if (!value.is_array()) return value.type == JsType::String;
    const JsObject* cell = value.object_val.get();
    return !(cell && cell->klass == ObjectClass::Arguments && cell->exotic);
}

/// The second question, for a value the first one could not answer without
/// running script: `method` is what the lookup found for it.
bool method_is_installed(const JsValue& value, const JsValue& method) {
    if (!method.is_function()) return false;
    const JsIntrinsics& realm = JsIntrinsics::get();
    if (value.is_array() && reads_places_directly(value)) {
        return method.identity() == realm.array_iterator_method.identity() &&
               holds_installed_next(realm.array_iterator_proto, realm.array_iterator_next);
    }
    if (value.type == JsType::String) {
        return method.identity() == realm.string_iterator_method.identity() &&
               holds_installed_next(realm.string_iterator_proto, realm.string_iterator_next);
    }
    return false;
}

[[noreturn]] void throw_not_iterable(const JsValue& value) {
    js_throw_type_error(js_describe_thrown(value) + " is not iterable");
}

} // namespace

bool js_iterator_method(const JsValue& value, JsValue& method) {
    method = value.is_nullish() ? JsValue::make_undefined() : value.get_property(iterator_name());
    if (method.is_nullish()) return false;
    if (!method.is_function()) throw_not_iterable(value);
    return true;
}

bool js_iterates_as_builtin(const JsValue& value) {
    // An iterator made by either installed method reads the value the way
    // visit_elements() and visit_code_points() do. Its `next` is a property of
    // the prototype its kind shares, where a script can replace it, so the
    // direct read is only taken while that property is still the function
    // install() wrote (holds_installed_next): a replaced `next` may do anything,
    // including yield something other than the elements, and the loop has to
    // call it.
    const JsIntrinsics& realm = JsIntrinsics::get();
    if (value.type == JsType::String) {
        // A primitive has no properties of its own: the lookup starts at the prototype.
        return holds_installed_method(realm.string_proto, realm.string_iterator_method) &&
               holds_installed_next(realm.string_iterator_proto, realm.string_iterator_next);
    }
    if (!value.is_array()) return false;
    // A mapped `arguments` object has the installed method and must still be
    // walked by it: its places are its parameters, not its elements.
    if (!reads_places_directly(value)) return false;
    // The lookup an array's `Symbol.iterator` would take, step by step, given
    // up at the first thing that is not the plain case: a host object, a
    // property of the array's own by that name (found without running it), or
    // a prototype that is not this realm's Array.prototype (a subclass, an
    // array of another realm, one whose prototype was set).
    const JsObject* cell = value.object_val.get();
    if (cell->exotic || cell->has_legacy_getters || cell->prototype != realm.array_proto) return false;
    // A `length` entry is not a reason to stop: every array whose length
    // names places nothing written to has one (Phase 288), and the iterator
    // reads such an array exactly as it reads any other.
    if (cell->properties.find(iterator_name()) != cell->properties.end()) return false;
    return holds_installed_method(realm.array_proto, realm.array_iterator_method) &&
           holds_installed_next(realm.array_iterator_proto, realm.array_iterator_next);
}

void js_iterate(const JsValue& iterable, const std::function<bool(const JsValue&)>& visit) {
    const bool is_string = iterable.type == JsType::String;
    if (js_iterates_as_builtin(iterable)) {
        if (is_string) visit_code_points(iterable, visit);
        else visit_elements(iterable, visit);
        return;
    }
    JsValue method;
    if (!js_iterator_method(iterable, method)) throw_not_iterable(iterable);
    if (method_is_installed(iterable, method)) {
        // The long way round to the same answer: a subclass, a getter that
        // hands out the installed method, the method assigned back.
        if (is_string) visit_code_points(iterable, visit);
        else visit_elements(iterable, visit);
        return;
    }
    iterate_with(iterable, method, visit);
}

void iterate_with_method(const JsValue& iterable, const JsValue& method,
                         const std::function<bool(const JsValue&)>& visit) {
    const bool is_string = iterable.type == JsType::String;
    if (js_iterates_as_builtin(iterable) || method_is_installed(iterable, method)) {
        if (is_string) visit_code_points(iterable, visit);
        else visit_elements(iterable, visit);
        return;
    }
    iterate_with(iterable, method, visit);
}

JsValue close_async_iterator(const JsValue& iterator, const JsValue& completion,
                             bool is_throw_completion,
                             const std::function<JsValue(const JsValue&)>& await_value) {
    // Step 3: Completion(GetMethod(iterator, "return")). Keep the abrupt bit
    // apart from its value: an accessor can throw `undefined` just as the
    // caller can, and both are real throw completions.
    bool have_return = false;
    JsValue method;
    bool close_is_abrupt = false;
    JsValue close_error;
    try {
        method = iterator.get_property("return");
        have_return = true;
    } catch (const JsThrow& thrown_by_get) {
        close_is_abrupt = true;
        close_error = thrown_by_get.value;
    }

    // Step 4: call it, then await what it answered — but only when the get and
    // call were normal. A call that throws skips the await.
    bool call_was_normal = false;
    JsValue call_result;
    if (have_return && !method.is_nullish()) {
        if (method.is_function()) {
            try {
                call_result = method.call_with_this(iterator, {});
                call_was_normal = true;
            } catch (const JsThrow& thrown_by_call) {
                close_is_abrupt = true;
                close_error = thrown_by_call.value;
            }
        } else {
            close_is_abrupt = true;
            close_error = js_make_error(JsErrorKind::TypeError,
                                        js_describe_thrown(method) + " is not a function");
        }
    }

    JsValue settled;
    bool has_settled = false;
    if (call_was_normal) {
        try {
            settled = await_value(call_result);
            has_settled = true;
        } catch (const JsThrow& thrown_by_await) {
            close_is_abrupt = true;
            close_error = thrown_by_await.value;
        }
    }

    // Step 5: when the caller is already leaving with a throw completion, that
    // exact value wins (including `undefined`) over a getter/call/await error
    // or the result's type. The await above still happens first, as required.
    if (is_throw_completion) return completion;
    // Step 6: otherwise an abrupt close is the error.
    if (close_is_abrupt) js_throw(close_error);
    // Step 7: a `return` that answered something that is not an object, once
    // awaited, is a TypeError.
    if (has_settled && !settled.is_object_like()) {
        js_throw_type_error("Iterator result " + js_describe_thrown(settled) + " is not an object");
    }
    return completion;
}

std::vector<JsValue> js_iterable_to_vector(const JsValue& iterable) {
    std::vector<JsValue> out;
    auto collect = [&](const JsValue& v) {
        out.push_back(v);
        return true;
    };
    const bool is_string = iterable.type == JsType::String;
    bool direct = js_iterates_as_builtin(iterable);
    // The lookup, the loop and the snapshot can each run script (a getter, a
    // proxy), and a collection there must see the iterable, the method and
    // the entries read so far — none of them is on a stack the heap scans.
    JsValue method = JsValue::make_undefined();
    WalkRoots roots({&iterable, &method}, {&out});
    if (!direct) {
        if (!js_iterator_method(iterable, method)) throw_not_iterable(iterable);
        direct = method_is_installed(iterable, method);
    }
    if (!direct) {
        iterate_with(iterable, method, collect);
    } else if (is_string) {
        visit_code_points(iterable, collect);
    } else {
        // Nothing runs between the first element and the last: one copy.
        // The iterator reads every place, so a hole is handed on as
        // `undefined`: spread and `Array.from` turn holes into elements.
        out = iterable.array_snapshot();
    }
    return out;
}

bool js_transfer_list_of(const JsValue& iterable, const JsValue& method, std::vector<JsValue>& out) {
    // Node's own loop, for a transfer list: what is not an object, or not
    // callable, ends the walk with no list instead of a TypeError, and the
    // entries read so far are dropped. `iterate_with` above stays the
    // language's loop — `for…of`, spread and `Array.from` keep 7.4.3's
    // TypeErrors — so this one is written out beside it, and only the two
    // transfer-list readers call it.
    if (method_is_installed(iterable, method)) {
        // An array or a string the realm still iterates itself: its iterator
        // would answer the same, so none is made.
        std::vector<JsValue> entries;
        // The snapshot reads each place as `a[i]` reads it, and a getter
        // there runs script; the entries read so far are rooted while it does
        // (finding 897).
        WalkRoots snapshot_roots({&iterable, &method}, {&entries});
        if (iterable.type == JsType::String) {
            auto collect = [&](const JsValue& v) {
                entries.push_back(v);
                return true;
            };
            visit_code_points(iterable, collect);
            out = std::move(entries);
        } else {
            out = iterable.array_snapshot();
        }
        return true;
    }
    // The method's body and every `next()` run script, and a collection at a
    // statement inside one of them must still see the iterator, `next` and
    // the entries read so far: they live only in these locals (finding 897).
    JsValue iterator = JsValue::make_undefined();
    JsValue next = JsValue::make_undefined();
    std::vector<JsValue> entries;
    WalkRoots roots({&iterable, &method, &iterator, &next}, {&entries});
    iterator = method.call_with_this(iterable, {});
    if (!iterator.is_object_like()) return false;
    // Read once, before the first step, as Node reads it.
    next = iterator.get_property("next");
    if (!next.is_function()) return false;
    while (true) {
        JsValue step = js_call(next, iterator, {});
        if (!step.is_object_like()) return false;
        if (step.get_property("done").is_truthy()) break;
        entries.push_back(step.get_property("value"));
    }
    out = std::move(entries);
    return true;
}

std::vector<std::string> js_for_in_keys(const JsValue& subject) {
    // Enumerable string keys: own first, then inherited, each once, with own
    // non-enumerable keys shadowing inherited enumerable ones.
    std::vector<std::string> keys;
    if (subject.is_nullish()) return keys;
    std::unordered_set<std::string> seen;
    std::vector<std::string> cross_keys;
    const bool cross_origin = litebird::dom::cross_origin_own_keys(subject, true, cross_keys);
    if (cross_origin) {
        for (const auto& key : cross_keys) seen.insert(key);
        for (const auto& key : cross_keys) {
            if (!key.empty() && key.find_first_not_of("0123456789") == std::string::npos) {
                keys.push_back(key);
            }
        }
    } else {
        for (const auto& key : subject.own_keys(true)) {
            seen.insert(key);
        }
        for (auto& key : subject.own_keys(false)) keys.push_back(std::move(key));
    }
    int guard = 0;
    for (JsObject* proto = (cross_origin || subject.type == JsType::String) ? nullptr
                           : subject.prototype_object();
         proto && guard < kMaxPrototypeChain; proto = proto->prototype, ++guard) {
        JsValue holder = JsValue::make_object(proto);
        std::vector<std::string> all = holder.own_keys(true);
        for (auto& key : holder.own_keys(false)) {
            if (seen.count(key)) continue;
            keys.push_back(std::move(key));
        }
        for (auto& key : all) seen.insert(std::move(key));
    }
    return keys;
}

// ---------------------------------------------------------------------------
// Built-in definition helpers
// ---------------------------------------------------------------------------

namespace {
thread_local JsIntrinsics* t_current_realm = nullptr;
/// The realm the innermost call will give back (CallRealmScope), so a step
/// that belongs to the caller's realm can name it while the callee's is
/// current. Restored with the scope, so a nested call sees its own caller.
thread_local JsIntrinsics* t_caller_realm = nullptr;

JsIntrinsics& default_realm() {
    // Leaked on purpose: values created in it may be destroyed by static
    // destructors that run in an unknown order.
    static JsIntrinsics* realm = new JsIntrinsics();
    return *realm;
}
}  // namespace

JsValue js_make_native(const char* name, int length, JsValue::NativeFn fn) {
    JsValue v = JsValue::make_native_function(std::move(fn));
    // §10.2.4/§10.2.5 define `length` before `name`, and the order is
    // observable: `Object.getOwnPropertyNames(Math.max)` is
    // ["length","name"] in a browser. (A script function's order is set in
    // JsEval.cpp and was already right.)
    v.define_property("length", JsValue::make_number(length), PropertyMap::Configurable);
    v.define_property("name", JsValue::make_string(name), PropertyMap::Configurable);
    // §10.2.4 [[Realm]]: the realm that is current while this function is
    // made — the realm being installed, for a built-in — so
    // GetFunctionRealm (JsValue::function_realm) can answer for it when a
    // default prototype has to come from this function's realm. No current
    // realm (a realm's own constructor, before it installs) records none:
    // asking get() there would re-enter the realm that is being made.
    if (t_current_realm) v.record_realm(t_current_realm);
    return v;
}

void js_mark_as_method(JsValue& function) {
    // A MethodDefinition is an ordinary function object with no [[Construct]]:
    // there is no way to write `new` in front of one in the language, and none
    // in front of a built-in method either. `js_make_native` takes every native
    // for a constructor unless its cell says otherwise, so a method says so.
    if (JsObject* cell = function.function_cell()) cell->not_constructor = true;
}

JsValue js_make_method(const char* name, int length, JsValue::NativeFn fn) {
    JsValue method = js_make_native(name, length, std::move(fn));
    js_mark_as_method(method);
    return method;
}

JsValue JsValue::make_html_dda() {
    // The [[IsHTMLDDA]] exotic object behind `document.all` (HTML Standard,
    // "The document.all object"): an ordinary callable with masquerades.
    // Calling it, with any this and any arguments, returns null -- the
    // annexB `emulates-undefined` files measure exactly that null (a
    // String.prototype.matchAll that calls its matcher gets null back).
    // It is not a constructor: `class C extends document.all` is a
    // TypeError before `prototype` is ever read. The remaining
    // masquerades live where the operations live: typeof "undefined"
    // (js_typeof), falsy (JsValue::is_truthy), and `==` only with null,
    // undefined and itself (js_loose_equals). SameValue and `===` do not
    // masquerade: Object.is(document.all, undefined) is false.
    JsValue v = js_make_method("", 0, [](const std::vector<JsValue>&) {
        return JsValue::make_null();
    });
    v.mark_html_dda();
    return v;
}

void install_error_stack_accessor(JsIntrinsics& realm) {
    // The standard says nothing about `stack`; this is the de-facto shape the
    // test262 suite pins down, and what V8 and JavaScriptCore expose. It is an
    // accessor on Error.prototype, and an error instance carries no own `stack`
    // until one is assigned to it.
    //
    // `get` answers from the [[ErrorData]] slot alone (ObjectClass::Error), so
    // it works for an instance whose own `stack` shadows this one, for one
    // built through a foreign new.target, and for a cross-realm instance: the
    // slot is found on the receiver, not through the prototype chain. Anything
    // without the slot -- a plain object, Error.prototype itself, a proxy --
    // answers undefined; a primitive receiver throws.
    //
    // `set` is SetterThatIgnoresPrototypeProperties: it refuses a value that is
    // not a string, refuses to write on Error.prototype itself (the property
    // there is this accessor, and replacing it would break every error), and
    // otherwise defines an ordinary own data property on the receiver. Set on
    // the receiver rather than on the root object, so a frozen or non-writable
    // own `stack` throws instead of silently doing nothing.
    JsValue getter = js_make_method("get stack", 0, [](const std::vector<JsValue>&) {
        JsValue receiver = JsValue::current_this();
        if (!receiver.is_object_like()) {
            js_throw_type_error("get Error.prototype.stack called on non-object");
        }
        JsObject* cell = receiver.object_val;
        if (!cell || (cell->klass != ObjectClass::Error && cell->klass != ObjectClass::DOMException)) return JsValue::make_undefined();
        return JsValue::make_string(js_error_stack_text(receiver));
    });
    // The home object is this realm's %Error.prototype%, captured here: the
    // SameValue check below is against the prototype this accessor was
    // installed on, not the current realm's. Asking JsIntrinsics::get()
    // instead made realm A's setter, called on realm B's Error.prototype,
    // miss the check, find realm B's own accessor, and call realm B's setter
    // on itself without end -- a RangeError where a TypeError belongs.
    JsObject* home = realm.error_protos[static_cast<int>(JsErrorKind::Error)];
    JsObject* type_error_proto = realm.error_protos[static_cast<int>(JsErrorKind::TypeError)];
    JsValue setter = js_make_method("set stack", 1, [home, type_error_proto](const std::vector<JsValue>& args) {
        // Every refusal here is this setter's realm's TypeError: the error is
        // made to carry this realm's %TypeError.prototype% whatever realm the
        // caller sits in (js_throw_type_error alone would take the current
        // realm's, and a cross-realm call would throw the wrong realm's error).
        auto fail = [type_error_proto](const std::string& message) {
            js_throw_type_error(message, type_error_proto);
        };
        JsValue receiver = JsValue::current_this();
        if (!receiver.is_object_like()) {
            fail("set Error.prototype.stack called on non-object");
        }
        const JsValue& value = js_arg(args, 0);
        if (value.type != JsType::String) {
            fail("Error.prototype.stack must be assigned a string");
        }
        // Step 3 of SetterThatIgnoresPrototypeProperties: the root object's
        // `stack` is this accessor, and replacing it would take the accessor
        // away from every error there is. An assignment to it throws, always.
        if (receiver.object_val && receiver.object_val == home) {
            fail("Cannot assign to Error.prototype.stack");
        }
        // A proxy receiver goes the spec's whole way round (steps 3-5 of
        // SetterThatIgnoresPrototypeProperties): [[GetOwnProperty]] answers
        // whether an own `stack` is there, and the write is then either
        // CreateDataPropertyOrThrow ([[DefineOwnProperty]], throwing when the
        // trap refuses) or [[Set]] with Throw=true. The fast path below
        // writes the receiver cell's own map directly, which no trap sees.
        if (js_value_is_proxy(receiver)) {
            if (js_proxy_get_own_property_descriptor(receiver, "stack").is_undefined()) {
                JsValue descriptor = JsValue::make_object();
                descriptor.set_property("value", value);
                descriptor.set_property("writable", JsValue::make_boolean(true));
                descriptor.set_property("enumerable", JsValue::make_boolean(true));
                descriptor.set_property("configurable", JsValue::make_boolean(true));
                js_proxy_define_descriptor(receiver, "stack", descriptor, /*should_throw=*/true);
            } else if (!js_set_with_receiver(receiver.property_cell(false), "stack", value, receiver)) {
                fail("Cannot set property stack");
            }
            return JsValue::make_undefined();
        }
        // The rest is `? receiver.[[Set]]("stack", v, receiver)`, written out:
        // set_property() creates the property on the receiver when the lookup
        // finds nothing, but it answers false rather than throwing when the
        // receiver refuses (not writable, not extensible), and the setter has
        // to throw. Where the own `stack` already is an accessor, its setter
        // gets the value and the descriptor is left alone.
        if (JsObject* cell = receiver.property_cell(true)) {
            PropertyMap* map = &cell->properties;
            auto it = map->find("stack");
            if (it == map->end()) {
                if (!cell->extensible || cell->frozen) {
                    fail("Cannot add property stack, object is not extensible");
                }
                (*map)["stack"] = value;
                return JsValue::make_undefined();
            }
            if (it->flags & PropertyMap::Accessor) {
                if (!it->setter || !it->setter->is_function()) {
                    fail("Cannot set property stack which has only a getter");
                }
                it->setter->call_with_this(receiver, {value});
                return JsValue::make_undefined();
            }
            if (cell->frozen || !(it->flags & PropertyMap::Writable)) {
                fail("Cannot assign to read only property 'stack'");
            }
            it->second = value;
            return JsValue::make_undefined();
        }
        if (!receiver.set_property("stack", value)) {
            fail("Cannot set property stack");
        }
        return JsValue::make_undefined();
    });

    JsObject* proto = realm.error_protos[static_cast<int>(JsErrorKind::Error)];
    auto& entry = proto->properties.entry("stack");
    entry.second = getter;
    entry.setter = std::make_shared<JsValue>(setter);
    entry.flags = PropertyMap::Configurable | PropertyMap::Accessor;
    proto->has_accessors = true;
}

void js_define_method(JsObject* object, const char* name, int length, JsValue::NativeFn fn) {
    auto& entry = object->properties.entry(name);
    entry.second = js_make_method(name, length, std::move(fn));
    entry.flags = PropertyMap::Hidden;
}

void js_define_method(JsValue& object, const char* name, int length, JsValue::NativeFn fn) {
    object.define_property(name, js_make_method(name, length, std::move(fn)), PropertyMap::Hidden);
}

void js_define_hidden(JsObject* object, const std::string& name, JsValue value) {
    auto& entry = object->properties.entry(name);
    entry.second = std::move(value);
    entry.flags = PropertyMap::Hidden;
}

void js_define_getter(JsObject* object, const char* name, JsValue::NativeFn getter) {
    JsValue getter_fn = js_make_native(name, 0, std::move(getter));
    // An accessor function has no [[Construct]]: `new` in front of a getter is
    // a TypeError in every engine, and the refusal has to come from the
    // construction path rather than from the getter's own body, which is what
    // answered before this mark was set (a getter run with an undefined
    // receiver threw its own "incompatible receiver" error instead).
    getter_fn.mark_not_constructor();
    auto& entry = object->properties.entry(name);
    entry.second = std::move(getter_fn);
    entry.setter.reset();
    entry.flags = PropertyMap::Configurable | PropertyMap::Accessor;
    object->has_accessors = true;
}

JsValue js_object_value(JsObject* object) {
    return JsValue::make_object(object);
}

// ---------------------------------------------------------------------------
// Intrinsics
// ---------------------------------------------------------------------------

JsIntrinsics::JsIntrinsics() {
    note_intrinsics_alive(this);
    // Only allocation happens here. Built-in methods are added by install(),
    // because installing them creates objects, and creating an object needs
    // these prototypes to exist already.
    // The one function made below belongs to this realm, so this realm is
    // the current one while it is made — as install() makes it later.
    struct MakeCurrent {
        JsIntrinsics* prev;
        MakeCurrent(JsIntrinsics* self) : prev(t_current_realm) { t_current_realm = self; }
        ~MakeCurrent() { t_current_realm = prev; }
    } make_current{this};
    auto& heap = Heap::default_heap();
    auto make = [&](JsObject* parent) {
        JsObject* obj = heap.allocate_object();
        obj->prototype = parent;
        return obj;
    };
    object_proto = make(nullptr);
    function_proto = make(object_proto);
    // Function.prototype is a function itself: it takes anything and returns
    // undefined. So the prototype of every function is a function, `typeof
    // Object.getPrototypeOf(f)` says so, and the cell knows its function the
    // way the cell of a parent class does (JsValue::as_prototype).
    // It is not a constructor: `new Function.prototype()` throws, and so does
    // `super()` in a class that extends null, whose parent is this function.
    {
        JsValue function = js_make_native("", 0, [](const std::vector<JsValue>&) { return JsValue::make_undefined(); });
        function.function_cell(function_proto);
        function_proto->set_function_value(function);
        function_proto->not_constructor = true;
    }
    // The two function kinds (§27.3.3.2, §20.2.3.2). Each is a function
    // itself — `typeof Object.getPrototypeOf(async function () {})` is
    // "function" — and neither is a constructor: `new (async function () {})`
    // is a TypeError because the function has no [[Construct]], and the
    // prototype object must not be one either.
    // Each kind's prototype is a *callable object*, not a language function:
    // Node says `typeof Object.getPrototypeOf(async function () {})` is
    // "object" while `typeof p.call` is "function", and it has no
    // [[FunctionKind]] of its own. So it is an ordinary object here, and the
    // callability is not modelled — nothing in the standard's own pages
    // reaches for it.
    auto make_function_kind = [&]() {
        JsObject* obj = make(function_proto);
        // Not `ObjectClass::Function`: that class is how `make_object` finds a
        // function's cell (`obj->function_value()`), and these objects have no
        // function behind them. With the class set but no value, make_object
        // answered a JsValue of type Object with a *null* object_val, and
        // whatever reached the prototype that way dereferenced it.
        return obj;
    };
    async_function_proto = make_function_kind();
    generator_function_proto = make_function_kind();
    async_generator_function_proto = make_function_kind();
    array_proto = make(object_proto);
    array_proto->is_array = true;
    array_proto->klass = ObjectClass::Array;
    // §20.1.3.7, §19.3.2, §20.4.3 and §20.5.1.2: the wrapper prototypes are
    // themselves wrapper *objects* — `Number.prototype` is a Number object
    // whose [[NumberData]] is +0, `Boolean.prototype` a Boolean object whose
    // [[BooleanData]] is false, `String.prototype` a String object whose
    // [[StringData]] is "" and `Symbol.prototype` a Symbol object with no
    // [[SymbolData]]. Without the slot every method they own threw on the
    // receiver it was invoked on by default: `Number.prototype + 0`, and so
    // `Number.prototype.toFixed(2)`, `String.prototype.charAt(0)` and
    // `JSON.stringify(Number.prototype)` were all a TypeError where every
    // other engine answers 0, "0.00", "" and 0. The slot is what
    // `js_wrapped_primitive` reads, so the class and the internal value are
    // both set here, at creation, rather than by any method that reads them.
    string_proto = make(object_proto);
    string_proto->klass = ObjectClass::String;
    string_proto->internal = std::make_shared<JsValue>(JsValue::make_string(""));
    // §22.1.3: a String object's `length` is an own, non-writable,
    // non-enumerable, non-configurable data property, and §20.4.3 makes
    // `String.prototype` the one whose value is 0. It is written here because
    // the character properties of a String object are computed from the slot
    // and only this one is stored.
    {
        auto& length = string_proto->properties.entry("length");
        length.second = JsValue::make_number(0);
        length.flags = 0;
    }
    number_proto = make(object_proto);
    number_proto->klass = ObjectClass::Number;
    number_proto->internal = std::make_shared<JsValue>(JsValue::make_number(0));
    boolean_proto = make(object_proto);
    boolean_proto->klass = ObjectClass::Boolean;
    boolean_proto->internal = std::make_shared<JsValue>(JsValue::make_boolean(false));
    symbol_proto = make(object_proto);
    symbol_proto->klass = ObjectClass::Symbol;
    // §20.5.1.2: `Symbol.prototype` has no [[SymbolData]] — it is not a Symbol
    // value — and carries `Symbol.toStringTag` so that Object.prototype's
    // brand answers "[object Symbol]".
    {
        auto& tag = symbol_proto->properties.entry("@@\x01toStringTag");
        tag.second = JsValue::make_string("Symbol");
        // §20.5.1.2's table: non-writable, non-enumerable, configurable.
        tag.flags = PropertyMap::Configurable;
    }
    // §32.6.4: BigInt.prototype is an ordinary object with no [[BigIntData]]
    // (`BigInt.prototype.valueOf()` refuses the receiver) — Plain, with the
    // tag that answers Object.prototype.toString's brand.
    bigint_proto = make(object_proto);
    {
        auto& tag = bigint_proto->properties.entry("@@\x01toStringTag");
        tag.second = JsValue::make_string("BigInt");
        tag.flags = PropertyMap::Configurable;
    }
    iterator_proto = make(object_proto);
    async_iterator_proto = make(object_proto);
    array_iterator_proto = make(iterator_proto);
    map_iterator_proto = make(iterator_proto);
    set_iterator_proto = make(iterator_proto);
    string_iterator_proto = make(iterator_proto);
    regexp_string_iterator_proto = make(iterator_proto);
    url_search_params_iterator_proto = make(iterator_proto);
    form_data_iterator_proto = make(iterator_proto);
    regexp_proto = make(object_proto);
    date_proto = make(object_proto);
    map_proto = make(object_proto);
    set_proto = make(object_proto);
    weakmap_proto = make(object_proto);
    weakset_proto = make(object_proto);
    weakref_proto = make(object_proto);
    finalization_registry_proto = make(object_proto);
    promise_proto = make(object_proto);
    error_protos[static_cast<int>(JsErrorKind::Error)] = make(object_proto);
    for (int i = 1; i < 7; ++i) error_protos[i] = make(error_protos[0]);

    for (JsObject* cell : {object_proto, function_proto, async_function_proto, generator_function_proto,
                           async_generator_function_proto,
                           array_proto, string_proto, number_proto,
                           boolean_proto, symbol_proto, bigint_proto, iterator_proto, async_iterator_proto,
                           array_iterator_proto,
                           map_iterator_proto, set_iterator_proto, string_iterator_proto,
                           regexp_string_iterator_proto, url_search_params_iterator_proto,
                           form_data_iterator_proto, regexp_proto, date_proto,
                           map_proto, set_proto, weakmap_proto, weakset_proto, weakref_proto,
                           finalization_registry_proto, promise_proto}) {
        m_roots.push_back(JsValue::make_object(cell));
    }
    for (JsObject* cell : error_protos) m_roots.push_back(JsValue::make_object(cell));

    // The collector frees anything it cannot reach, and nothing else points at
    // these: they are roots for as long as the realm exists.
    heap.add_root_provider(this, [this](std::vector<JsValue*>& roots) {
        for (auto& value : m_roots) roots.push_back(&value);
        for (auto& value : intl_roots) roots.push_back(&value);
        for (auto& entry : globals) roots.push_back(&entry.second);
        for (auto& entry : template_cache) roots.push_back(&entry.second.object);
        roots.push_back(&array_iterator_method);
        roots.push_back(&string_iterator_method);
    });
}

JsIntrinsics::~JsIntrinsics() {
    Heap::default_heap().remove_root_provider(this);
    if (t_current_realm == this) t_current_realm = nullptr;
    note_intrinsics_gone(this);
}

void JsIntrinsics::add_global(const std::string& name, JsValue value) {
    for (auto& entry : globals) {
        if (entry.first == name) {
            entry.second = std::move(value);
            return;
        }
    }
    globals.emplace_back(name, std::move(value));
}

const JsValue* JsIntrinsics::find_global(const std::string& name) const {
    for (const auto& entry : globals) {
        if (entry.first == name) return &entry.second;
    }
    return nullptr;
}

void JsIntrinsics::install() {
    std::lock_guard<std::recursive_mutex> lock(m_install_mutex);
    if (m_ready.load() || m_installing) return;
    m_installing = true;

    // Objects the installers create (Math, JSON, every function) must get this
    // realm's prototypes, so it is the current realm while they run.
    JsIntrinsics* previous = t_current_realm;
    t_current_realm = this;

    install_object_builtins(*this);
    install_error_builtins(*this);
    // After the constructors: the accessor needs realm.error_protos[Error].
    install_error_stack_accessor(*this);
    install_array_builtins(*this);
    // Each Web IDL iterable interface has its own iterator prototype, tag,
    // and brand. Web IDL's next operation is enumerable (unlike JS built-ins).
    js_install_iterator_prototype(regexp_string_iterator_proto, "RegExp String Iterator");
    js_install_iterator_prototype(url_search_params_iterator_proto, "URLSearchParams Iterator");
    js_install_iterator_prototype(form_data_iterator_proto, "FormData Iterator");
    url_search_params_iterator_proto->properties.entry("next").flags |= PropertyMap::Enumerable;
    form_data_iterator_proto->properties.entry("next").flags |= PropertyMap::Enumerable;
    install_string_builtins(*this);
    // What js_iterate() compares with: see js_iterates_as_builtin().
    array_iterator_method = js_object_value(array_proto).get_property(kIteratorKey);
    string_iterator_method = js_object_value(string_proto).get_property(kIteratorKey);
    array_iterator_next = js_object_value(array_iterator_proto).get_property("next");
    string_iterator_next = js_object_value(string_iterator_proto).get_property("next");
    install_number_builtins(*this);
    install_bigint_builtins(*this);
    install_collection_builtins(*this);
    install_regexp_builtins(*this);
    install_date_builtins(*this);
    install_json_builtins(*this);
    install_promise_builtins(*this);
    install_proxy_builtins(*this);

    t_current_realm = previous;
    m_ready.store(true);
}

void JsIntrinsics::set_current(JsIntrinsics* realm) {
    t_current_realm = realm;
}

JsIntrinsics* JsIntrinsics::current() {
    return t_current_realm;
}

CallRealmScope::CallRealmScope(JsIntrinsics* realm)
    : m_previous(t_current_realm), m_previous_caller(t_caller_realm) {
    t_caller_realm = m_previous;
    // A function of a realm whose interpreter is gone is still a value — a
    // method a page saved from a frame, a callback whose document was removed
    // — and its realm is not one to make current: the errors the call throws
    // are made in it, and reading its intrinsics after they were freed is a
    // read of freed memory (suite 1,345's saved `setLineDash`).
    if (realm && realm != m_previous && js_intrinsics_alive(realm)) t_current_realm = realm;
}

CallRealmScope::~CallRealmScope() {
    t_current_realm = m_previous;
    t_caller_realm = m_previous_caller;
}

JsIntrinsics* js_caller_realm() {
    return t_caller_realm;
}

JsIntrinsics& JsIntrinsics::get() {
    // A realm can be made current again after it died — a call scope
    // restoring the realm it remembered, a saved native operation entered
    // from C++ after its interpreter went (suite 1345) — and the
    // destructor's clearing above cannot see a resurrection that happens
    // after it ran. So current is asked, not trusted: a dead one is
    // dropped and the default realm stands in, as a null has always meant.
    if (t_current_realm && js_intrinsics_alive(t_current_realm)) return *t_current_realm;
    t_current_realm = nullptr;
    JsIntrinsics& realm = default_realm();
    if (!realm.m_ready.load(std::memory_order_acquire)) realm.install();
    return realm;
}

} // namespace litebird
