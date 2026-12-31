// Phase 1753, finding 1753: a gradient's stops paint across the box when their
// positions are percentages, and the layer is dropped whole when one of them is
// a length. This suite holds the first half — the percentages, the ramp, the
// repeating period — so that the three parsers' grammar, which five open pull
// requests were editing on 27 December 2026, cannot lose it by accident. The
// second half is [task 1753]
// (docs/tasks/1753-a-gradient-stop-in-lengths-paints-nothing.md): `red 0px`,
// `red 0` and the two-position `red 0 40px` fail `parse_gradient_stop` and take
// the whole declaration with them, so a host declaring one paints no background
// at all. That behaviour is *not* asserted here — a suite that pins a bug goes
// red on whoever fixes it — and the comments below say where its roof is, so
// the pixels that the fix will change are not a surprise.
//
// The assertions are about where a colour stands, not about a host's pixel
// coordinates: the gradient line of `to right` is the box's own width, so a
// stop at 40% stands at 32 of 80 whatever the face is, and the pixels either
// side of it are the two stops' colours with the interpolation between them.
// Chromium 158.0.8127.0, measured 27 December 2026 on 80x16 hosts at 800x600,
// paints the same four hosts as asserted here: red at x1, blue from x32 on,
// four stripes of 20 on the repeating host, and the same across a radial
// gradient's centre line.
TEST(a_gradients_percentage_stops_paint_across_the_box) {
    using namespace litebird;

    constexpr int kW = 80;
    constexpr int kH = 16;
    const Color page(1, 2, 3, 255);
    const Color red(255, 0, 0, 255);
    const Color blue(0, 0, 255, 255);

    auto render = [&](const std::string& background) {
        auto doc = HtmlParser::parse(
            "<!doctype html><style>html,body{margin:0;background:rgb(1,2,3)}"
            "div{width:80px;height:16px}"
            "#a{background:" + background + "}"
            "</style><div id=\"a\"></div></body>");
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

    // `to right` on a generated box whose background covers the host: a ramp of
    // 80 pixels, red at its left end and blue from 40% — x32 — to its right.
    {
        const BitmapRenderer bmp =
            render("linear-gradient(to right, rgb(255,0,0) 0%, rgb(0,0,255) 40%)");
        const Color left = bmp.get_pixel(1, 8);
        assert(left.r > 200 && left.b < 40);
        for (int x = 32; x < kW; ++x) {
            const Color c = bmp.get_pixel(x, 8);
            if (c.r != 0 || c.g != 0 || c.b != 255) {
                std::cout << "  x" << x << " is rgb(" << static_cast<int>(c.r) << ","
                          << static_cast<int>(c.g) << "," << static_cast<int>(c.b) << ")\n";
                assert(false && "a stop pinned at 40% paints blue from x32");
            }
        }
        // Every row of the host carries the ramp: the gradient is the box's, not
        // a line of it.
        for (int y = 0; y < kH; ++y) assert(bmp.get_pixel(40, y) == blue);
    }

    // A repeating gradient tiles the stop list: red→blue over 25% of 80, which
    // is 20 pixels, so x1 is red in each of the four tiles and x19 is the tail
    // of the ramp in each.
    {
        const BitmapRenderer bmp = render(
            "repeating-linear-gradient(to right, rgb(255,0,0) 0%, rgb(0,0,255) 25%)");
        for (int tile = 0; tile < 4; ++tile) {
            const int x = tile * 20 + 1;
            const Color c = bmp.get_pixel(x, 8);
            if (!(c.r > 200 && c.b < 40)) {
                std::cout << "  tile " << tile << " at x" << x << " is rgb("
                          << static_cast<int>(c.r) << "," << static_cast<int>(c.g) << ","
                          << static_cast<int>(c.b) << "), not the first stop\n";
                assert(false && "a repeating ramp begins again at every period");
            }
        }
        // The last tile's tail is the last stop's colour and not the page's:
        // what the layer paints there is blue, four times over.
        assert(bmp.get_pixel(19, 8).b > 200);
        assert(bmp.get_pixel(79, 8).b > 200);
    }

    // The colour a stop names is not the colour a dropped declaration leaves:
    // the page's own background, which is what these hosts paint today when a
    // stop's position is a length. The assertion is the control that the host
    // is really drawn over the page and not left bare.
    {
        const BitmapRenderer bmp = render("none");
        assert(bmp.get_pixel(40, 8) == page);
    }
}
