#include "litebird/html/HtmlParser.hpp"

#include "litebird/dom/Text.hpp"
#include "litebird/net/TextEncoding.hpp"

#include <algorithm>
#include <unordered_set>

namespace litebird {

namespace {

bool is_prescan_space(unsigned char b) {
    return b == 0x09u || b == 0x0Au || b == 0x0Cu || b == 0x0Du || b == 0x20u;
}

bool is_ascii_alpha_byte(unsigned char b) {
    return (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z');
}

char lower_ascii_byte(unsigned char b) {
    if (b >= 'A' && b <= 'Z') {
        return static_cast<char>(b + ('a' - 'A'));
    }
    return static_cast<char>(b);
}

// WHATWG HTML §13.2.3.2 "get an attribute".
bool prescan_get_attribute(std::string_view s, std::size_t& pos, std::string& attr_name, std::string& attr_value) {
    attr_name.clear();
    attr_value.clear();

    while (pos < s.size()) {
        unsigned char b = static_cast<unsigned char>(s[pos]);
        if (is_prescan_space(b) || b == 0x2Fu) {
            ++pos;
        } else {
            break;
        }
    }
    if (pos >= s.size()) {
        return false;
    }
    if (static_cast<unsigned char>(s[pos]) == 0x3Eu) {
        // Note: "get an attribute" leaves `pos` AT `>` on early `>`; caller advances.
        return false;
    }

    // Step 4-5: read attribute name.
    while (pos < s.size()) {
        unsigned char b = static_cast<unsigned char>(s[pos]);
        if (b == 0x3Du && !attr_name.empty()) {
            ++pos;
            goto value_step;
        }
        if (is_prescan_space(b)) {
            goto spaces_step;
        }
        if (b == 0x2Fu || b == 0x3Eu) {
            return true;
        }
        attr_name.push_back(lower_ascii_byte(b));
        ++pos;
    }
    return true;

spaces_step:
    while (pos < s.size() && is_prescan_space(static_cast<unsigned char>(s[pos]))) {
        ++pos;
    }
    if (pos >= s.size() || static_cast<unsigned char>(s[pos]) != 0x3Du) {
        return true;
    }
    ++pos;

value_step:
    while (pos < s.size() && is_prescan_space(static_cast<unsigned char>(s[pos]))) {
        ++pos;
    }
    if (pos >= s.size()) {
        // The prescan input is capped at 1,024 bytes. An attribute value whose
        // delimiter is cut off at that boundary is incomplete and cannot
        // contribute an encoding declaration.
        return false;
    }
    unsigned char quote = static_cast<unsigned char>(s[pos]);
    if (quote == 0x22u || quote == 0x27u) {
        ++pos;
        while (pos < s.size()) {
            unsigned char b = static_cast<unsigned char>(s[pos++]);
            if (b == quote) {
                return true;
            }
            attr_value.push_back(lower_ascii_byte(b));
        }
        return false;
    }
    if (quote == 0x3Eu) {
        return true;
    }
    while (pos < s.size()) {
        unsigned char b = static_cast<unsigned char>(s[pos]);
        if (is_prescan_space(b) || b == 0x3Eu) {
            return true;
        }
        attr_value.push_back(lower_ascii_byte(b));
        ++pos;
    }
    // An unquoted value is complete only when a delimiter was observed.
    return false;
}

// WHATWG HTML §13.2.3.2 "extract a character encoding from a meta element".
std::string extract_meta_content_encoding(std::string_view s) {
    std::size_t pos = 0;
    while (pos < s.size()) {
        // `s` is already ASCII-lowercased by `prescan_get_attribute`.
        std::size_t idx = s.find("charset", pos);
        if (idx == std::string_view::npos) {
            return {};
        }
        pos = idx + 7;
        while (pos < s.size() && is_prescan_space(static_cast<unsigned char>(s[pos]))) {
            ++pos;
        }
        if (pos >= s.size() || s[pos] != '=') {
            continue;
        }
        ++pos;
        while (pos < s.size() && is_prescan_space(static_cast<unsigned char>(s[pos]))) {
            ++pos;
        }
        if (pos >= s.size()) {
            return {};
        }
        char b = s[pos];
        if (b == '"' || b == '\'') {
            std::size_t close = s.find(b, pos + 1);
            if (close == std::string_view::npos) {
                return {};
            }
            return std::string(s.substr(pos + 1, close - (pos + 1)));
        }
        std::size_t end = pos;
        while (end < s.size() && !is_prescan_space(static_cast<unsigned char>(s[end])) && s[end] != ';') {
            ++end;
        }
        return std::string(s.substr(pos, end - pos));
    }
    return {};
}

} // namespace

std::shared_ptr<Document> HtmlParser::parse(std::string_view html, bool scripting) {
    HtmlTreeBuilder builder;
    builder.set_scripting(scripting);
    return builder.parse(html);
}

void HtmlParser::parse_into(const std::shared_ptr<Document>& document, std::string_view html, bool scripting,
                            HtmlTreeBuilder::ScriptHandler on_script,
                            const HtmlTreeBuilder::EncodingRestart& encoding_restart) {
    HtmlTreeBuilder builder;
    builder.set_scripting(scripting);
    builder.set_document(document);
    builder.set_script_handler(std::move(on_script));
    builder.set_encoding_restart(encoding_restart);
    builder.parse(html);
}

/// §13.2.6.5's restart, the caller's half: the raw bytes that follow the meta
/// which asked for the change, re-decoded in the asked encoding. `decoded` is
/// the text the parse is on and `decoded_offset` the position just past the
/// meta; the raw bytes that produced it are found by re-decoding prefixes of
/// `raw` with the encoding the document was decoded in (`document_encoding`)
/// and comparing exactly — a binary search lands close, and a bounded walk
/// settles it, because a prefix that ends inside a multi-byte sequence
/// decodes one replacement character where the whole stream decodes the
/// sequence. The remainder's own determination consults the transport label
/// first (a header keeps authority over a late meta — probed); when it does
/// not give the asked encoding, nothing changes and `remainder` stays empty.
bool HtmlParser::redecode_remainder(const std::string& raw, const std::string& decoded,
                                    std::size_t decoded_offset, std::string_view document_encoding,
                                    std::string_view transport_label, const std::string& pending_encoding,
                                    std::string& remainder, bool* bytes_so_far_read_the_same) {
    remainder.clear();
    if (decoded_offset > decoded.size()) return false;
    // §13.2.3.1's sniffs belong to the first attempt only. The re-decode is
    // deterministic: the prefix is compared under the encoding the first
    // attempt actually used, and the remainder's encoding is the tree
    // builder's decision — the transport label keeps the authority it had
    // (§13.2.3.1's order puts it before a meta), and without one the pending
    // encoding is the answer. No byte order mark and no prescan here: a BOM
    // mid-stream is text, and a re-run prescan would let a later meta — one
    // the prescan window never held — decide again what the tree builder has
    // already decided.
    const auto normalize = [](std::string_view s) {
        // The tokenizer's input preprocessing: \r\n and \r become \n, so the
        // offsets the tokenizer reports count what it consumes.
        std::string out;
        out.reserve(s.size());
        for (std::size_t i = 0; i < s.size(); ++i) {
            if (s[i] == '\r') {
                out.push_back('\n');
                if (i + 1 < s.size() && s[i + 1] == '\n') ++i;
            } else {
                out.push_back(s[i]);
            }
        }
        return out;
    };
    EncodingId prefix_chosen = EncodingId::Utf8;
    if (!get_encoding_from_label(document_encoding, prefix_chosen)) prefix_chosen = EncodingId::Utf8;
    const auto decode_plain = [](std::string_view bytes, EncodingId chosen) {
        std::string out;
        decode_with_encoding(bytes, chosen, out, false);
        return out;
    };
    const std::string normalized_decoded = normalize(decoded);
    const std::string prefix = normalized_decoded.substr(0, decoded_offset);
    const auto prefix_of = [&](std::size_t j) {
        return normalize(decode_plain(std::string_view(raw).substr(0, j), prefix_chosen));
    };
    std::size_t best = raw.size();
    {
        std::size_t lo = 0, hi = raw.size();
        while (lo < hi) {
            const std::size_t mid = (lo + hi) / 2;
            if (prefix_of(mid).size() < decoded_offset) lo = mid + 1;
            else hi = mid;
        }
        best = lo;
    }
    // The walk bound: the search can land a few bytes off when a multi-byte
    // sequence straddles it (a cut tail decodes as U+FFFD and inflates the
    // length), so both directions are walked, bounded; equality is the only
    // arbiter. One raw byte per decoded byte is the ASCII-markup norm, so the
    // common case is found on the first look.
    constexpr std::size_t kWalk = 1024;
    const std::size_t from = best > kWalk ? best - kWalk : 0;
    const std::size_t to = std::min(raw.size(), best + kWalk + 8);
    for (std::size_t j = from; j <= to; ++j) {
        if (prefix_of(j) == prefix) {
            EncodingId chosen = EncodingId::Utf8;
            if (transport_label.empty() || !get_encoding_from_label(transport_label, chosen)) {
                if (!get_encoding_from_label(pending_encoding, chosen)) return false;
            }
            if (bytes_so_far_read_the_same) {
                // The standard's on-the-fly condition: every byte read up to
                // the placed position means the same in the encoding the
                // document was decoded in and in the asked one. The prefix
                // under the first attempt's encoding is `prefix` itself — j
                // was placed by comparing against it.
                EncodingId pending_chosen = prefix_chosen;
                if (!get_encoding_from_label(pending_encoding, pending_chosen)) pending_chosen = prefix_chosen;
                *bytes_so_far_read_the_same =
                    (prefix == normalize(decode_plain(std::string_view(raw).substr(0, j), pending_chosen)));
            }
            // The raw bytes go out as they are: the tokenizer's swap-input
            // copy normalises the newlines when it takes them.
            remainder = decode_plain(std::string_view(raw).substr(j), chosen);
            if (std::string(canonical_encoding_name(chosen)) != pending_encoding) {
                remainder.clear();
                return false;
            }
            return true;
        }
    }
    return false;
}

std::shared_ptr<Document> HtmlParser::parse_document_bytes(const std::string& bytes,
                                                           std::string_view transport_charset_label,
                                                           std::string_view fallback_encoding_label,
                                                           bool scripting,
                                                           std::string* resolved_encoding_out,
                                                           bool* confidence_certain_out) {
    // §13.2.3.1 gives the attempt; §13.2.6.5 gives the one change, made in
    // place: the document carries its encoding and its confidence into the
    // parse, and when a meta asks and the bytes can answer, the parse
    // continues on the re-decoded remainder — no script is run twice, and
    // nothing the parse built is dropped.
    std::string resolved;
    bool certain = false;
    std::string text = decode_bytes(bytes, transport_charset_label, fallback_encoding_label, &resolved, &certain);
    auto document = std::make_shared<Document>();
    document->set_character_set(resolved);
    document->set_encoding_confidence_certain(certain);
    const std::string document_encoding = resolved;
    const std::string transport(transport_charset_label);
    HtmlTreeBuilder::EncodingRestart restart =
        [&bytes, &text, document_encoding, transport](std::size_t offset, const std::string& pending) {
            HtmlTreeBuilder::EncodingRestartAnswer answer;
            std::string remainder;
            redecode_remainder(bytes, text, offset, document_encoding, transport, pending, remainder,
                               &answer.bytes_so_far_read_the_same);
            answer.text = std::move(remainder);
            return answer;
        };
    parse_into(document, text, scripting, nullptr, restart);
    if (resolved_encoding_out) *resolved_encoding_out = document->character_set();
    if (confidence_certain_out) *confidence_certain_out = document->encoding_confidence_certain();
    return document;
}

std::shared_ptr<Node> HtmlParser::parse_fragment_with_context(std::string_view html,
                                                              const std::string& context_tag,
                                                              ElementNamespace context_namespace,
                                                              bool scripting) {
    HtmlTreeBuilder builder;
    builder.set_scripting(scripting);
    return builder.parse_fragment(html, context_tag, context_namespace);
}

std::vector<std::shared_ptr<Node>> HtmlParser::parse_inner_html(const Element& context, std::string_view html) {
    HtmlTreeBuilder builder;
    return builder.parse_fragment(html, context)->take_children();
}

std::vector<std::shared_ptr<Node>> HtmlParser::parse_fragment(std::string_view html,
                                                              std::vector<std::string>* out_stylesheets) {
    auto fragment = parse_fragment_with_context(html, "body");
    // Detach so callers can re-parent the nodes freely. All at once: taking
    // them off the front one by one moved every later sibling each time, and
    // `innerHTML` with 100,000 elements in it took 7 seconds.
    std::vector<std::shared_ptr<Node>> nodes = fragment->take_children();
    if (out_stylesheets) {
        for (const auto& node : nodes) {
            if (node->is_element() && static_cast<Element*>(node.get())->tag_name() == "style") {
                out_stylesheets->push_back(node->text_content());
            }
        }
    }
    return nodes;
}

std::string HtmlParser::prescan_meta_charset(std::string_view bytes) {
    const std::string_view head = bytes.substr(0, std::min<std::size_t>(bytes.size(), 1024));
    std::size_t pos = 0;

    while (pos < head.size()) {
        if (static_cast<unsigned char>(head[pos]) != 0x3Cu) {
            ++pos;
            continue;
        }

        // Comment: `<!--` ... `-->` (where `>` is at index >= pos + 4 preceded by `--`).
        if (pos + 4 <= head.size() && head.compare(pos, 4, "<!--") == 0) {
            std::size_t end = pos + 4;
            bool closed = false;
            while (end < head.size()) {
                if (head[end] == '>' && head[end - 1] == '-' && head[end - 2] == '-') {
                    pos = end + 1;
                    closed = true;
                    break;
                }
                ++end;
            }
            if (!closed) {
                return {};
            }
            continue;
        }

        // `<meta` followed by ASCII whitespace or `/`.
        if (pos + 6 <= head.size() &&
            lower_ascii_byte(static_cast<unsigned char>(head[pos + 1])) == 'm' &&
            lower_ascii_byte(static_cast<unsigned char>(head[pos + 2])) == 'e' &&
            lower_ascii_byte(static_cast<unsigned char>(head[pos + 3])) == 't' &&
            lower_ascii_byte(static_cast<unsigned char>(head[pos + 4])) == 'a' &&
            (is_prescan_space(static_cast<unsigned char>(head[pos + 5])) ||
             static_cast<unsigned char>(head[pos + 5]) == 0x2Fu)) {
            pos += 5;
            std::unordered_set<std::string> seen_attrs;
            bool got_pragma = false;
            enum class NeedPragma { Null, True, False } need_pragma = NeedPragma::Null;
            std::string charset;

            std::string attr_name;
            std::string attr_value;
            while (prescan_get_attribute(head, pos, attr_name, attr_value)) {
                if (!seen_attrs.insert(attr_name).second) {
                    continue;
                }
                if (attr_name == "http-equiv") {
                    if (attr_value == "content-type") {
                        got_pragma = true;
                    }
                } else if (attr_name == "content") {
                    if (charset.empty()) {
                        std::string extracted = extract_meta_content_encoding(attr_value);
                        if (!extracted.empty()) {
                            charset = std::move(extracted);
                            need_pragma = NeedPragma::True;
                        }
                    }
                } else if (attr_name == "charset") {
                    charset = attr_value;
                    need_pragma = NeedPragma::False;
                }
            }
            if (pos < head.size() && head[pos] == '>') {
                ++pos;
            }

            if (need_pragma == NeedPragma::Null) {
                continue;
            }
            if (need_pragma == NeedPragma::True && !got_pragma) {
                continue;
            }

            EncodingId enc = EncodingId::Utf8;
            if (!get_encoding_from_label(charset, enc)) {
                continue;
            }
            if (enc == EncodingId::Utf16BE || enc == EncodingId::Utf16LE) {
                enc = EncodingId::Utf8;
            } else if (enc == EncodingId::XUserDefined) {
                enc = EncodingId::Windows1252;
            }
            return std::string(canonical_encoding_name(enc));
        }

        // `<` + ASCII alpha, or `</` + ASCII alpha: skip tag name and attributes.
        if ((pos + 2 <= head.size() && is_ascii_alpha_byte(static_cast<unsigned char>(head[pos + 1]))) ||
            (pos + 3 <= head.size() && head[pos + 1] == '/' &&
             is_ascii_alpha_byte(static_cast<unsigned char>(head[pos + 2])))) {
            pos += (head[pos + 1] == '/') ? 2 : 1;
            while (pos < head.size()) {
                unsigned char b = static_cast<unsigned char>(head[pos]);
                if (is_prescan_space(b) || b == 0x3Eu) {
                    break;
                }
                ++pos;
            }
            std::string attr_name;
            std::string attr_value;
            while (prescan_get_attribute(head, pos, attr_name, attr_value)) {
            }
            if (pos < head.size() && head[pos] == '>') {
                ++pos;
            }
            continue;
        }

        // `<!`, `</`, or `<?`: advance past next `>`.
        if (pos + 2 <= head.size() &&
            (head[pos + 1] == '!' || head[pos + 1] == '/' || head[pos + 1] == '?')) {
            std::size_t gt = head.find('>', pos + 2);
            if (gt == std::string_view::npos) {
                return {};
            }
            pos = gt + 1;
            continue;
        }

        ++pos;
    }

    return {};
}

std::string HtmlParser::encoding_from_meta_attributes(
    const std::vector<std::pair<std::string, std::string>>& attributes) {
    // §13.2.6.5's per-meta steps, on the attributes as they were written: the
    // token keeps a repeated name, and where the browser is asked about a
    // `<meta charset="koi8-r" charset="windows-1252">` it reads the second,
    // so the last attribute with each name is the one. The last `charset`
    // needs no pragma; an `http-equiv="Content-Type"` pragma with a `content`
    // that carries a charset needs the pragma. A `charset` attribute wherever
    // it stands wins over what `content` took.
    std::string charset_attribute;
    std::string content_charset;
    bool got_pragma = false;
    for (const auto& [key, value] : attributes) {
        if (key == "charset") {
            charset_attribute = value;
        } else if (key == "http-equiv") {
            if (value == "content-type") got_pragma = true;
        } else if (key == "content") {
            std::string extracted = extract_meta_content_encoding(value);
            if (!extracted.empty()) content_charset = std::move(extracted);
        }
    }
    const bool from_charset_attribute = !charset_attribute.empty();
    const std::string& charset = from_charset_attribute ? charset_attribute : content_charset;
    if (charset.empty()) return {};
    if (!from_charset_attribute && !got_pragma) return {};
    EncodingId enc = EncodingId::Utf8;
    if (!get_encoding_from_label(charset, enc)) return {};
    if (enc == EncodingId::Utf16BE || enc == EncodingId::Utf16LE) {
        enc = EncodingId::Utf8;
    } else if (enc == EncodingId::XUserDefined) {
        enc = EncodingId::Windows1252;
    }
    return std::string(canonical_encoding_name(enc));
}

std::string HtmlParser::decode_bytes(std::string_view bytes,
                                     std::string_view transport_charset_label,
                                     std::string_view fallback_encoding_label,
                                     std::string* resolved_encoding_out,
                                     bool* confidence_certain_out) {
    EncodingId chosen = EncodingId::Utf8;
    std::size_t bom_len = 0;
    bool certain = false;

    if (sniff_bom_encoding(bytes, chosen, bom_len)) {
        bytes.remove_prefix(bom_len);
        certain = true;
    } else {
        bool resolved = false;
        if (!transport_charset_label.empty() && get_encoding_from_label(transport_charset_label, chosen)) {
            resolved = true;
            certain = true;
        }
        if (!resolved) {
            std::string meta_cs = prescan_meta_charset(bytes);
            if (!meta_cs.empty() && get_encoding_from_label(meta_cs, chosen)) {
                resolved = true;
                certain = true;
            }
        }
        if (!resolved) {
            if (fallback_encoding_label.empty() || !get_encoding_from_label(fallback_encoding_label, chosen)) {
                chosen = EncodingId::Utf8;
            }
        }
    }

    if (resolved_encoding_out) {
        *resolved_encoding_out = std::string(canonical_encoding_name(chosen));
    }
    if (confidence_certain_out) {
        *confidence_certain_out = certain;
    }

    std::string out_utf8;
    decode_with_encoding(bytes, chosen, out_utf8, false);
    return out_utf8;
}

} // namespace litebird
