// Phase 681, finding 681: a block's decoration is propagated to in-flow
// descendants. The property is not inherited, so an inline child's computed
// style alone cannot carry the block's line to its text.
TEST(block_text_decoration_propagates_to_inline_descendants) {
    using namespace litebird;

    auto rects_for_html = [](const std::string& html) {
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 400.0f, 300.0f);
        assert(root);
        const DisplayList list = DisplayList::build(root);
        std::vector<DrawRectCommand> rects;
        for (const auto& command : list.commands()) {
            std::visit([&](auto&& value) {
                using T = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<T, DrawRectCommand>) rects.push_back(value);
            }, command);
        }
        return rects;
    };
    auto painted_rects = [&](const std::string& body) {
        return rects_for_html(
            "<div style=\"font-size:40px;font-family:serif;text-decoration:underline solid red\">" +
            body + "</div>");
    };

    const Color red{255, 0, 0, 255};
    const Color blue{0, 0, 255, 255};

    // Direct text already carries its block's style. It must still draw once,
    // not once from the text style and a second time from propagation.
    const auto direct = painted_rects("MM");
    assert(direct.size() == 1);
    assert(direct[0].color == red);

    // A child cannot cancel the ancestor's decoration with `none`.
    const auto cancelled = painted_rects(
        "<span style=\"text-decoration:none\">MM</span>");
    assert(cancelled.size() == 1);
    assert(cancelled[0].color == red);

    // The ancestor's line survives alongside a line introduced by the child;
    // each uses the style of the element that specified it.
    const auto added = painted_rects(
        "<span style=\"text-decoration:line-through solid blue\">MM</span>");
    bool has_red = false;
    bool has_blue = false;
    for (const auto& rect : added) {
        has_red = has_red || rect.color == red;
        has_blue = has_blue || rect.color == blue;
    }
    assert(has_red);
    assert(has_blue);

    // `currentcolor` belongs to the origin too: otherwise identical parent
    // and child underlines stay distinct when their colors differ.
    const auto currentcolor = rects_for_html(
        "<div style=\"font-size:40px;font-family:serif;color:red;text-decoration:underline\">"
        "<span style=\"color:blue;text-decoration:underline\">MM</span></div>");
    has_red = false;
    has_blue = false;
    for (const auto& rect : currentcolor) {
        has_red = has_red || rect.color == red;
        has_blue = has_blue || rect.color == blue;
    }
    assert(has_red);
    assert(has_blue);

    // Propagation follows in-flow descendants through another block container.
    const auto nested_block = painted_rects(
        "<section><span style=\"text-decoration:none\">MM</span></section>");
    assert(nested_block.size() == 1);
    assert(nested_block[0].color == red);

    // Atomic inline-blocks and out-of-flow children are not decorated by the
    // surrounding block; their own contents start a separate propagation scope.
    const auto atomic = painted_rects(
        "<span style=\"display:inline-block\"><span>MM</span></span>");
    assert(atomic.empty());
    const auto positioned = painted_rects(
        "<span style=\"position:absolute;left:0;top:0\">MM</span>");
    assert(positioned.empty());
    const auto floated = painted_rects("<span style=\"float:left\">MM</span>");
    assert(floated.empty());
    const auto decorated_float = painted_rects(
        "<div style=\"float:left;text-decoration:underline solid blue\">"
        "<span style=\"text-decoration:none\">MM</span></div>");
    assert(decorated_float.size() == 1);
    assert(decorated_float[0].color == blue);
}
