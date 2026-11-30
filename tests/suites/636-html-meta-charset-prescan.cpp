// Phase 636, finding 636: an encoding declaration cut off by the 1,024-byte
// prescan window is not a complete attribute and cannot select a decoder.
TEST(html_meta_charset_prescan_ignores_attributes_cut_off_at_1024_bytes) {
    using namespace litebird;

    const auto padded = [](std::string_view suffix, std::string_view continuation) {
        std::string bytes(1024 - suffix.size(), ' ');
        bytes.append(suffix);
        // The continuation completes an otherwise valid declaration, but only
        // after the prescan window has ended.
        bytes.append(continuation);
        return bytes;
    };

    const std::string quoted = padded("<meta charset=\"shift_jis", "\" >tail");
    const std::string unquoted = padded("<meta charset=shift_jis", ">tail");
    assert(quoted.size() > 1024);
    assert(unquoted.size() > 1024);
    assert(HtmlParser::prescan_meta_charset(quoted).empty());
    assert(HtmlParser::prescan_meta_charset(unquoted).empty());

    // Once the attribute itself ends inside the window, the later end of the
    // start tag is not needed for the prescan to use it.
    std::string completed = "<meta charset=\"shift_jis\" ";
    completed.append(1024 - completed.size(), ' ');
    completed += ">";
    assert(HtmlParser::prescan_meta_charset(completed) == "Shift_JIS");

    std::string resolved;
    assert(HtmlParser::decode_bytes(quoted, {}, "UTF-8", &resolved) == quoted);
    assert(resolved == "UTF-8");
}
