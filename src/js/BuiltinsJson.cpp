// JSON.parse and JSON.stringify (ECMA-262 25.5).

#include "litebird/js/JsBuiltins.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/DomBindings.hpp"
#include "litebird/common/StackLimit.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string_view>
#include <unordered_set>

namespace litebird {

namespace {

using Args = const std::vector<JsValue>&;

// ---------------------------------------------------------------------------
// Parsing
// ---------------------------------------------------------------------------

/// The text a value was written as, for §25.5.1's reviver context.
///
/// It is the slice of the source between the value's first and last character,
/// so a number keeps `1.0` and `-0` and a string keeps its escapes. A span
/// rather than a copy: the parse holds a `std::string` that outlives every
/// entry of the map (the caller's `text` lives until `internalize` returns),
/// and the string is only built when a reviver actually reads `source`.
/// An object or an array has no `source` at all: §25.5.1's Record is only made
/// for a value that is not an Object, which is what `primitive` records.
struct ParsedSource {
    std::string_view text;   ///< empty when the value is an object or an array
    bool primitive{false};
    /// The value the slot held when the parse put it there. The reviver walk
    /// serves a span only while the value it is about to visit is still this
    /// one: a reviver that replaces `holder[k]` forward — during an earlier
    /// key's visit — makes the walk read a value the parse never made, and
    /// its context then says nothing (test262 `reviver-forward-modifies-object`;
    /// Node v22.22.3 answers `undefined` for the replaced key and its children).
    JsValue value;
};

/// Where a value was written, keyed by the holder it is read from and the key
/// it is read under — which is the pair `InternalizeJSONProperty` walks by, and
/// is what a primitive needs: it has no identity of its own to key on, and the
/// property that holds it does.
///
/// A side table rather than a slot on each value: the parser makes ordinary
/// objects and arrays, and a field on every `JsObject` for a feature only
/// `JSON.parse` uses would be paid for by the whole engine. The entries live
/// until the call returns.
using SourceKey = std::pair<const void*, std::string>;
using SourceMap = std::map<SourceKey, ParsedSource>;

/// §25.5.2's InternalizeJSONProperty, with the context of §25.5.1.
///
/// `source` is the text this value was written as, or null for an object or an
/// array. §25.5.1 makes the context a Record with one field, `source`, and
/// §25.5.5 step 9 builds it as `OrdinaryObjectCreate(%Object.prototype%)` with
/// `CreateDataPropertyOrThrow`, which is what the descriptor below is.
class JsonParser {
public:
    /// `record_sources` is false for a parse without a reviver: the spans are
    /// only read by the reviver walk, so §25.5.5's step order — ToString,
    /// then IsCallable, then the parse — lets the parser skip them entirely.
    /// A 2.1 MB document (200,000 primitives) parsed without one measured
    /// 4,570 ms for ten parses with the recording on and about 1,900 ms
    /// without; a parse with a reviver keeps the recording and is unchanged.
    explicit JsonParser(const std::string& text, bool record_sources = true)
        : m_text(text), m_record(record_sources) {}

