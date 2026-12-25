// Phase 1303, finding 1303: a gradient background layer uses the same tile
// size, position and repeat geometry as a URL image when those properties ask
// for a non-default tile. The default full-box gradient and viewport-sized
// clips retain their canvas behavior; both distinctions are covered by the
// vendored css-backgrounds reftests alongside these pixel-level controls.
TEST(gradient_backgrounds_use_tile_geometry) {
    using namespace litebird;

    const auto paint = [](const std::string& css, int w, int h) {
        const std::string html = "<!doctype html><html><body style=\"margin:0\">"
                                 "<div style=\"position:absolute;left:0;top:0;width:" +
                                 std::to_string(w) + "px;height:" + std::to_string(h) +
                                 "px;background-color:white;" + css + "\"></div></body></html>";
        auto doc = HtmlParser::parse(html);
        assert(doc);
        StyleResolver resolver = DocumentStyles::build_resolver(
            *doc, nullptr, static_cast<float>(w + 20), static_cast<float>(h + 20));
        auto root = LayoutTree::build(doc, resolver, static_cast<float>(w + 20), static_cast<float>(h + 20));
        assert(root);
        BitmapRenderer bmp(w + 20, h + 20);
        bmp.clear(Color::white());
        bmp.render(DisplayList::build(root));
        return bmp;
    };

    // A 20px red-to-blue gradient repeated across a 60px box resets its ramp
    // at each tile instead of stretching one gradient across the whole box.
    {
        const auto bmp = paint(
            "background-image:linear-gradient(to right,red 0%,red 50%,blue 50%,blue 100%);"
            "background-size:20px 10px;background-repeat:repeat-x;",
            60, 10);
        const Color first_red = bmp.get_pixel(5, 5);
        const Color first_blue = bmp.get_pixel(15, 5);
        const Color next_red = bmp.get_pixel(25, 5);
        assert(first_red.r > 220 && first_red.b < 40);
        assert(first_blue.b > 220 && first_blue.r < 40);
        assert(next_red.r > 220 && next_red.b < 40);
    }

    // `space` places three 30px gradient tiles across 100px, leaving 5px
    // gaps between them rather than filling the gaps or using a 30px step.
    {
        const auto bmp = paint(
            "background-image:linear-gradient(to right,red 0%,red 50%,blue 50%,blue 100%);"
            "background-size:30px 30px;background-repeat:space;",
            100, 30);
        const Color gap = bmp.get_pixel(32, 15);
        const Color second_tile = bmp.get_pixel(37, 15);
        assert(gap.r > 220 && gap.g > 220 && gap.b > 220);
        assert(second_tile.r > 220 && second_tile.b < 40);
    }

    // `round` stretches 30px tiles to three equal 33⅓px tiles. At x=31 the
    // first tile is blue; at x=34 the next tile has restarted at red.
    {
        const auto bmp = paint(
            "background-image:linear-gradient(to right,red 0%,red 50%,blue 50%,blue 100%);"
            "background-size:30px 30px;background-repeat:round;",
            100, 30);
        const Color end_first = bmp.get_pixel(31, 15);
        const Color start_second = bmp.get_pixel(34, 15);
        assert(end_first.b > 220 && end_first.r < 40);
        assert(start_second.r > 220 && start_second.b < 40);
    }

    // A far-edge position places a no-repeat tile 10px from the right and
    // 5px from the bottom; pixels outside that tile retain the box color.
    {
        const auto bmp = paint(
            "background-image:linear-gradient(to right,red 0%,red 50%,blue 50%,blue 100%);"
            "background-size:20px 10px;background-repeat:no-repeat;"
            "background-position:right 10px bottom 5px;",
            60, 30);
        const Color outside = bmp.get_pixel(25, 20);
        const Color inside = bmp.get_pixel(32, 20);
        assert(outside.r > 220 && outside.g > 220 && outside.b > 220);
        assert(inside.r > 220 && inside.b < 40);
    }
}
