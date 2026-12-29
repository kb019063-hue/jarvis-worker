// Phase 876, finding 876: an `@container` prelude is read whole. A `not`, a
// `<container-name>`, `and`, `or` and parentheses are all read, and what this
// engine cannot evaluate is unknown, which never applies. The prelude used to
// be cut from its first `(` to its last `)`: a `not` and a name in front of it
// were dropped, and so was every part the media query parser did not know, so
// a rule applied where the page said it must not.
//
// Both readers answer the same here: the cascade that layout and paint use,
// and the one behind `getComputedStyle`. `applies` is what CSS Conditional 5
// §5.4 says of the page (CSS Containment 3 §4.4 until the rule moved there);
// `rgb(0, 0, 0)` — the initial colour, the browser's own answer — is what a
// rule that does not apply leaves on the text, painted and read alike
// (Phase 1481 removed the UA sheet's invented `#222222` body floor).
TEST(a_not_or_a_name_in_a_container_query_is_read) {
    using namespace litebird;

    struct Case {
        const char* what;
        const char* outer; // the style attribute of #c, the outer container
        const char* inner; // the style attribute of #d, between #c and #a; empty for none
        const char* sheet;
        bool applies;
    };
    const char* WIDE = "container-type: inline-size; width: 500px";
    const char* NARROW = "container-type: inline-size; width: 300px";
    const char* WIDE_SIDE = "container-type: inline-size; width: 500px; container-name: side";
    const char* RULE = " { #a { color: rgb(1,2,3); } }";
    const Case cases[] = {
        // The five rows of the task's table.
        {"not (min-width: 400px) in a 500px container", WIDE, "", "@container not (min-width: 400px)", false},
        {"the same in a 300px container", NARROW, "", "@container not (min-width: 400px)", true},
        {"a name no container has", WIDE, "", "@container side (min-width: 400px)", false},
        {"the name the container has", WIDE_SIDE, "", "@container side (min-width: 400px)", true},
        {"(min-width: 400px) or (min-width: 9000px)", WIDE, "", "@container (min-width: 400px) or (min-width: 9000px)", true},
        // and, or, parentheses.
        {"and, both true", WIDE, "", "@container (min-width: 400px) and (max-width: 600px)", true},
        {"and, the second false", "container-type: inline-size; width: 700px", "", "@container (min-width: 400px) and (max-width: 600px)", false},
        {"and, the first false", NARROW, "", "@container (min-width: 400px) and (max-width: 600px)", false},
        {"or, the first true", WIDE, "", "@container (min-width: 9000px) or (min-width: 400px)", true},
        {"or, both false", NARROW, "", "@container (min-width: 9000px) or (min-width: 400px)", false},
        {"a parenthesised and, or a second operand", "container-type: inline-size; width: 700px", "",
         "@container ((min-width: 400px) and (max-width: 600px)) or (min-width: 650px)", true},
        {"not of a parenthesised and, both true", WIDE, "", "@container not ((min-width: 400px) and (max-width: 600px))", false},
        {"not of a parenthesised and, the second false", "container-type: inline-size; width: 700px", "",
         "@container not ((min-width: 400px) and (max-width: 600px))", true},
        {"a list of conditions, the second true", WIDE, "", "@container (min-width: 9000px), (min-width: 400px)", true},
        {"a list of conditions, none true", NARROW, "", "@container (min-width: 9000px), (min-width: 400px)", false},
        // What cannot be evaluated makes the whole condition unknown, and
        // unknown never applies -- not under `not`, not beside an operand
        // that is true (CSS Conditional 5 §5.4: no query container is
        // selected for such a condition; WPT container-selection-unknown-
        // features.html). A list is different: each condition is its own.
        {"an unknown feature beside a true one", WIDE, "", "@container (min-width: 400px) and (foo: bar)", false},
        {"a true operand beside an unknown feature", WIDE, "", "@container (min-width: 400px) or (foo: bar)", false},
        {"not of a true operand beside an unknown feature", WIDE, "", "@container not ((min-width: 400px) or (foo: bar))", false},
        {"a true operand beside style()", WIDE, "", "@container (min-width: 400px) or style(--x: y)", false},
        {"not of an unknown feature", NARROW, "", "@container not (foo: bar)", false},
        {"a list whose first condition is unknown", WIDE, "", "@container (foo: bar), (min-width: 400px)", true},
        {"style()", WIDE, "", "@container style(--x: y)", false},
        {"not style()", WIDE, "", "@container not style(--x: y)", false},
        {"a value that is not a length", WIDE, "", "@container (min-width: 50%)", false},
        {"a true operand beside a value that is not a length", WIDE, "", "@container (min-width: 400px) or (min-width: 50%)", false},
        {"a negative length", WIDE, "", "@container (min-width: -5px)", false},
        // A feature of the block size. An `inline-size` container is not a
        // valid query container for it, so none is selected. On a `size`
        // container the standard evaluates it against the block size; this
        // engine does not yet, and answers the same "unknown".
        {"a feature of the block size, an inline-size container", WIDE, "", "@container (min-height: 100px)", false},
        {"a true operand beside a feature of the block size", WIDE, "", "@container (min-width: 400px) or (min-height: 100px)", false},
        // What does not parse makes the at-rule invalid, and it is dropped.
        {"and and or at one level", WIDE, "", "@container (min-width: 1px) and (min-width: 1px) or (min-width: 1px)", false},
        {"and after not", NARROW, "", "@container not (min-width: 400px) and (max-width: 600px)", false},
        {"not( as a function", NARROW, "", "@container not(min-width: 400px)", false},
        // The name filters the containers; it is case-sensitive, and a
        // container may have several.
        {"a name that differs in case", WIDE_SIDE, "", "@container Side (min-width: 400px)", false},
        {"the second of two names", "container-type: inline-size; width: 500px; container-name: side main", "",
         "@container main (min-width: 400px)", true},
        {"container-name: none", "container-type: inline-size; width: 500px; container-name: none", "",
         "@container side (min-width: 400px)", false},
        {"the name declared in the sheet", "", "",
         "#c { container-type: inline-size; width: 500px; container-name: side; } @container side (min-width: 400px)", true},
        // The `container` shorthand carries the name too; both readers read it.
        {"the name in the container shorthand", "container: side / inline-size; width: 500px", "", "@container side (min-width: 400px)", true},
        {"the container shorthand without a name", "container: inline-size; width: 500px", "", "@container side (min-width: 400px)", false},
        {"the container shorthand, an unnamed query", "container: side / inline-size; width: 500px", "", "@container (min-width: 400px)", true},
        {"the container shorthand, two names", "container: side main / inline-size; width: 500px", "", "@container main (min-width: 400px)", true},
        {"a name and not", WIDE_SIDE, "", "@container side not (min-width: 400px)", false},
        {"a name and not, in a 300px container", "container-type: inline-size; width: 300px; container-name: side", "",
         "@container side not (min-width: 400px)", true},
        {"a name and or", WIDE_SIDE, "", "@container side (min-width: 9000px) or (min-width: 400px)", true},
        {"a named container that is not the nearest", WIDE_SIDE, "container-type: inline-size; width: 200px",
         "@container side (min-width: 400px)", true},
        {"an unnamed query takes the nearest container", WIDE, "container-type: inline-size; width: 200px",
         "@container (min-width: 400px)", false},
        // A name with no condition is true of any ancestor that has the
        // name, whatever its `container-type` (WPT query-container-name.html).
        // Neither a name nor a condition is not valid CSS, and the at-rule is
        // dropped.
        {"a bare name", WIDE_SIDE, "", "@container side", true},
        {"a bare name, a container with no type", "container-name: side", "", "@container side", true},
        {"a bare name, a named ancestor behind the nearest container", "container-name: side", "container-type: inline-size; width: 200px",
         "@container side", true},
        {"a bare name no container has", WIDE, "", "@container side", false},
        {"a bare @container", WIDE, "", "@container", false},
        // Keywords are case-insensitive; the range syntax is read as it is in
        // a media query; comments are skipped.
        {"NOT in capitals", WIDE, "", "@container NOT (min-width: 400px)", false},
        {"AND in capitals", WIDE, "", "@container (min-width: 400px) AND (max-width: 600px)", true},
        {"width > 450px", WIDE, "", "@container (width > 450px)", true},
        {"400px <= width <= 600px", WIDE, "", "@container (400px <= width <= 600px)", true},
        {"width = 500px", WIDE, "", "@container (width = 500px)", true},
        {"width < 500px", WIDE, "", "@container (width < 500px)", false},
        {"comments in the prelude", WIDE, "", "@container /* a */ not /* b */ (min-width: 400px)", false},
        // Nested at-rules: each must apply, each against its own container.
        {"nested, both apply", WIDE_SIDE, "", "@container side (min-width: 400px) { @container (max-width: 600px)", true},
        {"nested, the inner does not", WIDE_SIDE, "", "@container side (min-width: 400px) { @container (max-width: 400px)", false},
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
        const std::string want_painted = c.applies ? "rgb(1, 2, 3)" : "rgb(0, 0, 0)";
        const std::string want_computed = c.applies ? "rgb(1, 2, 3)" : "rgb(0, 0, 0)";
        const std::string got_painted = painted(html);
        const std::string got_computed = computed(html);
        if (got_painted != want_painted || got_computed != want_computed) {
            std::cerr << "container query: " << c.what << ": painted " << got_painted << " (want " << want_painted
                      << "), getComputedStyle " << got_computed << " (want " << want_computed << ")\n";
            ++wrong;
        }
    }
    assert(wrong == 0);
}
