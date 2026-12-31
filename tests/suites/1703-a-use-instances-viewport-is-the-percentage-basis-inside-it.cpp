// Phase 1703, finding 1703: the percentage basis of a stroke length is the
// viewport the element is *painted* in, and for a `<use>` instance that
// viewport belongs to the instance, not to any ancestor of the painted
// element. Phase 1700 gave the cascade `basis_for`, which walks the DOM to the
// nearest enclosing `<svg>`: right for a nested `<svg>`, wrong for an
// instance — `<use width="40" height="40">` over a `<symbol viewBox="0 0 20
// 20">` draws its children in a 20x20 user space that no ancestor of theirs
// describes, and over an `<svg width="10" height="10">` it draws them in a
// 40x40 one while their nearest `<svg>` ancestor still says 10x10.
//
// The painter knows this all along: `ref_w`/`ref_h` are the viewport it is
// painting the element in, and it already hands `ref_size` to the attribute
// and inline-style path — which is why `stroke-width="50%"` written as an
// *attribute* inside a `<use>` has always been right. Every assertion below
// uses the *stylesheet*, which goes through the cascade.
//
// Measured in device pixels of a 120x80 root viewport (diagonal 101.823), so
// a `50%` that reads the root draws a 50.91-unit stroke where the instance
// asks for 10 or 20.

TEST(a_use_instances_viewport_is_the_percentage_basis_inside_it) {
    using namespace litebird;

    const auto render = [](const std::string& head, const std::string& body) {
        auto doc = HtmlParser::parse("<!doctype html><html><head>" + head + "</head><body style=\"margin:0\">"
            "<svg id=\"s\" width=\"120\" height=\"80\">" + body + "</svg></body></html>");
        assert(doc);
        doc->set_viewport_size(120, 80);
        auto svg = doc->get_element_by_id("s");
        assert(svg);
        auto image = SvgRenderer::render(svg, 120.0f, 80.0f);
        assert(image && image->is_valid());
        return image;
    };
    const auto sheet = [](const std::string& css) { return "<style>" + css + "</style>"; };
    const auto ink = [](const std::shared_ptr<ImageData>& image, int x, int y) {
        return Color::from_argb(image->get_pixel(x, y)) != Color::transparent();
    };
    const auto blank = [](const std::shared_ptr<ImageData>& image, int x, int y) {
        return Color::from_argb(image->get_pixel(x, y)) == Color::transparent();
    };

    // 1. A `<symbol viewBox="0 0 20 20">`, instanced 20x20 at (10, 10): its
    // children draw in 20x20, whose diagonal is 20, so `stroke-width: 50%` is
    // 10 units and the rect's band around x=10..14 is [5, 19] in symbol space
    // — device [15, 29]. The root's basis would paint [ -15.5, 39.5 ] in
    // symbol space, device [-5.5, 49.5], so device x=12 and x=32 separate the
    // two answers, one on each side.
    const std::string symbol_case =
        "<symbol id=\"sym\" viewBox=\"0 0 20 20\">"
        "<rect x=\"10\" y=\"10\" width=\"4\" height=\"4\"/></symbol>"
        "<use href=\"#sym\" x=\"10\" y=\"10\" width=\"20\" height=\"20\"/>";
    const auto symbol_image = render(sheet("rect{fill:none;stroke:black;stroke-width:50%}"), symbol_case);
    assert(ink(symbol_image, 22, 22));
    assert(blank(symbol_image, 12, 22));
    assert(blank(symbol_image, 32, 22));

    // 2. The attribute path answers the same thing, and always has: the same
    // document with the length written on the rect rather than in the sheet.
    const std::string symbol_attr =
        "<symbol id=\"sym2\" viewBox=\"0 0 20 20\">"
        "<rect x=\"10\" y=\"10\" width=\"4\" height=\"4\" fill=\"none\" stroke=\"black\" stroke-width=\"50%\"/>"
        "</symbol>"
        "<use href=\"#sym2\" x=\"10\" y=\"10\" width=\"20\" height=\"20\"/>";
    const auto attr_image = render("", symbol_attr);
    for (int x = 0; x < 120; ++x) assert(ink(attr_image, x, 22) == ink(symbol_image, x, 22));

    // 3. A `<use>` of an `<svg width="10" height="10">` resized to 40x40: the
    // children draw in 40x40 (the use's width and height replace the target's
    // when it has no viewBox), diagonal 40, so `50%` is 20 units and the band
    // around x=5..7 is [-5, 17] — device [5, 27] at an offset of (10, 10).
    // The target's own 10x10, which is what a DOM walk sees, would give 5
    // units and a band of device [7.5, 19.5]: device x=24 is ink only under
    // the instance's basis.
    const std::string svg_case =
        "<svg id=\"t\" width=\"10\" height=\"10\">"
        "<rect x=\"5\" y=\"5\" width=\"2\" height=\"2\"/></svg>"
        "<use href=\"#t\" x=\"10\" y=\"10\" width=\"40\" height=\"40\"/>";
    const auto svg_image = render(sheet("rect{fill:none;stroke:black;stroke-width:50%}"), svg_case);
    assert(ink(svg_image, 24, 22));
    assert(blank(svg_image, 30, 22));

    // 4. An element in the root viewport still takes the root's diagonal: this
    // is Phase 1700's answer and it does not move. 50% of 101.823 is 50.91, so
    // the band around a rect at x=20..30 reaches device x=14.
    const std::string flat = "<rect x=\"20\" y=\"20\" width=\"10\" height=\"10\"/>";
    const auto flat_image = render(sheet("rect{fill:none;stroke:black;stroke-width:50%}"), flat);
    assert(ink(flat_image, 14, 30));
    assert(ink(flat_image, 5, 30));

    // 5. Inheritance inside the instance: a `50%` on a `<g>` in the symbol
    // reaches the rect, and resolves against the symbol's viewport too.
    const std::string grouped =
        "<symbol id=\"sym3\" viewBox=\"0 0 20 20\">"
        "<g><rect x=\"10\" y=\"10\" width=\"4\" height=\"4\"/></g></symbol>"
        "<use href=\"#sym3\" x=\"10\" y=\"10\" width=\"20\" height=\"20\"/>";
    const auto grouped_image = render(sheet("g{stroke-width:50%}rect{fill:none;stroke:black}"), grouped);
    assert(ink(grouped_image, 22, 22));
    assert(blank(grouped_image, 12, 22));
}