    /// Parses the whole text with an explicit stack, never the native one.
    ///
    /// A document nests as deeply as its text is long, and the browser takes a
    /// million levels (Chromium 158 parses `[`×1,000,000 + `]`×1,000,000 in
    /// 145 ms): the containers under construction are kept in a `Frame` vector
    /// and the recursive descent this parser used to be is one loop —
    /// Phase 1573, finding 1573.
    JsValue parse() {
        struct Frame {
            JsValue holder;
            char kind;          ///< '{' or '['
            std::string key;    ///< the object's pending key
            bool has_key{false};
        };
        std::vector<Frame> stack;
        JsValue result;
        bool done = false;

        // Puts a finished value where it belongs: into the innermost container,
        // or out as the root, and remembers the text it was written as.
        const auto attach = [&](const JsValue& value, const ParsedSource& source) {
            if (stack.empty()) {
                result = value;
                m_root_source = source;
                done = true;
                return;
            }
            Frame& frame = stack.back();
            if (frame.kind == '[') {
                const size_t index = frame.holder.object_val->array_elements.size();
                frame.holder.object_val->array_elements.push_back(value);
                remember(frame.holder, std::to_string(index), source);
            } else {
                frame.holder.define_property(frame.key, value, PropertyMap::Default);
                remember(frame.holder, frame.key, source);
            }
        };

        while (!done) {
            skip_space();
            if (m_pos >= m_text.size()) fail();
            // An object's key, and its colon, come before its value.
            if (!stack.empty() && stack.back().kind == '{' && !stack.back().has_key) {
                if (m_text[m_pos] != '"') fail();
                stack.back().key = parse_string();
                stack.back().has_key = true;
                skip_space();
                if (m_pos >= m_text.size() || m_text[m_pos] != ':') fail();
                ++m_pos;
                skip_space();
                if (m_pos >= m_text.size()) fail();
            }
            const size_t start = m_pos;
            const char first = m_text[m_pos];
            if (first == '[' || first == '{') {
                JsValue holder = first == '[' ? JsValue::make_array() : JsValue::make_object();
                ++m_pos;
                skip_space();
                if (m_pos >= m_text.size()) fail();
                if ((first == '[' && m_text[m_pos] == ']') || (first == '{' && m_text[m_pos] == '}')) {
                    ++m_pos;            // `[]` and `{}` are complete values at once
                } else {
                    stack.push_back(Frame{holder, first, {}, false});
                    continue;           // the value is the container's first child
                }
                attach(holder, ParsedSource{{}, false, holder});
            } else {
                JsValue value = parse_primitive(first);
                // A primitive keeps the text it was written as; a container has
                // no `source` at all (§25.5.1 makes a Record only for a value
                // that is not an Object).
                attach(value, ParsedSource{std::string_view(m_text).substr(start, m_pos - start), true, value});
            }
            if (done) break;
            // A value is in place: take what follows it, ending every container
            // that ends here — `[[[]]]` ends three.
            while (true) {
                skip_space();
                if (m_pos >= m_text.size()) fail();
                const char next = m_text[m_pos];
                if (next == ',') {
                    ++m_pos;
                    if (stack.back().kind == '{') stack.back().has_key = false;
                    break;
                }
                const char kind = stack.back().kind;
                if ((kind == '[' && next == ']') || (kind == '{' && next == '}')) {
                    ++m_pos;
                    JsValue finished = stack.back().holder;
                    stack.pop_back();
                    attach(finished, ParsedSource{{}, false, finished});
                    if (done) break;
                    continue;
                }
                fail();
            }
        }
        // §25.5.5 reads one value: `1 2`, `[1]x` and `nulll` are not JSON.
        skip_space();
        if (m_pos != m_text.size()) fail();
        return result;
    }

    /// The source of the root value, read after `parse()`.
    const ParsedSource& root_source() const { return m_root_source; }

private:
    [[noreturn]] void fail() const {
        if (m_pos >= m_text.size()) {
            js_throw_error(JsErrorKind::SyntaxError, "Unexpected end of JSON input");
        }
        // Report the offending character, taking care not to split a UTF-8 sequence.
        size_t len = 1;
        unsigned char c = static_cast<unsigned char>(m_text[m_pos]);
        if (c >= 0xF0) len = 4; else if (c >= 0xE0) len = 3; else if (c >= 0xC0) len = 2;
        js_throw_error(JsErrorKind::SyntaxError, "Unexpected token '" + m_text.substr(m_pos, len) +
                                                     "' in JSON at position " + std::to_string(m_pos));
    }

    void skip_space() {
        while (m_pos < m_text.size()) {
            char c = m_text[m_pos];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') ++m_pos;
            else break;
        }
    }

    bool consume_literal(const char* literal) {
        size_t n = std::char_traits<char>::length(literal);
        if (m_text.compare(m_pos, n, literal) != 0) return false;
        m_pos += n;
        return true;
    }

    /// Everything a value can be that is not a container: `parse` has already
    /// handled `[` and `{`, and this keeps the text it was written as.
    JsValue parse_primitive(char first) {
        switch (first) {
            case '"': return JsValue::make_string(parse_string());
            case 't': if (consume_literal("true")) return JsValue::make_boolean(true); fail();
            case 'f': if (consume_literal("false")) return JsValue::make_boolean(false); fail();
            case 'n': if (consume_literal("null")) return JsValue::make_null(); fail();
            default: return parse_number();
        }
    }

