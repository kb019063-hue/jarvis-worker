// Phase 1639, finding 1639: SVG stroke-dasharray is an inherited list in the
// document cascade. Presentation attributes remain hints below author rules;
// numbers, lengths and percentages are resolved as a list, not as one scalar.
TEST(svg_stroke_dasharray_follows_the_document_cascade) {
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
    const std::string dashed = "<line x1=\"10\" y1=\"40\" x2=\"110\" y2=\"40\" stroke=\"black\" stroke-width=\"6\" stroke-dasharray=\"10 10\"/>";
    const std::string bare = "<line x1=\"10\" y1=\"40\" x2=\"110\" y2=\"40\" stroke=\"black\" stroke-width=\"6\"/>";

    // The attribute's 10/10 pattern has ink at 17 and a gap at 27. A 20/20
    // stylesheet pattern fills that gap and opens the gap at 37.
    const auto original = render("", dashed);
    assert(ink(original, 17, 40) && blank(original, 27, 40) && ink(original, 37, 40));
    const auto styled = render(sheet("line{stroke-dasharray:20 20}"), dashed);
    assert(ink(styled, 27, 40) && blank(styled, 37, 40));
    const auto solid = render(sheet("line{stroke-dasharray:none}"), dashed);
    assert(ink(solid, 27, 40) && ink(solid, 37, 40));

    // Inline normal declarations beat normal author rules; important
    // declarations reverse that order in the usual CSS way.
    const auto inline_style = render(sheet("line{stroke-dasharray:10 10}"),
        "<line x1=\"10\" y1=\"40\" x2=\"110\" y2=\"40\" stroke=\"black\" stroke-width=\"6\" stroke-dasharray=\"10 10\" style=\"stroke-dasharray:20 20\"/>");
    assert(ink(inline_style, 27, 40) && blank(inline_style, 37, 40));
    const auto important_sheet = render(sheet("line{stroke-dasharray:10 10!important}"),
        "<line x1=\"10\" y1=\"40\" x2=\"110\" y2=\"40\" stroke=\"black\" stroke-width=\"6\" stroke-dasharray=\"10 10\" style=\"stroke-dasharray:20 20\"/>");
    assert(blank(important_sheet, 27, 40) && ink(important_sheet, 37, 40));
    const auto important_inline = render(sheet("line{stroke-dasharray:10 10!important}"),
        "<line x1=\"10\" y1=\"40\" x2=\"110\" y2=\"40\" stroke=\"black\" stroke-width=\"6\" stroke-dasharray=\"10 10\" style=\"stroke-dasharray:20 20!important\"/>");
    assert(ink(important_inline, 27, 40) && blank(important_inline, 37, 40));

    // A bogus or negative list is no declaration and leaves the hint alone.
    assert(blank(render(sheet("line{stroke-dasharray:bogus}"), dashed), 27, 40));
    assert(ink(render(sheet("line{stroke-dasharray:bogus}"), dashed), 37, 40));
    assert(blank(render(sheet("line{stroke-dasharray:20 -10}"), dashed), 27, 40));
    assert(ink(render(sheet("line{stroke-dasharray:20 -10}"), dashed), 37, 40));
    // The same grammar applies to presentation attributes: a malformed list
    // is ignored rather than partially harvested into a shorter pattern.
    const auto malformed = render("", "<line x1=\"10\" y1=\"40\" x2=\"110\" y2=\"40\" stroke=\"black\" stroke-width=\"6\" stroke-dasharray=\"10,,10\"/>");
    assert(ink(malformed, 27, 40) && ink(malformed, 37, 40));

    // Dasharray inherits. A child's own presentation hint is a cascaded
    // value and beats an inherited group declaration; unset takes that
    // inherited value, while initial restores the solid default.
    assert(ink(render(sheet("g{stroke-dasharray:20 20}"), "<g>" + bare + "</g>"), 27, 40));
    assert(blank(render(sheet("g{stroke-dasharray:20 20}"), "<g>" + bare + "</g>"), 37, 40));
    assert(blank(render(sheet("g{stroke-dasharray:20 20}"), "<g>" + dashed + "</g>"), 27, 40));
    assert(ink(render(sheet("g{stroke-dasharray:20 20}"), "<g>" + dashed + "</g>"), 37, 40));
    const std::string unset = "<line x1=\"10\" y1=\"40\" x2=\"110\" y2=\"40\" stroke=\"black\" stroke-width=\"6\" stroke-dasharray=\"10 10\" style=\"stroke-dasharray:unset\"/>";
    assert(ink(render(sheet("g{stroke-dasharray:20 20}"), "<g>" + unset + "</g>"), 27, 40));
    const std::string initial = "<line x1=\"10\" y1=\"40\" x2=\"110\" y2=\"40\" stroke=\"black\" stroke-width=\"6\" stroke-dasharray=\"10 10\" style=\"stroke-dasharray:initial\"/>";
    assert(ink(render("", initial), 27, 40) && ink(render("", initial), 37, 40));

    // Variables substitute before the list grammar is checked, and calc()
    // components remain inside their own parentheses while the list splits.
    const auto variables = render(sheet("line{--gap:20px;stroke-dasharray:calc(10px + 10px), var(--gap)}"), dashed);
    assert(ink(variables, 27, 40) && blank(variables, 37, 40));
    // Percentages use the root viewport's normalized diagonal in this phase;
    // 50% is about 50.9px here, so x=35 is in the first dash rather than the
    // gap of a 20/20 pattern.
    const auto percentage = render(sheet("line{stroke-dasharray:50% 50%}"), dashed);
    assert(ink(percentage, 35, 40));
    assert(blank(render(sheet("line{stroke-dasharray:20 20}"), dashed), 35, 40));

    // An odd list is repeated by the canvas exactly as its explicit even
    // equivalent is. A mixed calc() keeps its percentage for computed style
    // but resolves it against the viewport diagonal for painting.
    const auto odd = render(sheet("line{stroke-dasharray:10 20 5}"), dashed);
    const auto even = render(sheet("line{stroke-dasharray:10 20 5 10 20 5}"), dashed);
    for (int x = 11; x < 109; x += 7)
        assert(odd->get_pixel(x, 40) == even->get_pixel(x, 40));
    const auto mixed = render(sheet("line{stroke-dasharray:calc(50% - 10px) 20}"), dashed);
    assert(ink(mixed, 35, 40) && blank(mixed, 55, 40));
    const auto comments = render(sheet("line{stroke-dasharray:20/**/20}"), dashed);
    assert(ink(comments, 27, 40) && blank(comments, 37, 40));

    // Negative literals are invalid, but a valid calculation is clamped to
    // the non-negative range when it is used. A single all-zero list paints
    // solid; this is not the invalid-declaration fallback to the attribute's
    // 10/10 pattern.
    const auto negative_length = render(sheet("line{stroke-dasharray:calc(10px - 20px)}"), dashed);
    assert(ink(negative_length, 27, 40) && ink(negative_length, 37, 40));
    const auto negative_percentage = render(sheet("line{stroke-dasharray:calc(10% - 20%)}"), dashed);
    assert(ink(negative_percentage, 27, 40) && ink(negative_percentage, 37, 40));
    const auto negative_mixed = render(sheet("line{stroke-dasharray:calc(10px - 100%)}"), dashed);
    assert(ink(negative_mixed, 27, 40) && ink(negative_mixed, 37, 40));
    const auto negative_literal_calc = render(sheet("line{stroke-dasharray:calc(-10px)}"), dashed);
    assert(ink(negative_literal_calc, 27, 40) && ink(negative_literal_calc, 37, 40));

    // `all` expands to dasharray too. Restore the other paint properties
    // after the shorthand so these probes isolate the dash list.
    const auto all_initial = render(sheet("line{stroke-dasharray:20 20;all:initial;stroke:black;stroke-width:6}"), dashed);
    assert(ink(all_initial, 27, 40) && ink(all_initial, 37, 40));
    const auto all_unset = render(sheet("g{stroke-dasharray:20 20}line{stroke-dasharray:10 10;all:unset;stroke:black;stroke-width:6}"), "<g>" + bare + "</g>");
    assert(ink(all_unset, 27, 40) && blank(all_unset, 37, 40));

    // Layer rollback restores the lower layer's list, just as it does for
    // the scalar stroke geometry properties.
    const auto rollback = render(sheet("@layer a{line{stroke-dasharray:20 20}}line{stroke-dasharray:10 10;stroke-dasharray:revert-layer}"), dashed);
    assert(ink(rollback, 27, 40) && blank(rollback, 37, 40));

    // The script-facing reader uses the same hints, inheritance and grammar.
    TestPage page;
    page.load("<!doctype html><html><head><style>"
              "#sheet{stroke-dasharray:5, 10%}"
              "#calc{stroke-dasharray:calc(2px + 3px), 4}"
              "#relative{font-size:16px;stroke-dasharray:2em, 50%}"
              "#invalid{stroke-dasharray:bogus}"
              "#negative{stroke-dasharray:20 -10}"
              "#negative-calc{stroke-dasharray:calc(10px - 100%)}"
              "#negative-length-calc{stroke-dasharray:calc(10px - 20px)}"
              "#negative-percentage-calc{stroke-dasharray:calc(10% - 20%)}"
              "#negative-literal-calc{stroke-dasharray:calc(-10px)}"
              "#mixed{font-size:16px;stroke-dasharray:calc(50% - 10px), 2em}"
              "#comments{stroke-dasharray:5/**/10}"
              "#all-initial{stroke-dasharray:20 20;all:initial}"
              "#all-unset{stroke-dasharray:10 10;all:unset}"
              "#parent{stroke-dasharray:7 9}"
              "</style></head><body><svg width=\"120\" height=\"80\">"
              "<line id=\"hint\" stroke-dasharray=\"10 20\"/>"
              "<line id=\"sheet\"/>"
              "<line id=\"calc\"/>"
              "<line id=\"relative\"/>"
              "<line id=\"inline\" style=\"stroke-dasharray:5 10\"/>"
              "<line id=\"invalid\" stroke-dasharray=\"7 8\"/>"
              "<line id=\"negative\" stroke-dasharray=\"7 8\"/>"
              "<line id=\"negative-calc\" stroke-dasharray=\"7 8\"/>"
              "<line id=\"negative-length-calc\"/>"
              "<line id=\"negative-percentage-calc\"/>"
              "<line id=\"negative-literal-calc\"/>"
              "<line id=\"mixed\"/>"
              "<line id=\"comments\"/>"
              "<line id=\"all-initial\"/>"
              "<g id=\"all-parent\" style=\"stroke-dasharray:7 9\"><line id=\"all-unset\"/></g>"
              "<g id=\"parent\"><line id=\"child\"/><line id=\"unset\" style=\"stroke-dasharray:unset\"/></g>"
              "<line id=\"initial\" style=\"stroke-dasharray:initial\"/>"
              "<line id=\"vars\" style=\"--gap:20px;stroke-dasharray:calc(10px + 10px), var(--gap)\"/>"
              "</svg></body></html>");
    const auto read = [&](const char* id) {
        return page.js.eval(std::string("getComputedStyle(document.getElementById('") + id +
                            "')).getPropertyValue('stroke-dasharray')").to_string();
    };
    assert(read("hint") == "10px, 20px");
    assert(read("sheet") == "5px, 10%");
    assert(read("calc") == "5px, 4px");
    assert(read("relative") == "32px, 50%");
    assert(read("inline") == "5px, 10px");
    assert(page.js.eval("document.getElementById('inline').style.getPropertyValue('stroke-dasharray')").to_string() == "5, 10");
    // An invalid stylesheet declaration does not displace the presentation
    // hint; the same is true of a list containing a negative component.
    assert(read("invalid") == "7px, 8px");
    assert(read("negative") == "7px, 8px");
    assert(read("negative-calc") == "calc(-100% + 10px)");
    assert(read("negative-length-calc") == "0px");
    assert(read("negative-percentage-calc") == "0%");
    assert(read("negative-literal-calc") == "0px");
    assert(read("mixed") == "calc(50% - 10px), 32px");
    assert(read("comments") == "5px, 10px");
    assert(read("all-initial") == "none");
    assert(read("all-unset") == "7px, 9px");
    assert(read("parent") == "7px, 9px");
    assert(read("child") == "7px, 9px");
    assert(read("unset") == "7px, 9px");
    assert(read("initial") == "none");
    assert(read("vars") == "20px, 20px");
}
