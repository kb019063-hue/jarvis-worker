// Phase 951, finding 951, task row 103: a feature of the block size in a
// container query is evaluated. CSS Conditional 5 §6.1 makes a size feature of
// the block axis unknown in an `inline-size` container — no query container is
// selected for it — and in a `size` container it is true or false against the
// container's block size. Phase 876 read the prelude whole and made every
// block-axis feature unknown, which is the right answer for the first case and
// the wrong one for the second: 2,000px of container and a `min-height` of
// 100px applied nothing.
//
// Both readers are asked, as suite 876 asks them: the cascade layout and paint
// use, and the one behind `getComputedStyle`. `applies` is what CSS Conditional
// 5 says; `rgb(34, 34, 34)` is what a rule that does not apply leaves on the
// text and `rgb(0, 0, 0)` what `getComputedStyle` answers then.
TEST(a_block_size_feature_in_a_container_query_is_evaluated) {
    using namespace litebird;

    struct Case {
        const char* what;
        const char* outer; // the style attribute of #c, the container
        const char* inner; // the style attribute of #d, between #c and #a
        const char* sheet;
        bool applies;
    };
    // The container of the task file's repro.
    const char* SIZE500 = "container-type: size; width: 500px; height: 500px";
    const char* SIZE_H400 = "container-type: size; width: 500px; height: 400px";
    const char* INSIDE = "container-type: inline-size; width: 500px; height: 500px";
    const char* NO_HEIGHT = "container-type: size; width: 500px";
    const char* RULE = " { #a { color: rgb(1,2,3); } }";
    const Case cases[] = {
        // The task file's own repro: a 500px block holds more than 100px.
        {"the task's repro", SIZE500, "", "@container (min-height: 100px)", true},
        // The other side of the same comparison: 500px is not more than 900px.
        {"a bound the block size does not reach", SIZE500, "", "@container (min-height: 900px)", false},
        {"a maximum the block size is under", SIZE500, "", "@container (max-height: 600px)", true},
        {"a maximum the block size is over", SIZE500, "", "@container (max-height: 400px)", false},
        // The longhand names of the axis are the same feature.
        {"min-block-size", SIZE500, "", "@container (min-block-size: 100px)", true},
        {"max-block-size, false", SIZE500, "", "@container (max-block-size: 400px)", false},
        {"block-size, the range form", SIZE500, "", "@container (block-size > 100px)", true},
        {"height, the range form, false", SIZE500, "", "@container (height > 900px)", false},
        {"height = 400px on a 400px block", SIZE_H400, "", "@container (height = 400px)", true},
        {"400px <= height <= 600px", SIZE_H400, "", "@container (400px <= height <= 600px)", true},
        // §6.1: an `inline-size` container does not query its block axis, so
        // no container is selected — even though it is 500px tall.
        {"an inline-size container does not answer a block feature", INSIDE, "", "@container (min-height: 100px)", false},
        {"and neither beside a true inline operand", INSIDE, "",
         "@container (min-width: 400px) or (min-height: 100px)", false},
        {"not of a block feature is not true either", INSIDE, "", "@container not (min-height: 9000px)", false},
        // No declared block size is no definite size, and an indefinite axis is
        // unknown rather than zero: a `size` container that states a width only
        // must not answer `min-height` from a size nothing declared.
        {"a size container with no declared height", NO_HEIGHT, "", "@container (min-height: 1px)", false},
        // A condition with features of both axes: both are evaluated.
        {"both axes true", SIZE500, "", "@container (min-width: 400px) and (min-height: 100px)", true},
        {"both axes, the block false", SIZE500, "", "@container (min-width: 400px) and (min-height: 900px)", false},
        {"both axes, the inline false", SIZE500, "", "@container (min-width: 900px) and (min-height: 100px)", false},
        // The nearest container of the axis decides, and a name filters.
        {"a named size container", "container-type: size; width: 500px; height: 500px; container-name: card", "",
         "@container card (min-height: 100px)", true},
        {"a name no container has", SIZE500, "", "@container side (min-height: 100px)", false},
        {"the container shorthand, size", "container: card / size; width: 500px; height: 500px", "",
         "@container card (min-height: 100px)", true},
        // An inline-size container nearer than the size container that holds
        // the value: the nearer one is not a query container for this axis, so
        // the search goes past it to the one that is.
        {"past an inline-size container to a size one", SIZE500, INSIDE, "@container (min-height: 100px)", true},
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
        const std::string want_painted = c.applies ? "rgb(1, 2, 3)" : "rgb(34, 34, 34)";
        const std::string want_computed = c.applies ? "rgb(1, 2, 3)" : "rgb(0, 0, 0)";
        const std::string got_painted = painted(html);
        const std::string got_computed = computed(html);
        if (got_painted != want_painted || got_computed != want_computed) {
            std::cerr << "block-size container query: " << c.what << ": painted " << got_painted << " (want "
                      << want_painted << "), getComputedStyle " << got_computed << " (want " << want_computed << ")\n";
            ++wrong;
        }
    }
    assert(wrong == 0);
}
