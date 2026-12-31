// Phase 1700, finding 1521: the percentage basis of an SVG stroke length is
// the normalised diagonal of the viewport the element draws in, and a nested
// `<svg>` that establishes a viewport makes its own. Until this phase the
// cascade was built for the root viewport and every stroke length in the
// document resolved against that one diagonal, so `stroke-width: 50%` inside
// `<svg width="40" height="40">` was half of the root's 101.98 (50.91 user
// units) rather than half of 40.
//
// The shape of the fixture: the root `<svg>` is 120x80, whose normalised
// diagonal is hypot(120, 80) / sqrt(2) = 101.823. A nested `<svg>` at (10, 10)
// with `viewBox="0 0 40 40"` draws its children in a 40x40 user space whose
// diagonal is hypot(40, 40) / sqrt(2) = 40 exactly. Every assertion below is
// the pixel that separates the root's basis from the nested one.

TEST(svg_percentage_lengths_under_a_nested_svg) {
    using namespace litebird;

    const auto render = [](const std::string& body) {
        auto doc = HtmlParser::parse("<!doctype html><html><head></head><body style=\"margin:0\">"
            "<svg id=\"s\" width=\"120\" height=\"80\">" + body + "</svg></body></html>");
        assert(doc);
        doc->set_viewport_size(120, 80);
        auto svg = doc->get_element_by_id("s");
        assert(svg);
        auto image = SvgRenderer::render(svg, 120.0f, 80.0f);
        assert(image && image->is_valid());
        return image;
    };
    const auto ink = [](const std::shared_ptr<ImageData>& image, int x, int y) {
        return Color::from_argb(image->get_pixel(x, y)) == Color(0, 0, 0, 255);
    };
    const auto blank = [](const std::shared_ptr<ImageData>& image, int x, int y) {
        return Color::from_argb(image->get_pixel(x, y)) == Color::transparent();
    };

    // stroke-width: 50% of the nested viewport's 40 is a 20-unit stroke; 50%
    // of the root's 101.823 is 50.91. The rect's left edge runs down x=20 in
    // the nested space, so its band is x in [10, 30] at 20 units and
    // x in [-5.46, 45.46] at 50.91. Device x = 10 + nested x: the band reaches
    // device x = 20 at 20 units and device x = 4.5 at 50.91, so device
    // (14, 30) -- nested (4, 20) -- is ink only under the old basis.
    const std::string sized =
        "<svg x=\"10\" y=\"10\" width=\"40\" height=\"40\" viewBox=\"0 0 40 40\">"
        "<rect x=\"20\" y=\"20\" width=\"10\" height=\"10\" fill=\"none\" stroke=\"black\" stroke-width=\"50%\"/>"
        "</svg>";
    const auto sized_image = render(sized);
    assert(ink(sized_image, 25, 30));
    assert(blank(sized_image, 14, 30));

    // The same percentage on an element in the root viewport still takes the
    // root's diagonal: this is the answer Phase 1521 measured and it does not
    // move. At 50.91 units the band is device x in [-5.46, 45.46], and a rect
    // at x=20 covers device x = 14.
    const std::string flat =
        "<rect x=\"20\" y=\"20\" width=\"10\" height=\"10\" fill=\"none\" stroke=\"black\" stroke-width=\"50%\"/>";
    assert(ink(render(flat), 14, 30));

    // stroke-dashoffset: the pattern starts at -offset, so 50% of the nested
    // viewport's 35.355 is a phase of 17.678, which modulo the 10-unit period
    // is 7.678: the dashes cover nested [2.322, 7.322) and device [13, 17).
    // 50% of the root's 101.823 is 50.91, a phase of 0.91, and the dashes
    // cover device [19, 24) instead. So device x = 14 is ink inside and 21 is
    // ink only under the old basis.
    const std::string dashed =
        "<svg x=\"10\" y=\"10\" width=\"30\" height=\"40\" viewBox=\"0 0 30 40\">"
        "<line x1=\"0\" y1=\"20\" x2=\"30\" y2=\"20\" stroke=\"black\" stroke-width=\"4\""
        " stroke-dasharray=\"5 5\" stroke-dashoffset=\"50%\"/>"
        "</svg>";
    const auto dashed_image = render(dashed);
    assert(ink(dashed_image, 14, 30));
    assert(blank(dashed_image, 21, 30));
    // The same offset written out as the nested basis resolves it, and as the
    // root's would: the first is this image, the second is not.
    const std::string dashed_nested_px =
        "<svg x=\"10\" y=\"10\" width=\"30\" height=\"40\" viewBox=\"0 0 30 40\">"
        "<line x1=\"0\" y1=\"20\" x2=\"30\" y2=\"20\" stroke=\"black\" stroke-width=\"4\""
        " stroke-dasharray=\"5 5\" stroke-dashoffset=\"17.678\"/>"
        "</svg>";
    const std::string dashed_root_px =
        "<svg x=\"10\" y=\"10\" width=\"30\" height=\"40\" viewBox=\"0 0 30 40\">"
        "<line x1=\"0\" y1=\"20\" x2=\"30\" y2=\"20\" stroke=\"black\" stroke-width=\"4\""
        " stroke-dasharray=\"5 5\" stroke-dashoffset=\"50.91\"/>"
        "</svg>";
    const auto nested_px = render(dashed_nested_px);
    const auto root_px = render(dashed_root_px);
    assert(ink(nested_px, 14, 30) && blank(nested_px, 21, 30));
    assert(blank(root_px, 14, 30) && ink(root_px, 21, 30));

    // stroke-dasharray: 50% of the nested diagonal is 17.678 on and 17.678
    // off, so nested x = 20 is in the gap; 50% of the root's is 50.91 on and
    // 50.91 off, so the same point is ink under the old basis. Device x = 30
    // is nested x = 20.
    const std::string dasharray =
        "<svg x=\"10\" y=\"10\" width=\"30\" height=\"40\" viewBox=\"0 0 30 40\">"
        "<line x1=\"0\" y1=\"20\" x2=\"30\" y2=\"20\" stroke=\"black\" stroke-width=\"4\""
        " stroke-dasharray=\"50% 50%\"/>"
        "</svg>";
    const auto dasharray_image = render(dasharray);
    assert(blank(dasharray_image, 30, 30));
    assert(ink(dasharray_image, 20, 30));

    // A nested `<svg>` with no viewBox takes its `width` and `height`, which
    // are 40 by 40 here too, and a nested one that is a percentage of the
    // parent resolves against the parent's viewport: 50% of 120 x 50% of 80
    // is 60 x 40, whose diagonal is hypot(60, 40) / sqrt(2) = 50.99, and 50%
    // of it is 25.49 units.
    const std::string nested_no_box =
        "<svg x=\"10\" y=\"10\" width=\"50%\" height=\"50%\">"
        "<rect x=\"25\" y=\"20\" width=\"10\" height=\"10\" fill=\"none\" stroke=\"black\" stroke-width=\"50%\"/>"
        "</svg>";
    const auto no_box = render(nested_no_box);
    assert(ink(no_box, 30, 30));
    assert(blank(no_box, 12, 30));

    // Two levels: the inner `<svg>`'s own viewport is the basis inside it, not
    // the middle one's. The middle is 40 x 40 at (10, 10); the inner is
    // 20 x 20 at (5, 5) inside it, so its diagonal is 20 and 50% is 10 units.
    const std::string nested_twice =
        "<svg x=\"10\" y=\"10\" width=\"40\" height=\"40\" viewBox=\"0 0 40 40\">"
        "<svg x=\"5\" y=\"5\" width=\"20\" height=\"20\" viewBox=\"0 0 20 20\">"
        "<rect x=\"10\" y=\"10\" width=\"4\" height=\"4\" fill=\"none\" stroke=\"black\" stroke-width=\"50%\"/>"
        "</svg></svg>";
    const auto twice = render(nested_twice);
    // Device (22, 27) is inner (7, 12) -- inside the 10-unit stroke band --
    // and device (16, 16) is inner (1, 1), which only a basis wider than the
    // inner `<svg>` puts ink in.
    assert(ink(twice, 22, 27));
    assert(blank(twice, 16, 16));
}
