// Phase 698, finding 698: a whitespace-only text node between two inline
// siblings of a block is a space of the line. The block parent dropped it,
// because build_boxes kept whitespace only under an inline parent, so
// `<b>Hello</b> <i>world</i>` painted its words touching.
TEST(a_space_between_inline_siblings_of_a_block_is_kept) {
    using namespace litebird;

    auto texts_for_html = [](const std::string& html) {
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 400.0f, 300.0f);
        assert(root);
        const DisplayList list = DisplayList::build(root);
        std::vector<DrawTextCommand> texts;
        for (const auto& command : list.commands()) {
            std::visit([&](auto&& value) {
                using T = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<T, DrawTextCommand>) texts.push_back(value);
            }, command);
        }
        return texts;
    };
    auto text_named = [](const std::vector<DrawTextCommand>& texts, const std::string& word) {
        for (const auto& text : texts) {
            if (text.text == word) return text;
        }
        assert(false && "the word is painted");
        return DrawTextCommand{};
    };
    const std::string style = "<body style=\"margin:0;font-size:40px;font-family:serif\">";

    // The space between the two inline elements is a width of the line: the
    // second word starts a space further on than when the two touch.
    const auto spaced = texts_for_html(style + "<p><b>Hello</b> <i>world</i></p></body>");
    const auto touching = texts_for_html(style + "<p><b>Hello</b><i>world</i></p></body>");
    const float gap = text_named(spaced, "world").position.x - text_named(touching, "world").position.x;
    assert(gap > 8.0f);
    assert(gap < 14.0f);

    // A `<div>` is a block parent too, and a span pair is the same case.
    const auto div_spaced = texts_for_html(style + "<div><span>KL</span> <span>MN</span></div></body>");
    const auto div_touching = texts_for_html(style + "<div><span>KL</span><span>MN</span></div></body>");
    const float div_gap =
        text_named(div_spaced, "MN").position.x - text_named(div_touching, "MN").position.x;
    assert(div_gap > 8.0f);

    // A space the line does not need is still not painted as a width: at the
    // start of a line, and between two blocks, the whitespace is removed as
    // before. The first word of `<p> <b>x</b></p>` starts at the edge.
    const auto leading = texts_for_html(style + "<p> <b>x</b></p></body>");
    assert(text_named(leading, "x").position.x == 0.0f);

    // Whitespace between two blocks makes no line: the second block sits
    // where it would without it.
    const auto blocks_spaced = texts_for_html(style + "<div><p>a</p> <p>b</p></div></body>");
    const auto blocks_touching = texts_for_html(style + "<div><p>a</p><p>b</p></div></body>");
    assert(text_named(blocks_spaced, "b").position.y == text_named(blocks_touching, "b").position.y);

    // A space after a line break is not painted either: `<br>` ends the line.
    const auto after_break = texts_for_html(style + "<p>a<br> <b>b</b></p></body>");
    assert(text_named(after_break, "b").position.x == 0.0f);
}