    JsValue parse_number() {
        size_t start = m_pos;
        if (m_pos < m_text.size() && m_text[m_pos] == '-') ++m_pos;
        if (m_pos >= m_text.size()) fail();
        if (m_text[m_pos] == '0') {
            ++m_pos;                                   // a leading zero stands alone
        } else if (m_text[m_pos] >= '1' && m_text[m_pos] <= '9') {
            while (m_pos < m_text.size() && std::isdigit(static_cast<unsigned char>(m_text[m_pos]))) ++m_pos;
        } else {
            fail();
        }
        if (m_pos < m_text.size() && m_text[m_pos] == '.') {
            ++m_pos;
            if (m_pos >= m_text.size() || !std::isdigit(static_cast<unsigned char>(m_text[m_pos]))) fail();
            while (m_pos < m_text.size() && std::isdigit(static_cast<unsigned char>(m_text[m_pos]))) ++m_pos;
        }
        if (m_pos < m_text.size() && (m_text[m_pos] == 'e' || m_text[m_pos] == 'E')) {
            ++m_pos;
            if (m_pos < m_text.size() && (m_text[m_pos] == '+' || m_text[m_pos] == '-')) ++m_pos;
            if (m_pos >= m_text.size() || !std::isdigit(static_cast<unsigned char>(m_text[m_pos]))) fail();
            while (m_pos < m_text.size() && std::isdigit(static_cast<unsigned char>(m_text[m_pos]))) ++m_pos;
        }
        return JsValue::make_number(std::strtod(m_text.substr(start, m_pos - start).c_str(), nullptr));
    }

    unsigned read_hex4() {
        unsigned value = 0;
        for (int i = 0; i < 4; ++i) {
            if (m_pos >= m_text.size()) fail();
            char c = m_text[m_pos];
            int digit = (c >= '0' && c <= '9') ? c - '0'
                      : (c >= 'a' && c <= 'f') ? c - 'a' + 10
                      : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1;
            if (digit < 0) fail();
            value = value * 16 + static_cast<unsigned>(digit);
            ++m_pos;
        }
        return value;
    }

    std::string parse_string() {
        ++m_pos;        // opening quote
        std::string out;
        while (true) {
            if (m_pos >= m_text.size()) fail();
            unsigned char c = static_cast<unsigned char>(m_text[m_pos]);
            if (c == '"') {
                ++m_pos;
                return out;
            }
            if (c < 0x20) fail();              // raw control characters are not allowed
            if (c != '\\') {
                out += static_cast<char>(c);
                ++m_pos;
                continue;
            }
            ++m_pos;
            if (m_pos >= m_text.size()) fail();
            char esc = m_text[m_pos++];
            switch (esc) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': {
                    uint32_t cp = read_hex4();
                    // Join a surrogate pair written as two escapes.
                    if (cp >= 0xD800 && cp <= 0xDBFF && m_pos + 1 < m_text.size() &&
                        m_text[m_pos] == '\\' && m_text[m_pos + 1] == 'u') {
                        size_t save = m_pos;
                        m_pos += 2;
                        uint32_t low = read_hex4();
                        if (low >= 0xDC00 && low <= 0xDFFF) cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                        else m_pos = save;
                    }
                    js_append_code_point(out, cp);
                    break;
                }
                default:
                    --m_pos;
                    fail();
            }
        }
    }

    const std::string& m_text;
    size_t m_pos{0};
public:
    /// The spans recorded so far, keyed by the holder and key each value was
    /// found under. Handed to the reviver walk by `take_sources`.
    SourceMap take_sources() { return std::move(m_sources); }
private:
    /// Records the value just parsed under the holder it has been put into.
    /// A duplicate key's span is the **last** one recorded, because the
    /// property the reviver walks holds the last writer's value: the
    /// reviver is visited once per property, with that value, and its
    /// context says what *that* value was written as. Node v22.22.3
    /// measured: `{"a":1,"a":22}` gives value 22 with source "22";
    /// `{"a":null,"a":5}` gives 5 with "5"; three duplicates keep the
    /// third. (Phase 471 asserted the first and cited this same Node —
    /// finding 541 has the probes.) A discarded earlier object leaves its
    /// spans keyed by its own identity, which no walk visits.
    void remember(const JsValue& holder, const std::string& key, const ParsedSource& source) {
        if (!m_record) return;
        if (const void* id = holder.identity()) {
            m_sources[SourceKey{id, key}] = source;
        }
    }
    SourceMap m_sources;
    ParsedSource m_root_source;
    bool m_record{true};
};

