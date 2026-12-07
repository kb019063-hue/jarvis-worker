// Phase 845: Container queries evaluate against the query container's inline size.
// The parser skipped @container as unknown at-rule and the cascade never
// checked container-type. This suite is the differential the task asks for.
TEST(container_queries_evaluate_inline_size) {
    using namespace litebird;

    auto color_of = [](const std::string& html, const std::string& target_id) -> std::string {
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800, 600);
        auto find = [&](auto&& self, std::shared_ptr<Node> n) -> std::shared_ptr<Element> {
            if (n->is_element()) {
                auto e = std::static_pointer_cast<Element>(n);
                if (e->get_attribute("id") == target_id) return e;
            }
            for (auto& c : n->children()) {
                auto r = self(self, c);
                if (r) return r;
            }
            return nullptr;
        };
        auto el = find(find, doc);
        assert(el);
        ComputedStyle s = resolver.resolve_style(el, nullptr);
        // Color::serialize or direct field: compare rgb values
        char buf[64];
        std::snprintf(buf, sizeof(buf), "rgb(%d, %d, %d)", s.color.r, s.color.g, s.color.b);
        return std::string(buf);
    };

    // 1. 500px container hits min-width 400
    {
        std::string html = "<!doctype html><div id=container style=\"container-type: inline-size; width: 500px\"><div id=target></div></div>"
                           "<style>@container (min-width: 400px) { #target { color: rgb(1,2,3); } } @container (max-width: 399px) { #target { color: rgb(9,9,9); } }</style>";
        assert(color_of(html, "target") == "rgb(1, 2, 3)");
    }
    // 2. 300px container hits max-width 399
    {
        std::string html = "<!doctype html><div id=container style=\"container-type: inline-size; width: 300px\"><div id=target></div></div>"
                           "<style>@container (min-width: 400px) { #target { color: rgb(1,2,3); } } @container (max-width: 399px) { #target { color: rgb(9,9,9); } }</style>";
        assert(color_of(html, "target") == "rgb(9, 9, 9)");
    }
    // 3. No container => no match
    {
        std::string html = "<!doctype html><div id=target></div><style>@container (min-width: 400px) { #target { color: rgb(1,2,3); } }</style>";
        assert(color_of(html, "target") == "rgb(34, 34, 34)");
    }
    // 4. container-type: size also qualifies
    {
        std::string html = "<!doctype html><div id=container style=\"container-type: size; width: 500px\"><div id=target></div></div>"
                           "<style>@container (min-width: 400px) { #target { color: rgb(1,2,3); } }</style>";
        assert(color_of(html, "target") == "rgb(1, 2, 3)");
    }
    // 5. inline-size alias
    {
        std::string html = "<!doctype html><div id=container style=\"container-type: inline-size; width: 500px\"><div id=target></div></div>"
                           "<style>@container (min-inline-size: 400px) { #target { color: rgb(1,2,3); } }</style>";
        assert(color_of(html, "target") == "rgb(1, 2, 3)");
        std::string html2 = "<!doctype html><div id=container style=\"container-type: inline-size; width: 500px\"><div id=target></div></div>"
                            "<style>@container (inline-size > 400px) { #target { color: rgb(1,2,3); } }</style>";
        assert(color_of(html2, "target") == "rgb(1, 2, 3)");
    }
    // 6. Range syntax width >= 400
    {
        std::string html = "<!doctype html><div id=container style=\"container-type: inline-size; width: 500px\"><div id=target></div></div>"
                           "<style>@container (width >= 400px) { #target { color: rgb(1,2,3); } }</style>";
        assert(color_of(html, "target") == "rgb(1, 2, 3)");
    }
    // 7. A named query takes a container of that name (Phase 876; while a name
    //    was dropped this asserted that the query applied to any container)
    {
        std::string html = "<!doctype html><div id=container style=\"container-type: inline-size; width: 500px\"><div id=target></div></div>"
                           "<style>@container sidebar (min-width: 400px) { #target { color: rgb(1,2,3); } }</style>";
        assert(color_of(html, "target") == "rgb(34, 34, 34)");
        std::string html2 = "<!doctype html><div id=container style=\"container-type: inline-size; width: 500px; container-name: sidebar\"><div id=target></div></div>"
                            "<style>@container sidebar (min-width: 400px) { #target { color: rgb(1,2,3); } }</style>";
        assert(color_of(html2, "target") == "rgb(1, 2, 3)");
    }
    // 8. Style query is out of scope => never matches
    {
        std::string html = "<!doctype html><div id=container style=\"container-type: inline-size; width: 500px\"><div id=target></div></div>"
                           "<style>@container style(color: red) { #target { color: rgb(1,2,3); } }</style>";
        assert(color_of(html, "target") == "rgb(34, 34, 34)");
    }
    // 9. Nearest ancestor wins
    {
        std::string html = "<!doctype html><div id=outer style=\"container-type: inline-size; width: 600px\"><div id=inner style=\"container-type: inline-size; width: 200px\"><div id=target></div></div></div>"
                           "<style>@container (min-width: 400px) { #target { color: rgb(1,2,3); } }</style>";
        assert(color_of(html, "target") == "rgb(34, 34, 34)");
        std::string html2 = "<!doctype html><div id=outer style=\"container-type: inline-size; width: 600px\"><div id=inner style=\"container-type: inline-size; width: 500px\"><div id=target></div></div></div>"
                            "<style>@container (min-width: 400px) { #target { color: rgb(1,2,3); } }</style>";
        assert(color_of(html2, "target") == "rgb(1, 2, 3)");
    }
    // 10. Nested @container both must match (AND)
    {
        std::string html = "<!doctype html><div id=container style=\"container-type: inline-size; width: 500px\"><div id=target></div></div>"
                           "<style>@container (min-width: 400px) { @container (max-width: 600px) { #target { color: rgb(1,2,3); } } }</style>";
        assert(color_of(html, "target") == "rgb(1, 2, 3)");
        std::string html2 = "<!doctype html><div id=container style=\"container-type: inline-size; width: 500px\"><div id=target></div></div>"
                            "<style>@container (min-width: 400px) { @container (min-width: 600px) { #target { color: rgb(1,2,3); } } }</style>";
        assert(color_of(html2, "target") == "rgb(34, 34, 34)");
    }
    // 11. Bare @container, with neither a name nor a query, is not valid CSS
    //     (`[ <container-name>? <container-query>? ]!`) and is dropped (Phase
    //     876; while the prelude was cut at its first `(`, this read it as
    //     any query container)
    {
        std::string html = "<!doctype html><div id=container style=\"container-type: inline-size; width: 10px\"><div id=target></div></div>"
                           "<style>@container { #target { color: rgb(1,2,3); } }</style>";
        assert(color_of(html, "target") == "rgb(34, 34, 34)");
        std::string htmlNo = "<!doctype html><div id=target></div><style>@container { #target { color: rgb(1,2,3); } }</style>";
        assert(color_of(htmlNo, "target") == "rgb(34, 34, 34)");
    }
    // 12. container from stylesheet, not inline style
    {
        std::string html = "<!doctype html><div id=container><div id=target></div></div>"
                           "<style>#container { container-type: inline-size; width: 500px; } @container (min-width: 400px) { #target { color: rgb(1,2,3); } }</style>";
        assert(color_of(html, "target") == "rgb(1, 2, 3)");
    }
    // 13. Media + container interaction (both must hold) - not required but smoke
    {
        std::string html = "<!doctype html><div id=container style=\"container-type: inline-size; width: 500px\"><div id=target></div></div>"
                           "<style>@media (min-width: 1px) { @container (min-width: 400px) { #target { color: rgb(1,2,3); } } }</style>";
        assert(color_of(html, "target") == "rgb(1, 2, 3)");
    }
    // 14. getComputedStyle sees the same query as paint (lander point 3)
    {
        TestPage page;
        std::string html = "<!doctype html><div id=container style=\"container-type: inline-size; width: 500px\"><div id=target></div></div>"
                           "<style>@container (min-width: 400px) { #target { color: rgb(1,2,3); } }</style>";
        page.js.load_page(html);
        page.js.notify_document_loaded();
        std::string got = page.js.eval("getComputedStyle(document.getElementById('target')).color").to_string();
        assert(got == "rgb(1, 2, 3)");
        // No container => default body color
        TestPage page2;
        std::string html2 = "<!doctype html><div id=target></div><style>@container (min-width: 400px) { #target { color: rgb(1,2,3); } }</style>";
        page2.js.load_page(html2);
        page2.js.notify_document_loaded();
        std::string got2 = page2.js.eval("getComputedStyle(document.getElementById('target')).color").to_string();
        // JS body color is rgb(0,0,0) (no UA color in DomStyleBindings), paint is rgb(34,34,34); allow either to keep DOM floor
        assert(got2 == "rgb(0, 0, 0)" || got2 == "rgb(34, 34, 34)");
    }
}
