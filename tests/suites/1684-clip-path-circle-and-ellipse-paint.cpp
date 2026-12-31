// Phase 1684, finding 1684: `clip-path: circle()` and `clip-path: ellipse()`
// were stored by the parser and then not painted at all, so the box came out
// whole where Chromium 158 clips it to the shape (Phase 1500 took `inset()`
// and `clip: rect()`; its table names `circle(0)` as painting nothing there
// and the whole 960 px here). One red 40x24 box at (100, 100) on a dark page,
// as in Phase 1500's suite. The figures asserted are the geometry of the
// shapes (CSS Shapes 1 section 3.2 and 3.3): a percentage circle radius
// resolves against sqrt(width^2 + height^2)/sqrt(2) of the border box,
// `closest-side` is the least distance from the centre to a side, ellipse
// percentages are of the width and height respectively, and a pixel is pure
// red exactly when the shape covers it whole -- its centre at least half a
// pixel inside the curve, the same signed-distance reading the renderer's
// rounded clips use. Edge pixels are blends and are asserted only as
// "not the page colour" or "the page colour", never as a Chromium count:
// this suite's oracle is the shape, not Skia's scan converter.
TEST(clip_path_circle_and_ellipse_paint_their_box) {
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
        const DisplayList list = DisplayList::build(root);
        BitmapRenderer bmp(kW, kH);
        bmp.clear(page);
        bmp.render(list);
        return bmp;
    };
    // The pure-red pixels of the page: how many, and the box they make.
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
    auto changed = [&](const BitmapRenderer& bmp) {
        int n = 0;
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x)
                if (bmp.get_pixel(x, y) != page) ++n;
        return n;
    };

    // circle(0) paints nothing at all: no red, and no blend either.
    {
        const BitmapRenderer bmp = render("clip-path:circle(0)");
        assert(painted(bmp).count == 0 && changed(bmp) == 0);
    }
    // circle(12px at 50% 50%): centre (120,112), radius 12. Pure red is the
    // disc of radius 11.5 about the centre, pixel centres read: x 109..130,
    // y 101..122, and the corners stay the page colour.
    {
        const BitmapRenderer bmp = render("clip-path:circle(closest-side at 50% 50%)");
        const Painted p = painted(bmp);
        assert(p.x0 == 109 && p.x1 == 130 && p.y0 == 101 && p.y1 == 122);
        assert(bmp.get_pixel(120, 112) == red);
        assert(bmp.get_pixel(100, 100) == page && bmp.get_pixel(139, 123) == page);
        assert(p.count > 380 && p.count < 453);  // pi*12^2 = 452, less the blends
    }
    // The same disc spelled with its length, and with no radius at all:
    // `circle()` is closest-side at the centre.
    {
        const Painted a = painted(render("clip-path:circle(12px at 50% 50%)"));
        const Painted b = painted(render("clip-path:circle()"));
        const Painted c = painted(render("clip-path:circle(closest-side at 50% 50%)"));
        assert(a.count == b.count && a.x0 == b.x0 && a.x1 == b.x1 && a.y0 == b.y0 && a.y1 == b.y1);
        assert(a.count == c.count && a.x0 == c.x0 && a.x1 == c.x1 && a.y0 == c.y0 && a.y1 == c.y1);
    }
    // circle(50% at 50% 50%): the radius is half of sqrt((40^2+24^2)/2) =
    // 16.49px, wider than the box is tall, so the disc is cut by the top and
    // bottom of the box and the pure-red box is x 104..135 by y 100..123.
    {
        const BitmapRenderer bmp = render("clip-path:circle(50% at 50% 50%)");
        const Painted p = painted(bmp);
        assert(p.x0 == 104 && p.x1 == 135 && p.y0 == 100 && p.y1 == 123);
        assert(bmp.get_pixel(100, 100) == page && bmp.get_pixel(139, 112) == page);
    }
    // farthest-side at the centre is 20px: the leftmost column is a blend
    // (its centre is 19.5px out), the next is pure red, the corners page.
    {
        const BitmapRenderer bmp = render("clip-path:circle(farthest-side at 50% 50%)");
        assert(bmp.get_pixel(120, 112) == red && bmp.get_pixel(101, 112) == red);
        assert(bmp.get_pixel(100, 100) == page && bmp.get_pixel(100, 112) != red);
    }
    // A position at a corner: circle(6px at 0% 0%) is centred on (100,100),
    // so the box's own top-left pixel is inside it and its far corner is not.
    {
        const BitmapRenderer bmp = render("clip-path:circle(6px at 0% 0%)");
        assert(bmp.get_pixel(100, 100) == red);
        assert(bmp.get_pixel(139, 123) == page && bmp.get_pixel(139, 100) == page);
    }
    // A percentage position off centre: circle(10px at 25% 50%) is centred
    // on (110,112), so its disc reaches neither the box's right edge nor its
    // top-left corner. (The same disc spelled `closest-side` there is 10px
    // by the least-distance rule; that spelling is not asserted here -- see
    // finding 1684 on the declaration that arrived without its `circle(`.)
    {
        const BitmapRenderer bmp = render("clip-path:circle(10px at 25% 50%)");
        assert(bmp.get_pixel(110, 112) == red);
        assert(bmp.get_pixel(139, 112) == page && bmp.get_pixel(100, 100) == page);
    }
    // ellipse(20px 12px at 50% 50%) is the ellipse inscribed in the box:
    // the mid-height rows reach x 101..138 pure red, the corners are page,
    // and the pure area is below the box's 960 and near pi*20*12 = 754.
    {
        const BitmapRenderer bmp = render("clip-path:ellipse(20px 12px at 50% 50%)");
        const Painted p = painted(bmp);
        assert(p.x0 == 101 && p.x1 == 138 && p.y0 == 100 && p.y1 == 123);
        assert(bmp.get_pixel(120, 112) == red);
        assert(bmp.get_pixel(100, 100) == page && bmp.get_pixel(139, 123) == page);
        assert(p.count > 650 && p.count < 960);
    }
    // ellipse() with no radii is closest-side both ways, which at the centre
    // of this box is the inscribed ellipse above, pixel for pixel.
    {
        const Painted a = painted(render("clip-path:ellipse()"));
        const Painted b = painted(render("clip-path:ellipse(20px 12px at 50% 50%)"));
        assert(a.count == b.count && a.x0 == b.x0 && a.x1 == b.x1 && a.y0 == b.y0 && a.y1 == b.y1);
    }
    // ellipse percentages: 50% of the width and 50% of the height is the
    // inscribed ellipse again.
    {
        const Painted a = painted(render("clip-path:ellipse(50% 50% at center)"));
        const Painted b = painted(render("clip-path:ellipse(20px 12px at 50% 50%)"));
        assert(a.count == b.count && a.x0 == b.x0 && a.x1 == b.x1 && a.y0 == b.y0 && a.y1 == b.y1);
    }
}
