// Phase 1366, finding 1366: SVG font-size is a document-cascade property.
TEST(svg_font_size_follows_the_document_cascade) {
    using namespace litebird;

    const auto render = [](const std::string& head, const std::string& body,
                           const std::string& root_attrs = "", float viewport_w = 320.0f,
                           float viewport_h = 120.0f) {
        const std::string html =
            "<!doctype html><html><head>" + head + "</head><body style=\"margin:0\">"
            "<svg id=\"s\" width=\"320\" height=\"120\" font-family=\"DejaVu Sans\" " + root_attrs + ">" +
            body + "</svg></body></html>";
        auto doc = HtmlParser::parse(html);
        assert(doc);
        doc->set_viewport_size(viewport_w, viewport_h);
        auto svg = doc->get_element_by_id("s");
        assert(svg);
        auto image = SvgRenderer::render(svg, 320.0f, 120.0f);
        assert(image && image->is_valid());
        return image;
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
    const auto ink = [](const std::shared_ptr<ImageData>& image) {
        int count = 0, right = -1, bottom = -1;
        for (int y = 0; y < image->height; ++y) {
            for (int x = 0; x < image->width; ++x) {
                if ((image->get_pixel(x, y) >> 24) != 0) {
                    ++count;
                    right = std::max(right, x);
                    bottom = std::max(bottom, y);
                }
            }
        }
        return std::tuple<int, int, int>{count, right, bottom};
    };
    const std::string text = "<text x=\"10\" y=\"80\">AB</text>";
    const auto size = [&](int px) {
        return render("", "<text x=\"10\" y=\"80\" font-size=\"" + std::to_string(px) + "\">AB</text>");
    };

    // A document rule reaches the painter, and is not confused with the SVG
    // renderer's old 16px default. The reference is the same pixels painted
    // from a presentation attribute, not a font-dependent absolute width.
    const auto baseline = render("", text);
    const auto forty = size(40);
    assert(std::get<0>(ink(forty)) > std::get<0>(ink(baseline)));
    assert(std::get<0>(ink(size(200))) > std::get<0>(ink(forty)));
    assert(same(render("<style>text{font-size:40px}</style>", text), forty));
    assert(same(render("", "<style>text{font-size:40px}</style>" + text), forty));

    // Presentation hints lose to author rules, including a universal rule at
    // the same specificity and a rule in an author layer. Inline normal beats
    // sheet normal; important reverses that order and inline important wins.
    const std::string hinted = "<text id=\"t\" x=\"10\" y=\"80\" font-size=\"12\">AB</text>";
    assert(same(render("<style>*{font-size:28px}</style>", hinted), size(28)));
    assert(same(render("<style>@layer a,b;@layer a{#t{font-size:30px}}@layer b{#t{font-size:32px}}</style>",
                       hinted), size(32)));
    assert(same(render("<style>text{font-size:24px}.big{font-size:30px}#t{font-size:36px}</style>",
                       "<text id=\"t\" class=\"big\" x=\"10\" y=\"80\" font-size=\"12\">AB</text>"), size(36)));
    assert(same(render("<style>#t{font-size:34px}</style>",
                       "<text id=\"t\" x=\"10\" y=\"80\" font-size=\"12\" style=\"font-size:29px\">AB</text>"), size(29)));
    assert(same(render("<style>#t{font-size:37px!important}</style>",
                       "<text id=\"t\" x=\"10\" y=\"80\" font-size=\"12\" style=\"font-size:29px\">AB</text>"), size(37)));
    assert(same(render("<style>#t{font-size:37px!important}</style>",
                       "<text id=\"t\" x=\"10\" y=\"80\" style=\"font-size:29px!important\">AB</text>"), size(29)));

    // The root and HTML ancestors participate, and percentages/em resolve
    // against the inherited size, not the element's own declaration.
    assert(same(render("<style>body{font-size:28px}</style>", text), size(28)));
    assert(same(render("<style>svg{font-size:33px}</style>", text, "font-size=\"12\""), size(33)));
    assert(same(render("<style>html{font-size:20px}text{font-size:2rem}</style>", text), forty));
    const auto standalone = [&](const std::string& root_style, const std::string& child_style) {
        auto doc = std::make_shared<Document>();
        xml::XmlError error;
        const std::string source = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"320\" height=\"120\" "
                                   "font-family=\"DejaVu Sans\" style=\"" + root_style + "\">"
                                   "<style>text{font-size:" + child_style + "}</style>"
                                   "<text x=\"10\" y=\"80\">AB</text></svg>";
        assert(xml::parse_xml_document(doc, source, error));
        auto svg = doc->document_element();
        assert(svg);
        auto image = SvgRenderer::render(svg, 320.0f, 120.0f);
        assert(image && image->is_valid());
        return image;
    };
    assert(same(standalone("font-size:20px", "2rem"), forty));
    assert(same(standalone("font-size:2rem", "2rem"), size(64)));
    assert(same(standalone("", "32px"), size(32)));
    {
        auto svg = std::make_shared<Element>("svg", ElementNamespace::SVG);
        svg->set_attribute("font-family", "DejaVu Sans");
        auto style = std::make_shared<Element>("style", ElementNamespace::SVG);
        style->append_child(std::make_shared<Text>("text{font-size:36px}"));
        svg->append_child(style);
        auto child = std::make_shared<Element>("text", ElementNamespace::SVG);
        child->set_attribute("x", "10"); child->set_attribute("y", "80");
        child->append_child(std::make_shared<Text>("AB"));
        svg->append_child(child);
        assert(same(SvgRenderer::render(svg, 320.0f, 120.0f), size(36)));
    }
    assert(same(render("<style>g{font-size:30px}text{font-size:150%}</style>",
                       "<g>" + text + "</g>"), size(45)));
    assert(same(render("<style>g{font-size:30px}text{font-size:1.5em}</style>",
                       "<g>" + text + "</g>"), size(45)));
    assert(same(render("<style>g{font-size:30px}</style>",
                       "<g><text x=\"10\" y=\"80\" font-size=\"150%\">AB</text></g>"), size(45)));
    assert(same(render("<style>g{font-size:30px}</style>",
                       "<g><text x=\"10\" y=\"80\" font-size=\"1.5em\">AB</text></g>"), size(45)));
    assert(same(render("<style>html{font-size:20px}</style>",
                       "<text x=\"10\" y=\"80\" font-size=\"2rem\">AB</text>"), forty));
    assert(same(render("", "<text x=\"10\" y=\"80\" font-size=\"10vw\">AB</text>"), size(32)));
    assert(same(render("<style>svg{--size:34px}text{font-size:var(--size)}</style>", text), size(34)));
    assert(same(render("<style>text{font-size:var(--missing, 34px)}</style>", text), size(34)));
    assert(same(render("<style>g{font-size:30px}text{--s:bogus;font-size:var(--s)}</style>",
                       "<g>" + hinted + "</g>"), size(30)));
    assert(same(render("<style>g{font-size:30px;--size:34px}</style>",
                       "<g><text x=\"10\" y=\"80\" font-size=\"var(--size)\">AB</text></g>"), size(34)));
    assert(same(render("<style>g{font-size:30px}</style>",
                       "<g><text x=\"10\" y=\"80\" font-size=\"var(--missing)\">AB</text></g>"), size(30)));
    assert(same(render("<style>text{font:32px DejaVu Sans}</style>", text), size(32)));
    assert(same(render("<style>text{font:32px / 1.2 DejaVu Sans}</style>", text), size(32)));
    assert(same(render("<style>text{font:large DejaVu Sans}</style>", text), size(18)));

    // The text collector must carry the same computed parent through tspan and
    // textPath, not fall back to the presentation-only SvgStyle.
    const std::string spans = "<text x=\"10\" y=\"80\">A<tspan>BC</tspan></text>";
    assert(same(render("<style>text{font-size:30px}tspan{font-size:150%}</style>", spans),
                render("", "<text x=\"10\" y=\"80\" font-size=\"30\">A<tspan font-size=\"45\">BC</tspan></text>")));
    const std::string path = "<defs><path id=\"p\" d=\"M10 80H250\"/></defs>"
                             "<text><textPath href=\"#p\">AB</textPath></text>";
    const auto path_size = render("", "<defs><path id=\"p\" d=\"M10 80H250\"/></defs>"
                                      "<text><textPath href=\"#p\" font-size=\"36\">AB</textPath></text>");
    assert(same(render("<style>textPath{font-size:36px}</style>", path), path_size));
    assert(same(render("<style>:is(textpath){font-size:36px}</style>", path), path_size));
    assert(same(render("<style>textpath:is(textpath){font-size:36px}</style>", path), path_size));

    // The referenced element inherits from its use instance, not from defs.
    const std::string target = "<defs><text id=\"target\" x=\"10\" y=\"80\">AB</text></defs>"
                               "<use href=\"#target\" font-size=\"36\"/>";
    assert(same(render("", target), size(36)));
    assert(same(render("<style>#target{font-size:44px}</style>", target), size(44)));
    const std::string symbol = "<defs><symbol id=\"mark\" font-size=\"32\">"
                               "<text x=\"10\" y=\"80\">AB</text></symbol></defs>"
                               "<use href=\"#mark\" font-size=\"20\"/>";
    assert(same(render("", symbol), size(32)));

    // Linked sheets and imports use the document loader, and media queries use
    // the document viewport rather than the SVG's target dimensions.
    assert(same(render("<link rel=\"stylesheet\" href=\"data:text/css,text%7Bfont-size%3A44px%7D\">", text), size(44)));
    assert(same(render("<style>@import url(\"data:text/css,text%7Bfont-size%3A46px%7D\");"
                       "text{font-size:48px}</style>", text), size(48)));
    assert(same(render("<style>@import url(\"data:text/css,text%7Bfont-size%3A46px%7D\") layer(a);"
                       "@layer b{text{font-size:48px}}</style>", text), size(48)));
    assert(same(render("<style>@media (min-width:300px){text{font-size:38px}}</style>", text,
                       "", 400.0f, 120.0f), size(38)));
    assert(same(render("<style>@media (min-width:300px){text{font-size:38px}}</style>", text,
                       "", 200.0f, 120.0f), baseline));

    // A document snapshot is shared by sibling SVGs, not by different states
    // of the same sheet. Text, CSSOM, adopted sheets and tree order can change
    // without losing each SVG's own presentation hints.
    {
        const auto ref12 = size(12), ref28 = size(28), ref34 = size(34), ref36 = size(36), ref38 = size(38);
        const auto ref42 = size(42), ref46 = size(46), ref48 = size(48);
        const std::string svg = "<svg width=\"320\" height=\"120\" font-family=\"DejaVu Sans\">" + text + "</svg>";
        const std::string hinted_svg = "<svg width=\"320\" height=\"120\" font-family=\"DejaVu Sans\">" + hinted + "</svg>";
        auto doc = HtmlParser::parse("<!doctype html><html><head><style id=\"sheet\">text{font-size:28px}</style>"
                                     "</head><body>" + svg + hinted_svg + "</body></html>");
        auto sheet = doc->get_element_by_id("sheet");
        assert(sheet);
        auto body = doc->body();
        assert(body && body->children().size() == 2);
        auto a = std::dynamic_pointer_cast<Element>(body->children()[0]);
        auto b = std::dynamic_pointer_cast<Element>(body->children()[1]);
        assert(a && b);
        const auto paint = [](const std::shared_ptr<Element>& root) {
            return SvgRenderer::render(root, 320.0f, 120.0f);
        };
        auto b_text = std::dynamic_pointer_cast<Element>(b->first_child());
        assert(b_text && b_text->get_attribute("style").empty());
        assert(same(paint(a), ref28) && same(paint(b), ref28));
        assert(b_text->get_attribute("style").empty());
        auto source = std::dynamic_pointer_cast<Text>(sheet->first_child());
        assert(source);
        source->set_text("text{font-size:34px}"); // no tree-version bump
        assert(same(paint(a), ref34) && same(paint(b), ref34));

        auto cssom_text = std::make_shared<std::string>("text{font-size:38px}");
        Document::CssomSheet cssom;
        cssom.source = source->text();
        cssom.serialize = [cssom_text]() { return *cssom_text; };
        doc->set_cssom_sheet(sheet, cssom);
        assert(same(paint(a), ref38) && same(paint(b), ref38));
        *cssom_text = "text{font-size:42px}";
        assert(same(paint(a), ref42) && same(paint(b), ref42));
        cssom.disabled = true;
        doc->set_cssom_sheet(sheet, cssom);
        assert(same(paint(a), baseline));
        assert(same(paint(b), ref12));
        assert(b_text->get_attribute("style").empty());
        sheet->parent()->remove_child(sheet);
        assert(same(paint(a), baseline));
        assert(same(paint(b), ref12));

        auto adopted = std::make_shared<Document::AdoptedStyleSheet>();
        adopted->text = "text{font-size:46px}";
        doc->set_adopted_sheets({adopted});
        assert(same(paint(a), ref46) && same(paint(b), ref46));
        adopted->text = "text{font-size:48px}";
        ++adopted->generation;
        assert(same(paint(a), ref48) && same(paint(b), ref48));
        doc->set_adopted_sheets({});

        auto nested = std::make_shared<Element>("style", ElementNamespace::SVG);
        nested->append_child(std::make_shared<Text>("text{font-size:36px}"));
        b->append_child(nested);
        assert(same(paint(a), ref36) && same(paint(b), ref36));
        b->remove_child(nested);
        assert(same(paint(a), baseline));
        assert(same(paint(b), ref12));
        assert(b_text->get_attribute("style").empty());
    }

    // Font size is routed alongside paint (Phase 1431) and text spacing
    // (Phase 1428); invalid/important presentation values do not replace a
    // valid inherited size.
    assert(same(render("<style>text{font-size:40px;fill:red}</style>", text),
                render("", "<text x=\"10\" y=\"80\" font-size=\"40\" fill=\"red\">AB</text>")));
    assert(same(render("<style>text{font-size:40px;letter-spacing:40px;fill:red}</style>", text),
                render("", "<text x=\"10\" y=\"80\" font-size=\"40\" fill=\"red\" style=\"letter-spacing:40px\">AB</text>")));
    assert(same(render("<style>text{font-size:bogus}</style>", hinted), size(12)));
    assert(same(render("<style>#t{font-size:28px}</style>",
                       "<text id=\"t\" x=\"10\" y=\"80\" font-size=\"12\" style=\"font-size:bogus;fill:black\">AB</text>"), size(28)));
    assert(same(render("<style>#t{font-size:28px}</style>",
                       "<text id=\"t\" x=\"10\" y=\"80\" style=\"font-size:30px;font-size:bogus;fill:black\">AB</text>"), size(30)));
    {
        const std::string original = "font-size:bogus;fill:black;/*";
        auto doc = HtmlParser::parse("<!doctype html><html><body><svg width=\"320\" height=\"120\" font-family=\"DejaVu Sans\" font-size=\"12\">"
                                     "<text x=\"10\" y=\"80\" font-size=\"calc(1em)\" style=\"" + original + "\">AB</text>"
                                     "</svg></body></html>");
        auto svg = std::dynamic_pointer_cast<Element>(doc->body()->first_child());
        auto child = std::dynamic_pointer_cast<Element>(svg->first_child());
        assert(child && child->get_attribute("style") == original);
        assert(same(SvgRenderer::render(svg, 320.0f, 120.0f), size(12)));
        assert(child->get_attribute("style") == original);
    }
    assert(same(render("", "<text x=\"10\" y=\"80\" font-size=\"40!important\">AB</text>"), baseline));
    assert(same(render("", "<text x=\"10\" y=\"80\" font-size=\"40 px\">AB</text>"), baseline));
    assert(same(render("", "<text x=\"10\" y=\"80\" font-size=\"0x20\">AB</text>"), baseline));
    assert(std::get<0>(ink(render("", "<text x=\"10\" y=\"80\" font-size=\"0\">AB</text>"))) == 0);
}