JsValue internalize(JsValue holder, const std::string& key, const JsValue& reviver,
                    const SourceMap& sources, bool source_eligible) {
    if (stack_is_exhausted()) js_throw_range_error("JSON is nested too deeply");
    JsValue value = holder.get_property(key);
    const ParsedSource* source = nullptr;
    // A replaced ancestor has no child parse records. An object moved from
    // elsewhere in this parse must not recover them by its identity alone.
    if (const void* holder_id = holder.identity(); source_eligible && holder_id) {
        const auto found = sources.find(SourceKey{holder_id, key});
        // The span is the parse's, and it describes the value the parse put
        // here. A reviver that replaced the slot forward — during an earlier
        // key's visit — leaves the walk reading a value the parse never made,
        // and its context then says nothing. SameValue is required here:
        // replacing -0 with +0 (or the reverse) invalidates the source too.
        if (found != sources.end() && js_same_value(found->second.value, value))
            source = &found->second;
    }
    if (value.is_object_like() && !value.is_function()) {
        const auto visit_child = [&](const std::string& child) {
            JsValue revived = internalize(value, child, reviver, sources, source != nullptr);
            if (revived.is_undefined()) {
                value.delete_property(child);
            } else {
                // CreateDataProperty, not Set: do not invoke setters and reset
                // configurable properties to ordinary data attributes. False
                // definitions (non-configurable/non-extensible) are ignored;
                // an abrupt completion must still propagate.
                (void)js_create_data_property(value, child, revived);
            }
        };
        // InternalizeJSONProperty captures an array's length once, then Gets
        // every index, including holes and non-enumerable places. Extra named
        // properties do not participate. Arguments use array backing storage
        // here but are not arrays for the standard's IsArray test — and the
        // test is `? IsArray` (§7.2.2): a proxy of an array walks as one,
        // its length and every place through the traps, a revoked one throws.
        if (js_is_array_argument(value)) {
            // A genuine array's length is already an integral uint32, so its
            // LengthOfArrayLike needs no further clamping. Stream the keys:
            // materializing them all would allocate for even unvisited indices.
            const double declared_length = js_to_number(value.get_property("length"));
            const size_t length = declared_length > 0
                ? static_cast<size_t>(std::min(declared_length, 9007199254740991.0)) : 0;
            for (size_t index = 0; index < length; ++index) visit_child(std::to_string(index));
        } else {
            std::vector<std::string> keys;
            if (!litebird::dom::cross_origin_own_keys(value, false, keys)) keys = value.own_keys();
            for (const auto& child : keys) visit_child(child);
        }
    }
    JsValue context = JsValue::make_object();
    if (source && source->primitive) {
        // The one copy this parse makes of the value's text, and only because
        // the reviver is reading it: the parse kept a span (ParsedSource).
        context.define_property("source", JsValue::make_string(source->text), PropertyMap::Default);
    }
    return reviver.call_with_this(holder, {JsValue::make_string(key), value, context});
}

// ---------------------------------------------------------------------------
// Serialising
/// The text a `JSON.rawJSON` object carries, and whether `value` is one.
///
/// The slot is a real internal one, in the heap cell, not a property: a plain
/// object that happens to have `rawJSON` of its own is not one (Node says
/// `JSON.isRawJSON({rawJSON: "1"})` is false), nor is one that inherits the
/// name, nor one a script gives a `%`-prefixed property to. Only the object
/// `JSON.rawJSON` made has it, which is what §25.5.3.1's `[[IsRawJSON]]`
/// means by an internal slot.
struct RawJsonText {
    std::string text;
};

/// Whether `value` is an object `JSON.rawJSON` made.
bool is_raw_json(const JsValue& value) {
    // `internal` is a `shared_ptr<void>`: the owner names the concrete type,
    // which is why every other slot in the engine is read the same way — by
    // knowing what it holds. A cell that some other built-in made has a
    // different `internal`, and `rawJSON` of its own was never a slot.
    JsObject* cell = value.object_val;
    return cell != nullptr && static_cast<bool>(cell->internal) &&
           cell->raw_json_slot;
}

/// The text of a raw JSON object; the caller has checked `is_raw_json`.
const std::string& raw_json_text(const JsValue& value) {
    return static_cast<const RawJsonText*>(value.object_val->internal.get())->text;
}

/// §25.5.1.1's grammar, for the text `JSON.rawJSON` accepts.
///
/// The standard asks for a JSON *number*, `true`, `false`, `null` or a JSON
/// *string* — not an object and not an array — with no space around it.
/// `JsonParser` is not reused for the whole job: it reads any JSON value, so
/// it would accept `{}` and `[1]`, both of which Node refuses here ("Unexpected
/// token '{'"). It is not needed for the string case either, where the answer
/// is the quoted text as it stands.
bool raw_json_accepts(const std::string& text) {
    if (text.empty()) return false;
    if (text == "true" || text == "false" || text == "null") return true;
    // A JSON string: the escape grammar is `JsonParser`'s, and parsing the
    // whole text as one value is what holds it to it.
    if (text.front() == '"') {
        try {
            return JsonParser(text).parse().type == JsType::String;
        } catch (...) {
            return false;
        }
    }
    // A JSON number: `-?` `0` | `[1-9][0-9]*` (`.` `[0-9]+`)? (`[eE]` `[+-]?` `[0-9]+`)?
    // `+1`, `01`, `.5`, `5.`, `1e` and `Infinity` are the cases this rejects
    // and Node rejects too.
    size_t i = 0;
    if (text[i] == '-') ++i;
    if (i >= text.size()) return false;
    if (text[i] == '0') {
        ++i;                                    // a leading zero is the whole integer part
    } else if (text[i] >= '1' && text[i] <= '9') {
        while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) ++i;
    } else {
        return false;
    }
    if (i < text.size() && text[i] == '.') {
        ++i;
        const size_t digits = i;
        while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) ++i;
        if (i == digits) return false;          // `1.` is not a number
    }
    if (i < text.size() && (text[i] == 'e' || text[i] == 'E')) {
        ++i;
        if (i < text.size() && (text[i] == '+' || text[i] == '-')) ++i;
        const size_t digits = i;
        while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) ++i;
        if (i == digits) return false;          // `1e` is not a number
    }
    return i == text.size();                    // and nothing may follow it
}

