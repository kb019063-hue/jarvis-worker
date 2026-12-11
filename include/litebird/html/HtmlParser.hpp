#pragma once

#include "litebird/dom/Document.hpp"
#include "litebird/html/HtmlTreeBuilder.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace litebird {

/// Thin facade over HtmlTreeBuilder, which implements the WHATWG HTML
/// parsing algorithm.
class HtmlParser {
public:
    static std::shared_ptr<Document> parse(std::string_view html, bool scripting = true);

    /// Parses a page into `document`, which must be empty, and calls
    /// `on_script` for each <script> when its end tag has been read, before
    /// anything after it is parsed (see HtmlTreeBuilder::set_script_handler).
    /// This is how a page with scripts is loaded:
    /// JsInterpreter::load_page() is the caller.
    ///
    /// When `encoding_restart` is given (see
    /// HtmlTreeBuilder::set_encoding_restart), a `<meta>` element that asks
    /// for an encoding change (HTML §13.2.6.5) gets the raw bytes re-decoded
    /// from the meta on and the same parse continues on them.
    static void parse_into(const std::shared_ptr<Document>& document, std::string_view html, bool scripting,
                           HtmlTreeBuilder::ScriptHandler on_script,
                           const HtmlTreeBuilder::EncodingRestart& encoding_restart = nullptr);

    /// §13.2.6.5's restart, the bytes' half: finds the raw bytes that produced
    /// `decoded[0:decoded_offset]` by re-decoding prefixes of `raw` with
    /// `document_encoding` and comparing exactly, then answers the rest of
    /// `raw` decoded in `pending_encoding` (the transport label still comes
    /// first in that determination, so a header keeps authority over a late
    /// meta). False, with `remainder` empty, when the bytes cannot be placed
    /// or the determination does not give the asked encoding. When
    /// `bytes_so_far_read_the_same` is given it answers whether every byte
    /// before the placed position reads the same in `document_encoding` and in
    /// `pending_encoding` — the condition the standard's on-the-fly decoder
    /// change asks for.
    static bool redecode_remainder(const std::string& raw, const std::string& decoded,
                                   std::size_t decoded_offset, std::string_view document_encoding,
                                   std::string_view transport_label, const std::string& pending_encoding,
                                   std::string& remainder, bool* bytes_so_far_read_the_same = nullptr);

    /// Fragment parsing with a context element given by name, returning a
    /// DocumentFragment. The corpus runner and the tests use this.
    static std::shared_ptr<Node> parse_fragment_with_context(
        std::string_view html,
        const std::string& context_tag,
        ElementNamespace context_namespace = ElementNamespace::HTML,
        bool scripting = true);

    /// What `context.innerHTML = html` puts into the element: `html` parsed
    /// as the content of `context`. The same markup is different nodes in
    /// different elements: "<td>x" is a cell in a <tr> and the text "x" in a
    /// <div>, "<b>" is an element in a <p> and three characters in a
    /// <textarea>, and "<circle>" is an SVG element only inside an <svg>.
    static std::vector<std::shared_ptr<Node>> parse_inner_html(const Element& context, std::string_view html);

    /// Fragment helper for a shadow root: parses in a <body> context and
    /// hands back the child nodes directly. Every element that may host a
    /// shadow root parses like a <body>; a form above the host is not
    /// looked for, so a <form> in the markup is always kept.
    static std::vector<std::shared_ptr<Node>> parse_fragment(
        std::string_view html,
        std::vector<std::string>* out_stylesheets = nullptr);

    /// WHATWG HTML §13.2.3.2 "prescan a byte stream to determine its encoding":
    /// inspects up to the first 1024 bytes of `bytes` for `<meta charset>` or
    /// `<meta http-equiv="Content-Type" content="...">`, mapping UTF-16BE/LE
    /// to `"UTF-8"` and `x-user-defined` to `"windows-1252"`. Returns empty
    /// string when no recognized `<meta>` encoding is found.
    static std::string prescan_meta_charset(std::string_view bytes);

    /// WHATWG HTML §13.2.3.1 character encoding determination + decoding:
    /// 1. BOM sniff (`UTF-8`, `UTF-16BE`, `UTF-16LE`) — strips one BOM.
    /// 2. `transport_charset_label` (HTTP `Content-Type: ...; charset=...`).
    /// 3. `<meta>` prescan of the first 1024 bytes.
    /// 4. `fallback_encoding_label` (`"UTF-8"` by default, or same-origin parent).
    /// Writes the canonical WHATWG encoding name to `*resolved_encoding_out`
    /// when non-null, and §13.2.3.1's confidence to
    /// `*confidence_certain_out`: true when the BOM, the transport label or
    /// the prescan named the encoding, false when only the fallback did.
    static std::string decode_bytes(
        std::string_view bytes,
        std::string_view transport_charset_label = {},
        std::string_view fallback_encoding_label = "UTF-8",
        std::string* resolved_encoding_out = nullptr,
        bool* confidence_certain_out = nullptr);

    /// Parses `bytes` the way a document load does — §13.2.3.1's determination,
    /// then §13.2.6.5's one change-the-encoding restart when a `<meta>` the
    /// prescan window never reached names a different encoding. No scripts run.
    /// Writes the encoding the document ended up with to
    /// `*resolved_encoding_out` when non-null, and its confidence to
    /// `*confidence_certain_out` when non-null (certain after a restart).
    static std::shared_ptr<Document> parse_document_bytes(const std::string& bytes,
                                                          std::string_view transport_charset_label = {},
                                                          std::string_view fallback_encoding_label = "UTF-8",
                                                          bool scripting = false,
                                                          std::string* resolved_encoding_out = nullptr,
                                                          bool* confidence_certain_out = nullptr);

    /// The encoding the attributes of one `<meta>` element name — a `charset`
    /// attribute, else an `http-equiv="Content-Type"` `content` — mapped the
    /// way §13.2.3.2 maps it: UTF-16 labels to UTF-8 and `x-user-defined` to
    /// windows-1252. Empty when the attributes name none. This is the function
    /// the prescan and the tree builder's §13.2.6.5 rule both ask.
    static std::string encoding_from_meta_attributes(
        const std::vector<std::pair<std::string, std::string>>& attributes);
};

} // namespace litebird
