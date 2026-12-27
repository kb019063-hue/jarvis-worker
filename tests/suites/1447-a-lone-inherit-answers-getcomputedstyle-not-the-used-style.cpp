// Phase 1447, finding 1447

TEST(a_lone_inherit_answers_getcomputedstyle_not_the_used_style) {
    using namespace litebird;

    constexpr int kW = 800;
    constexpr int kH = 600;
    const Color white(255, 255, 255, 255);
    const Color blue(0, 0, 255, 255);
    const Color red(255, 0, 0, 255);
    const Color current(51, 102, 153, 255);

    auto render = [&](const std::string& css, const std::string& body) {
        auto doc = HtmlParser::parse("<!doctype html><style>html,body{margin:0;background:#ffffff}" +
                                     css + "</style>" + body);
        StyleResolver resolver = DocumentStyles::build_resolver(
            *doc, nullptr, static_cast<float>(kW), static_cast<float>(kH));
        auto root = LayoutTree::build(doc, resolver, static_cast<float>(kW), static_cast<float>(kH));
        assert(root);
        const DisplayList list = DisplayList::build(root);
        BitmapRenderer bmp(kW, kH);
        bmp.clear(white);
        bmp.render(list);
        return bmp;
    };

    // margin: inherit
    {
        const BitmapRenderer bmp = render(
            "div{width:10px;height:10px;background:blue} .parent{margin:11px} .child{margin:inherit}",
            "<div class=parent><div class=child></div></div>");
        // parent margin is 11, child margin is 11.
        // margin collapse: parent top margin 11 collapses with child top margin 11 -> 11.
        // horizontal margin does not collapse: left margin is 11 (parent) + 11 (child) = 22.
        assert(bmp.get_pixel(22, 11) == blue);
        assert(bmp.get_pixel(21, 11) == white);
    }

    // border-width: inherit
    {
        const BitmapRenderer bmp = render(
            "div{width:10px;height:10px;background:blue;border-style:solid;border-color:black} .parent{border-width:7px} .child{border-width:inherit}",
            "<div class=parent><div class=child></div></div>");
        // parent border 7. child border 7.
        // total top = 7 (parent) + 7 (child) = 14. Left = 14.
        assert(bmp.get_pixel(14, 14) == blue);
        assert(bmp.get_pixel(13, 13) == Color(0, 0, 0, 255));
    }

    // border-color: inherit
    {
        const BitmapRenderer bmp = render(
            "div{width:10px;height:10px;border-style:solid;border-width:3px} .parent{border-color:red;color:blue} .child{border-color:inherit;color:green}",
            "<div class=parent><div class=child></div></div>");
        // child border-color is inherit, so it takes parent's border-color (red).
        // if it were initial, it would take currentcolor (green).
        assert(bmp.get_pixel(3, 3) == red);
    }
}
