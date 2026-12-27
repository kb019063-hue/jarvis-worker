// Phase 1469, finding 1469: the individual transform properties `translate`,
// `rotate` and `scale` were dropped by the parser, so a box that declared one
// was painted where it stood; and `transform-origin` was not read at paint
// time, so every transform pivoted about the page's top-left corner. Chromium
// 158 paints the box about the centre of its border box, or about the origin
// the page declares. The figures are the pixels of one red 40x24 box at
// (100, 100) that Chromium 158 paints, read from a screenshot of each page.
//
// Still open, and not asserted: `clip-path`, `clip`, `filter: opacity(0)`,
// `mask-image`, a paused animation, and the rasterising of a rotated
// rectangle, which is painted as its axis-aligned bounding box.
TEST(individual_transform_properties_paint_about_transform_origin) {
    using namespace litebird;

    constexpr int kW = 240;
    constexpr int kH = 240;
    const Color page(1, 2, 3, 255);
    const Color red(255, 0, 0, 255);

    auto render = [&](const std::string& style) {
        auto doc = HtmlParser::parse(
            "<!doctype html><style>html,body{margin:0;background:rgb(1,2,3)}"
            "i{position:absolute;left:100px;top:100px;width:40px;height:24px;background:#f00}"
            "</style><i style=\"" + style + "\"></i>");
        StyleResolver resolver = DocumentStyles::build_resolver(
            *doc, nullptr, static_cast<float>(kW), static_cast<float>(kH));
        auto root = LayoutTree::build(doc, resolver, static_cast<float>(kW), static_cast<float>(kH));
        assert(root);
        // Named, not iterated from a temporary (the sanitizer job's stack-use-after-scope).
        const DisplayList list = DisplayList::build(root);
        BitmapRenderer bmp(kW, kH);
        bmp.clear(page);
        bmp.render(list);
        return bmp;
    };
    // The red pixels of the page: how many, and the box they make (x0, y0, x1, y1).
    struct Painted {
        int count;
        int x0, y0, x1, y1;
    };
    auto painted = [&](const BitmapRenderer& bmp) {
        Painted p{0, kW, kH, -1, -1};
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x)
                if (bmp.get_pixel(x, y) == red) {
                    ++p.count;
                    p.x0 = std::min(p.x0, x);
                    p.y0 = std::min(p.y0, y);
                    p.x1 = std::max(p.x1, x);
                    p.y1 = std::max(p.y1, y);
                }
        return p;
    };
    auto same = [](const Painted& a, const Painted& b) {
        return a.count == b.count && a.x0 == b.x0 && a.y0 == b.y0 && a.x1 == b.x1 && a.y1 == b.y1;
    };

    // translate: 10px 8px moves the box by (10, 8): 110..149 by 108..131, 960 pixels.
    {
        const Painted p = painted(render("translate:10px 8px"));
        assert(p.count == 960);
        assert(p.x0 == 110 && p.y0 == 108 && p.x1 == 149 && p.y1 == 131);
        // The same translate written as a transform paints the same box.
        assert(same(p, painted(render("transform:translate(10px,8px)"))));
    }
    // rotate: 90deg turns the 40x24 box's centre in place, a 24x40 box: 400 pixels here.
    {
        const Painted p = painted(render("rotate:90deg;width:40px;height:10px"));
        assert(p.count == 400);
        assert(p.x0 == 115 && p.y0 == 85 && p.x1 == 124 && p.y1 == 124);
        assert(same(p, painted(render("transform:rotate(90deg);width:40px;height:10px"))));
    }
    // scale: 0.5 halves the box about its centre (120, 112): 110..129 by 106..117, 240 pixels.
    {
        const Painted p = painted(render("scale:0.5"));
        assert(p.count == 240);
        assert(p.x0 == 110 && p.y0 == 106 && p.x1 == 129 && p.y1 == 117);
        assert(same(p, painted(render("transform:scale(0.5)"))));
    }
    // scale: 0 paints nothing, as a transform of scale 0 does.
    assert(painted(render("scale:0")).count == 0);
    // transform-origin: the top-left corner keeps the box where it is: 100..119 by 100..111.
    {
        const Painted p = painted(render("scale:0.5;transform-origin:0 0"));
        assert(p.count == 240 && p.x0 == 100 && p.y0 == 100 && p.x1 == 119 && p.y1 == 111);
        assert(same(p, painted(render("scale:0.5;transform-origin:left top"))));
    }
    // A bottom-right origin in percentages: the box moves to 120..139 by 112..123.
    {
        const Painted p = painted(render("scale:0.5;transform-origin:100% 100%"));
        assert(p.count == 240 && p.x0 == 120 && p.y0 == 112 && p.x1 == 139 && p.y1 == 123);
    }
    // A keyword pair written in the other order names the same origin.
    {
        const Painted p = painted(render("rotate:90deg;width:40px;height:10px;transform-origin:bottom right"));
        assert(p.count == 400 && p.x0 == 140 && p.y0 == 70 && p.x1 == 149 && p.y1 == 109);
    }
    // The individual properties and the transform compose in the spec's order:
    // translate, then rotate, then scale, then the transform list.
    {
        const Painted a = painted(render("translate:10px 8px;rotate:30deg;scale:1.5"));
        const Painted b = painted(render("transform:translate(10px,8px) rotate(30deg) scale(1.5)"));
        assert(a.count > 0 && same(a, b));
    }
}
