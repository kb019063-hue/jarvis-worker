// Phase 741, finding 741: background-clip is read, and its initial value is
// the border box. The property was parsed and reflected to script, and nothing
// read it: a background painted in the padding box, so a transparent or dotted
// border showed whatever lay beneath it. Reference page: background-clip-002
// (a green box under a dotted transparent border, over a red box, and no red).
TEST(background_clip_initial_value_paints_the_border_box) {
    using namespace litebird;

    // The rectangle of the green background, as the display list paints it.
    // The box is 100px wide and high, with a 10px dotted transparent border and
    // 5px of padding, so its border box is 130px, its padding box 110px and its
    // content 100px. The page has no other green.
    auto green_rect = [](const std::string& style) {
        auto doc = HtmlParser::parse(
            "<body style=\"margin:0\"><div id=b style=\"width:100px;height:100px;"
            "background-color:green;border:10px dotted transparent;padding:5px;" + style +
            "\"></div></body>");
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 400.0f, 400.0f);
        assert(root);
        const DisplayList list = DisplayList::build(root);
        std::optional<Rect> found;
        for (const auto& cmd : list.commands()) {
            std::visit([&](auto&& a) {
                using T = std::decay_t<decltype(a)>;
                if constexpr (std::is_same_v<T, DrawRectCommand>) {
                    if (a.color == Color(0, 128, 0)) found = a.rect;
                }
            }, cmd);
        }
        assert(found);
        return *found;
    };
    auto near = [](float a, float b) { return std::abs(a - b) < 0.01f; };
    auto is_box = [&](const Rect& r, float x, float size) {
        return near(r.x, x) && near(r.y, x) && near(r.width, size) && near(r.height, size);
    };

    // 1. The initial value is the border box: the green reaches under the border.
    assert(is_box(green_rect(""), 0.0f, 130.0f));

    // 2. The keywords: padding-box (inside the border), content-box (inside the padding).
    assert(is_box(green_rect("background-clip:padding-box"), 10.0f, 110.0f));
    assert(is_box(green_rect("background-clip:content-box"), 15.0f, 100.0f));
    assert(is_box(green_rect("background-clip:border-box"), 0.0f, 130.0f));

    // 3. `text` paints the padding box, as the engine did before this was read.
    assert(is_box(green_rect("background-clip:text"), 10.0f, 110.0f));

    // 4. A list is one entry per layer, and the colour takes the bottom-most
    //    layer's entry. Two images: the second entry, content-box.
    assert(is_box(green_rect("background-clip:border-box, content-box;background-image:none, none"),
                  15.0f, 100.0f));
    //    One image: the first entry, content-box, is the only layer.
    assert(is_box(green_rect("background-clip:content-box, border-box;background-image:none"),
                  15.0f, 100.0f));
    //    Three entries over two layers: the third is ignored.
    assert(is_box(green_rect("background-clip:border-box, padding-box, content-box;background-image:none, none"),
                  10.0f, 110.0f));

    // 5. The shorthand resets background-clip to its initial value.
    assert(is_box(green_rect("background-clip:content-box;background:green"), 0.0f, 130.0f));

    // 6. A list with an entry that is not a box keyword is an invalid declaration:
    //    dropped whole, so the value it had (the initial value) stays.
    assert(is_box(green_rect("background-clip:border-box, nonsense"), 0.0f, 130.0f));
}
