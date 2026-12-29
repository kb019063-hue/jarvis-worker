// Phase 1471, finding 1471: SVG opacity follows the document cascade.
TEST(svg_opacity_follows_the_document_cascade) {
    using namespace litebird;

    const auto render = [](const std::string& head, const std::string& body,
                           const std::string& root_attrs = "") {
        auto doc = HtmlParser::parse("<!doctype html><html><head>" + head + "</head><body style=\"margin:0\">"
            "<svg id=\"s\" width=\"120\" height=\"80\" font-family=\"DejaVu Sans\" " + root_attrs + ">" +
            body + "</svg></body></html>");
        assert(doc);
        doc->set_viewport_size(120, 80);
        auto svg = doc->get_element_by_id("s");
        assert(svg);
        auto image = SvgRenderer::render(svg, 120.0f, 80.0f);
        assert(image && image->is_valid());
        return image;
    };
    const auto rect = [](const std::string& attrs = "", const std::string& id = "r") {
        return "<rect id=\"" + id + "\" x=\"12\" y=\"12\" width=\"60\" height=\"40\" fill=\"red\" stroke=\"blue\" stroke-width=\"6\" " + attrs + "/>";
    };
    const auto sheet = [](const std::string& css) { return "<style>" + css + "</style>"; };
    const auto pixel = [](const std::shared_ptr<ImageData>& image, int x, int y) {
        return Color::from_argb(image->get_pixel(x, y));
    };
    int checks = 0;
    const auto paints = [&](const std::shared_ptr<ImageData>& image, int fill, int stroke) {
        ++checks;
        const Color f = pixel(image, 40, 32), s = pixel(image, 10, 32);
        const Color ef = fill == 0 ? Color::transparent() : Color(255, 0, 0, static_cast<uint8_t>(fill));
        const Color es = stroke == 0 ? Color::transparent() : Color(0, 0, 255, static_cast<uint8_t>(stroke));
        if (f != ef || s != es) std::cerr << "opacity paint check " << checks << ": fill=" << f.to_hex() << "/" << int(f.a)
            << " stroke=" << s.to_hex() << "/" << int(s.a) << " expected=" << ef.to_hex() << "/" << int(ef.a)
            << "," << es.to_hex() << "/" << int(es.a) << '\n';
        assert(f == ef && s == es);
    };
    const auto same = [](const std::shared_ptr<ImageData>& a, const std::shared_ptr<ImageData>& b) {
        assert(a && b && a->width == b->width && a->height == b->height);
        for (int y = 0; y < a->height; ++y)
            for (int x = 0; x < a->width; ++x)
                if (a->get_pixel(x, y) != b->get_pixel(x, y)) return false;
        return true;
    };
    const auto max_alpha = [](const std::shared_ptr<ImageData>& image) {
        int out = 0;
        for (int y = 0; y < image->height; ++y)
            for (int x = 0; x < image->width; ++x)
                out = std::max(out, static_cast<int>(image->get_pixel(x, y) >> 24));
        return out;
    };

    paints(render("", rect()), 255, 255);
    paints(render("", rect("opacity=\".5\" fill-opacity=\".5\" stroke-opacity=\".5\"")), 64, 64);
    paints(render(sheet("#r{opacity:.5}"), rect()), 128, 128);
    paints(render("", sheet("#r{opacity:.5}") + rect()), 128, 128);
    paints(render(sheet("svg *{opacity:.5}"), rect("opacity=\".2\"")), 128, 128);
    paints(render(sheet("rect{opacity:.2}.x{opacity:.3}#r{opacity:.5}"), rect("class=\"x\" opacity=\".8\"")), 128, 128);
    paints(render(sheet("#r{opacity:.2}#r{opacity:.5}"), rect()), 128, 128);
    paints(render(sheet("#r{opacity:.2}"), rect("style=\"opacity:.5\"")), 128, 128);
    paints(render(sheet("#r{opacity:.5!important}"), rect("style=\"opacity:.2\"")), 128, 128);
    paints(render(sheet("#r{opacity:.2!important}"), rect("style=\"opacity:.5!important\"")), 128, 128);
    paints(render("", rect("style=\"opacity:.5!important;opacity:.2\"")), 128, 128);
    paints(render(sheet("#r{opacity:.5;opacity:bogus}"), rect("opacity=\".2\"")), 128, 128);
    paints(render(sheet("#r{opacity:bogus}"), rect("opacity=\".5\"")), 128, 128);
    paints(render(sheet("#r{opacity:.5}"), rect("style=\"opacity:bogus\"")), 128, 128);
    paints(render("", rect("style=\"opac\\69ty:.5\"")), 128, 128);

    // The three values are independent; fill/stroke opacity are inherited,
    // while opacity is non-inherited and an explicit inherit copies the parent.
    paints(render(sheet("g{fill-opacity:.5;stroke-opacity:.25}"), "<g><g>" + rect() + "</g></g>"), 128, 64);
    paints(render(sheet("g{fill-opacity:.5;stroke-opacity:.25}#r{fill-opacity:initial;stroke-opacity:unset}"),
                  "<g>" + rect() + "</g>"), 255, 64);
    paints(render(sheet("g{fill-opacity:.5;stroke-opacity:.25}#r{fill-opacity:inherit;stroke-opacity:inherit}"),
                  "<g>" + rect() + "</g>"), 128, 64);
    paints(render(sheet("g{opacity:.5}"), "<g>" + rect() + "</g>"), 128, 128);
    paints(render(sheet("g{opacity:.5}#r{opacity:inherit}"), "<g>" + rect() + "</g>"), 64, 64);
    paints(render(sheet("g{opacity:.5}#r{opacity:unset}"), "<g>" + rect() + "</g>"), 128, 128);
    paints(render(sheet("g{opacity:.5}#r{opacity:initial}"), "<g>" + rect() + "</g>"), 128, 128);
    paints(render(sheet("g{opacity:.5}#r{opacity:revert}"), "<g>" + rect("opacity=\".2\"") + "</g>"), 128, 128);
    paints(render(sheet("g{opacity:.5}g g{opacity:.5}"), "<g><g>" + rect() + "</g></g>"), 64, 64);
    paints(render(sheet("#s{opacity:.5}"), rect()), 128, 128);
    paints(render(sheet("#s{opacity:.5}"), rect("opacity=\".5\"")), 64, 64);
    paints(render(sheet("#r{opacity:0}"), rect()), 0, 0);

    // The opacity of a group and a shape is applied after its children or its
    // fill and stroke have painted, not once for each overlapping primitive.
    const std::string overlapping = "<rect x=\"10\" y=\"10\" width=\"60\" height=\"45\" fill=\"red\"/>"
                                    "<rect x=\"30\" y=\"10\" width=\"60\" height=\"45\" fill=\"blue\"/>";
    const auto group = render(sheet("g{opacity:.5}"), "<g>" + overlapping + "</g>");
    assert(pixel(group, 20, 32) == Color(255, 0, 0, 128));
    assert(pixel(group, 40, 32) == Color(0, 0, 255, 128));
    const auto shape = render(sheet("#r{opacity:.5}"), rect());
    assert(pixel(shape, 13, 32) == Color(0, 0, 255, 128));
    assert(pixel(shape, 40, 32) == Color(255, 0, 0, 128));

    // Number, percentage and math grammar; invalid values do not displace the
    // preceding declaration or the presentation hint.
    paints(render(sheet("#r{opacity:50%}"), rect()), 128, 128);
    paints(render(sheet("#r{opacity:calc(50%)}"), rect()), 128, 128);
    paints(render(sheet("#r{opacity:calc(.25 + .25)}"), rect()), 128, 128);
    paints(render(sheet("#r{opacity:calc(sibling-index() / 4)}"),
                  "<g><rect x=\"0\" y=\"0\" width=\"1\" height=\"1\" fill=\"none\"/>" + rect() + "</g>"), 128, 128);
    paints(render(sheet("#r{opacity:sibling-index()}"), rect("opacity=\".5\"")), 255, 255);
    paints(render(sheet("#r{opacity:min(.75, .5)}"), rect()), 128, 128);
    paints(render(sheet("#r{opacity:min(75%, 50%)}"), rect()), 128, 128);
    paints(render(sheet("#r{opacity:max(25%, 50%)}"), rect()), 128, 128);
    paints(render(sheet("#r{opacity:clamp(0%, 75%, 50%)}"), rect()), 128, 128);
    paints(render(sheet("#r{opacity:clamp(0%, 150%, 100%)}"), rect()), 255, 255);
    paints(render(sheet("#r{opacity:abs(-50%)}"), rect()), 128, 128);
    paints(render(sheet("#r{opacity:sign(50%)}"), rect()), 255, 255);
    paints(render(sheet("#r{opacity:sign(-50%)}"), rect()), 0, 0);
    paints(render(sheet("#r{opacity:calc(50% + .25)}"), rect("opacity=\".5\"")), 128, 128);
    paints(render(sheet("#r{opacity:clamp(0, 150%, 100%)}"), rect("opacity=\".5\"")), 128, 128);
    paints(render(sheet("#r{opacity:-.5}"), rect()), 0, 0);
    paints(render(sheet("#r{opacity:1.5}"), rect()), 255, 255);
    paints(render(sheet("#r{opacity:calc(1px)}"), rect("opacity=\".5\"")), 128, 128);
    paints(render(sheet("#r{opacity:1foo}"), rect("opacity=\".5\"")), 128, 128);
    paints(render(sheet("#r{fill-opacity:50%;stroke-opacity:25%}"), rect()), 128, 64);
    paints(render(sheet("#r{fill-opacity:calc(25% + 25%);stroke-opacity:calc(.25)}"), rect()), 128, 64);

    // Layers and rollback, including all and the presentation hint below author.
    paints(render(sheet("@layer a,b;@layer a{#r{opacity:.2}}@layer b{#r{opacity:.8}}"), rect()), 204, 204);
    paints(render(sheet("@layer a,b;@layer a{#r{opacity:.2!important}}@layer b{#r{opacity:.8!important}}"), rect()), 51, 51);
    paints(render(sheet("@layer a,b;@layer a{#r{opacity:.2}}@layer b{#r{opacity:.8;opacity:revert-layer}}"), rect()), 51, 51);
    paints(render(sheet("@layer a{#r{opacity:.2}}#r{opacity:revert-layer}"), rect("opacity=\".8\"")), 51, 51);
    paints(render(sheet("@layer a{#r{opacity:revert-layer}}"), rect("opacity=\".5\"")), 128, 128);
    paints(render(sheet("#r{opacity:.2}"), rect("style=\"opacity:revert-layer\"")), 51, 51);
    paints(render(sheet("#r{opacity:.2;opacity:revert-layer}"), rect("opacity=\".5\"")), 128, 128);
    paints(render(sheet("@layer a{#r{opacity:.2}}#r{all:revert-layer;fill:red;stroke:blue}"),
                  rect("opacity=\".8\"")), 51, 51);
    paints(render(sheet("@layer a{#r{fill-opacity:.5;stroke-opacity:.25}}#r{all:revert-layer;fill:red;stroke:blue}"),
                  rect("fill-opacity=\".8\" stroke-opacity=\".8\"")), 128, 64);
    // Phase 1521: all:initial/all:unset now reach stroke-width too (it was
    // attribute-only here), resetting it to its initial/inherited 1px and
    // moving the stroke off the sampled point; pin the width the sample
    // assumes (6, the attribute's) after the all:.
    paints(render(sheet("g{fill-opacity:.5;stroke-opacity:.25}#r{all:initial;fill:red;stroke:blue;stroke-width:6}"),
                  "<g>" + rect() + "</g>"), 255, 255);
    paints(render(sheet("g{fill-opacity:.5;stroke-opacity:.25}#r{all:unset;fill:red;stroke:blue;stroke-width:6}"),
                  "<g>" + rect() + "</g>"), 128, 64);

    // Variables are substituted after the cascade; invalid-at-computed-value
    // means initial for opacity and inherited for the paint opacities.
    paints(render(sheet("g{--o:.5}#r{opacity:var(--o)}"), "<g>" + rect("opacity=\".2\"") + "</g>"), 128, 128);
    paints(render(sheet("#r{opacity:var(--missing,.5)}"), rect("opacity=\".2\"")), 128, 128);
    paints(render(sheet("#r{opacity:var(--missing)}"), rect("opacity=\".2\"")), 255, 255);
    paints(render(sheet("g{fill-opacity:.5;stroke-opacity:.25}#r{fill-opacity:var(--missing);stroke-opacity:var(--missing)}"),
                  "<g>" + rect("fill-opacity=\".8\" stroke-opacity=\".8\"") + "</g>"), 128, 64);

    // Use instances inherit paint opacity from the host but their own opacity
    // is a separate group; selectors still match inside the referenced subtree.
    const std::string target = "<defs><rect id=\"target\" x=\"12\" y=\"12\" width=\"60\" height=\"40\" fill=\"red\" stroke=\"blue\" stroke-width=\"6\"/></defs>";
    paints(render(sheet("#target{opacity:.5}"), target + "<use href=\"#target\"/>"), 128, 128);
    paints(render(sheet("#target{opacity:.5}"), target + "<use href=\"#target\" opacity=\".5\"/>"), 64, 64);
    paints(render(sheet("use{fill-opacity:.5;stroke-opacity:.25}"), target + "<use href=\"#target\"/>"), 128, 64);
    const std::string symbol = "<defs><symbol id=\"mark\"><rect x=\"12\" y=\"12\" width=\"60\" height=\"40\" fill=\"red\" stroke=\"blue\" stroke-width=\"6\"/></symbol></defs>";
    paints(render(sheet("#mark{opacity:.5}"), symbol + "<use href=\"#mark\"/>"), 128, 128);
    paints(render(sheet("#mark{opacity:.5}"), symbol + "<use href=\"#mark\" opacity=\".5\"/>"), 64, 64);

    const std::string text = "<text x=\"10\" y=\"60\" font-size=\"40\" font-weight=\"bold\">AB</text>";
    const std::string text_hint = "<text x=\"10\" y=\"60\" font-size=\"40\" font-weight=\"bold\" opacity=\".5\">AB</text>";
    assert(same(render(sheet("text{opacity:.5}"), text), render("", text_hint)));
    assert(max_alpha(render(sheet("text{opacity:.5}"), text)) == 128);
    const std::string spans = "<text x=\"10\" y=\"60\" font-size=\"40\" font-weight=\"bold\">A<tspan>B</tspan>C</text>";
    const std::string span_hint = "<text x=\"10\" y=\"60\" font-size=\"40\" font-weight=\"bold\">A<tspan opacity=\".5\">B</tspan>C</text>";
    assert(same(render(sheet("tspan{opacity:.5}"), spans), render("", span_hint)));
    const std::string overlap_text = "<text x=\"10 10\" y=\"60\" font-size=\"40\" font-weight=\"bold\" fill=\"red\">AB</text>";
    assert(max_alpha(render(sheet("text{opacity:.5}"), overlap_text)) == 128);
    const std::string overlap_span = "<text y=\"60\" font-size=\"40\" font-weight=\"bold\" fill=\"red\">"
                                     "<tspan x=\"10 10\">AB</tspan></text>";
    assert(max_alpha(render(sheet("tspan{opacity:.5}"), overlap_span)) == 128);
    const std::string separate_spans = "<text y=\"60\" font-size=\"40\" font-weight=\"bold\" fill=\"red\">"
                                       "<tspan x=\"10\">A</tspan><tspan x=\"10\">B</tspan></text>";
    assert(max_alpha(render(sheet("tspan{opacity:.5}"), separate_spans)) == 192);
    const std::string nested_span = "<text y=\"60\" font-size=\"40\" font-weight=\"bold\" fill=\"red\">"
                                    "<tspan><tspan x=\"10 10\">AB</tspan></tspan></text>";
    assert(max_alpha(render(sheet("tspan{opacity:.5}"), nested_span)) == 64);

    {
        auto doc = HtmlParser::parse("<!doctype html><html><head><style>#r{opacity:.5}</style></head>"
                                     "<body><svg id=\"s\" width=\"120\" height=\"80\">" + rect("style=\"fill:red\"") +
                                     "</svg></body></html>");
        auto svg = doc->get_element_by_id("s"), el = doc->get_element_by_id("r");
        auto source = std::dynamic_pointer_cast<Text>(doc->head()->first_child()->first_child());
        assert(svg && el && source);
        paints(SvgRenderer::render(svg, 120.0f, 80.0f), 128, 128);
        assert(el->get_attribute("style") == "fill:red");
        source->set_text("#r{opacity:.25}");
        paints(SvgRenderer::render(svg, 120.0f, 80.0f), 64, 64);
        assert(el->get_attribute("style") == "fill:red");
    }

    // Detached and standalone SVG use their own presentation hints and styles.
    {
        auto svg = std::make_shared<Element>("svg", ElementNamespace::SVG);
        auto style = std::make_shared<Element>("style", ElementNamespace::SVG);
        style->append_child(std::make_shared<Text>("rect{opacity:.5;fill-opacity:.5;stroke-opacity:.25}"));
        svg->append_child(style);
        auto shape = std::make_shared<Element>("rect", ElementNamespace::SVG);
        shape->set_attribute("x", "12"); shape->set_attribute("y", "12");
        shape->set_attribute("width", "60"); shape->set_attribute("height", "40");
        shape->set_attribute("fill", "red"); shape->set_attribute("stroke", "blue");
        shape->set_attribute("stroke-width", "6");
        svg->append_child(shape);
        paints(SvgRenderer::render(svg, 120.0f, 80.0f), 64, 32);
    }
    {
        auto doc = std::make_shared<Document>();
        xml::XmlError error;
        const std::string source = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"120\" height=\"80\" "
                                   "fill=\"red\" stroke=\"blue\" fill-opacity=\".5\" stroke-opacity=\".25\">"
                                   "<rect x=\"12\" y=\"12\" width=\"60\" height=\"40\" stroke-width=\"6\"/></svg>";
        assert(xml::parse_xml_document(doc, source, error));
        auto svg = doc->document_element();
        assert(svg);
        paints(SvgRenderer::render(svg, 120.0f, 80.0f), 128, 64);
    }

    // getComputedStyle reads the same SVG hints and cascade, including the
    // inherited paint opacities and non-inherited opacity.
    {
        TestPage page;
        page.load("<!doctype html><head><style>g{opacity:.5;fill-opacity:.25;stroke-opacity:.75}"
                  "#a{opacity:.8;fill-opacity:50%;stroke-opacity:calc(.5)}#b{opacity:inherit}"
                  "#c{opacity:unset;fill-opacity:unset;stroke-opacity:initial}#d{opacity:var(--missing)}"
                  "#e{opacity:bogus;fill-opacity:bogus}#f{opacity:revert-layer}"
                  "@layer a{#g{opacity:.2;fill-opacity:.5;stroke-opacity:.25}}#g{all:revert-layer}"
                  "#h{opacity:calc(sibling-index() / 10)}#i{opacity:calc(1 / sibling-count())}"
                  "#j{opacity:sibling-index()}</style></head><body>"
                  "<svg><g><rect id=\"a\" opacity=\".2\" fill-opacity=\".2\" stroke-opacity=\".2\"/>"
                  "<rect id=\"b\"/><rect id=\"c\"/><rect id=\"d\" opacity=\".2\"/>"
                  "<rect id=\"e\" opacity=\".4\" fill-opacity=\".6\"/><rect id=\"f\" opacity=\".3\"/>"
                  "<rect id=\"g\" opacity=\".8\" fill-opacity=\".8\" stroke-opacity=\".8\"/><rect id=\"h\"/>"
                  "<rect id=\"i\"/><rect id=\"j\" opacity=\".5\"/></g></svg></body></html>");
        const auto computed = [&](const std::string& id, const std::string& property) {
            return page.js.eval("getComputedStyle(document.getElementById('" + id + "'))." + property).to_string();
        };
        assert(computed("a", "opacity") == "0.8");
        assert(computed("a", "fillOpacity") == "0.5");
        assert(computed("a", "strokeOpacity") == "0.5");
        assert(computed("b", "opacity") == "0.5");
        assert(computed("b", "fillOpacity") == "0.25");
        assert(computed("b", "strokeOpacity") == "0.75");
        assert(computed("c", "opacity") == "1");
        assert(computed("c", "fillOpacity") == "0.25");
        assert(computed("c", "strokeOpacity") == "1");
        assert(computed("d", "opacity") == "1");
        assert(computed("e", "opacity") == "0.4");
        assert(computed("e", "fillOpacity") == "0.6");
        assert(computed("f", "opacity") == "0.3");
        assert(computed("g", "opacity") == "0.2");
        assert(computed("g", "fillOpacity") == "0.5");
        assert(computed("g", "strokeOpacity") == "0.25");
        assert(computed("h", "opacity") == "0.8");
        assert(computed("i", "opacity") == "0.1");
        assert(computed("j", "opacity") == "1");
        page.js.eval("document.getElementById('a').style.opacity='min(75%, 50%)'");
        assert(computed("a", "opacity") == "0.5");
        page.js.eval("document.getElementById('a').style.opacity='sign(-50%)'");
        assert(computed("a", "opacity") == "0");
        page.js.eval("document.getElementById('a').style.opacity='calc(1px / 2px)';"
                     "document.getElementById('a').style.fillOpacity='calc(1px / 2px)';"
                     "document.getElementById('a').style.strokeOpacity='calc(1px / 4px)'");
        assert(computed("a", "opacity") == "0.5");
        assert(computed("a", "fillOpacity") == "0.5");
        assert(computed("a", "strokeOpacity") == "0.25");
        assert(page.js.eval("document.getElementById('a').style.opacity").to_string() == "calc(1px / 2px)");
        page.js.eval("document.getElementById('a').style.opacity='.3';"
                     "document.getElementById('a').style.fillOpacity='.6';"
                     "document.getElementById('a').style.strokeOpacity='.4'");
        assert(computed("a", "opacity") == "0.3");
        assert(computed("a", "fillOpacity") == "0.6");
        assert(computed("a", "strokeOpacity") == "0.4");
    }
}
