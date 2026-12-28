// Native button's 1px themed stroke is not an authored 2px CSS border.
TEST(native_button_keeps_authored_border_styles) {
    using namespace litebird;
    auto check = [](const std::string& tag, const std::string& declaration,
                    EdgeStyles styles, float expected_width) {
        auto doc = HtmlParser::parse("<!doctype html><body style='margin:0'><" + tag +
            " style='" + declaration + "'>" + (tag == "button" ? "</button>" : ""));
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 300, 100);
        assert(root);
        const DisplayList list = DisplayList::build(root);
        size_t found = 0;
        for (const auto& command : list.commands()) {
            if (const auto* border = std::get_if<DrawBorderCommand>(&command)) {
                assert(border->styles == styles);
                assert(border->width.top == expected_width);
                assert(border->width.right == expected_width);
                assert(border->width.bottom == expected_width);
                assert(border->width.left == expected_width);
                ++found;
            }
        }
        assert(found == 1);
    };
    const EdgeStyles solid(BorderStyle::Solid);
    check("button", "", solid, 1);
    check("input type=submit", "", solid, 1);
    check("button", "border:2px dashed #767676", EdgeStyles(BorderStyle::Dashed), 2);
    check("button", "border:2px dotted #767676", EdgeStyles(BorderStyle::Dotted), 2);
    check("button", "border:2px double #767676", EdgeStyles(BorderStyle::Double), 2);
    check("input type=reset", "border:2px dashed #767676", EdgeStyles(BorderStyle::Dashed), 2);
    check("button", "border-style:solid dashed solid dotted",
          EdgeStyles(BorderStyle::Solid,BorderStyle::Dashed,BorderStyle::Solid,BorderStyle::Dotted), 2);
    check("button", "border:2px solid red", solid, 2);
}
