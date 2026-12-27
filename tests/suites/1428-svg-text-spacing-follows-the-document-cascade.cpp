// Phase 1428, finding 1428: SVG text spacing is a document-cascade property.
TEST(svg_text_spacing_follows_the_document_cascade) {
    using namespace litebird;

    const auto document = [](const std::string& head, const std::string& body) {
        auto doc = HtmlParser::parse("<!doctype html><html><head>" + head +
            "</head><body style=\"margin:0\"><svg id=\"s\" width=\"320\" height=\"120\" "
            "font-family=\"DejaVu Sans\" font-size=\"40\">" + body + "</svg></body></html>");
        assert(doc);
        doc->set_viewport_size(320.0f, 120.0f);
        return doc;
    };
    const auto render = [&](const std::string& head, const std::string& body) {
        auto doc = document(head, body);
        auto svg = doc->get_element_by_id("s");
        assert(svg);
        auto image = SvgRenderer::render(svg, 320.0f, 120.0f);
        assert(image && image->is_valid());
        return image;
    };
    const auto same = [](const std::shared_ptr<ImageData>& a, const std::shared_ptr<ImageData>& b) {
        assert(a && b && a->width == b->width && a->height == b->height);
        for (int y = 0; y < a->height; ++y)
            for (int x = 0; x < a->width; ++x)
                if (a->get_pixel(x, y) != b->get_pixel(x, y)) return false;
        return true;
    };
    const auto text = [](const std::string& attrs = "", const std::string& content = "AB") {
        return "<text id=\"t\" x=\"10\" y=\"80\" " + attrs + ">" + content + "</text>";
    };
    const auto sheet = [](const std::string& css) { return "<style>" + css + "</style>"; };
    const auto inline_value = [&](const std::string& value, const std::string& content = "AB") {
        return render("", text("style=\"" + value + "\"", content));
    };
    const auto hint = [&](const std::string& value, const std::string& content = "AB") {
        return render("", text(value, content));
    };
    const auto baseline = render("", text());
    const auto forty = inline_value("letter-spacing:40px");
    assert(!same(baseline, forty));

    // The same pixels as an explicit inline value, not a font-dependent width.
    assert(same(render(sheet("text{letter-spacing:40px}"), text()), forty));
    assert(same(render("", "<style>text{letter-spacing:40px}</style>" + text()), forty));
    assert(same(render(sheet("text{word-spacing:40px}"), text("", "A B")),
                inline_value("word-spacing:40px", "A B")));
    assert(same(render(sheet("*{letter-spacing:25px}"), text("letter-spacing=\"12\"")),
                inline_value("letter-spacing:25px")));
    assert(same(render(sheet("#t{letter-spacing:20px}.wide{letter-spacing:30px}#t{letter-spacing:35px}"),
                       text("class=\"wide\" letter-spacing=\"12\"")), inline_value("letter-spacing:35px")));
    assert(same(render(sheet("#t{letter-spacing:35px}#t{letter-spacing:45px}"), text()),
                inline_value("letter-spacing:45px")));

    // Normal inline wins over the sheet; important reverses that order; an
    // important inline declaration wins over an important sheet declaration.
    assert(same(render(sheet("#t{letter-spacing:35px}"), text("style=\"letter-spacing:25px\"")),
                inline_value("letter-spacing:25px")));
    assert(same(render(sheet("#t{letter-spacing:55px!important}"), text("style=\"letter-spacing:25px\"")),
                inline_value("letter-spacing:55px")));
    assert(same(render(sheet("#t{letter-spacing:55px!important}"),
                       text("style=\"letter-spacing:25px!important\"")), inline_value("letter-spacing:25px")));
    assert(same(render("", text("style=\"letter-spacing:25px!important;letter-spacing:40px\"")),
                inline_value("letter-spacing:25px")));
    assert(same(render(sheet("@layer a,b;@layer a{#t{letter-spacing:20px}}@layer b{#t{letter-spacing:30px}}"),
                       text()), inline_value("letter-spacing:30px")));
    assert(same(render(sheet("@layer a,b;@layer a{#t{letter-spacing:20px!important}}"
                             "@layer b{#t{letter-spacing:30px!important}}"), text()), inline_value("letter-spacing:20px")));
    assert(same(render(sheet("@layer a{#t{letter-spacing:30px}}#t{letter-spacing:10px}"), text()),
                inline_value("letter-spacing:10px")));
    assert(same(render(sheet("@layer a,b;@layer a{#t{letter-spacing:20px}}"
                             "@layer b{#t{letter-spacing:revert-layer}}"), text()), inline_value("letter-spacing:20px")));
    assert(same(render(sheet("@layer a,b;@layer a{#t{letter-spacing:20px}}"
                             "@layer b{#t{letter-spacing:revert-layer!important}}"), text()), inline_value("letter-spacing:20px")));
    assert(same(render(sheet("@layer a.b;@layer c;@layer a.d;"
                             "@layer a.b{#t{letter-spacing:10px}}@layer c{#t{letter-spacing:30px}}"
                             "@layer a.d{#t{letter-spacing:20px}}"), text()), inline_value("letter-spacing:30px")));
    assert(same(render(sheet("@layer a.b;@layer c;@layer a.d;"
                             "@layer a.b{#t{letter-spacing:10px!important}}@layer c{#t{letter-spacing:30px!important}}"
                             "@layer a.d{#t{letter-spacing:20px!important}}"), text()), inline_value("letter-spacing:10px")));
    assert(same(render(sheet("@layer outer{@layer b,c;@layer b{#t{letter-spacing:10px}}"
                             "@layer c{#t{letter-spacing:20px}}}"), text()), inline_value("letter-spacing:20px")));
    assert(same(render(sheet("@layer outer{@layer b{#t{letter-spacing:10px}}#t{letter-spacing:30px}}"), text()),
                inline_value("letter-spacing:30px")));
    assert(same(render(sheet("@layer{#t{letter-spacing:10px}}") + sheet("@layer{#t{letter-spacing:revert-layer}}"), text()),
                inline_value("letter-spacing:10px")));
    assert(same(render(sheet("@layer{#t{letter-spacing:10px!important}}") +
                       sheet("@layer{#t{letter-spacing:revert-layer!important}}"), text()), inline_value("letter-spacing:10px")));
    assert(same(render(sheet("@layer a,b;@layer a{g{letter-spacing:20px}}"
                             "@layer b{#t{letter-spacing:revert-layer}}"),
                       "<g>" + text("letter-spacing=\"15\"") + "</g>"), inline_value("letter-spacing:15px")));
    assert(same(render(sheet("@layer a{#t{letter-spacing:25px}}#t{letter-spacing:revert-layer}"), text()),
                inline_value("letter-spacing:25px")));
    assert(same(render(sheet("#t{letter-spacing:30px}"), text("style=\"letter-spacing:revert-layer\"")),
                inline_value("letter-spacing:30px")));
    assert(same(render(sheet("#t{letter-spacing:20px}"), text("style=\"letter-spacing:revert-layer!important\"")),
                inline_value("letter-spacing:20px")));
    assert(same(render(sheet("#t{letter-spacing:20px;letter-spacing:revert-layer}"), text("letter-spacing=\"15\"")),
                hint("letter-spacing=\"15\"")));
    assert(same(render(sheet("#t{letter-spacing:20px!important;letter-spacing:revert-layer!important}"),
                       text("letter-spacing=\"15\"")), hint("letter-spacing=\"15\"")));
    assert(same(render(sheet("#t{letter-spacing:revert}"), text("letter-spacing=\"15\"")), baseline));
    assert(same(render(sheet("#t{--rollback:revert-layer;letter-spacing:var(--rollback)}"),
                       text("letter-spacing=\"15\"")), baseline));
    assert(same(render(sheet("#t{letter-spacing:var(--missing, revert-layer)}"), text("letter-spacing=\"15\"")),
                hint("letter-spacing=\"15\"")));
    assert(same(render(sheet("#t{--rollback:revert-layer;letter-spacing:var(--rollback)}"),
                       "<g letter-spacing=\"15\">" + text("letter-spacing=\"25\"") + "</g>"),
                inline_value("letter-spacing:15px")));

    // Invalid values are not declarations; a winning variable that is invalid
    // at computed-value time inherits instead of exposing a lower hint.
    assert(same(render(sheet("#t{letter-spacing:bogus}"), text("letter-spacing=\"15\"")),
                hint("letter-spacing=\"15\"")));
    assert(same(render(sheet("#t{letter-spacing:15}"), text("letter-spacing=\"15\"")),
                hint("letter-spacing=\"15\"")));
    assert(same(render(sheet("#t{letter-spacing:calc(1deg)}"), text("letter-spacing=\"15\"")),
                hint("letter-spacing=\"15\"")));
    assert(same(render(sheet("#t{letter-spacing:calc(1foo)}"), text("letter-spacing=\"15\"")),
                hint("letter-spacing=\"15\"")));
    assert(same(render(sheet("#t{letter-spacing:calc(0)}"), text("letter-spacing=\"15\"")),
                hint("letter-spacing=\"15\"")));
    assert(same(render("", "<g letter-spacing=\"15\" word-spacing=\"20\">" +
                           text("letter-spacing=\"calc(0)\" word-spacing=\"calc(0)\"", "A B") + "</g>"),
                render("", text("", "A B"))));
    assert(same(render(sheet("#t{letter-spacing:25px}"), text("style=\"letter-spacing:bogus\"")),
                inline_value("letter-spacing:25px")));
    assert(same(render(sheet("#t{letter-spacing:25px;letter-spacing:bogus}"), text()),
                inline_value("letter-spacing:25px")));
    assert(same(render(sheet("#t{letter-spacing:0}"), text("letter-spacing=\"15\"")), baseline));
    assert(same(render(sheet("g{letter-spacing:20px}#t{letter-spacing:var(--missing)}"),
                       "<g>" + text("letter-spacing=\"15\"") + "</g>"), inline_value("letter-spacing:20px")));
    assert(same(render(sheet("#t{--gap:25px;letter-spacing:var(--gap)}"), text()),
                inline_value("letter-spacing:25px")));
    assert(same(render(sheet("#t{letter-spacing:var(--missing, 25px)}"), text()),
                inline_value("letter-spacing:25px")));

    // CSS-wide values distinguish initial from inherited, and affect each
    // property independently; presentation hints are below author rules.
    assert(same(render(sheet("#t{letter-spacing:normal}"), "<g letter-spacing=\"20\">" + text() + "</g>"), baseline));
    assert(same(render(sheet("#t{letter-spacing:initial}"), "<g letter-spacing=\"20\">" + text() + "</g>"), baseline));
    assert(same(render(sheet("#t{letter-spacing:unset}"), "<g letter-spacing=\"20\">" + text() + "</g>"),
                inline_value("letter-spacing:20px")));
    assert(same(render(sheet("#t{letter-spacing:inherit}"), "<g letter-spacing=\"20\">" + text("letter-spacing=\"15\"") + "</g>"),
                inline_value("letter-spacing:20px")));
    assert(same(render(sheet("#t{word-spacing:normal}"), "<g word-spacing=\"20\">" + text("", "A B") + "</g>"),
                render("", text("", "A B"))));
    assert(same(render(sheet("#t{word-spacing:unset}"), "<g word-spacing=\"20\">" + text("", "A B") + "</g>"),
                inline_value("word-spacing:20px", "A B")));
    assert(same(render(sheet("#t{word-spacing:30px!important}"), text("style=\"word-spacing:10px\"", "A B")),
                inline_value("word-spacing:30px", "A B")));
    assert(same(render(sheet("#t{word-spacing:30px}"), text("style=\"word-spacing:10px\"", "A B")),
                inline_value("word-spacing:10px", "A B")));
    assert(same(render(sheet("#t{letter-spacing:25px;all:initial}"), text("letter-spacing=\"15\"")),
                inline_value("font-size:16px")));
    assert(same(render(sheet("#t{all:initial;letter-spacing:25px}"), text()),
                inline_value("font-size:16px;letter-spacing:25px")));

    // Relative values are computed on their element and then inherited as an
    // absolute value, not recalculated against a tspan's different font.
    assert(same(render(sheet("#t{letter-spacing:.5em}"), text()), inline_value("letter-spacing:20px")));
    assert(same(render(sheet("#t{letter-spacing:50%}"), text()), inline_value("letter-spacing:20px")));
    assert(same(render(sheet("#t{letter-spacing:calc(10px + .5em)}"), text()), inline_value("letter-spacing:30px")));
    assert(same(render(sheet("#t{letter-spacing:calc(10px + 20%)}"), text()), inline_value("letter-spacing:18px")));
    assert(same(render(sheet("#t{letter-spacing:calc(5vw + 10%)}"), text()), inline_value("letter-spacing:20px")));
    assert(same(render(sheet("#t{letter-spacing:min(25px, 10vh)}"), text()), inline_value("letter-spacing:12px")));
    assert(same(render(sheet("html{font-size:20px}#t{letter-spacing:2rem}"), text()), forty));
    assert(same(render(sheet("#t{l\\65 tter-spacing:25px}"), text()), inline_value("letter-spacing:25px")));
    assert(same(render("", text("style=\"l\\65 tter-spacing:25px\"")), inline_value("letter-spacing:25px")));
    const std::string spans = "<text id=\"t\" x=\"10\" y=\"80\">A<tspan>B</tspan>C</text>";
    assert(same(render(sheet("#t{letter-spacing:20px}tspan{font-size:50px}"), spans),
                render("", "<text x=\"10\" y=\"80\" style=\"letter-spacing:20px\">"
                           "A<tspan font-size=\"50\">B</tspan>C</text>")));
    assert(same(render(sheet("#t{letter-spacing:.5em}tspan{font-size:50px}"), spans),
                render("", "<text x=\"10\" y=\"80\" style=\"letter-spacing:20px\">"
                           "A<tspan font-size=\"50\">B</tspan>C</text>")));
    assert(same(render(sheet("tspan{letter-spacing:40px}"), spans),
                render("", "<text x=\"10\" y=\"80\">A<tspan style=\"letter-spacing:40px\">B</tspan>C</text>")));

    // The same cascade reaches a referenced text and a textPath, and a change
    // to a stylesheet is visible on the next render without mutating style.
    const std::string path = "<defs><path id=\"p\" d=\"M10 80H250\"/></defs>"
                              "<text><textPath href=\"#p\">AB</textPath></text>";
    const std::string path_inline = "<defs><path id=\"p\" d=\"M10 80H250\"/></defs>"
                                    "<text><textPath href=\"#p\" style=\"letter-spacing:20px\">AB</textPath></text>";
    assert(same(render(sheet("textPath{letter-spacing:20px}"), path), render("", path_inline)));
    const std::string use = "<defs><text id=\"target\" x=\"10\" y=\"80\">AB</text></defs><use href=\"#target\"/>";
    assert(same(render(sheet("#target{letter-spacing:30px}"), use), inline_value("letter-spacing:30px")));
    const std::string use_instance = "<defs><text id=\"target\" x=\"10\" y=\"80\">AB</text></defs>"
                                      "<use id=\"u\" href=\"#target\"/>";
    assert(same(render(sheet("#u{letter-spacing:20px}"), use_instance), inline_value("letter-spacing:20px")));
    assert(same(render(sheet("#u{word-spacing:20px}"),
                       "<defs><text id=\"target\" x=\"10\" y=\"80\">A B</text></defs><use id=\"u\" href=\"#target\"/>"),
                inline_value("word-spacing:20px", "A B")));
    assert(same(render(sheet("#u{letter-spacing:20px}"),
                       "<defs><g id=\"target\"><text x=\"10\" y=\"80\">AB</text></g></defs><use id=\"u\" href=\"#target\"/>"),
                inline_value("letter-spacing:20px")));
    assert(same(render(sheet("#u{letter-spacing:30px}#target{letter-spacing:10px}"), use_instance),
                inline_value("letter-spacing:10px")));
    {
        auto doc = document(sheet("#t{letter-spacing:20px}"), text("style=\"fill:black\""));
        auto svg = doc->get_element_by_id("s");
        auto el = doc->get_element_by_id("t");
        auto source = std::dynamic_pointer_cast<Text>(doc->head()->first_child()->first_child());
        assert(svg && el && source);
        assert(same(SvgRenderer::render(svg, 320.0f, 120.0f), inline_value("letter-spacing:20px")));
        assert(el->get_attribute("style") == "fill:black");
        source->set_text("#t{letter-spacing:35px}");
        assert(same(SvgRenderer::render(svg, 320.0f, 120.0f), inline_value("letter-spacing:35px")));
        assert(el->get_attribute("style") == "fill:black");
    }

    // The box path and painter read the same cascade, including the trailing
    // gap in a text run; Chromium reports 80 for two 40px letter gaps.
    const auto width = [&](const std::string& head, const std::string& body) {
        auto doc = document(head, body);
        auto el = doc->get_element_by_id("t");
        assert(el);
        return svg_element_bbox(el).width;
    };
    assert(std::abs(width(sheet("#t{letter-spacing:40px}"), text()) - width("", text()) - 80.0f) < 1.0f);
    assert(std::abs(width(sheet("#t{word-spacing:40px}"), text("", "A B")) - width("", text("", "A B")) - 40.0f) < 1.0f);
    const std::string path_box = "<defs><path id=\"p\" d=\"M10 80H250\"/></defs>"
                                 "<text id=\"t\"><textPath href=\"#p\">AB</textPath></text>";
    assert(std::abs(width(sheet("textPath{letter-spacing:20px}"), path_box) - width("", path_box) - 40.0f) < 1.0f);
    const auto width_of = [&](const std::string& head, const std::string& body, const char* id) {
        auto doc = document(head, body);
        auto el = doc->get_element_by_id(id);
        assert(el);
        return svg_element_bbox(el).width;
    };
    assert(std::abs(width_of(sheet("#u{letter-spacing:20px}"), use_instance, "u") -
                    width_of("", use_instance, "u") - 40.0f) < 1.0f);
    assert(std::abs(width_of(sheet("#u{word-spacing:20px}"),
                              "<defs><text id=\"target\" x=\"10\" y=\"80\">A B</text></defs><use id=\"u\" href=\"#target\"/>", "u") -
                    width_of("", "<defs><text id=\"target\" x=\"10\" y=\"80\">A B</text></defs><use id=\"u\" href=\"#target\"/>", "u") -
                    20.0f) < 1.0f);
    assert(std::abs(width_of(sheet("#u{letter-spacing:20px}"),
                              "<defs><g id=\"target\"><text x=\"10\" y=\"80\">AB</text></g></defs><use id=\"u\" href=\"#target\"/>", "u") -
                    width_of("", "<defs><g id=\"target\"><text x=\"10\" y=\"80\">AB</text></g></defs><use id=\"u\" href=\"#target\"/>", "u") -
                    40.0f) < 1.0f);
    assert(std::abs(width_of(sheet("#u{letter-spacing:30px}#target{letter-spacing:10px}"), use_instance, "u") -
                    width_of("", use_instance, "u") - 20.0f) < 1.0f);

    // The computed-style reader sees the same SVG hints and rollback, not
    // just the box. The zero spelling is SVG-specific: letter is `normal`,
    // word is `0px`; a percentage stays a percentage in computed style.
    {
        TestPage page;
        page.document().set_viewport_size(320.0f, 120.0f);
        page.load("<!doctype html><head><style>svg{font-size:40px}"
                  "@layer a,b;@layer a{#d{letter-spacing:20px}}"
                  "@layer b{#d{letter-spacing:revert-layer!important}}"
                  "#i{letter-spacing:20px}#k{letter-spacing:20px;letter-spacing:revert-layer}"
                  "#l{letter-spacing:revert}#m{letter-spacing:revert-layer}"
                  "#n{letter-spacing:25px;all:revert-layer}#o{letter-spacing:0;word-spacing:normal}"
                  "#p{letter-spacing:50%;word-spacing:50%}#q{letter-spacing:calc(1vw + 10%)}"
                  "#r{word-spacing:1vw}</style></head><body><svg>"
                  "<g letter-spacing=\"15\" word-spacing=\"20\">"
                  "<text id=\"a\">A B</text><text id=\"b\" letter-spacing=\"0\" word-spacing=\"0\">A B</text>"
                  "<text id=\"c\" letter-spacing=\"1em\" word-spacing=\"50%\">A B</text>"
                  "<text id=\"d\">A B</text><text id=\"i\" style=\"letter-spacing:revert-layer!important\">A B</text>"
                  "<text id=\"k\">A B</text><text id=\"l\" letter-spacing=\"25\">A B</text>"
                  "<text id=\"m\" letter-spacing=\"25\">A B</text><text id=\"n\" letter-spacing=\"30\">A B</text>"
                  "<text id=\"o\">A B</text><text id=\"p\">A B</text><text id=\"q\">A B</text>"
                  "<text id=\"r\">A B</text></g></svg></body>");
        const auto computed = [&](const char* id, const char* property) {
            return page.js.eval(std::string("getComputedStyle(document.getElementById('") + id + "'))." + property).to_string();
        };
        assert(computed("a", "letterSpacing") == "15px");
        assert(computed("a", "wordSpacing") == "20px");
        assert(computed("b", "letterSpacing") == "normal");
        assert(computed("b", "wordSpacing") == "0px");
        assert(computed("c", "letterSpacing") == "40px");
        assert(computed("c", "wordSpacing") == "50%");
        assert(computed("d", "letterSpacing") == "20px");
        assert(computed("i", "letterSpacing") == "20px");
        assert(computed("k", "letterSpacing") == "15px");
        assert(computed("l", "letterSpacing") == "15px");
        assert(computed("m", "letterSpacing") == "25px");
        assert(computed("n", "letterSpacing") == "30px");
        assert(computed("o", "letterSpacing") == "normal");
        assert(computed("o", "wordSpacing") == "0px");
        assert(computed("p", "letterSpacing") == "50%");
        assert(computed("p", "wordSpacing") == "50%");
        assert(computed("q", "letterSpacing") == "calc(10% + 3.2px)");
        assert(computed("r", "wordSpacing") == "3.2px");
    }
    {
        TestPage page;
        page.load("<!doctype html><head><style>svg{font-size:40px}"
                  "@layer a.b;@layer c;@layer a.d;"
                  "@layer a.b{#a{letter-spacing:10px}#b{letter-spacing:10px!important}}"
                  "@layer c{#a{letter-spacing:30px}#b{letter-spacing:30px!important}}"
                  "@layer a.d{#a{letter-spacing:20px}#b{letter-spacing:20px!important}}"
                  "@layer parent,child;@layer parent{#kparent{letter-spacing:20px}}"
                  "@layer child{#k{letter-spacing:revert-layer}}"
                  "@layer{#i{letter-spacing:10px}}</style>"
                  "<style>@layer{#i{letter-spacing:revert-layer}}</style></head><body><svg>"
                  "<text id=\"a\">AB</text><text id=\"b\">AB</text><text id=\"i\">AB</text>"
                  "<g id=\"kparent\"><text id=\"k\" letter-spacing=\"15\">AB</text></g>"
                  "<g letter-spacing=\"15\" word-spacing=\"20\"><text id=\"zero\" letter-spacing=\"calc(0)\" "
                  "word-spacing=\"calc(0)\">A B</text><text id=\"invalid\" letter-spacing=\"1fr\" word-spacing=\"1fr\">A B</text></g>"
                  "</svg></body>");
        const auto computed = [&](const char* id) {
            return page.js.eval(std::string("getComputedStyle(document.getElementById('") + id + "')).letterSpacing").to_string();
        };
        assert(computed("a") == "30px");
        assert(computed("b") == "10px");
        assert(computed("i") == "10px");
        assert(computed("k") == "15px");
        assert(computed("zero") == "0%");
        assert(page.js.eval("getComputedStyle(document.getElementById('zero')).wordSpacing").to_string() == "0%");
        assert(computed("invalid") == "15px");
        assert(page.js.eval("getComputedStyle(document.getElementById('invalid')).wordSpacing").to_string() == "20px");
    }
}
