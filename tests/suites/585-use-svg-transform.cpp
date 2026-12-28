// Phase 585: nested SVG viewport transforms do not move their painted children.
TEST(svg_nested_viewport_transform_does_not_move_its_contents) {
    auto render = [](const std::string& content) {
        auto doc = HtmlParser::parse("<svg width='80' height='60' viewBox='0 0 80 60'>" + content + "</svg>");
        auto svgs = doc->get_elements_by_tag_name("svg");
        assert(!svgs.empty());
        auto img = SvgRenderer::render(svgs[0], 80, 60);
        assert(img);
        return img;
    };
    auto green = [](const auto& img, int x, int y) {
        auto c = img->get_pixel_color(x, y);
        return c.r == 0 && c.g == 255 && c.b == 0 && c.a == 255;
    };
    auto clear = [](const auto& img, int x, int y) {
        return img->get_pixel_color(x, y).a == 0;
    };
    auto instance = render("<defs><svg id='s' x='3' y='4' width='20' height='20' transform='translate(10 10)'>"
                           "<rect width='10' height='10' fill='lime'/></svg></defs>"
                           "<use href='#s' x='20' y='10' transform='translate(5 5)'/>");
    assert(green(instance, 28, 19) && green(instance, 37, 28));
    assert(clear(instance, 38, 29) && clear(instance, 20, 10));
    auto child = render("<defs><svg id='s' width='20' height='20' transform='translate(10 10)'>"
                        "<g transform='translate(6 7)'><rect width='10' height='10' fill='lime'/></g>"
                        "</svg></defs><use href='#s'/>");
    assert(green(child, 6, 7) && green(child, 15, 16));
    assert(clear(child, 16, 17));
    auto ordinary = render("<g transform='translate(20 10)'><svg x='3' y='4' width='20' height='20' "
                           "transform='translate(10 10)'><rect width='10' height='10' fill='lime'/>"
                           "</svg></g>");
    assert(green(ordinary, 23, 14) && clear(ordinary, 33, 24));
    auto rect = render("<defs><rect id='r' width='10' height='10' transform='translate(10 10)' "
                       "fill='lime'/></defs><use href='#r'/>");
    assert(green(rect, 10, 10) && clear(rect, 0, 0));
}