// ---------------------------------------------------------------------------

void quote_into(std::string& out, std::string_view s) {
    static const char* hex = "0123456789abcdef";
    out += '"';
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    out += "\\u00";
                    out += hex[c >> 4];
                    out += hex[c & 15];
                } else if (c == 0xED && i + 2 < s.size() && static_cast<unsigned char>(s[i + 1]) >= 0xA0) {
                    // A lone surrogate (stored as three bytes) is written as an
                    // escape so the output stays well-formed.
                    unsigned unit = ((c & 0x0F) << 12) | ((static_cast<unsigned char>(s[i + 1]) & 0x3F) << 6) |
                                    (static_cast<unsigned char>(s[i + 2]) & 0x3F);
                    char buffer[8];
                    std::snprintf(buffer, sizeof(buffer), "\\u%04x", unit);
                    out += buffer;
                    i += 2;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    out += '"';
}

/// Which internal slot a wrapper object carries — the dispatch §25.5.2's
/// steps 4-5 make on `[[NumberData]]`, `[[StringData]]` and `[[BooleanData]]`,
/// and the replacer list's step 4 makes on `[[NumberData]]` and
/// `[[StringData]]` alone.
enum class WrapperKind { None, Number, String, Boolean, Symbol, BigInt };

WrapperKind wrapper_kind(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val) return WrapperKind::None;
    switch (value.object_val->klass) {
        case ObjectClass::Number: return WrapperKind::Number;
        case ObjectClass::String: return WrapperKind::String;
        case ObjectClass::Boolean: return WrapperKind::Boolean;
        case ObjectClass::Symbol: return WrapperKind::Symbol;
        case ObjectClass::BigInt: return WrapperKind::BigInt;
        default: return WrapperKind::None;
    }
}

class JsonWriter {
public:
    JsonWriter(const JsValue& replacer, const JsValue& space) {
        if (replacer.is_function()) {
            m_replacer = replacer;
        } else if (js_is_array_argument(replacer)) {
            // §25.5.2's PropertyList: `? IsArray(replacer)` opens the walk and
            // LengthOfArrayLike + Get read it — a proxy of an array names the
            // properties its get trap answers for (Node v22.22.3 reads a
            // length of 2 from the trap and nothing else), and a revoked one
            // throws from the IsArray.
            m_has_allow_list = true;
            const double declared_length = js_to_number(replacer.get_property("length"));
            const size_t length = declared_length > 0
                ? static_cast<size_t>(std::min(declared_length, 9007199254740991.0)) : 0;
            for (size_t index = 0; index < length; ++index) {
                const JsValue item = replacer.get_property(std::to_string(index));
                // Step 4: a String item names itself, a Number item is
                // ToString'd, a String or Number *object* is ToString'd too —
                // with the hint the call gives, so a toString override
                // answers before valueOf — and anything else (null, a
                // boolean, a plain object, a symbol, a function) names
                // nothing. Node v22.22.3: `[null, undefined, false, {}]`
                // selects no property at all.
                std::string key;
                if (item.type == JsType::String) {
                    key = js_to_string(item);
                } else if (item.type == JsType::Number) {
                    key = js_to_string(item);
                } else if (item.is_object_like()) {
                    const WrapperKind kind = wrapper_kind(item);
                    if (kind != WrapperKind::Number && kind != WrapperKind::String) continue;
                    key = js_to_string(item);
                } else {
                    continue;
                }
                if (std::find(m_allow_list.begin(), m_allow_list.end(), key) == m_allow_list.end()) {
                    m_allow_list.push_back(key);
                }
            }
        }
        // Steps 4-6: a Number object's space is ToNumber'd (valueOf answers
        // first, so an override wins), a String object's is ToString'd
        // (toString answers first), and any other object leaves the gap
        // empty — the spec's dispatch is on the slots, with no ToPrimitive
        // fallback, so `JSON.stringify(v, null, {})` writes no space at all.
        const auto space_kind = wrapper_kind(space);
        if (space.type == JsType::Number || space_kind == WrapperKind::Number) {
            const double number = space.type == JsType::Number ? space.number_val : js_to_number(space);
            const int count = static_cast<int>(std::min(10.0, std::max(0.0, js_to_integer(number))));
            m_gap.assign(static_cast<size_t>(count), ' ');
        } else if (space.type == JsType::String || space_kind == WrapperKind::String) {
            // The first ten code units of the string the slot (or the
            // override) gives.
            m_gap = js_to_string(space).substr(0, 10);
        }
    }

