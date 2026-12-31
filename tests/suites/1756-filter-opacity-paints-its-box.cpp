// Phase 1756, finding 1756: `filter: opacity()` was parsed into
// `ComputedStyle::filters` but never read by the paint path, so a box declaring
// `filter: opacity(0)` painted whole. CSS Filter Effects 1 §1.1 composes the
// `opacity()` amounts of a filter list into one group opacity over the box and
// all its descendants, multiplied by the `opacity` property, and a non-`none`
// filter creates a stacking context (paint_role's OutOfFlow).
//
// The oracle is the engine's own `opacity` property, which Chromium matches for
// a box whose only filter functions are `opacity()`: every case compares whole
// 240x240 pixel buffers, so a wrong alpha, a missing descendant, or a change in
// paint order shows up. The suite is red on base `c926798` at its first case.
TEST(filter_opacity_paints_its_box) {
    using namespace litebird;

    constexpr int kW = 240;
    constexpr int kH = 240;
    const Color page(1, 2, 3, 255);

    auto render = [&](const std::string& css, const std::string& body) {
        auto doc = HtmlParser::parse(
            "<!doctype html><html><head><style>"
            "html,body{margin:0;background:rgb(1,2,3)}"
            "#a{position:absolute;left:100px;top:100px;width:40px;height:24px;background:#f00}"
            "#kid{position:absolute;left:0;top:0;width:10px;height:10px;background:#0f0}"
            "#b{position:absolute;left:110px;top:110px;width:40px;height:24px;background:#00f}"
            "</style>" + css + "</head><body>" + body + "</body></html>");
        assert(doc);
        StyleResolver resolver = DocumentStyles::build_resolver(
            *doc, nullptr, static_cast<float>(kW), static_cast<float>(kH));
        const std::shared_ptr<LayoutBox> root =
            LayoutTree::build(doc, resolver, static_cast<float>(kW), static_cast<float>(kH));
        assert(root);
        // Named, not iterated from a temporary (the sanitizer job's stack-use-after-scope).
        const DisplayList list = DisplayList::build(root);
        BitmapRenderer bmp(kW, kH);
        bmp.clear(page);
        bmp.render(list);
        return bmp;
    };
    auto same = [&](const BitmapRenderer& a, const BitmapRenderer& b) {
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x)
                if (a.get_pixel(x, y) != b.get_pixel(x, y)) return false;
        return true;
    };
    const auto box = [](const std::string& attrs) { return "<div id=\"a\" " + attrs + "></div>"; };
    const auto page_of = [&](const std::string& css, const std::string& body) {
        return render(css, body);
    };

    // 1. `filter: opacity(0)` hides the box entirely, chrome included — the
    // named example of the open row. The control is `opacity: 0` and the empty
    // page; on base all three differ because the filter is ignored.
    {
        const auto filtered = page_of("", box("style=\"filter:opacity(0)\""));
        const auto prop = page_of("", box("style=\"opacity:0\""));
        const auto bare = page_of("", "");
        assert(same(bare, prop));
        assert(same(bare, filtered));
        for (int y = 100; y < 124; ++y)
            for (int x = 100; x < 140; ++x)
                assert(filtered.get_pixel(x, y) == page);
    }

    // 2. Fractional opacity, number and percentage forms, clamped out-of-range
    // values, and composition of several `opacity()` functions.
    assert(same(page_of("", box("style=\"filter:opacity(0.5)\"")),
                page_of("", box("style=\"opacity:0.5\""))));
    assert(same(page_of("", box("style=\"filter:opacity(50%)\"")),
                page_of("", box("style=\"opacity:0.5\""))));
    assert(same(page_of("", box("style=\"filter:opacity(0.2) opacity(0.5)\"")),
                page_of("", box("style=\"opacity:0.1\""))));
    assert(same(page_of("", box("style=\"filter:opacity(-1)\"")),
                page_of("", box("style=\"opacity:0\""))));
    assert(same(page_of("", box("style=\"filter:opacity(2)\"")),
                page_of("", box("style=\"opacity:1\""))));
    assert(same(page_of("", box("style=\"filter:none\"")),
                page_of("", box(""))));

    // 3. The filter's opacity multiplies the `opacity` property.
    assert(same(page_of("", box("style=\"filter:opacity(0.5);opacity:0.5\"")),
                page_of("", box("style=\"opacity:0.25\""))));

    // 4. A group opacity applies to the element and its descendants as one
    // layer: compositing each separately would double-blend the green child
    // over the red parent before the layer reaches the page.
    const auto nested = [](const std::string& style) {
        return "<div id=\"a\" style=\"" + style + "\"><div id=\"kid\"></div></div>";
    };
    {
        const auto filtered = page_of("", nested("filter:opacity(0.5)"));
        assert(same(filtered, page_of("", nested("opacity:0.5"))));
        assert(filtered.get_pixel(105, 105) != page);
    }
    // With `filter: opacity(0)` even a descendant paints nothing.
    {
        const auto filtered = page_of("", nested("filter:opacity(0)"));
        assert(same(page_of("", nested("opacity:0")), filtered));
        assert(same(page_of("", ""), filtered));
    }

    // 5. A filter creates a stacking context, so a filtered box paints as a
    // unit in paint order against a later overlapping positioned sibling.
    const auto pair = [](const std::string& style) {
        return "<div id=\"a\" style=\"" + style + "\"></div><div id=\"b\"></div>";
    };
    assert(same(page_of("", pair("filter:opacity(0.5)")),
                page_of("", pair("opacity:0.5"))));
}
