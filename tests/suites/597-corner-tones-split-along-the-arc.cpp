// Phase 597, finding 597: `groove`, `ridge`, `inset` and `outset` split their
// tones along a corner arc, not just along the straight runs. Phase 567
// shaped the band of a rounded box by its corner radius, but the four corner
// caps it paints were filled in one flat tone -- the horizontal edge's -- so
// a groove border's corner was the base colour, and an inset border's
// top-right corner was dark all the way across where the right edge is light.
// The cap now divides the corner by its diagonal between the two edges that
// meet there (the miter join), and within each half divides a two-tone band
// at half its depth from the corner's centre, which is where the straight
// band divides it too.
TEST(a_corner_cap_splits_its_tones_along_the_arc) {
    using namespace litebird;

    auto render = [](const std::string& css, BitmapRenderer& bmp, Rect& box) {
        const std::string html =
            "<body style=\"margin:40px;background:#ffffff\"><div id=box style=\"" + css +
            "\"></div></body>";
        auto doc = HtmlParser::parse(html);
        auto el = doc->get_element_by_id("box");
        assert(el);
        StyleResolver resolver;
        auto root = LayoutTree::build(doc, resolver, 200.0f, 200.0f);
        assert(root);
        assert(el->has_layout_box());
        box = el->bounding_box();
        bmp.render(DisplayList::build(root));
    };
    const auto dark_red = [](const Color& c) { return c.r == 127 && c.g == 0 && c.b == 0; };
    const auto light_red = [](const Color& c) { return c.r == 255 && c.g == 127 && c.b == 127; };
    const auto is_red = [](const Color& c) { return c.r > 200 && c.g < 60 && c.b < 60; };
    const auto is_white = [](const Color& c) { return c.r > 240 && c.g > 240 && c.b > 240; };

    // A 40px box with a 6px border and a 20px radius: the border box is 52px
    // square, the band runs between radii 14 and 20 from each corner's
    // centre, and a two-tone band divides at radius 17. The top-left corner
    // is where the top and left edges agree, so it isolates the radial split;
    // the top-right corner is where they disagree, so it isolates the
    // diagonal split between them.
    const std::string base = "width:40px;height:40px;border-radius:20px;border:6px ";

    // ---------------------------------------------------------------------
    // 1. `groove`: the outer half of the band is dark on the top and left
    //    edges and light on the right, the inner half the reverse. Along the
    //    top-left arc the cap divides at radius 17 -- dark outside it, light
    //    inside -- and along the top-right arc the diagonal hands the corner
    //    to the right edge, whose inner half is dark.
    // ---------------------------------------------------------------------
    {
        BitmapRenderer bmp(200, 200);
        bmp.clear(Color::white());
        Rect box;
        render(base + "groove #ff0000", bmp, box);
        const int x0 = static_cast<int>(box.x);
        const int y0 = static_cast<int>(box.y);
        const int w = static_cast<int>(box.width);
        // The straight runs, the control the arc is measured against.
        assert(dark_red(bmp.get_pixel(x0 + 20, y0 + 1)));    // top, outer half
        assert(light_red(bmp.get_pixel(x0 + 20, y0 + 4)));   // top, inner half
        assert(light_red(bmp.get_pixel(x0 + w - 2, y0 + 20)));  // right, outer half
        // The top-left cap: (6,6) is 19px from the centre (outer half),
        // (8,8) is 16px (inner half).
        assert(dark_red(bmp.get_pixel(x0 + 6, y0 + 6)));
        assert(light_red(bmp.get_pixel(x0 + 8, y0 + 8)));
        // The top-right cap: (42,6) is on the top edge's side of the diagonal
        // and in its outer half; (44,10) is on the right edge's side and in
        // its inner half, which for the right edge is dark.
        assert(dark_red(bmp.get_pixel(x0 + 42, y0 + 6)));
        assert(dark_red(bmp.get_pixel(x0 + 44, y0 + 10)));
        // Outside the outer curve and inside the inner one, nothing.
        assert(is_white(bmp.get_pixel(x0 + 2, y0 + 2)));
        assert(is_white(bmp.get_pixel(x0 + 12, y0 + 12)));
    }

    // ---------------------------------------------------------------------
    // 2. `ridge` is the exact inverse: light outside, dark inside on the top
    //    and left, and the right edge's inner half is light.
    // ---------------------------------------------------------------------
    {
        BitmapRenderer bmp(200, 200);
        bmp.clear(Color::white());
        Rect box;
        render(base + "ridge #ff0000", bmp, box);
        const int x0 = static_cast<int>(box.x);
        const int y0 = static_cast<int>(box.y);
        const int w = static_cast<int>(box.width);
        assert(light_red(bmp.get_pixel(x0 + 20, y0 + 1)));
        assert(dark_red(bmp.get_pixel(x0 + 20, y0 + 4)));
        assert(dark_red(bmp.get_pixel(x0 + w - 2, y0 + 20)));
        assert(light_red(bmp.get_pixel(x0 + 6, y0 + 6)));
        assert(dark_red(bmp.get_pixel(x0 + 8, y0 + 8)));
        assert(light_red(bmp.get_pixel(x0 + 42, y0 + 6)));
        assert(light_red(bmp.get_pixel(x0 + 44, y0 + 10)));
    }

    // ---------------------------------------------------------------------
    // 3. `inset` shades the whole band: dark on the top and left, light on
    //    the right. The top-left corner is dark throughout; the top-right
    //    corner is divided by its diagonal, dark on the top edge's side and
    //    light on the right edge's.
    // ---------------------------------------------------------------------
    {
        BitmapRenderer bmp(200, 200);
        bmp.clear(Color::white());
        Rect box;
        render(base + "inset #ff0000", bmp, box);
        const int x0 = static_cast<int>(box.x);
        const int y0 = static_cast<int>(box.y);
        const int w = static_cast<int>(box.width);
        assert(dark_red(bmp.get_pixel(x0 + 20, y0 + 1)));
        assert(light_red(bmp.get_pixel(x0 + w - 2, y0 + 20)));
        assert(dark_red(bmp.get_pixel(x0 + 6, y0 + 6)));
        assert(dark_red(bmp.get_pixel(x0 + 8, y0 + 8)));
        assert(dark_red(bmp.get_pixel(x0 + 42, y0 + 6)));
        assert(light_red(bmp.get_pixel(x0 + 44, y0 + 10)));
    }

    // ---------------------------------------------------------------------
    // 4. `outset` is the inverse shading: light on the top and left, dark on
    //    the right, divided the same way.
    // ---------------------------------------------------------------------
    {
        BitmapRenderer bmp(200, 200);
        bmp.clear(Color::white());
        Rect box;
        render(base + "outset #ff0000", bmp, box);
        const int x0 = static_cast<int>(box.x);
        const int y0 = static_cast<int>(box.y);
        const int w = static_cast<int>(box.width);
        assert(light_red(bmp.get_pixel(x0 + 20, y0 + 1)));
        assert(dark_red(bmp.get_pixel(x0 + w - 2, y0 + 20)));
        assert(light_red(bmp.get_pixel(x0 + 6, y0 + 6)));
        assert(light_red(bmp.get_pixel(x0 + 8, y0 + 8)));
        assert(light_red(bmp.get_pixel(x0 + 42, y0 + 6)));
        assert(dark_red(bmp.get_pixel(x0 + 44, y0 + 10)));
    }

    // ---------------------------------------------------------------------
    // 5. The control: a `solid` border is one tone, and the cap still paints
    //    it in that tone -- the split only touches the four shading styles.
    // ---------------------------------------------------------------------
    {
        BitmapRenderer bmp(200, 200);
        bmp.clear(Color::white());
        Rect box;
        render(base + "solid #ff0000", bmp, box);
        const int x0 = static_cast<int>(box.x);
        const int y0 = static_cast<int>(box.y);
        assert(is_red(bmp.get_pixel(x0 + 6, y0 + 6)));
        assert(is_red(bmp.get_pixel(x0 + 8, y0 + 8)));
        assert(is_red(bmp.get_pixel(x0 + 42, y0 + 6)));
        assert(is_red(bmp.get_pixel(x0 + 44, y0 + 10)));
        assert(is_white(bmp.get_pixel(x0 + 2, y0 + 2)));
    }
}
