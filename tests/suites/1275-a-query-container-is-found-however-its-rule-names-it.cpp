// Phase 1275, finding 1275: a query container is found by its id or its
// `style` attribute only, and the two readers of a container query do not
// read the same. Since Phase 845 a container rule is read twice — by the
// cascade layout and paint use (`src/css/StyleResolver.cpp`) and by the one
// behind `getComputedStyle` (`src/js/DomStyleBindings.cpp`). The task's
// table, measured 6 December 2026, had a container named by a class or a
// type selector finding nothing in the first reader (`fast_container_type`'s
// quick id check, the #820 fast path), the range syntax and the `container`
// shorthand read by the first reader only, and a width in percent or `auto`
// read by neither: a script was told of a colour that was not on the page,
// or the other way round. The second reader gained the range syntax and the
// shorthand before this phase; what stayed wrong is the first reader's
// container finding and, in both readers, a width that is not a plain
// length.
//
// Both readers now find the container however its rule names it — the id
// quick answer the #820 nest of fourteen `div`s was kept, the matcher
// covers a class, a type and the rest — and read its width as the row says:
// a percentage of the containing block's own width and `auto` (the
// containing block's width) resolve up the tree, the initial containing
// block being the viewport. A container with `width: 500px` answers as
// before (Phase 845's suite holds), and one whose width is 50% of a 300px
// parent is 150px wide: the query above 400px does not match it.
//
// The oracle is Chromium 158.0.0 on these exact pages (read 19 December
// 2026 through `tools/watch/chrome.sh`): the rule `@container (min-width:
// 400px) { #a { color: rgb(1,2,3) } }` paints `#010203` and reads
// `rgb(1, 2, 3)` wherever the container's inline size reaches 400px, and
// paints `#222222` / reads `rgb(0, 0, 0)` where it does not. The painted
// floor differs from the script's (a UA body colour of `#222222`, which the
// DOM reader has not), so each reader keeps its own.

TEST(a_query_container_is_found_however_its_rule_names_it) {
    using namespace litebird;

    // The cascade layout and paint use: the resolver's own answer.
    auto paint_color_of = [](const std::string& html, const std::string& target_id) -> std::string {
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
        char buf[64];
        std::snprintf(buf, sizeof(buf), "rgb(%d, %d, %d)", s.color.r, s.color.g, s.color.b);
        return std::string(buf);
    };

    // The cascade behind `getComputedStyle`.
    auto js_color_of = [](const std::string& html, const std::string& target_id) -> std::string {
        TestPage page;
        page.js.load_page(html);
        page.js.notify_document_loaded();
        return page.js.eval("getComputedStyle(document.getElementById('" + target_id + "')).color").to_string();
    };

    struct Case {
        std::string what;
        std::string html;
    };
    const std::string applied = "rgb(1, 2, 3)";      // both readers, matched
    const std::string paint_floor = "rgb(34, 34, 34)";  // painted, unmatched
    const std::string js_floor = "rgb(0, 0, 0)";        // the script's floor

    const std::string query = "@container (min-width: 400px) { #a { color: rgb(1,2,3); } }";

    const Case cases[] = {
        // The rows of the task's table that were answered by one reader or
        // by neither. `#c` and `style=""` were both readers' already.
        {"a container named by a class",
         "<style>.c{container-type:inline-size;width:500px}" + query + "</style>"
         "<div class=c><div id=a>a</div></div>"},
        {"a container named by a compound selector",
         "<style>div.c{container-type:inline-size;width:500px}" + query + "</style>"
         "<div class=c><div id=a>a</div></div>"},
        {"a container named by a type selector",
         "<style>section{container-type:inline-size;width:500px}" + query + "</style>"
         "<section><div id=a>a</div></section>"},
        {"a container named by an id, read through the quick answer",
         "<style>#c{container-type:inline-size;width:500px}" + query + "</style>"
         "<div id=c><div id=a>a</div></div>"},
        // The range syntax and the `container` shorthand: the first reader
        // had them when the row was written, the second gained them since;
        // both are read alike now.
        {"a range query with >",
         "<style>#c{container-type:inline-size;width:500px}@container (width > 450px) { #a { color: rgb(1,2,3); } }</style>"
         "<div id=c><div id=a>a</div></div>"},
        {"a range query with >=",
         "<style>#c{container-type:inline-size;width:500px}@container (width >= 450px) { #a { color: rgb(1,2,3); } }</style>"
         "<div id=c><div id=a>a</div></div>"},
        {"a range query between two values",
         "<style>#c{container-type:inline-size;width:500px}@container (400px <= width <= 600px) { #a { color: rgb(1,2,3); } }</style>"
         "<div id=c><div id=a>a</div></div>"},
        {"the container shorthand with a name",
         "<style>#c{container:side / inline-size;width:500px}" + query + "</style>"
         "<div id=c><div id=a>a</div></div>"},
        // A width that is not a plain length: the percentage resolves
        // against the containing block's own width up the tree, `auto` is
        // that width (the box's own decoration is not subtracted from it).
        {"a width in percent of a wider parent",
         "<style>#c{container-type:inline-size;width:50%}" + query + "</style>"
         "<div style='width:1000px'><div id=c><div id=a>a</div></div></div>"},
        {"an auto width filling its parent",
         "<style>#c{container-type:inline-size;width:auto}" + query + "</style>"
         "<div style='width:500px'><div id=c><div id=a>a</div></div></div>"},
        // The nearest container decides, whatever names it: the old quick
        // answer would have read the id-named box above this one.
        {"the nearest container decides over a farther id-named one",
         "<style>#c1{container-type:inline-size;width:200px}.c2{container-type:inline-size;width:500px}"
         + query + "</style>"
         "<div id=c1><div class=c2><div id=a>a</div></div></div>"},
    };

    const Case negatives[] = {
        {"a width in percent of a narrower parent",
         "<style>#c{container-type:inline-size;width:50%}" + query + "</style>"
         "<div style='width:300px'><div id=c><div id=a>a</div></div></div>"},
        {"a container named by a class, too narrow for the query",
         "<style>.c{container-type:inline-size;width:300px}" + query + "</style>"
         "<div class=c><div id=a>a</div></div>"},
    };

    for (const Case& c : cases) {
        const std::string paint = paint_color_of(c.html, "a");
        const std::string js = js_color_of(c.html, "a");
        if (paint != applied) {
            std::fprintf(stderr, "%s: painted %s, expected %s\n", c.what.c_str(), paint.c_str(), applied.c_str());
        }
        assert(paint == applied);
        if (js != applied) {
            std::fprintf(stderr, "%s: getComputedStyle %s, expected %s\n", c.what.c_str(), js.c_str(), applied.c_str());
        }
        assert(js == applied);
    }
    for (const Case& c : negatives) {
        const std::string paint = paint_color_of(c.html, "a");
        const std::string js = js_color_of(c.html, "a");
        if (paint != paint_floor) {
            std::fprintf(stderr, "%s: painted %s, expected %s\n", c.what.c_str(), paint.c_str(), paint_floor.c_str());
        }
        assert(paint == paint_floor);
        if (js != js_floor && js != paint_floor) {
            std::fprintf(stderr, "%s: getComputedStyle %s, expected the script's floor\n", c.what.c_str(), js.c_str());
        }
        assert(js == js_floor || js == paint_floor);
    }
}
