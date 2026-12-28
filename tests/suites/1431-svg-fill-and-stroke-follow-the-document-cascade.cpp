// Phase 1431, finding 1431: SVG paint follows the document cascade.
TEST(svg_fill_and_stroke_follow_the_document_cascade) {
    using namespace litebird;

    const auto render = [](const std::string& head, const std::string& body,
                           const std::string& root_attrs = "", const std::string& root_id = "s") {
        const std::string html = "<!doctype html><html><head>" + head + "</head><body style=\"margin:0\">"
            "<svg id=\"" + root_id + "\" width=\"120\" height=\"80\" font-family=\"DejaVu Sans\" " + root_attrs + ">" +
            body + "</svg></body></html>";
        auto doc = HtmlParser::parse(html);
        assert(doc);
        doc->set_viewport_size(120, 80);
        auto svg = doc->get_element_by_id(root_id);
        assert(svg);
        auto image = SvgRenderer::render(svg, 120.0f, 80.0f);
        assert(image && image->is_valid());
        return image;
    };
    const auto rect = [](const std::string& attrs = "") {
        return "<rect id=\"r\" x=\"12\" y=\"12\" width=\"60\" height=\"40\" " + attrs + "/>";
    };
    const auto pixel = [](const std::shared_ptr<ImageData>& image, int x, int y) {
        return Color::from_argb(image->get_pixel(x, y));
    };
    const auto paints = [&](const std::shared_ptr<ImageData>& image, Color fill, Color stroke) {
        assert(pixel(image, 40, 32) == fill);
        assert(pixel(image, 10, 32) == stroke);
    };
    const auto same = [](const std::shared_ptr<ImageData>& a, const std::shared_ptr<ImageData>& b) {
        assert(a && b && a->width == b->width && a->height == b->height);
        for (int y = 0; y < a->height; ++y) {
            for (int x = 0; x < a->width; ++x) {
                if (a->get_pixel(x, y) != b->get_pixel(x, y)) return false;
            }
        }
        return true;
    };
    const auto red = Color::red(), blue = Color::blue(), green = Color::green(), black = Color::black();
    const auto orange = Color(255, 165, 0), transparent = Color::transparent();
    const std::string wide = "stroke-width=\"6\"";
    const std::string hinted = rect("fill=\"orange\" stroke=\"orange\" " + wide);

    // Defaults and the presentation-only baseline; no author CSS is required.
    paints(render("", rect()), black, transparent);
    paints(render("", rect("fill=\"none\" stroke=\"none\" " + wide)), transparent, transparent);
    paints(render("", rect("fill=\"red\" stroke=\"blue\" " + wide)), red, blue);
    paints(render("<style>#r{stroke:blue}</style>", rect(wide)), black, blue);
    paints(render("<style>#r{fill:red}</style>", rect(wide)), red, transparent);

    // The document and embedded SVG styles beat presentation hints, even at
    // universal specificity. Specificity, source order and inline precedence
    // are the same as for the shared document cascade.
    const std::string rules = "<style>#r{fill:red;stroke:blue}</style>";
    paints(render(rules, hinted), red, blue);
    paints(render("", "<style>#r{fill:red;stroke:blue}</style>" + hinted), red, blue);
    paints(render("<style>*{fill:red;stroke:blue}</style>", hinted), red, blue);
    paints(render("<style>rect{fill:green;stroke:green}.x{fill:blue;stroke:blue}#r{fill:red;stroke:green}</style>",
                  rect("class=\"x\" fill=\"orange\" stroke=\"orange\" " + wide)), red, green);
    paints(render("<style>#r{fill:green;stroke:green}#r{fill:red;stroke:blue}</style>", hinted), red, blue);
    paints(render(rules, rect("fill=\"orange\" stroke=\"orange\" style=\"fill:green;stroke:orange\" " + wide)), green, orange);
    paints(render("<style>#r{fill:red!important;stroke:blue!important}</style>",
                  rect("fill=\"orange\" stroke=\"orange\" style=\"fill:green;stroke:orange\" " + wide)), red, blue);
    paints(render("<style>#r{fill:red!important;stroke:blue!important}</style>",
                  rect("style=\"fill:green!important;stroke:orange!important\" " + wide)), green, orange);
    paints(render("<style>#r{fill:red;fill:bogus;stroke:blue}</style>", hinted), red, blue);
    paints(render("<style>#r{fill:bogus;stroke:bogus}</style>", hinted), orange, orange);
    paints(render(rules, rect("fill=\"orange\" stroke=\"orange\" style=\"fill:green;fill:bogus;stroke:bogus\" " + wide)), green, blue);
    paints(render("", rect("style=\"f\\69ll:green;str\\6f ke:blue\" " + wide)), green, blue);

    // Layers and rollback: a lower layer supplies a value for revert-layer,
    // but a same-layer rule cannot; unlayered and inline are separate tiers.
    paints(render("<style>@layer a,b;@layer a{#r{fill:red;stroke:red}}@layer b{#r{fill:blue;stroke:blue}}</style>", hinted), blue, blue);
    paints(render("<style>@layer a,b;@layer a{#r{fill:red!important;stroke:red!important}}@layer b{#r{fill:blue!important;stroke:blue!important}}</style>", hinted), red, red);
    paints(render("<style>@layer a,b;@layer a{#r{fill:red;stroke:red}}@layer b{#r{fill:blue;fill:revert-layer;stroke:blue;stroke:revert-layer}}</style>", hinted), red, red);
    paints(render("<style>@layer a,b;@layer a{#r{fill:red!important;stroke:red!important}}@layer b{#r{fill:blue!important;fill:revert-layer!important;stroke:blue!important;stroke:revert-layer!important}}</style>", hinted), red, red);
    paints(render("<style>@layer a,b;@layer a{#r{fill:revert-layer;stroke:revert-layer}}</style>", hinted), orange, orange);
    paints(render("<style>@layer a{#r{fill:blue;stroke:blue}}#r{fill:green;fill:revert-layer;stroke:green;stroke:revert-layer}</style>", hinted), blue, blue);
    paints(render("<style>#r{fill:green;stroke:blue}</style>",
                  rect("fill=\"orange\" stroke=\"orange\" style=\"fill:revert-layer;stroke:revert-layer\" " + wide)), green, blue);
    paints(render("<style>#r{fill:green!important;stroke:blue!important}</style>",
                  rect("style=\"fill:revert-layer!important;stroke:revert-layer!important\" " + wide)), green, blue);
    paints(render("<style>#r{fill:green;stroke:green}@layer a{#r{fill:blue!important;fill:revert-layer!important;stroke:blue!important;stroke:revert-layer!important}}</style>",
                  hinted), orange, orange);
    paints(render("<style>#r{fill:green;stroke:green}@layer a{#r{fill:blue!important;fill:revert-layer!important;stroke:blue!important;stroke:revert-layer!important}}</style>",
                  rect(wide)), black, transparent);

    // CSS-wide values and all: fill, stroke and color all inherit, but their
    // initial values differ. `revert` discards an element's presentation hint.
    const auto nested = [&](const std::string& attrs) {
        return "<g fill=\"red\" stroke=\"blue\"><g>" + rect(attrs + " " + wide) + "</g></g>";
    };
    paints(render("", nested("")), red, blue);
    paints(render("", nested("fill=\"inherit\" stroke=\"inherit\"")), red, blue);
    paints(render("", nested("style=\"fill:unset;stroke:unset\"")), red, blue);
    paints(render("", nested("style=\"fill:initial;stroke:initial\"")), black, transparent);
    paints(render("<style>#r{fill:revert;stroke:revert}</style>", nested("fill=\"orange\" stroke=\"orange\"")), red, blue);
    paints(render("<style>#r{all:initial}</style>", nested("fill=\"orange\" stroke=\"orange\"")), black, transparent);
    paints(render("<style>#r{all:inherit}</style>", nested("fill=\"orange\" stroke=\"orange\" style=\"stroke-width:6\"")), red, blue);
    paints(render("<style>@layer a{#r{fill:blue;stroke:green}}#r{all:revert-layer}</style>", nested("fill=\"orange\" stroke=\"orange\"")), blue, green);

    // `currentColor` is resolved at each descendant, including inside colors
    // and URL fallbacks. The inherited paint itself stays dynamic.
    paints(render("<style>body{color:blue}svg{fill:currentColor;stroke:currentColor}</style>", rect(wide)), blue, blue);
    paints(render("<style>g{fill:currentColor;stroke:currentColor;color:red}rect{color:blue}</style>",
                  "<g>" + rect(wide) + "</g>"), blue, blue);
    paints(render("<style>g{fill:currentColor;stroke:currentColor;color:red}rect{color:blue;fill:inherit;stroke:inherit}</style>",
                  "<g>" + rect(wide) + "</g>"), blue, blue);
    paints(render("<style>g{fill:color-mix(in srgb,currentColor 50%,red);stroke:currentColor;color:blue}rect{color:green}</style>",
                  "<g>" + rect(wide) + "</g>"), Color(128, 64, 0), green);
    paints(render("<style>g{fill:url(#missing) currentColor;stroke:url(#missing) currentColor;color:red}rect{color:blue}</style>",
                  "<g>" + rect(wide) + "</g>"), blue, blue);
    paints(render("<style>g{fill:url(#missing) color-mix(in srgb,currentColor 50%,red);color:blue}rect{color:green}</style>",
                  "<g>" + rect(wide) + "</g>"), Color(128, 64, 0), transparent);
    paints(render("<style>#r{fill:currentColor;color:red}</style>", rect(wide)), red, transparent);
    paints(render("", rect("style=\"fill:currentColor;color:green;stroke:currentColor\" " + wide)), green, green);
    paints(render("<style>#r{color:initial;fill:currentColor}</style>", "<g color=\"red\">" + rect(wide) + "</g>"), black, transparent);

    // Variables are substituted after the cascade, with invalid-at-computed-
    // value inheritance instead of the earlier hint or declaration.
    paints(render("<style>g{--p:red;--s:blue}#r{fill:var(--p);stroke:var(--s)}</style>", "<g>" + hinted + "</g>"), red, blue);
    paints(render("<style>#r{fill:var(--missing,orange);stroke:var(--missing,green)}</style>", hinted), orange, green);
    paints(render("<style>g{--p:red}#r{fill:var(--missing);stroke:var(--missing)}</style>", nested("fill=\"orange\" stroke=\"orange\"")), red, blue);
    paints(render("<style>g{--p:red}#r{--p:initial;fill:var(--p,green)}</style>", "<g>" + hinted + "</g>"), green, orange);
    paints(render("<style>g{--p:red}#r{--p:unset;fill:var(--p)}</style>", "<g>" + hinted + "</g>"), red, orange);
    paints(render("<style>g{--wide:green}#r{all:var(--wide)}</style>", nested("fill=\"orange\" stroke=\"orange\" style=\"stroke-width:6\"")), green, green);
    paints(render("<style>g{--wide:red}#r{all:var(--missing,initial)}</style>", nested("fill=\"orange\" stroke=\"orange\"")), black, transparent);

    // A paint server remains a server: quoted and escaped local URLs, URL
    // fallback/none, and a real gradient rather than a frozen solid color.
    const std::string gradient = "<defs><linearGradient id=\"grad\"><stop offset=\"0\" stop-color=\"red\"/>"
                                 "<stop offset=\"1\" stop-color=\"blue\"/></linearGradient></defs>";
    const auto reference = render("", gradient + rect("fill=\"url(#grad)\" stroke=\"url(#grad)\" " + wide));
    assert(pixel(reference, 20, 32) != pixel(reference, 65, 32));
    assert(pixel(reference, 20, 32).a == 255 && pixel(reference, 65, 32).a == 255);
    assert(same(render("<style>#r{fill:url('#grad');stroke:url(\"#grad\")}</style>", gradient + hinted), reference));
    assert(same(render("<style>#r{fill:url(#g\\72 ad);stroke:url(#grad)}</style>", gradient + hinted), reference));
    assert(same(render("<style>#r{fill:url(#grad) green;stroke:url(#grad) orange}</style>", gradient + hinted), reference));
    paints(render("<style>#r{fill:url(#missing) green;stroke:url(#missing) blue}</style>", hinted), green, blue);
    paints(render("<style>#r{fill:url(#missing) none;stroke:url(#missing)}</style>", hinted), transparent, transparent);
    paints(render("<style>#r{fill:url(#missing) not-a-color;stroke:url(#missing) not-a-color}</style>", hinted), orange, orange);
    paints(render("<style>#r{fill:url(#grad) not-a-color;stroke:url(#grad) not-a-color}</style>", gradient + hinted), orange, orange);

    // The text collector carries paint through tspan and textPath; use and
    // symbols carry the instance parent, while a target's own style wins.
    const std::string spans = "<text x=\"10\" y=\"60\">A<tspan id=\"sp\">B</tspan>C</text>";
    assert(same(render("<style>text{fill:red;stroke:blue}tspan{fill:green;stroke:orange}</style>", spans),
                render("", "<text x=\"10\" y=\"60\" fill=\"red\" stroke=\"blue\">A<tspan fill=\"green\" stroke=\"orange\">B</tspan>C</text>")));
    const std::string text = "<text x=\"10\" y=\"60\">AB</text>";
    assert(same(render("<style>text{fill:url(#grad);stroke:url(#grad)}</style>", gradient + text),
                render("", gradient + "<text x=\"10\" y=\"60\" fill=\"url(#grad)\" stroke=\"url(#grad)\">AB</text>")));
    const std::string path = "<defs><path id=\"p\" d=\"M10 60H110\"/></defs><text><textPath href=\"#p\">AB</textPath></text>";
    assert(same(render("<style>textPath{fill:red;stroke:blue}</style>", path),
                render("", "<defs><path id=\"p\" d=\"M10 60H110\"/></defs><text><textPath href=\"#p\" fill=\"red\" stroke=\"blue\">AB</textPath></text>")));
    const std::string target = "<defs><g fill=\"purple\"><rect id=\"target\" x=\"12\" y=\"12\" width=\"60\" height=\"40\"/></g></defs>";
    paints(render("", target + "<use href=\"#target\" fill=\"red\" stroke=\"blue\" " + wide + "/>"), red, blue);
    paints(render("<style>#target{fill:green;stroke:orange}</style>", target + "<use href=\"#target\" fill=\"red\" stroke=\"blue\" " + wide + "/>"), green, orange);
    const std::string symbol = "<defs><symbol id=\"mark\"><rect x=\"12\" y=\"12\" width=\"60\" height=\"40\"/></symbol></defs>";
    paints(render("<style>#mark{fill:red;stroke:blue}</style>", symbol + "<use href=\"#mark\" " + wide + "/>"), red, blue);
    paints(render("", symbol + "<use href=\"#mark\" fill=\"green\" stroke=\"orange\" " + wide + "/>"), green, orange);

    // Virel's rendered regressions: selectors cannot cross the use boundary
    // or see the original defs ancestry. Both simple selectors and relations
    // wholly inside the copied target still apply; the use supplies inheritance.
    const Color boundary_red(220, 30, 30), boundary_green(20, 160, 60);
    const std::string boundary_rect = "<rect x=\"12\" y=\"12\" width=\"60\" height=\"40\"/>";
    const std::string boundary_path = "<path d=\"M12 12H72V52H12Z\"/>";
    const std::string boundary_host_red = "<use href=\"#mark\" fill=\"rgb(220,30,30)\" stroke=\"blue\" " + wide + "/>";
    const std::string boundary_host_green = "<use href=\"#mark\" fill=\"rgb(20,160,60)\" stroke=\"blue\" " + wide + "/>";
    const auto symbol_of = [&](const std::string& content) { return "<defs><symbol id=\"mark\">" + content + "</symbol></defs>"; };
    const auto group_of = [&](const std::string& content) { return "<defs><g id=\"mark\">" + content + "</g></defs>"; };
    paints(render("<style>#s27 path{fill:rgb(20,160,60);stroke:rgb(20,160,60)}</style>",
                  symbol_of(boundary_path) + boundary_host_red, "", "s27"), boundary_red, blue);
    paints(render("<style>#s28 defs rect{fill:rgb(220,30,30);stroke:rgb(220,30,30)}</style>",
                  "<defs><rect id=\"mark\" x=\"12\" y=\"12\" width=\"60\" height=\"40\"/></defs>" + boundary_host_green,
                  "", "s28"), boundary_green, blue);
    paints(render("<style>#s29 defs rect{fill:rgb(220,30,30);stroke:rgb(220,30,30)}</style>",
                  symbol_of(boundary_rect) + boundary_host_green, "", "s29"), boundary_green, blue);
    paints(render("<style>#s defs g rect{fill:red;stroke:red}#s g rect{fill:red;stroke:red}</style>",
                  group_of(boundary_rect) + boundary_host_green), boundary_green, blue);
    paints(render("<style>defs rect{fill:red;stroke:red}use rect{fill:red;stroke:red}</style>",
                  group_of(boundary_rect) + boundary_host_green), boundary_green, blue);
    paints(render("<style>svg > use > rect{fill:red;stroke:red}</style>",
                  "<defs><rect id=\"mark\" x=\"12\" y=\"12\" width=\"60\" height=\"40\"/></defs>" + boundary_host_green),
           boundary_green, blue);
    paints(render("<style>#s path{fill:red}path{fill:rgb(20,160,60)}</style>",
                  symbol_of(boundary_path) + boundary_host_red), boundary_green, blue);
    paints(render("<style>#s defs rect{fill:red}rect{fill:rgb(20,160,60)}</style>",
                  symbol_of(boundary_rect) + boundary_host_red), boundary_green, blue);
    paints(render("<style>path + rect{fill:red;stroke:red}</style>",
                  "<defs><path d=\"M0 0H1V1H0Z\"/><rect id=\"mark\" x=\"12\" y=\"12\" width=\"60\" height=\"40\"/></defs>" + boundary_host_green),
           boundary_green, blue);
    paints(render("<style>path{fill:rgb(20,160,60);stroke:orange}</style>",
                  symbol_of(boundary_path) + boundary_host_red), boundary_green, orange);
    paints(render("<style>.paint{fill:rgb(20,160,60);stroke:orange}</style>",
                  symbol_of("<rect class=\"paint\" x=\"12\" y=\"12\" width=\"60\" height=\"40\"/>") + boundary_host_red),
           boundary_green, orange);
    paints(render("<style>#shape{fill:rgb(20,160,60);stroke:orange}</style>",
                  symbol_of("<rect id=\"shape\" x=\"12\" y=\"12\" width=\"60\" height=\"40\"/>") + boundary_host_red),
           boundary_green, orange);
    paints(render("<style>#mark path{fill:rgb(20,160,60);stroke:orange}</style>",
                  symbol_of(boundary_path) + boundary_host_red), boundary_green, orange);
    paints(render("<style>#mark > rect{fill:rgb(20,160,60);stroke:orange}</style>",
                  group_of(boundary_rect) + boundary_host_red), boundary_green, orange);
    paints(render("<style>g rect{fill:rgb(20,160,60);stroke:orange}</style>",
                  group_of(boundary_rect) + boundary_host_red), boundary_green, orange);
    paints(render("<style>path + rect{fill:rgb(20,160,60);stroke:orange}</style>",
                  group_of("<path d=\"M0 0H1V1H0Z\" fill=\"none\"/>" + boundary_rect) + boundary_host_red), boundary_green, orange);
    const std::string direct_boundary = "<defs><rect id=\"mark\" x=\"12\" y=\"12\" width=\"60\" height=\"40\"/></defs>";
    paints(render("<style>#mark:first-child{fill:rgb(20,160,60)}</style>", direct_boundary + boundary_host_red), boundary_green, blue);
    paints(render("<style>#mark:only-child{fill:rgb(20,160,60)}</style>", direct_boundary + boundary_host_red), boundary_green, blue);
    paints(render("<style>#mark:nth-child(1 of rect){fill:rgb(20,160,60)}</style>", direct_boundary + boundary_host_red), boundary_green, blue);
    paints(render("<style>#mark:empty{fill:rgb(20,160,60)}</style>", direct_boundary + boundary_host_red), boundary_green, blue);
    paints(render("<style>#mark:not(:first-child){fill:rgb(20,160,60)}</style>", direct_boundary + boundary_host_red), boundary_red, blue);
    paints(render("<style>#mark > rect:first-child{fill:rgb(20,160,60)}</style>",
                  symbol_of(boundary_rect) + boundary_host_red), boundary_green, blue);
    paints(render("<style>#mark{fill:rgb(20,160,60);stroke:orange}</style>",
                  group_of(boundary_rect) + boundary_host_red), boundary_green, orange);
    paints(render("<style>#s use{fill:rgb(20,160,60);stroke:blue}</style>",
                  group_of(boundary_rect) + "<use href=\"#mark\" " + wide + "/>"), boundary_green, blue);
    paints(render("<style>use{--paint:rgb(20,160,60);stroke:blue}rect{fill:var(--paint)}</style>",
                  symbol_of(boundary_rect) + "<use href=\"#mark\" " + wide + "/>"), boundary_green, blue);
    paints(render("<style>#s defs rect{fill:red}#s use{fill:rgb(20,160,60)}</style>",
                  "<defs><g fill=\"purple\"><rect id=\"mark\" x=\"12\" y=\"12\" width=\"60\" height=\"40\"/></g></defs>"
                  "<use href=\"#mark\" stroke=\"blue\" " + wide + "/>"), boundary_green, blue);
    {
        const std::string shared = "<defs><g id=\"shared\"><rect x=\"0\" y=\"12\" width=\"20\" height=\"40\"/></g></defs>";
        const auto image = render("<style>#s defs rect{fill:purple}</style>", shared +
                                  "<use href=\"#shared\" x=\"12\" fill=\"rgb(220,30,30)\"/>"
                                  "<use href=\"#shared\" x=\"50\" fill=\"rgb(20,160,60)\"/>");
        assert(pixel(image, 20, 32) == boundary_red);
        assert(pixel(image, 60, 32) == boundary_green);
    }
    paints(render("<style>#s path{fill:red}#mark{fill:rgb(20,160,60)}</style>",
                  symbol_of(boundary_path) + "<defs><g id=\"outer\"><use href=\"#mark\"/></g></defs>"
                  "<use href=\"#outer\" fill=\"red\" stroke=\"blue\" " + wide + "/>"), boundary_green, blue);
    assert(same(render("<style>#copy tspan{fill:green}</style>",
                       "<defs><text id=\"copy\" x=\"10\" y=\"60\">A<tspan>B</tspan>C</text></defs>"
                       "<use href=\"#copy\" fill=\"red\"/>"),
                render("", "<text x=\"10\" y=\"60\" fill=\"red\">A<tspan fill=\"green\">B</tspan>C</text>")));
    assert(same(render("", "<defs><text id=\"copy\" x=\"10\" y=\"60\" font-size=\"28\">AB</text></defs>"
                           "<use href=\"#copy\" fill=\"red\"/>"),
                render("", "<text x=\"10\" y=\"60\" font-size=\"28\" fill=\"red\">AB</text>")));
    assert(same(render("<style>#copy{letter-spacing:12px;fill:red}</style>",
                       "<defs><text id=\"copy\" x=\"10\" y=\"60\">AB</text></defs><use href=\"#copy\"/>"),
                render("", "<text x=\"10\" y=\"60\" letter-spacing=\"12\" fill=\"red\">AB</text>")));
    assert(same(render("", "<defs><text id=\"copy\" x=\"10\" y=\"60\" letter-spacing=\"12\">AB</text></defs>"
                           "<use href=\"#copy\" fill=\"red\"/>"),
                render("", "<text x=\"10\" y=\"60\" letter-spacing=\"12\" fill=\"red\">AB</text>")));
    assert(same(render("<style>#copy tspan{letter-spacing:12px;fill:green}</style>",
                       "<defs><text id=\"copy\" x=\"10\" y=\"60\">A<tspan>B</tspan>C</text></defs>"
                       "<use href=\"#copy\" fill=\"red\"/>"),
                render("", "<text x=\"10\" y=\"60\" fill=\"red\">A<tspan letter-spacing=\"12\" fill=\"green\">B</tspan>C</text>")));
    assert(same(render("<style>#shape{fill:url(#grad);stroke:url(#grad)}</style>", gradient +
                       "<defs><rect id=\"shape\" x=\"12\" y=\"12\" width=\"60\" height=\"40\"/></defs>"
                       "<use href=\"#shape\" " + wide + "/>"), reference));
    {
        auto doc = HtmlParser::parse("<!doctype html><html><body><svg id=\"s\" width=\"120\" height=\"80\">"
                                     "<defs><g id=\"source\"><rect id=\"shape\" x=\"12\" y=\"12\" width=\"60\" height=\"40\" "
                                     "style=\"fill:red;/*\"/></g></defs><use href=\"#shape\" stroke=\"blue\" stroke-width=\"6\"/></svg></body></html>");
        auto svg = doc->get_element_by_id("s"), source = doc->get_element_by_id("source"), shape = doc->get_element_by_id("shape");
        assert(svg && source && shape && shape->parent() == source);
        paints(SvgRenderer::render(svg, 120.0f, 80.0f), red, blue);
        assert(shape->parent() == source && shape->get_attribute("style") == "fill:red;/*");
        shape->set_attribute("style", "fill:green;/*");
        paints(SvgRenderer::render(svg, 120.0f, 80.0f), green, blue);
        assert(shape->parent() == source && shape->get_attribute("style") == "fill:green;/*");
    }

    // A detached SVG uses its own stylesheet; a standalone XML SVG inherits
    // paint from its root, and a live style edit is reflected on the next paint.
    {
        auto svg = std::make_shared<Element>("svg", ElementNamespace::SVG);
        auto style = std::make_shared<Element>("style", ElementNamespace::SVG);
        style->append_child(std::make_shared<Text>("rect{fill:red;stroke:blue}"));
        svg->append_child(style);
        auto shape = std::make_shared<Element>("rect", ElementNamespace::SVG);
        shape->set_attribute("x", "12"); shape->set_attribute("y", "12");
        shape->set_attribute("width", "60"); shape->set_attribute("height", "40");
        shape->set_attribute("stroke-width", "6");
        svg->append_child(shape);
        paints(SvgRenderer::render(svg, 120.0f, 80.0f), red, blue);
    }
    {
        auto doc = std::make_shared<Document>();
        xml::XmlError error;
        const std::string source = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"120\" height=\"80\" fill=\"red\" stroke=\"blue\">"
                                   "<rect x=\"12\" y=\"12\" width=\"60\" height=\"40\" stroke-width=\"6\"/></svg>";
        assert(xml::parse_xml_document(doc, source, error));
        auto svg = doc->document_element();
        assert(svg);
        paints(SvgRenderer::render(svg, 120.0f, 80.0f), red, blue);
    }
    {
        auto doc = HtmlParser::parse("<!doctype html><html><head><style id=\"sheet\">#r{fill:red;stroke:blue}</style></head><body>"
                                     "<svg id=\"s\" width=\"120\" height=\"80\"><rect id=\"r\" x=\"12\" y=\"12\" width=\"60\" height=\"40\" stroke-width=\"6\"/></svg></body></html>");
        auto svg = doc->get_element_by_id("s");
        auto sheet = doc->get_element_by_id("sheet");
        auto shape = doc->get_element_by_id("r");
        paints(SvgRenderer::render(svg, 120.0f, 80.0f), red, blue);
        const std::string inline_style = "fill:orange;stroke:green;/*";
        shape->set_attribute("style", inline_style);
        paints(SvgRenderer::render(svg, 120.0f, 80.0f), orange, green);
        assert(shape->get_attribute("style") == inline_style);
        shape->remove_attribute("style");
        auto source = std::dynamic_pointer_cast<Text>(sheet->first_child());
        assert(source);
        source->set_text("#r{fill:green;stroke:orange}");
        paints(SvgRenderer::render(svg, 120.0f, 80.0f), green, orange);
        source->set_text("#r{fill:url(#missing) currentColor;color:blue}");
        paints(SvgRenderer::render(svg, 120.0f, 80.0f), blue, transparent);
    }
}
