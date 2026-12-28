#include "litebird/js/Json.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/JsOps.hpp"
#include <cstdint>
#include <sstream>
#include <cctype>
#include <cstdlib>
#include <stdexcept>
#include <iomanip>

namespace litebird {

class JsonParser {
public:
    explicit JsonParser(std::string_view input) : m_src(input) {}

    JsValue parse() {
        skip_whitespace();
        if (m_pos >= m_src.size()) {
            throw std::runtime_error("Unexpected end of JSON input");
        }
        JsValue res = parse_value();
        // The grammar admits one value and nothing after it: `1 2`, `[1]x` and
        // `nulll` are not JSON, and `JSON.parse` refuses them.
        skip_whitespace();
        if (m_pos < m_src.size()) throw std::runtime_error("Unexpected content after the JSON value");
        return res;
    }

private:
    std::string_view m_src;
    size_t m_pos{0};

    char peek() const {
        return (m_pos < m_src.size()) ? m_src[m_pos] : '\0';
    }

    char advance() {
        return (m_pos < m_src.size()) ? m_src[m_pos++] : '\0';
    }

    void skip_whitespace() {
        while (m_pos < m_src.size() && (m_src[m_pos] == ' ' || m_src[m_pos] == '\t' ||
                                        m_src[m_pos] == '\r' || m_src[m_pos] == '\n')) {
            m_pos++;
        }
    }

    JsValue parse_value() {
        js_check_stack();
        skip_whitespace();
        char c = peek();
        if (c == '"') return parse_string();
        if (c == '{') return parse_object();
        if (c == '[') return parse_array();
        if (c == 't' || c == 'f') return parse_boolean();
        if (c == 'n') return parse_null();
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) return parse_number();
        throw std::runtime_error(std::string("Unexpected character in JSON: '") + c + "'");
    }

    /// The four hexadecimal digits of a `\u` escape, or the syntax the string
    /// grammar asks for when one of them is not a digit.
    std::uint32_t read_hex4() {
        if (m_pos + 4 > m_src.size()) throw std::runtime_error("Invalid unicode escape");
        std::uint32_t value = 0;
        for (int i = 0; i < 4; i++) {
            const char c = m_src[m_pos++];
            value <<= 4;
            if (c >= '0' && c <= '9') value |= static_cast<std::uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') value |= static_cast<std::uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') value |= static_cast<std::uint32_t>(c - 'A' + 10);
            else throw std::runtime_error("Invalid unicode escape");
        }
        return value;
    }

    JsValue parse_string() {
        advance(); // skip opening quote
        std::string s;
        while (m_pos < m_src.size()) {
            char c = advance();
            if (c == '"') {
                return JsValue::make_string(s);
            }
            if (c == '\\') {
                if (m_pos >= m_src.size()) throw std::runtime_error("Unterminated escape sequence in JSON string");
                char esc = advance();
                switch (esc) {
                    case '"': s += '"'; break;
                    case '\\': s += '\\'; break;
                    case '/': s += '/'; break;
                    case 'b': s += '\b'; break;
                    case 'f': s += '\f'; break;
                    case 'n': s += '\n'; break;
                    case 'r': s += '\r'; break;
                    case 't': s += '\t'; break;
                    case 'u': {
                        // `\uXXXX` names a code point, whatever its value: the
                        // four digits are read, a high surrogate is joined to
                        // the low one written after it, and the result is
                        // UTF-8. Writing `?` for everything above U+007F was a
                        // defect this parser had to itself — `fetch().json()`
                        // read a `\u200b` as `?`, which in a URL opens a query
                        // (Phase 1480).
                        std::uint32_t cp = read_hex4();
                        if (cp >= 0xD800 && cp <= 0xDBFF && m_pos + 1 < m_src.size() &&
                            m_src[m_pos] == '\\' && m_src[m_pos + 1] == 'u') {
                            const std::size_t save = m_pos;
                            m_pos += 2;
                            const std::uint32_t low = read_hex4();
                            if (low >= 0xDC00 && low <= 0xDFFF) cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                            else m_pos = save;
                        }
                        js_append_code_point(s, cp);
                        break;
                    }
                    default:
                    // An escape the grammar does not name is a syntax error,
                    // not the character after the backslash.
                    throw std::runtime_error("Invalid escape in JSON string");
                }
            } else {
                // A raw control character cannot appear in a JSON string; it
                // has to be written as an escape.
                if (static_cast<unsigned char>(c) < 0x20)
                    throw std::runtime_error("Control character in JSON string");
                s += c;
            }
        }
        throw std::runtime_error("Unterminated JSON string");
    }

    // JSON's number: `-?(0|[1-9][0-9]*)(\.[0-9]+)?([eE][+-]?[0-9]+)?`. No
    // leading zero, no bare `.`, no exponent without its digits — `01`, `1.`
    // and `1e` are not numbers, and `JSON.parse` refuses all three. A value
    // too large for a double is the infinity it names, not a refusal: `1e400`
    // is `Infinity` in Chromium, which a JSON string then writes as `null`.
    JsValue parse_number() {
        const size_t start = m_pos;
        if (peek() == '-') advance();
        if (peek() == '0') {
            advance();
        } else if (peek() >= '1' && peek() <= '9') {
            while (std::isdigit(static_cast<unsigned char>(peek()))) advance();
        } else {
            throw std::runtime_error("Invalid number in JSON");
        }
        if (peek() == '.') {
            advance();
            if (!std::isdigit(static_cast<unsigned char>(peek())))
                throw std::runtime_error("Invalid number in JSON");
            while (std::isdigit(static_cast<unsigned char>(peek()))) advance();
        }
        if (peek() == 'e' || peek() == 'E') {
            advance();
            if (peek() == '+' || peek() == '-') advance();
            if (!std::isdigit(static_cast<unsigned char>(peek())))
                throw std::runtime_error("Invalid number in JSON");
            while (std::isdigit(static_cast<unsigned char>(peek()))) advance();
        }
        const std::string num_str(m_src.substr(start, m_pos - start));
        // `strtod` puts the infinity of an out-of-range exponent in the value
        // and ERANGE in `errno`; that is the number, not a failure.
        return JsValue::make_number(std::strtod(num_str.c_str(), nullptr));
    }

    JsValue parse_boolean() {
        if (m_src.substr(m_pos, 4) == "true") {
            m_pos += 4;
            return JsValue::make_boolean(true);
        }
        if (m_src.substr(m_pos, 5) == "false") {
            m_pos += 5;
            return JsValue::make_boolean(false);
        }
        throw std::runtime_error("Invalid boolean literal in JSON");
    }

    JsValue parse_null() {
        if (m_src.substr(m_pos, 4) == "null") {
            m_pos += 4;
            return JsValue::make_null();
        }
        throw std::runtime_error("Invalid null literal in JSON");
    }

    JsValue parse_array() {
        advance(); // skip '['
        skip_whitespace();
        std::vector<JsValue> elements;
        if (peek() == ']') {
            advance();
            return JsValue::make_array(elements);
        }

        while (true) {
            elements.push_back(parse_value());
            skip_whitespace();
            if (peek() == ']') {
                advance();
                break;
            }
            if (peek() == ',') {
                advance();
                skip_whitespace();
            } else {
                throw std::runtime_error("Expected ',' or ']' in JSON array");
            }
        }
        return JsValue::make_array(elements);
    }

    JsValue parse_object() {
        advance(); // skip '{'
        skip_whitespace();
        JsValue obj = JsValue::make_object();
        if (peek() == '}') {
            advance();
            return obj;
        }

        while (true) {
            skip_whitespace();
            if (peek() != '"') throw std::runtime_error("Expected string key in JSON object");
            JsValue key_val = parse_string();
            std::string key = key_val.string_val.str();

            skip_whitespace();
            if (peek() != ':') throw std::runtime_error("Expected ':' after key in JSON object");
            advance(); // skip ':'

            JsValue val = parse_value();
            // Define, not set: `__proto__` is a key like any other in JSON,
            // and setting it would make the object's prototype instead.
            obj.define_property(key, val, PropertyMap::Default);

            skip_whitespace();
            if (peek() == '}') {
                advance();
                break;
            }
            if (peek() == ',') {
                advance();
                skip_whitespace();
            } else {
                throw std::runtime_error("Expected ',' or '}' in JSON object");
            }
        }
        return obj;
    }
};

