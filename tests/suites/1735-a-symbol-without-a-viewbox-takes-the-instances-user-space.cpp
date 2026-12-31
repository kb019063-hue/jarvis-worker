// Phase 1735, finding 1735: the tail Phase 1703 wrote down as "unwritten
// rather than unknown" — a `<use>` instance whose viewport is a `<symbol>`
// with **no** `viewBox`. Such a symbol's user space is the instance's
// `width`/`height` (SVG 2 §5.5 and §7.10): a `<use width="40" height="40">`
// makes a 40x40 viewport, whose normalised diagonal is 40, so a stylesheet's
// `stroke-width: 50%` inside it is 20 user units. The same symbol's case
// *with* a viewBox is Phase 1703's suite; this file is the arrangement with no
// viewBox at all, where the viewport comes only from the `<use>`.
//
// Both doors are measured: the stylesheet (which reaches the cascade) and the
// presentation attribute (which never did). Every number below is a device
// pixel of a 120x80 root viewport, whose own diagonal is 101.823.

TEST(a_symbol_without_a_viewbox_takes_the_instances_user_space) {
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

    // 1. A symbol with no viewBox, instanced 40x40 at (10, 10). Its user space
    // is 40x40 and the rect at x=10..14 carries a 20-unit stroke, so the band
    // is x in [0, 24] — device [10, 34] on a row through the middle of it.
    // The root's basis would put the band at [-10.5, 34.5], device
    // [-0.5, 44.5]: device x=38 is ink only under the root's basis, and x=20
    // is ink under both, which is the control.
    const std::string no_box =
        "<symbol id=\"sym\"><rect x=\"10\" y=\"10\" width=\"4\" height=\"4\"/></symbol>"
        "<use href=\"#sym\" x=\"10\" y=\"10\" width=\"40\" height=\"40\"/>";
    const auto stylesheet = render(sheet("rect{fill:none;stroke:black;stroke-width:50%}"), no_box);
    assert(ink(stylesheet, 20, 22));
    assert(blank(stylesheet, 38, 22));

    // 2. The same document with the length on the rect: the attribute door has
    // answered the instance since before either phase, and the two must agree
    // pixel for pixel down the whole row.
    const std::string no_box_attr =
        "<symbol id=\"sym2\"><rect x=\"10\" y=\"10\" width=\"4\" height=\"4\""
        " fill=\"none\" stroke=\"black\" stroke-width=\"50%\"/></symbol>"
        "<use href=\"#sym2\" x=\"10\" y=\"10\" width=\"40\" height=\"40\"/>";
    const auto attribute = render("", no_box_attr);
    for (int x = 0; x < 120; ++x) assert(ink(attribute, x, 22) == ink(stylesheet, x, 22));

    // 3. A non-uniform instance, 60x40: the viewport is still 1:1 — no viewBox
    // means no scaling — and its diagonal is 50.99, so 50% is 25.49 units and
    // the band is [-2.75, 26.75], device [7.25, 36.75]. Device x=40 separates
    // it from the root's 50.91, whose band reaches device 54.
    const std::string wide =
        "<symbol id=\"sym3\"><rect x=\"10\" y=\"10\" width=\"4\" height=\"4\"/></symbol>"
        "<use href=\"#sym3\" x=\"10\" y=\"10\" width=\"60\" height=\"40\"/>";
    const auto wide_image = render(sheet("rect{fill:none;stroke:black;stroke-width:50%}"), wide);
    assert(ink(wide_image, 10, 22));
    assert(blank(wide_image, 40, 22));

    // 4. A `<use>` with no width and no height: the symbol's viewport is the
    // whole of the parent's — 120x80, diagonal 101.823 — so 50% is 50.91 and
    // the band around a rect at user x=20..24 is [-5.46, 49.46], device
    // [4.54, 59.46] at the use's (10, 10). Any "zero-size instance" answer
    // would paint nothing at all.
    const std::string defaulted =
        "<symbol id=\"sym4\"><rect x=\"20\" y=\"20\" width=\"4\" height=\"4\"/></symbol>"
        "<use href=\"#sym4\" x=\"10\" y=\"10\"/>";
    const auto defaulted_image = render(sheet("rect{fill:none;stroke:black;stroke-width:50%}"), defaulted);
    assert(ink(defaulted_image, 6, 32));
    assert(blank(defaulted_image, 65, 32));

    // 5. Inheritance inside such an instance: the `50%` on a `<g>` in the
    // symbol is the instance's basis too, and reaches the rect.
    const std::string grouped =
        "<symbol id=\"sym5\"><g><rect x=\"10\" y=\"10\" width=\"4\" height=\"4\"/></g></symbol>"
        "<use href=\"#sym5\" x=\"10\" y=\"10\" width=\"40\" height=\"40\"/>";
    const auto grouped_image = render(sheet("g{stroke-width:50%}rect{fill:none;stroke:black}"), grouped);
    assert(ink(grouped_image, 20, 22));
    assert(blank(grouped_image, 38, 22));
}
