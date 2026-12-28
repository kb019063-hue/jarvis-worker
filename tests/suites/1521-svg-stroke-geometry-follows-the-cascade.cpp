// Phase 1521, finding 1521: SVG stroke-width, stroke-linecap,
// stroke-linejoin, stroke-miterlimit, stroke-dashoffset and fill-rule follow
// the document cascade. On the base the painter read those six from the
// presentation attributes and the inline style only: a stylesheet's
// `rect{stroke-width:18}` over a `stroke-width="2"` attribute left the 2px
// stroke standing, `stroke-linecap:round` left the square cap, a bevel
// join or a miterlimit of 1 left the miter tip, `fill-rule:evenodd` left
// the overlap filled and `stroke-dashoffset:5` left the dash in place
// (measured through the CLI on the base, the same shapes as below). Inline
// style already beat the stylesheet, and still does. Every line below is
// the cascade's answer; `stroke-dasharray` stays attribute-only (finding
// 1521).

TEST(svg_stroke_geometry_follows_the_document_cascade) {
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
        return Color::from_argb(image->get_pixel(x, y)) == Color(0, 0, 0, 255);
    };
    const auto blank = [](const std::shared_ptr<ImageData>& image, int x, int y) {
        return Color::from_argb(image->get_pixel(x, y)) == Color::transparent();
    };

    // stroke-width: the stylesheet beats the hint, the hint beats nothing,
    // and a bogus value displaces neither.
    const std::string rect2 = "<rect x=\"12\" y=\"12\" width=\"60\" height=\"40\" fill=\"none\" stroke=\"black\" stroke-width=\"2\"/>";
    const auto thin = render("", rect2);
    assert(blank(thin, 18, 32) && ink(thin, 12, 32));
    const auto thick = render(sheet("rect{stroke-width:18}"), rect2);
    assert(ink(thick, 18, 32) && ink(thick, 12, 32));
    assert(blank(render(sheet("#s rect{stroke-width:2}"), "<rect x=\"12\" y=\"12\" width=\"60\" height=\"40\" fill=\"none\" stroke=\"black\" stroke-width=\"18\"/>"), 18, 32));
    assert(blank(render(sheet("rect{stroke-width:bogus}"), rect2), 18, 32));
    assert(ink(render(sheet("rect{stroke-width:2}"), "<rect x=\"12\" y=\"12\" width=\"60\" height=\"40\" fill=\"none\" stroke=\"black\" stroke-width=\"2\" style=\"stroke-width:18\"/>"), 18, 32));
    assert(blank(render(sheet("rect{stroke-width:2!important}"), "<rect x=\"12\" y=\"12\" width=\"60\" height=\"40\" fill=\"none\" stroke=\"black\" stroke-width=\"2\" style=\"stroke-width:18\"/>"), 18, 32));

    // Lengths resolve: calc(), var(), em against the element's font size,
    // and % of the viewport diagonal (hypot(120,80)/sqrt(2) ~= 101.8, so
    // 20% is a 20.4px stroke: in at x=18, out at x=24).
    assert(ink(render(sheet("rect{stroke-width:calc(9px * 2)}"), rect2), 18, 32));
    assert(ink(render(sheet(":root{--w:18px}rect{stroke-width:var(--w)}"), rect2), 18, 32));
    assert(ink(render(sheet("rect{font-size:9px;stroke-width:2em}"), rect2), 18, 32));
    const auto pct = render(sheet("rect{stroke-width:20%}"), rect2);
    assert(ink(pct, 18, 32) && blank(pct, 24, 32));
    // sibling-index() still resolves (the calc context scans siblings only
    // when a value names it -- the deep-dump mend, finding 1521): indices
    // 1 and 2 over a 9px unit, so the second rect's stroke is 18px.
    const std::string pair = std::string("<rect x=\"12\" y=\"12\" width=\"60\" height=\"40\" fill=\"none\" stroke=\"black\"/>") +
                             "<rect x=\"12\" y=\"54\" width=\"60\" height=\"24\" fill=\"none\" stroke=\"black\"/>";
    const auto sib = render(sheet("svg rect{stroke-width:calc(sibling-index() * 9px)}"), pair);
    assert(ink(sib, 15, 32) && blank(sib, 18, 32));
    assert(ink(sib, 19, 66) && blank(sib, 22, 66));

    // Inheritance: all six inherit. A group rule reaches the shape, unset
    // is inherit, initial is the property's own initial.
    const std::string bare = "<rect x=\"12\" y=\"12\" width=\"60\" height=\"40\" fill=\"none\" stroke=\"black\"/>";
    assert(ink(render(sheet("g{stroke-width:18}"), "<g>" + bare + "</g>"), 18, 32));
    assert(ink(render(sheet("g{stroke-width:18}rect{stroke-width:unset}"), "<g>" + bare + "</g>"), 18, 32));
    assert(blank(render(sheet("g{stroke-width:18}rect{stroke-width:initial}"), "<g>" + bare + "</g>"), 18, 32));
    // all:unset reaches stroke-width too (fill is re-pinned none after it,
    // since all:unset also unsets fill to its inherited black).
    assert(blank(render(sheet("rect{all:unset}rect{fill:none}"), "<rect x=\"12\" y=\"12\" width=\"60\" height=\"40\" fill=\"none\" stroke=\"black\" stroke-width=\"18\"/>"), 18, 32));

    // stroke-linecap: round extends past the butt endpoint at (60,40).
    const std::string line = "<line x1=\"10\" y1=\"40\" x2=\"60\" y2=\"40\" stroke=\"black\" stroke-width=\"20\" stroke-linecap=\"butt\"/>";
    assert(blank(render("", line), 64, 40));
    assert(ink(render(sheet("line{stroke-linecap:round}"), line), 64, 40));
    // Inheritance reaches the cap only where the element carries no hint of
    // its own: the butt attribute is a cascaded value and beats the
    // inherited round, as a presentation attribute should.
    assert(blank(render(sheet("g{stroke-linecap:round}"), "<g>" + line + "</g>"), 64, 40));
    assert(ink(render(sheet("g{stroke-linecap:round}"), "<g><line x1=\"10\" y1=\"40\" x2=\"60\" y2=\"40\" stroke=\"black\" stroke-width=\"20\"/></g>"), 64, 40));

    // stroke-linejoin and stroke-miterlimit at the apex (50,18) of a sharp
    // corner: the miter tip reaches about y=3, a bevel is cut at about
    // y=9, so (50,6) separates them. The corner's miter ratio is ~2.1.
    const std::string corner = "<path d=\"M30,55 L50,18 L70,55\" fill=\"none\" stroke=\"black\" stroke-width=\"16\" stroke-linejoin=\"miter\"/>";
    assert(ink(render("", corner), 50, 6));
    assert(blank(render(sheet("path{stroke-linejoin:bevel}"), corner), 50, 6));
    assert(blank(render(sheet("path{stroke-miterlimit:1}"), corner), 50, 6));
    assert(ink(render(sheet("path{stroke-miterlimit:4}"), corner), 50, 6));

    // fill-rule: the hole where the same-direction subpaths overlap.
    const std::string rings = "<path d=\"M20,10 h60 v60 h-60 Z M40,30 h20 v20 h-20 Z\" fill=\"black\" fill-rule=\"nonzero\"/>";
    assert(ink(render("", rings), 50, 40));
    const auto evenodd = render(sheet("path{fill-rule:evenodd}"), rings);
    assert(blank(evenodd, 50, 40) && ink(evenodd, 30, 20));

    // stroke-dashoffset shifts the attribute's dash pattern: at offset 0
    // x=17 is in the dash and x=27 in the gap; at offset 5 they swap.
    const std::string dashed = "<line x1=\"10\" y1=\"40\" x2=\"110\" y2=\"40\" stroke=\"black\" stroke-width=\"6\" stroke-dasharray=\"10 10\" stroke-dashoffset=\"0\"/>";
    assert(ink(render("", dashed), 17, 40) && blank(render("", dashed), 27, 40));
    const auto shifted = render(sheet("line{stroke-dashoffset:5}"), dashed);
    assert(blank(shifted, 17, 40) && ink(shifted, 27, 40));
}