JsValue Json::parse(std::string_view json_str) {
    JsonParser parser(json_str);
    return parser.parse();
}

static std::string escape_string(const std::string& s) {
    std::string out = "\"";
    for (char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 32) {
                    std::stringstream ss;
                    ss << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(c);
                    out += ss.str();
                } else {
                    out += c;
                }
                break;
        }
    }
    out += '"';
    return out;
}

std::string Json::stringify(const JsValue& value) {
    // No cycle detection here: a structure that contains itself ends in this
    // check, as a RangeError, instead of running off the end of the stack.
    js_check_stack();
    switch (value.type) {
        case JsType::Undefined:
        case JsType::Null:
            return "null";
        case JsType::Boolean:
            return value.bool_val ? "true" : "false";
        case JsType::Number: {
            if (value.number_val == static_cast<int64_t>(value.number_val)) {
                return std::to_string(static_cast<int64_t>(value.number_val));
            }
            std::stringstream ss;
            ss << value.number_val;
            return ss.str();
        }
        case JsType::String:
            return escape_string(value.string_val.str());
        case JsType::Object: {
            if (value.object_val && value.object_val->is_array) {
                // The length, not the storage: places past the last element are
                // holes, and a hole is written `null` (Phase 288).
                const size_t length = static_cast<size_t>(
                    js_to_number(value.get_property("length")));
                std::string res = "[";
                for (size_t i = 0; i < length; ++i) {
                    // A hole is not an element with a value to write: JSON has
                    // no way to leave a place out of an array, so it writes
                    // null, exactly as it does for undefined.
                    const bool hole = value.is_array_hole(i) ||
                                      !value.object_val ||
                                      i >= value.object_val->array_elements.size();
                    res += hole ? "null" : stringify(value.object_val->array_elements[i]);
                    if (i + 1 < length) res += ",";
                }
                res += "]";
                return res;
            }

            std::string res = "{";
            bool first = true;
            if (value.object_val) {
                for (const auto& [k, v] : value.object_val->properties) {
                    if (k.rfind("__", 0) == 0) continue; // skip internal metadata
                    if (v.type == JsType::Undefined || v.type == JsType::Function || v.type == JsType::NativeFunction) continue;
                    if (!first) res += ",";
                    first = false;
                    res += escape_string(k) + ":" + stringify(v);
                }
            }
            res += "}";
            return res;
        }
        default:
            return "null";
    }
}

} // namespace litebird