    /// Returns false when the value has no JSON form (undefined, functions).
    bool write_property(const JsValue& holder, const std::string& key, std::string& out) {
        JsValue value = holder.get_property(key);
        return write_root(holder, key, std::move(value), out);
    }

private:
    // One node of §25.5.2's SerializeJSONProperty, decided before anything
    // is written for it: a scalar's text (raw JSON, a quoted string, a
    // number, a literal), no JSON form at all, or a container to descend
    // into. Deciding at the head is what lets the walk run on an explicit
    // frame stack (Phase 1596): the recursive walk settled "this member
    // writes nothing" only by buffering the member's whole text first,
    // because every container does write something — `[]` and `{}` at the
    // least — so nothing below the head can change the answer.
    struct Prepared {
        enum class Kind { None, Scalar, Container } kind{Kind::None};
        std::string scalar;
        JsValue container;
    };

    Prepared prepare(const JsValue& holder, const std::string& key, JsValue value) {
        // `toJSON` is asked of an object — and of a BigInt primitive too:
        // V8 runs `BigInt.prototype.toJSON` before it refuses to serialise
        // one, so a prototype that answers replaces the refusal entirely.
        if (value.is_object_like() || value.type == JsType::BigInt) {
            JsValue to_json = value.get_property("toJSON");
            if (to_json.is_function()) value = to_json.call_with_this(value, {JsValue::make_string(key)});
        }
        if (m_replacer.is_function()) {
            value = m_replacer.call_with_this(holder, {JsValue::make_string(key), value});
        }
        // §25.5.2's SerializeJSONProperty asks for `[[IsRawJSON]]` here, after
        // `toJSON` and the replacer have each had their turn (a replacer that
        // returns another value replaces the raw object first) and before
        // `[[IsCallable]]`-style branches. Nothing is quoted and nothing is
        // reformatted: the text the object was made with is what goes out, so
        // `1e1000` — a number a `double` cannot hold — survives the round trip.
        Prepared prepared;
        if (is_raw_json(value)) {
            prepared.kind = Prepared::Kind::Scalar;
            prepared.scalar = raw_json_text(value);
            return prepared;
        }

        // Step 5: `new Number(8.5)` serialises with ToNumber — the hint the
        // call gives, so valueOf answers first and a toString override is
        // never asked (test262 value-number-object, which wants the "2" a
        // valueOf returns and not the 42 the slot holds). A String object
        // converts with ToString, where toString answers first, and a
        // Boolean object with ToBoolean, which is the slot and no method. A
        // Symbol wrapper is none of the three and stays an object.
        switch (wrapper_kind(value)) {
            case WrapperKind::Number: value = JsValue::make_number(js_to_number(value)); break;
            case WrapperKind::String: value = JsValue::make_string(js_to_string(value)); break;
            case WrapperKind::Boolean:
            case WrapperKind::BigInt:
                if (const JsValue* inner = js_wrapped_primitive(value)) value = *inner;
                break;
            case WrapperKind::Symbol:
            case WrapperKind::None:
                break;
        }

        switch (value.type) {
            case JsType::Null:
                prepared.kind = Prepared::Kind::Scalar;
                prepared.scalar = "null";
                return prepared;
            case JsType::Boolean:
                prepared.kind = Prepared::Kind::Scalar;
                prepared.scalar = value.bool_val ? "true" : "false";
                return prepared;
            case JsType::String:
                prepared.kind = Prepared::Kind::Scalar;
                quote_into(prepared.scalar, value.string_val.view());
                return prepared;
            case JsType::Number:
                prepared.kind = Prepared::Kind::Scalar;
                prepared.scalar = std::isfinite(value.number_val) ? js_number_to_string(value.number_val) : "null";
                return prepared;
            case JsType::BigInt:
                // §25.5.2 has no serialisation for one, wrapper or not:
                // `JSON.stringify(1n)` and `JSON.stringify(Object(1n))` both
                // refuse in V8, in these words.
                js_throw_type_error("Do not know how to serialize a BigInt");
            case JsType::Undefined:
            case JsType::Symbol:
            case JsType::Function:
            case JsType::NativeFunction:
                return prepared;
            default:
                break;
        }
        prepared.kind = Prepared::Kind::Container;
        prepared.container = value;
        return prepared;
    }

