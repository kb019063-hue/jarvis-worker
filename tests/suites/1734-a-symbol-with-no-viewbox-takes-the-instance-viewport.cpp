// Phase 1734, finding 1734: the unwritten half of Phase 1703's rule. A `<use>`
// instance whose viewport is a `<symbol>` **with no `viewBox`** takes the
// instance's `width`/`height` as its user space (SVG 2 §5.5, §7.10), so a
// percentage stroke length in a stylesheet resolves against the normalised
// diagonal of that instance — not of the root `<svg>`, and not of a viewBox
// the symbol does not have. Phase 1703 threaded `ref_w`/`ref_h`/`ref_size`
// from `render_element` into `resolve_element_style` and `resolve_paints`, and
// its suite covered a symbol *with* a viewBox and a resized `<svg>` instance;
// the no-viewBox symbol was unmeasured.
//
// Every case here asserts the stylesheet path against the pixel output of the
// attribute path (which was already right, because `render_element` hands
// `ref_size` to `apply_style_property`), and separates the instance's basis
// from the root's by pixels that only one of them paints. The root viewport
// is 120x80, diagonal 101.823, so `stroke-width: 50%` on the root is 50.91
// units — far wider than the 10 units of a 20x20 instance.

TEST(a_symbol_with_no_viewbox_takes_the_instance_viewport) {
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

    // 1. A `<symbol>` with no viewBox, instanced 20x20 at (10, 10). Its user
    // space is 20x20 (diagonal 20), so `stroke-width: 50%` is 10 units and the
    // band around the rect's x=10..14 is [5, 19] in symbol space — device
    // [15, 29]. The root's basis would paint device [-5.5, 49.5], so device
    // x=12 and x=32 separate the two answers, one on each side.
    const std::string symbol_case =
        "<symbol id=\"sym\"><rect x=\"10\" y=\"10\" width=\"4\" height=\"4\"/></symbol>"
        "<use href=\"#sym\" x=\"10\" y=\"10\" width=\"20\" height=\"20\"/>";
    const auto symbol_image = render(sheet("rect{fill:none;stroke:black;stroke-width:50%}"), symbol_case);
    assert(ink(symbol_image, 22, 22));
    assert(blank(symbol_image, 12, 22));
    assert(blank(symbol_image, 32, 22));
    assert(blank(symbol_image, 40, 22));

    // 2. The attribute path answers the same thing, and always has: compare
    // the whole scanline rather than a few sample points.
    const std::string symbol_attr =
        "<symbol id=\"sym2\">"
        "<rect x=\"10\" y=\"10\" width=\"4\" height=\"4\" fill=\"none\" stroke=\"black\" stroke-width=\"50%\"/>"
        "</symbol>"
        "<use href=\"#sym2\" x=\"10\" y=\"10\" width=\"20\" height=\"20\"/>";
    const auto attr_image = render("", symbol_attr);
    for (int x = 0; x < 120; ++x) assert(ink(attr_image, x, 22) == ink(symbol_image, x, 22));

    // 3. A larger instance of the same no-viewBox symbol: 40x40 gives a 40
    // diagonal and a 20-unit stroke, whose half-width is 10 and whose band
    // around x=10..14 is [0, 24] — device [10, 34] at (10, 10). The root's
    // 50.91-unit stroke has a half-width of 25.45 and reaches device 49.45:
    // device x=8 and x=46 are ink only under the root's basis.
    const std::string larger_case =
        "<symbol id=\"sym3\"><rect x=\"10\" y=\"10\" width=\"4\" height=\"4\"/></symbol>"
        "<use href=\"#sym3\" x=\"10\" y=\"10\" width=\"40\" height=\"40\"/>";
    const auto larger_image = render(sheet("rect{fill:none;stroke:black;stroke-width:50%}"), larger_case);
    assert(ink(larger_image, 32, 22));
    assert(blank(larger_image, 8, 22));
    assert(blank(larger_image, 46, 22));
    const std::string larger_attr =
        "<symbol id=\"sym4\">"
        "<rect x=\"10\" y=\"10\" width=\"4\" height=\"4\" fill=\"none\" stroke=\"black\" stroke-width=\"50%\"/>"
        "</symbol>"
        "<use href=\"#sym4\" x=\"10\" y=\"10\" width=\"40\" height=\"40\"/>";
    const auto larger_attr_image = render("", larger_attr);
    for (int x = 0; x < 120; ++x) assert(ink(larger_attr_image, x, 22) == ink(larger_image, x, 22));

    // 4. An inherited `50%` on a `<g>` inside the no-viewBox symbol resolves
    // against the instance's viewport too, exactly as it did with a viewBox.
    const std::string grouped =
        "<symbol id=\"sym5\"><g><rect x=\"10\" y=\"10\" width=\"4\" height=\"4\"/></g></symbol>"
        "<use href=\"#sym5\" x=\"10\" y=\"10\" width=\"20\" height=\"20\"/>";
    const auto grouped_image = render(sheet("g{stroke-width:50%}rect{fill:none;stroke:black}"), grouped);
    assert(ink(grouped_image, 22, 22));
    assert(blank(grouped_image, 12, 22));
    assert(blank(grouped_image, 32, 22));

    // 5. Percentages on the `<use>`'s own width and height resolve in the
    // enclosing viewport: `width="25%" height="25%"` of 120x80 is a 30x20
    // instance, diagonal sqrt(30^2 + 20^2)/sqrt(2) = 25.495, so `50%` is
    // 12.747 units and its half-width is 6.37 — a band around x=10..14 of
    // [3.63, 20.37], device [13.63, 30.37] at (10, 10). The root's 50.91-unit
    // stroke would reach device 49.45: x=36 separates the two.
    const std::string pct_size =
        "<symbol id=\"sym6\"><rect x=\"10\" y=\"10\" width=\"4\" height=\"4\"/></symbol>"
        "<use href=\"#sym6\" x=\"10\" y=\"10\" width=\"25%\" height=\"25%\"/>";
    const auto pct_image = render(sheet("rect{fill:none;stroke:black;stroke-width:50%}"), pct_size);
    assert(ink(pct_image, 26, 22));
    assert(blank(pct_image, 36, 22));
    const std::string pct_attr =
        "<symbol id=\"sym7\">"
        "<rect x=\"10\" y=\"10\" width=\"4\" height=\"4\" fill=\"none\" stroke=\"black\" stroke-width=\"50%\"/>"
        "</symbol>"
        "<use href=\"#sym7\" x=\"10\" y=\"10\" width=\"25%\" height=\"25%\"/>";
    const auto pct_attr_image = render("", pct_attr);
    for (int x = 0; x < 120; ++x) assert(ink(pct_attr_image, x, 22) == ink(pct_image, x, 22));
}
