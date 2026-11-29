// Phase 572: the <use> instance sizes the referenced SVG viewport.
TEST(svg_use_referenced_viewport_paints_at_instance_size) {
    auto render = [](const std::string& content) {
        auto doc = HtmlParser::parse("<svg width='80' height='60' viewBox='0 0 80 60'>" + content + "</svg>");
        auto images = doc->get_elements_by_tag_name("svg");
        assert(!images.empty());
        auto image = SvgRenderer::render(images[0], 80, 60);
        assert(image);
        return image;
    };
    auto green = [](const auto& image, int x, int y) {
        auto c = image->get_pixel_color(x, y);
        return c.r == 0 && c.g == 255 && c.b == 0 && c.a == 255;
    };
    auto clear = [](const auto& image, int x, int y) {
        return image->get_pixel_color(x, y).a == 0;
    };
    const std::string source = "<defs><svg id='s' x='2' y='3' width='20' height='10' "
        "viewBox='0 0 10 10' preserveAspectRatio='none' fill='lime'>"
        "<rect width='10' height='10'/></svg></defs>";
    auto wide = render(source + "<use href='#s' x='5' y='7' width='40' height='20'/>");
    assert(green(wide, 7, 10) && green(wide, 46, 29));
    assert(clear(wide, 6, 10) && clear(wide, 47, 29) && clear(wide, 7, 30));
    auto width_only = render(source + "<use href='#s' width='40'/>");
    assert(green(width_only, 41, 12) && clear(width_only, 42, 12) && clear(width_only, 2, 13));
    auto default_size = render(source + "<use href='#s'/>");
    assert(green(default_size, 21, 12) && clear(default_size, 22, 12));
    auto zero = render(source + "<use href='#s' width='0' height='20'/>");
    assert(clear(zero, 2, 3));
    auto negative = render(source + "<use href='#s' width='40' height='-1'/>");
    assert(clear(negative, 2, 3));
    auto percentage = render(source + "<use href='#s' width='50%' height='50%'/>");
    assert(green(percentage, 41, 32) && clear(percentage, 42, 32));
    // A size on <use> does not resize an ordinary shape reference.
    auto rect = render("<defs><rect id='r' width='10' height='10' fill='lime'/></defs>"
                       "<use href='#r' width='40' height='20'/>");
    assert(green(rect, 9, 9) && clear(rect, 10, 9));
    // A self-reference remains guarded.
    auto cycle = render("<defs><svg id='s'><use href='#s'/></svg></defs>"
                        "<use href='#s' width='40' height='20'/>");
    assert(clear(cycle, 1, 1));
}
