// Phase 1595, finding 1595: SVG display and visibility follow the document
// cascade, while presentation attributes remain the lowest-priority hints.
TEST(svg_display_visibility_follow_the_document_cascade) {
    using namespace litebird;

    const auto render = [](const std::string& head, const std::string& body, const std::string& root_attrs = "") {
        auto doc = HtmlParser::parse("<!doctype html><html><head>" + head + "</head><body style=\"margin:0\">"
            "<svg id=\"s\" width=\"120\" height=\"80\" " + root_attrs + ">" + body + "</svg></body></html>");
        assert(doc);
        doc->set_viewport_size(120, 80);
        auto svg = doc->get_element_by_id("s");
        assert(svg);
        auto image = SvgRenderer::render(svg, 120.0f, 80.0f);
        assert(image && image->is_valid());
        return image;
    };
    const auto sheet = [](const std::string& css) { return "<style>" + css + "</style>"; };
    const auto painted = [](const std::shared_ptr<ImageData>& image) {
        return Color::from_argb(image->get_pixel(20, 20)) == Color(0, 0, 0, 255);
    };
    const auto blank = [](const std::shared_ptr<ImageData>& image) {
        return Color::from_argb(image->get_pixel(20, 20)) == Color::transparent();
    };
    const std::string rect = "<rect x=\"10\" y=\"10\" width=\"40\" height=\"30\" fill=\"black\"/>";
    const auto rect_with = [](const std::string& attrs) {
        return "<rect x=\"10\" y=\"10\" width=\"40\" height=\"30\" fill=\"black\" " + attrs + "/>";
    };

    // A stylesheet declaration beats a presentation attribute. Inline normal
    // declarations beat normal author rules; important declarations reverse
    // that order in the usual CSS way.
    assert(painted(render("", rect)));
    assert(blank(render(sheet("rect{display:none}"), rect)));
    assert(painted(render(sheet("rect{display:block}"), rect_with("display=\"none\""))));
    assert(blank(render(sheet("rect{display:block}"), rect_with("style=\"display:none\""))));
    assert(painted(render(sheet("rect{display:block!important}"), rect_with("style=\"display:none\""))));
    assert(blank(render(sheet("rect{display:block!important}"), rect_with("style=\"display:none!important\""))));

    assert(blank(render(sheet("rect{visibility:hidden}"), rect)));
    assert(painted(render(sheet("rect{visibility:visible}"), rect_with("visibility=\"hidden\""))));
    assert(blank(render(sheet("rect{visibility:visible}"), rect_with("style=\"visibility:hidden\""))));
    assert(blank(render(sheet("rect{visibility:hidden!important}"), rect_with("style=\"visibility:visible\""))));
    assert(painted(render(sheet("rect{visibility:hidden!important}"), rect_with("style=\"visibility:visible!important\""))));

    // Invalid declarations do not displace a valid presentation hint.
    assert(blank(render(sheet("rect{display:bogus}"), rect_with("display=\"none\""))));
    assert(blank(render(sheet("rect{visibility:bogus}"), rect_with("visibility=\"hidden\""))));

    // Visibility inherits, and a descendant can override it. Display on an
    // ancestor still removes the whole subtree.
    const std::string grouped = "<g>" + rect + "</g>";
    assert(blank(render(sheet("g{visibility:hidden}"), grouped)));
    assert(painted(render(sheet("g{visibility:hidden}rect{visibility:visible}"), grouped)));
    assert(blank(render(sheet("g{visibility:hidden}rect{visibility:unset}"), grouped)));
    assert(painted(render(sheet("g{visibility:hidden}rect{visibility:initial}"), grouped)));
    assert(blank(render(sheet("g{display:none}rect{display:block}"), grouped)));

    // CSS-wide `all` reaches both properties. Variables are substituted after
    // the cascade, and a missing variable falls back to the property's own
    // initial/inherited value rather than painting a bogus keyword.
    assert(painted(render(sheet("rect{all:initial}"), rect_with("display=\"none\" visibility=\"hidden\""))));
    assert(blank(render(sheet("g{visibility:hidden}rect{all:unset}"), grouped)));
    assert(blank(render(sheet("rect{--d:none;--v:hidden;display:var(--d);visibility:var(--v)}"), rect)));
    assert(painted(render(sheet("rect{display:var(--missing);visibility:var(--missing)}"), rect)));

    // Layer order and revert-layer use the same rollback buckets as paint.
    assert(painted(render(sheet("@layer a,b;@layer a{rect{display:none}}@layer b{rect{display:block}}"), rect)));
    assert(blank(render(sheet("@layer a{rect{display:none}}rect{display:block;display:revert-layer}"), rect)));
    assert(blank(render(sheet("@layer a{rect{visibility:hidden}}rect{visibility:visible;visibility:revert-layer}"), rect)));

    // The root viewport is styled too. Display on it removes the whole tree;
    // visibility inherits, but a child can override it.
    assert(blank(render("", rect, "display=\"none\"")));
    assert(blank(render("", rect, "visibility=\"hidden\"")));
    assert(painted(render(sheet("#s{display:block}"), rect, "display=\"none\"")));
    assert(painted(render(sheet("#s{visibility:visible}"), rect, "visibility=\"hidden\"")));
    assert(blank(render(sheet("#s{display:none}#s rect{display:block}"), rect)));
    assert(painted(render(sheet("#s{visibility:hidden}#s rect{visibility:visible}"), rect)));

    // A use instance inherits visibility from its host, while the referenced
    // element's own declarations still win. Display on either the host or the
    // referenced target removes the instance, including a symbol target.
    const std::string use_rect = "<defs>" + rect_with("id=\"target\"") + "</defs><use href=\"#target\"/>";
    assert(painted(render("", use_rect)));
    assert(blank(render(sheet("#target{display:none}"), use_rect)));
    assert(blank(render(sheet("use{display:none}"), use_rect)));
    assert(blank(render(sheet("use{visibility:hidden}"), use_rect)));
    assert(painted(render(sheet("use{visibility:hidden}#target{visibility:visible}"), use_rect)));
    const std::string use_symbol = "<defs><symbol id=\"shape\">" + rect + "</symbol></defs><use href=\"#shape\"/>";
    assert(painted(render("", use_symbol)));
    assert(blank(render(sheet("#shape{display:none}"), use_symbol)));
    assert(blank(render(sheet("#shape{visibility:hidden}"), use_symbol)));
    assert(painted(render(sheet("#shape{visibility:hidden}rect{visibility:visible}"), use_symbol)));

    // The temporary inline probes do not leak into the DOM.
    {
        auto doc = HtmlParser::parse("<!doctype html><html><head></head><body><svg id=\"s\" width=\"120\" height=\"80\">" +
                                     rect_with("style=\"display:none;visibility:hidden\"") + "</svg></body></html>");
        assert(doc);
        auto svg = doc->get_element_by_id("s");
        auto el = doc->get_element_by_id("s")->first_child();
        assert(svg && el && el->is_element());
        auto image = SvgRenderer::render(svg, 120.0f, 80.0f);
        assert(image && blank(image));
        assert(static_cast<Element&>(*el).get_attribute("style") == "display:none;visibility:hidden");
    }

    // The script-facing computed style uses the same presentation hints.
    TestPage page;
    page.load("<!doctype html><html><head><style>"
              "#author{display:block;visibility:visible}"
              "#inline{display:block;visibility:visible}"
              "#important{display:block!important;visibility:visible!important}"
              "@layer a{#layer{display:none;visibility:hidden}}"
              "#layer{display:block;visibility:visible;display:revert-layer;visibility:revert-layer}"
              "</style></head><body><svg width=\"120\" height=\"80\">"
              "<g visibility=\"hidden\">"
              "<rect id=\"hint\" display=\"none\" visibility=\"hidden\"/>"
              "<rect id=\"author\" display=\"none\" visibility=\"hidden\"/>"
              "<rect id=\"inline\" display=\"none\" visibility=\"hidden\" "
              "style=\"display:none;visibility:hidden\"/>"
              "<rect id=\"important\" display=\"none\" visibility=\"hidden\" "
              "style=\"display:none;visibility:hidden\"/>"
              "<rect id=\"invalid\" display=\"bogus\" visibility=\"bogus\"/>"
              "<rect id=\"vars\" style=\"--d:none;--v:hidden;display:var(--d);visibility:var(--v)\"/>"
              "</g>"
              "<rect id=\"invalid-root\" display=\"bogus\" visibility=\"bogus\"/>"
              "<g style=\"display:none\"><rect id=\"child\"/></g>"
              "<rect id=\"layer\" display=\"block\" visibility=\"visible\"/>"
              "<defs><rect id=\"target\" width=\"10\" height=\"10\"/></defs>"
              "<use id=\"use-host\" href=\"#target\" display=\"none\" visibility=\"hidden\"/>"
              "</svg></body></html>");
    const auto read = [&](const char* id, const char* property) {
        return page.js.eval(std::string("getComputedStyle(document.getElementById('") + id +
                            "')).getPropertyValue('" + property + "')").to_string();
    };
    assert(read("hint", "display") == "none");
    assert(read("hint", "visibility") == "hidden");
    assert(read("author", "display") == "block");
    assert(read("author", "visibility") == "visible");
    assert(read("inline", "display") == "none");
    assert(read("inline", "visibility") == "hidden");
    assert(read("important", "display") == "block");
    assert(read("important", "visibility") == "visible");
    assert(read("invalid", "display") == "inline");
    assert(read("invalid", "visibility") == "hidden");
    assert(read("invalid-root", "display") == "inline");
    assert(read("invalid-root", "visibility") == "visible");
    assert(read("vars", "display") == "none");
    assert(read("vars", "visibility") == "hidden");
    // Display does not inherit, even when it suppresses the parent's subtree.
    assert(read("child", "display") == "inline");
    assert(read("child", "visibility") == "visible");
    assert(read("layer", "display") == "none");
    assert(read("layer", "visibility") == "hidden");
    assert(read("use-host", "display") == "none");
    assert(read("use-host", "visibility") == "hidden");

    TestPage root_page;
    root_page.load("<!doctype html><html><body><svg id=\"root\" display=\"none\" visibility=\"hidden\">"
                   "<rect id=\"root-child\"/></svg></body></html>");
    const auto root_read = [&](const char* id, const char* property) {
        return root_page.js.eval(std::string("getComputedStyle(document.getElementById('") + id +
                                 "')).getPropertyValue('" + property + "')").to_string();
    };
    assert(root_read("root", "display") == "none");
    assert(root_read("root", "visibility") == "hidden");
    assert(root_read("root-child", "display") == "inline");
    assert(root_read("root-child", "visibility") == "hidden");
}
