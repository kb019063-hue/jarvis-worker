// Phase 1500, finding 1500: `clip-path` and `clip` were dropped by the
// parser, so a box that declared one was painted whole. Chromium 158 clips
// the box to `clip-path: inset(...)` and, on an out-of-flow box, to
// `clip: rect(...)`, its chrome included. The figures are the pixels of one
// red 40x24 box at (100, 100) that Chromium 158 paints, read from a
// screenshot of each page.
//
// Still open, and not asserted: `clip-path: circle()`, `filter: opacity(0)`,
// `mask-image`, a paused animation, and `scale: 0` on a percentage `translate`.
TEST(clip_path_inset_and_clip_rect_paint_their_box) {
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

    // inset(0) keeps the whole box: 100..139 by 100..123, 960 pixels.
    {
        const Painted p = painted(render("clip-path:inset(0)"));
        assert(p.count == 960 && p.x0 == 100 && p.y0 == 100 && p.x1 == 139 && p.y1 == 123);
    }
    // inset(50%) leaves a box of no size: nothing is painted.
    assert(painted(render("clip-path:inset(50%)")).count == 0);
    // inset(0 20px 0 0) cuts 20px off the right: 100..119 by 100..123, 480 pixels.
    {
        const Painted p = painted(render("clip-path:inset(0 20px 0 0)"));
        assert(p.count == 480 && p.x0 == 100 && p.y0 == 100 && p.x1 == 119 && p.y1 == 123);
    }
    // clip: rect(0, 20px, 12px, 0) on an absolute box: 100..119 by 100..111, 240 pixels.
    {
        const Painted p = painted(render("clip:rect(0px,20px,12px,0px)"));
        assert(p.count == 240 && p.x0 == 100 && p.y0 == 100 && p.x1 == 119 && p.y1 == 111);
    }
    // clip: rect(0, 0, 0, 0) on an absolute box paints nothing.
    assert(painted(render("clip:rect(0px,0px,0px,0px)")).count == 0);
}
