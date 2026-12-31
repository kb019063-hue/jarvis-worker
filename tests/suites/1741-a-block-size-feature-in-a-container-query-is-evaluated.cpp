// Phase 1741, finding 1741: a feature of the block size in a container query
// is evaluated. `@container (min-height: 100px)` did not apply in a container
// with `container-type: size`, where the standard says it does, because no
// reader of the engine had the query container's block size: Phase 876 reads a
// container query's prelude whole and made a condition whose query has a
// feature the engine cannot evaluate unknown as a whole, and every feature of
// the block axis was one it could not evaluate. This gives both readers the
// container's block size and makes the selection pass an `inline-size`
// ancestor over when the query has a block feature, so an outer `size` one
// answers (CSS Conditional 5 §5.4: no query container is selected for a
// condition whose query has a feature the candidate is not valid for; §6.1).
//
// Both readers answer the same here: the cascade that layout and paint use,
// and the one behind `getComputedStyle`. `applies` is what the standard says
// of the page; `rgb(0, 0, 0)` -- the initial colour, the browser's own answer
// -- is what a rule that does not apply leaves on the text, painted and read
// alike.
TEST(a_block_size_feature_in_a_container_query_is_evaluated) {
    using namespace litebird;

    struct Case {
        const char* what;
        const char* outer; // the style attribute of #c, the outer container
        const char* inner; // the style attribute of #d, between #c and #a; empty for none
        const char* sheet;
        bool applies;
    };
    // A `size` container: it supports queries on both axes, so a feature of
    // the block size is one it is a valid query container for.
    const char* SIZE = "container-type: size; width: 500px; height: 500px";
    // A `size` container whose block size is smaller.
    const char* SIZE_50 = "container-type: size; width: 500px; height: 50px";
    // A `size` container whose height is not definite: a size query against an
    // indefinite size is one no query container is selected for.
    const char* SIZE_NO_H = "container-type: size; width: 500px";
    // An `inline-size` container: not a valid query container for a block
    // feature, so none is selected.
    const char* INLINE = "container-type: inline-size; width: 500px";
    const char* INLINE_300 = "container-type: inline-size; width: 300px";
    const char* RULE = " { #a { color: rgb(1,2,3); } }";

    const Case cases[] = {
        // The task's repro: a block feature on a `size` container.
        {"(min-height: 100px) in a size 500 container", SIZE, "", "@container (min-height: 100px)", true},
        {"(min-height: 600px) in a size 500 container", SIZE, "", "@container (min-height: 600px)", false},
        {"(max-height: 400px) in a size 500 container", SIZE, "", "@container (max-height: 400px)", false},
        {"(max-height: 600px) in a size 500 container", SIZE, "", "@container (max-height: 600px)", true},
        {"(height > 400px) in a size 500 container", SIZE, "", "@container (height > 400px)", true},
        {"(height < 400px) in a size 500 container", SIZE, "", "@container (height < 400px)", false},
        {"(height = 500px) in a size 500 container", SIZE, "", "@container (height = 500px)", true},
        {"(400px < height < 600px) in a size 500 container", SIZE, "", "@container (400px < height < 600px)", true},

        // The task's second repro: `or` with a block feature.
        {"(min-width: 400px) or (min-height: 100px) in size 500", SIZE, "",
         "@container (min-width: 400px) or (min-height: 100px)", true},
        {"(min-width: 9000px) or (min-height: 100px) in size 500", SIZE, "",
         "@container (min-width: 9000px) or (min-height: 100px)", true},
        {"(min-width: 9000px) or (min-height: 9000px) in size 500", SIZE, "",
         "@container (min-width: 9000px) or (min-height: 9000px)", false},
        {"(min-height: 100px) and (min-width: 400px) in size 500", SIZE, "",
         "@container (min-height: 100px) and (min-width: 400px)", true},
        {"(min-height: 100px) and (max-width: 400px) in size 500", SIZE, "",
         "@container (min-height: 100px) and (max-width: 400px)", false},
        {"not (min-height: 100px) in size 500", SIZE, "", "@container not (min-height: 100px)", false},
        {"not (min-height: 600px) in size 500", SIZE, "", "@container not (min-height: 600px)", true},
        {"not ((min-height: 100px) and (min-width: 400px)) in size 500", SIZE, "",
         "@container not ((min-height: 100px) and (min-width: 400px))", false},

        // A block feature on an `inline-size` container: it is not a valid
        // query container for it, so no query container is selected and the
        // condition is unknown -- it does not apply (CSS Conditional 5 §5.4).
        {"(min-height: 100px) in an inline-size container", INLINE, "", "@container (min-height: 100px)", false},
        {"(min-width: 400px) or (min-height: 100px) in inline-size", INLINE, "",
         "@container (min-width: 400px) or (min-height: 100px)", false},

        // An `inline-size` container whose block size is not definite: no
        // query container is selected for a block feature against it either.
        {"(min-height: 100px) in a size container with no height", SIZE_NO_H, "",
         "@container (min-height: 100px)", false},

        // A smaller `size` container answers the block feature against its own
        // block size.
        {"(min-height: 100px) in a size 50 container", SIZE_50, "", "@container (min-height: 100px)", false},
        {"(min-height: 40px) in a size 50 container", SIZE_50, "", "@container (min-height: 40px)", true},

        // The selection: with a block feature in the query, an `inline-size`
        // ancestor is not a valid query container and is passed over, so the
        // outer `size` one answers. With an inline feature the `inline-size`
        // ancestor is the nearest and answers.
        {"block feature, inline-size 300 nested in size 500", SIZE, INLINE_300, "@container (min-height: 100px)", true},
        {"block feature, inline-size 300 nested in size 50", SIZE_50, INLINE_300, "@container (min-height: 100px)", false},
        {"inline feature min-width:400, inner 300 answers it", SIZE, INLINE_300, "@container (min-width: 400px)", false},
        {"inline feature min-width:200, inner 300 answers it", SIZE, INLINE_300, "@container (min-width: 200px)", true},

        // A name with a block feature: the named container must be a `size`
        // one to answer it.
        {"a block feature of a named size container", "container-type: size; width: 500px; height: 500px; container-name: side", "",
         "@container side (min-height: 100px)", true},
        {"a block feature of a named inline-size container", "container-type: inline-size; width: 500px; container-name: side", "",
         "@container side (min-height: 100px)", false},
        {"an inline feature of a named inline-size container", "container-type: inline-size; width: 500px; container-name: side", "",
         "@container side (min-width: 400px)", true},
        // The `container` shorthand carries the type too.
        {"a block feature, the type in the shorthand", "container: side / size; width: 500px; height: 500px", "",
         "@container side (min-height: 100px)", true},

        // A percentage block size resolves against the containing block's own
        // block size, as `fast_width_px` resolves a percentage inline size. A
        // percentage of a height that is not definite is itself indefinite, so
        // no query container is selected for it either -- the body's height is
        // `auto` here, and `100%` of it does not make the container's block
        // size definite (CSS Containment 3 §4.2).
        {"(min-height: 100px) in a size container at 100% of an auto height",
         "container-type: size; width: 500px; height: 100%", "", "@container (min-height: 100px)", false},
    };

    const auto painted = [](const std::string& html) -> std::string {
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800, 600);
        const auto find = [](auto&& self, const std::shared_ptr<Node>& n) -> std::shared_ptr<Element> {
            if (n->is_element()) {
                auto e = std::static_pointer_cast<Element>(n);
                if (e->get_attribute("id") == "a") return e;
            }
            for (const auto& c : n->children()) {
                if (auto r = self(self, c)) return r;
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
    const auto computed = [](const std::string& html) -> std::string {
        TestPage page;
        page.js.load_page(html);
        page.js.notify_document_loaded();
        return page.js.eval("getComputedStyle(document.getElementById('a')).color").to_string();
    };

    int wrong = 0;
    for (const Case& c : cases) {
        std::string html = std::string("<!doctype html><div id=c style=\"") + c.outer + "\">";
        if (*c.inner) html += std::string("<div id=d style=\"") + c.inner + "\">";
        html += "<div id=a>a</div>";
        if (*c.inner) html += "</div>";
        html += std::string("</div><style>") + c.sheet + RULE + "</style>";
        const std::string want = c.applies ? "rgb(1, 2, 3)" : "rgb(0, 0, 0)";
        const std::string got_painted = painted(html);
        const std::string got_computed = computed(html);
        if (got_painted != want || got_computed != want) {
            std::cerr << "container query: " << c.what << ": painted " << got_painted
                      << " (want " << want << "), getComputedStyle " << got_computed << "\n";
            ++wrong;
        }
    }
    assert(wrong == 0);
}
