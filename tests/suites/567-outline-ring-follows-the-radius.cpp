// Phase 567, finding 567: an outline ring and a border band on a box with
// `border-radius` follow the corners. `DrawBorderCommand` carried the radius
// and `BitmapRenderer` never read it, so the band of a rounded box was a
// square ring: `border-radius: 12px; border: 6px solid` painted the four
// corners that the box itself had cut away, and the outline ring -- which is
// the same command -- was square on every rounded box, which the row of
// "Open tasks" has recorded since Phase 202.
TEST(an_outline_ring_follows_the_border_radius) {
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
    const auto is_red = [](const Color& c) { return c.r > 200 && c.g < 60 && c.b < 60; };
    const auto is_white = [](const Color& c) { return c.r > 240 && c.g > 240 && c.b > 240; };

    // ---------------------------------------------------------------------
    // 1. The outline ring on a rounded box: its outer curve is the border
    //    box's radius grown by `outline-offset + outline-width`, its inner
    //    curve the border box's own radius, and the two are concentric.
    // ---------------------------------------------------------------------
    {
        BitmapRenderer bmp(200, 200);
        bmp.clear(Color::white());
        Rect box;
        render("width:40px;height:40px;border-radius:12px;"
               "outline:4px solid #ff0000;outline-offset:0px", bmp, box);
        const int x0 = static_cast<int>(box.x);
        const int y0 = static_cast<int>(box.y);
        // The top-left corner of the ring's rectangle: inside the band's
        // square, 4.5px outside the outer curve, so nothing is painted.
        assert(is_white(bmp.get_pixel(x0 - 3, y0 - 3)));
        assert(is_white(bmp.get_pixel(x0 - 1, y0 - 2)));
        // The straight run of the same band paints as it always did.
        assert(is_red(bmp.get_pixel(x0 + 20, y0 - 2)));
        assert(is_red(bmp.get_pixel(x0 - 2, y0 + 20)));
        // On the diagonal the band is painted between the two curves
        // (12 < distance from the shared corner centre < 16) ...
        assert(is_red(bmp.get_pixel(x0 + 2, y0 + 2)));
        // ... and the box's inside, which the inner curve bounds, is not.
        assert(is_white(bmp.get_pixel(x0 + 6, y0 + 6)));
        assert(is_white(bmp.get_pixel(x0 + 20, y0 + 20)));
    }

    // A square box is unchanged: the ring keeps its four corners, which is
    // the control that says the mask only trims what the radius cut.
    {
        BitmapRenderer bmp(200, 200);
        bmp.clear(Color::white());
        Rect box;
        render("width:40px;height:40px;outline:4px solid #ff0000;outline-offset:0px", bmp, box);
        const int x0 = static_cast<int>(box.x);
        const int y0 = static_cast<int>(box.y);
        assert(is_red(bmp.get_pixel(x0 - 3, y0 - 3)));
        assert(is_red(bmp.get_pixel(x0 - 1, y0 - 2)));
    }

    // `outline-offset` moves the ring out and grows its curve with it, so the
    // band stays concentric with the box's corner rather than square-cornered
    // a few pixels further out.
    {
        BitmapRenderer bmp(200, 200);
        bmp.clear(Color::white());
        Rect box;
        render("width:40px;height:40px;border-radius:12px;"
               "outline:4px solid #ff0000;outline-offset:4px", bmp, box);
        const int x0 = static_cast<int>(box.x);
        const int y0 = static_cast<int>(box.y);
        // The band now runs from 8px outside the border box to 4px, on the
        // curve the offset grew: its own square corner is clear, its straight
        // runs are painted, the diagonal is painted between the two curves
        // (12 < d < 20) and the gap between it and the box is not.
        assert(is_white(bmp.get_pixel(x0 - 7, y0 - 7)));
        assert(is_red(bmp.get_pixel(x0 + 20, y0 - 6)));
        assert(is_red(bmp.get_pixel(x0 - 6, y0 + 20)));
        assert(is_red(bmp.get_pixel(x0 - 2, y0 - 2)));
        // The hole the ring encloses is the border box grown by the offset, so
        // the box itself is not painted over.
        assert(is_white(bmp.get_pixel(x0 + 10, y0 + 10)));
    }

    // ---------------------------------------------------------------------
    // 2. The same command draws the border band, so a rounded border follows
    //    its own corners: outer radius the box's, inner radius that less the
    //    border width (CSS Backgrounds 3 §5.2), floored at zero.
    // ---------------------------------------------------------------------
    {
        BitmapRenderer bmp(200, 200);
        bmp.clear(Color::white());
        Rect box;
        render("width:40px;height:40px;border-radius:20px;border:6px solid #ff0000", bmp, box);
        const int x0 = static_cast<int>(box.x);
        const int y0 = static_cast<int>(box.y);
        // Inside the border box but outside the outer curve: nothing.
        assert(is_white(bmp.get_pixel(x0 + 1, y0 + 1)));
        assert(is_white(bmp.get_pixel(x0 + 3, y0 + 2)));
        // The straight edge keeps its full width.
        assert(is_red(bmp.get_pixel(x0 + 26, y0 + 2)));
        assert(is_red(bmp.get_pixel(x0 + 2, y0 + 26)));
        // The diagonal band between the two curves (14 < d < 20) is painted,
        // and the padding box inside the inner curve is not.
        assert(is_red(bmp.get_pixel(x0 + 8, y0 + 8)));
        assert(is_white(bmp.get_pixel(x0 + 12, y0 + 12)));
    }

    // A border wider than the radius: the inner curve has no radius left, so
    // the band is bounded by the outer curve alone -- the padding box (20x20
    // here) is a rectangle in the middle, and the corners are cut by the outer
    // curve rather than squared off again.
    {
        BitmapRenderer bmp(200, 200);
        bmp.clear(Color::white());
        Rect box;
        render("width:20px;height:20px;border-radius:4px;border:10px solid #ff0000", bmp, box);
        const int x0 = static_cast<int>(box.x);
        const int y0 = static_cast<int>(box.y);
        assert(is_white(bmp.get_pixel(x0 + 0, y0 + 0)));
        assert(is_red(bmp.get_pixel(x0 + 5, y0 + 5)));
        // The border box is 40x40 (20px of content and 10px each way), so the
        // straight bands are 10px deep and the padding box in the middle is
        // the content rectangle.
        assert(is_red(bmp.get_pixel(x0 + 20, y0 + 2)));
        assert(is_red(bmp.get_pixel(x0 + 2, y0 + 20)));
        assert(is_white(bmp.get_pixel(x0 + 20, y0 + 20)));
        assert(is_white(bmp.get_pixel(x0 + 41, y0 + 20)));
    }

    // A rounded box whose radius has been clamped to half its shorter side —
    // a pill — has no square corner anywhere along its curve.
    {
        BitmapRenderer bmp(200, 200);
        bmp.clear(Color::white());
        Rect box;
        render("width:80px;height:20px;border-radius:40px;background:#ff0000", bmp, box);
        const int x0 = static_cast<int>(box.x);
        const int y0 = static_cast<int>(box.y);
        // The background still paints its own curve (the control for the
        // clamp), and its corner is clear.
        assert(is_red(bmp.get_pixel(x0 + 40, y0 + 10)));
        assert(is_white(bmp.get_pixel(x0 + 1, y0 + 0)));
    }
}