    // One container still being written: its place read and the depth its
    // members indent to. The depth is a count, not the indent string the
    // recursive walk copied per level — at a million levels the copies
    // alone are quadratic.
    struct Frame {
        JsValue container;
        bool is_array{false};
        int depth{0};
        size_t length{0};
        size_t index{0};
        std::vector<std::string> keys;
        size_t key_index{0};
        bool any{false};
    };

    // Opens a prepared container in `out` and pushes its frame, unless it
    // is an empty array, which closes at once and pushes none. The
    // circular check is against the containers still open above this one.
    void enter_container(Prepared& prepared, std::string& out, int depth, std::vector<Frame>& stack) {
        const void* id = prepared.container.identity();
        if (m_ancestors.find(id) != m_ancestors.end()) {
            js_throw_type_error("Converting circular structure to JSON");
        }
        Frame frame;
        frame.container = prepared.container;
        frame.depth = depth;
        // SerializeJSONArray asks `? IsArray(value)` (§7.2.2) — a proxy of an
        // array serializes as one, its length and every place through the
        // traps; a revoked one throws from the question.
        frame.is_array = js_is_array_argument(prepared.container);
        if (frame.is_array) {
            // The array's length, not its storage: a length that names places
            // nothing was written to holds no elements (Phase 288), and JSON
            // writes those places as `null` exactly as it writes a hole.
            const double declared = js_to_number(prepared.container.get_property("length"));
            frame.length = declared > 0.0 ? static_cast<size_t>(declared) : 0;
            if (frame.length == 0) { out += "[]"; return; }
            out += '[';
        } else {
            if (m_has_allow_list) {
                frame.keys = m_allow_list;
            } else if (!litebird::dom::cross_origin_own_keys(frame.container, false, frame.keys)) {
                frame.keys = frame.container.own_keys();
            }
            out += '{';
        }
        m_ancestors.insert(id);
        stack.push_back(std::move(frame));
    }

    bool write_root(const JsValue& holder, const std::string& key, JsValue value, std::string& out) {
        Prepared prepared = prepare(holder, key, value);
        if (prepared.kind == Prepared::Kind::None) return false;
        if (prepared.kind == Prepared::Kind::Scalar) { out += prepared.scalar; return true; }
        std::vector<Frame> stack;
        enter_container(prepared, out, 0, stack);
        while (!stack.empty()) {
            Frame& frame = stack.back();
            if (frame.is_array) {
                if (frame.index >= frame.length) {
                    newline(out, frame.depth);
                    out += ']';
                    m_ancestors.erase(frame.container.identity());
                    stack.pop_back();
                    continue;
                }
                if (frame.index) out += ',';
                newline(out, frame.depth + 1);
                const size_t i = frame.index++;
                const std::string index_key = std::to_string(i);
                // Each place is read as `a[i]` reads it, which is the
                // standard's `Get`. A hole reads `undefined` unless the
                // index has an accessor of its own or the prototype has
                // the index, and `undefined` has nothing to write and
                // becomes null.
                JsValue element = js_value_is_proxy(frame.container)
                    ? frame.container.get_property(index_key)
                    : js_array_get(frame.container, i);
                Prepared child = prepare(frame.container, index_key, element);
                if (child.kind == Prepared::Kind::None) {
                    out += "null";
                } else if (child.kind == Prepared::Kind::Scalar) {
                    out += child.scalar;
                } else {
                    enter_container(child, out, frame.depth + 1, stack);
                }
                continue;
            }
            bool descended = false;
            while (frame.key_index < frame.keys.size()) {
                const std::string child_key = frame.keys[frame.key_index++];
                if (m_has_allow_list && !frame.container.has_own_property(child_key)) continue;
                // SerializeJSONObject's K is the *enumerable* own keys
                // (EnumerableOwnPropertyNames): `own_keys` is already the
                // enumerable list, and for a proxy it answers the descriptor
                // ask per key through the traps, so a key that is there but
                // not enumerable writes nothing.
                Prepared child = prepare(frame.container, child_key, frame.container.get_property(child_key));
                if (child.kind == Prepared::Kind::None) continue;
                if (frame.any) out += ',';
                frame.any = true;
                newline(out, frame.depth + 1);
                quote_into(out, child_key);
                out += m_gap.empty() ? ":" : ": ";
                if (child.kind == Prepared::Kind::Scalar) {
                    out += child.scalar;
                } else {
                    enter_container(child, out, frame.depth + 1, stack);
                    descended = true;
                }
                break;
            }
            if (descended) continue;
            if (frame.key_index >= frame.keys.size()) {
                if (frame.any) newline(out, frame.depth);
                out += '}';
                m_ancestors.erase(frame.container.identity());
                stack.pop_back();
            }
        }
        return true;
    }

