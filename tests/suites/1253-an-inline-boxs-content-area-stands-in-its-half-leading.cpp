// Phase 1253, finding 1253: an inline box's content area stands half of its
// leading below the top of its line and half above the bottom of it (CSS 2.1
// §10.8.1), where the engine left it at the line's top. Chromium 158 puts a
// `<span>` in a 30px line 5px down, in a 20px line at the top, and in a 12px
// line 4px above it; each rectangle's vertical edges are whole pixels, floored.
//
// The face is the host's, so nothing below writes the content area down: it is
// measured at run time (the way 1175 measures a span's height), and the
// expectation is that measurement's half-leading. The differences between the
// cases are the browser's own arithmetic and do not depend on the face.
TEST(an_inline_boxs_content_area_stands_in_its_half_leading) {
    using namespace litebird;

    // A span alone in a line of `line-height: N`, and the boxes it is measured
    // with: the block (whose content box is the line's top) and the span.
    auto measure = [](float line_height) {
        auto doc = HtmlParser::parse(
            "<!doctype html><style>html,body{margin:0}</style>"
            "<div id='d' style='font:16px monospace;line-height:" +
            std::to_string(static_cast<int>(line_height)) +
            "px'><span id='s'>one</span></div>");
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        assert(root);
        // The block's own box is its layout box; an inline element's rectangle
        // is the one the fragment pass assembled on the element (finding
        // 1212), not the `InlineBox`'s, which stands for no geometry at all.
        std::map<std::string, Rect> found;
        std::function<void(const std::shared_ptr<LayoutBox>&)> walk =
            [&](const std::shared_ptr<LayoutBox>& b) {
                if (!b) return;
                if (b->node && b->node->is_element()) {
                    Element& el = *b->node->as_element();
                    const std::string id = el.get_attribute("id");
                    if (!id.empty()) {
                        found[id] = b->box_type == BoxType::InlineNode ? el.bounding_box()
                                                                       : b->dimensions.border_box();
                    }
                }
                for (const auto& ch : b->children) walk(ch);
            };
        walk(root);
        return found;
    };

    const auto twenty = measure(20.0f);
    const auto thirty = measure(30.0f);
    const auto twelve = measure(12.0f);
    const float content = twenty.at("s").height;

    // The content area is the face's ascent and descent -- not the line's
    // height, which is finding 1212's, and a sanity check here.
    assert(content > 0.0f);
    assert(content < 20.0f);

    // Where it stands: half of `line-height - content` down the line, floored.
    // In a 20px line with this host's 19px area that is 0, in a 30px line 5,
    // and in a 12px line (a negative leading) 4 above the line's top -- which
    // is what Chromium 158 answers, its own face giving the same three
    // numbers here.
    auto offset_in = [&](const std::map<std::string, Rect>& boxes) {
        return boxes.at("s").y - boxes.at("d").y;
    };
    auto half_leading = [&](float line_height) {
        return static_cast<float>(std::floor((line_height - content) / 2.0f));
    };
    assert(offset_in(twenty) == half_leading(20.0f));
    assert(offset_in(thirty) == half_leading(30.0f));
    assert(offset_in(twelve) == half_leading(12.0f));

    // The browser's own numbers for a 19px content area, as a relation: the
    // span in a 30px line stands 5 below the same span in a 20px line, and the
    // one in a 12px line 4 above it, whatever the face does to the content
    // area the two share.
    assert(offset_in(thirty) - offset_in(twenty) == 5.0f);
    assert(offset_in(twelve) - offset_in(twenty) == -4.0f);

    // And the content area is still the height it was: the line moves it and
    // does not resize it.
    assert(twenty.at("s").height == content);
    assert(thirty.at("s").height == content);
    assert(twelve.at("s").height == content);
}