    void newline(std::string& out, int depth) const {
        if (m_gap.empty()) return;
        out += '\n';
        for (int i = 0; i < depth; ++i) out += m_gap;
    }

    JsValue m_replacer;
    bool m_has_allow_list{false};
    std::vector<std::string> m_allow_list;
    std::string m_gap;
    std::unordered_set<const void*> m_ancestors;
};

} // namespace

void install_json_builtins(JsIntrinsics& realm) {
    JsValue json = JsValue::make_object();

    js_define_method(json, "parse", 2, [](Args args) {
        std::string text = js_to_string(js_arg(args, 0));
        // §25.5.5's order: the text is read, the reviver is asked, then the
        // text is parsed. Asking first is what lets the parser skip the
        // span recording a parse without a reviver would never read.
        const JsValue& reviver = js_arg(args, 1);
        const bool with_reviver = reviver.is_function();
        JsonParser parser(text, with_reviver);
        JsValue value = parser.parse();
        if (with_reviver) {
            // The root's context is built here, from the text the whole call
            // was given; every other value's is remembered by the parser as it
            // went. `parse_value` recorded the root before `parse` skipped the
            // trailing space, so `JSON.parse(' 1 ')` gives the reviver `"1"`.
            SourceMap sources = parser.take_sources();
            JsValue root = JsValue::make_object();
            if (const void* id = root.identity()) sources[SourceKey{id, ""}] = parser.root_source();
            root.define_property("", value, PropertyMap::Default);
            return internalize(root, "", reviver, sources, true);
        }
        return value;
    });

    js_define_method(json, "stringify", 3, [](Args args) {
        JsonWriter writer(js_arg(args, 1), js_arg(args, 2));
        JsValue wrapper = JsValue::make_object();
        wrapper.define_property("", js_arg(args, 0), PropertyMap::Default);
        std::string out;
        if (!writer.write_property(wrapper, "", out)) return JsValue::make_undefined();
        return JsValue::make_string(out);
    });

    // §25.5.3.1. The text is held to the grammar *before* the object is made,
    // so a rejected call leaves nothing behind: the answer is a SyntaxError
    // and never a TypeError, which is Node's answer too.
    js_define_method(json, "rawJSON", 1, [](Args args) {
        const std::string text = js_to_string(js_arg(args, 0));
        if (!raw_json_accepts(text)) {
            js_throw_error(JsErrorKind::SyntaxError, "\"" + text + "\" is not valid JSON");
        }
        // The prototype is null: Node answers `Object.getPrototypeOf(JSON.rawJSON("42"))`
        // with `null`, and it is why `JSON.stringify` spreads one as its own
        // `rawJSON` property and nothing else.
        JsValue result = JsValue::make_object();
        result.object_val->prototype = nullptr;
        result.define_property("rawJSON", JsValue::make_string(text),
                               static_cast<unsigned>(PropertyMap::Enumerable));
        // Non-writable, non-configurable and enumerable, as Node reports it;
        // sealed against anything being added. The prototype and the cell's
        // other fields are set directly rather than through `Object.freeze`,
        // which would ask the realm for the function and could throw.
        result.object_val->extensible = false;
        result.object_val->sealed = true;
        result.object_val->frozen = true;
        result.object_val->internal = std::make_shared<RawJsonText>(RawJsonText{text});
        result.object_val->raw_json_slot = true;
        return result;
    });

    // §25.5.3.2. Asks the internal slot, never the property: a forged
    // `{rawJSON: "1"}` is false, and so is one that inherits the name.
    js_define_method(json, "isRawJSON", 1, [](Args args) {
        return JsValue::make_boolean(is_raw_json(js_arg(args, 0)));
    });

    json.define_property("@@\x01toStringTag", JsValue::make_string("JSON"), PropertyMap::Configurable);
    realm.add_global("JSON", json);
}

} // namespace litebird
