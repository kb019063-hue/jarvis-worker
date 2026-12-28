// Phase 735, finding 735: `:lang()` matches, and the values of the attribute
// names HTML 4.16.2 lists fold case — in both matchers, from the same rules.
//
// The twelve `:lang(` lines and the ten attribute-value lines of
// tests/selectors/ledger.txt are the differential's grade on this; what is
// held here is the behaviour the two references were measured giving (Chrome
// 158 over the debugging protocol, nwsapi 2.2.28 under jsdom — Phase 735's
// probe, recorded in docs/findings/735-…): the language walk stops at the
// first element carrying `lang` (an empty value is no language and is not
// inherited past), `xml:lang` is an XML document's attribute and is ignored
// in an HTML document, a well-formed range matches its language up to a
// subtag boundary and nothing else, a range or a language that is not
// well-formed matches nothing, and a `:lang()` argument that is not one bare
// range — a list, a quote, a wildcard — is an invalid selector, because both
// references answer SyntaxError to all three even though Selectors 4 allows
// them. The forty-six names, the `i` flag and the `s` flag are HTML 4.16.2's
// rule, and `attribute_value_folds` is now asked by both matchers.
TEST(lang_matches_and_attribute_values_fold) {
    using namespace litebird;

    const std::string page =
        "<body>"
        "<div id=\"a\" lang=\"EN\"><p id=\"b\">one</p><p id=\"c\" lang=\"fr\">two</p>"
        "<p id=\"d\" lang=\"en-GB\">three</p><a id=\"t\" href=\"#x\">link</a></div>"
        "<div id=\"f\" lang=\"fr\"><p id=\"g\" lang=\"en\">four</p></div>"
        "<p id=\"h\" xml:lang=\"en\">five</p>"
        "<div id=\"i\" lang=\"en\"><p id=\"j\" lang=\"\">six</p></div>"
        "<p id=\"k\">seven</p>"
        "<div id=\"l\" type=\"BUTTON\">eight</div>"
        "<div id=\"m\" type=\"button\">nine</div>"
        "<div id=\"n\" data-kind=\"box\">ten</div>"
        "<div id=\"o\" title=\"one\">eleven</div>"
        "<p id=\"p\" lang=\"EN fr\">twelve</p>"
        "<p id=\"q\" lang=\"en-Latn\">thirteen</p>"
        "<p id=\"e\" lang=\"de-Latn-DE\">fourteen</p>"
        "<p id=\"z\" lang=\"en-\">fifteen</p>"
        "</body>";

    // --- The script side: what `querySelectorAll`, `matches` and `closest`
    // --- answer from `SelectorList`, the path the DOM API itself runs. -----
    {
        auto document = HtmlParser::parse(page);
        assert(document);
        auto ids_for = [&document](const std::string& selector) {
            SelectorList list;
            if (!SelectorList::parse(selector, list)) return std::string("<invalid>");
            std::string ids;
            for (const auto& el : list.select(*document, false)) {
                if (!ids.empty()) ids += ",";
                ids += el->id();
            }
            return ids.empty() ? std::string("(none)") : ids;
        };

        // 1. The language walk: the nearest `lang` on the element or an
        // ancestor, inherited the way the page means it, compared
        // ASCII case-insensitively at every subtag.
        assert(ids_for(":lang(en)") == "a,b,d,t,g,i,q");
        assert(ids_for(":lang(en-gb)") == "d");
        assert(ids_for(":lang(EN)") == "a,b,d,t,g,i,q");
        assert(ids_for(":lang(fr)") == "c,f");
        // The range is the language up to a subtag boundary: `de` reaches
        // `de-Latn-DE`, and `de-DE` does not (measured: Chrome 158 answers
        // `(none)` to `:lang(de-DE)` on `lang="de-Latn-DE"`, whatever MDN's
        // example says).
        assert(ids_for(":lang(de)") == "e");
        assert(ids_for(":lang(de-DE)") == "(none)");
        // `xml:lang` is ignored in an HTML document (h), an empty `lang` is
        // no language and stops the walk (j, under a `lang="en"` parent), a
        // language that is not well-formed matches nothing (z, `lang="en-"`),
        // and a space-separated list is not a range (p, `lang="EN fr"`).
        assert(ids_for(":lang(en)") == "a,b,d,t,g,i,q");
        // `:lang()` under a combinator, and on a type.
        assert(ids_for(":lang(en) > p") == "b,c,d,j");
        assert(ids_for("a:lang(en)") == "t");
        assert(ids_for("div:lang(fr) p") == "g");
        // Whitespace inside the argument is the argument's, not the range's.
        assert(ids_for(":lang( en )") == "a,b,d,t,g,i,q");

        // 2. The argument that is not one bare range: Selectors 4 allows a
        // comma-separated list, a quoted string and an escaped wildcard, and
        // both references reject all of it (measured: SyntaxError in Chrome
        // 158 for `:lang(en, fr)`, `:lang("en")` and `:lang(*-latn)`; nwsapi's
        // grammar is one bare range). The engine follows the references: an
        // invalid selector is an error a script is told about.
        assert(ids_for(":lang()") == "<invalid>");
        assert(ids_for(":lang(en,)") == "<invalid>");
        assert(ids_for(":lang(en, fr)") == "<invalid>");
        assert(ids_for(":lang(\"en\")") == "<invalid>");
        assert(ids_for(":lang(*-latn)") == "<invalid>");
        assert(ids_for(":lang(en us)") == "<invalid>");

        // 3. `matches` on one element, the second of the three questions the
        // differential asks.
        SelectorList lang_en;
        assert(SelectorList::parse(":lang(en)", lang_en));
        auto a = document->get_element_by_id("a");
        auto k = document->get_element_by_id("k");
        assert(a && k);
        assert(lang_en.matches(*a));
        assert(!lang_en.matches(*k));

        // 4. The attribute values HTML 4.16.2 lists fold case; the ones it
        // does not list are compared as written. `lang` and `type` fold in
        // both directions and through every operator; `data-kind` and
        // `title` fold nowhere. `z` carries `lang="en-"`, which is no
        // language: `:lang(en)` passes it by, but `|=` and `^=` are the
        // attribute operators and the standard's rule for them is a plain
        // prefix — "beginning with the value, immediately followed by a
        // hyphen" — with no well-formedness behind it (Selectors 4,
        // `[att|=val]`). Blink was measured declining `z` there and nwsapi
        // matching it, the references disagree, and the engine keeps the
        // standard's rule it already had.
        assert(ids_for("[lang=EN]") == "a,g,i");
        assert(ids_for("[lang=en]") == "a,g,i");
        assert(ids_for("[lang|=en]") == "a,d,g,i,q,z");
        assert(ids_for("[lang|=EN]") == "a,d,g,i,q,z");
        assert(ids_for("[lang^=EN]") == "a,d,g,i,p,q,z");
        assert(ids_for("[lang~=EN]") == "a,g,i,p");
        assert(ids_for("[type=BUTTON]") == "l,m");
        assert(ids_for("[data-kind=box]") == "n");
        assert(ids_for("[data-kind$=Box]") == "(none)");
        assert(ids_for("[title=ONE]") == "(none)");
        // The flags: `i` folds every attribute, `s` folds none of them —
        // including the listed ones, which is what `s` is for (HTML 4.16.2:
        // `[type=a s]` matches `a` but not `A`). Chrome 158 rejects the `s`
        // flag outright (measured); this engine has always parsed it, and now
        // it means what the standard says.
        assert(ids_for("[lang=EN i]") == "a,g,i");
        assert(ids_for("[type=button s]") == "m");
        assert(ids_for("[lang=en s]") == "g,i");
    }

    // --- The cascade side: what an author rule applies to, asked the way the
    // --- finding asks it — `resolve_style` over a page whose rule is the
    // --- selector. A fix that only answered the DOM API would be half a fix.
    {
        auto color_of = [&](const std::string& style, const std::string& id) {
            auto document = HtmlParser::parse("<style>" + style + "</style>" + page);
            auto el = document->get_element_by_id(id);
            assert(el);
            const StyleResolver resolver = DocumentStyles::build_resolver(*document, nullptr, 200.0f, 100.0f);
            return resolver.resolve_style(el).color;
        };

        // 5. `:lang()` in an author rule: the inherited language, the subtag
        // and the case-fold all reach the cascade, and none of the things
        // that are not a language (a sibling's, `xml:lang`, an empty value,
        // an ill-formed tag, a space-separated list) does.
        assert(color_of("p:lang(en) { color: rgb(1, 2, 3); }", "b") == Color(1, 2, 3, 255));
        assert(color_of("p:lang(en) { color: rgb(1, 2, 3); }", "d") == Color(1, 2, 3, 255));
        assert(color_of("p:lang(en) { color: rgb(1, 2, 3); }", "g") == Color(1, 2, 3, 255));
        assert(color_of("p:lang(en) { color: rgb(1, 2, 3); }", "q") == Color(1, 2, 3, 255));
        // The negative half asserts the rule's colour is *absent*, not that a
        // particular colour is present: `color` inherits, and the engine's UA
        // sheet gives `body` a colour of its own, so an element the rule does
        // not reach keeps whatever the UA sheet and inheritance leave it --
        // pinning that value here would tie this suite to the UA sheet rather
        // than to `:lang()`. rgb(1, 2, 3) is the rule's colour and nothing
        // else produces it, so its absence is exactly "the rule did not apply".
        assert(color_of("p:lang(en) { color: rgb(1, 2, 3); }", "c") != Color(1, 2, 3, 255));
        assert(color_of("p:lang(en) { color: rgb(1, 2, 3); }", "k") != Color(1, 2, 3, 255));
        assert(color_of("p:lang(en) { color: rgb(1, 2, 3); }", "j") != Color(1, 2, 3, 255));
        assert(color_of("p:lang(en) { color: rgb(1, 2, 3); }", "h") != Color(1, 2, 3, 255));
        assert(color_of("p:lang(en) { color: rgb(1, 2, 3); }", "z") != Color(1, 2, 3, 255));
        assert(color_of("p:lang(en) { color: rgb(1, 2, 3); }", "p") != Color(1, 2, 3, 255));
        // An invalid argument styles nothing, the way an invalid selector
        // does here.
        assert(color_of(":lang() { color: rgb(0, 0, 1); }", "a") != Color(0, 0, 1, 255));

        // 6. The listed attribute values in an author rule: folded through
        // `=`, `|=` and the flags, and nowhere else.
        assert(color_of("div[lang=en] { color: rgb(4, 5, 6); }", "a") == Color(4, 5, 6, 255));
        assert(color_of("div[lang=en] { color: rgb(4, 5, 6); }", "i") == Color(4, 5, 6, 255));
        assert(color_of("div[lang=en] { color: rgb(4, 5, 6); }", "f") != Color(4, 5, 6, 255));
        assert(color_of("p[lang|=en] { color: rgb(5, 5, 5); }", "d") == Color(5, 5, 5, 255));
        assert(color_of("div[type=BUTTON] { color: rgb(7, 8, 9); }", "l") == Color(7, 8, 9, 255));
        assert(color_of("div[type=BUTTON] { color: rgb(7, 8, 9); }", "m") == Color(7, 8, 9, 255));
        assert(color_of("div[type=button s] { color: rgb(2, 2, 2); }", "m") == Color(2, 2, 2, 255));
        assert(color_of("div[type=button s] { color: rgb(2, 2, 2); }", "l") != Color(2, 2, 2, 255));
        // The `i` flag on the cascade side asks for a name that is *not* on the
        // list to fold: `data-kind` with `i` matches `BOX` against `box`, and
        // without it does not. The script side showed this flag; the cascade
        // records it in `CssParser` and reads it in `match_attr_operator`, and
        // both halves of the one rule are asked here.
        assert(color_of("div[data-kind=BOX i] { color: rgb(6, 6, 6); }", "n") == Color(6, 6, 6, 255));
        assert(color_of("div[data-kind=BOX] { color: rgb(6, 6, 6); }", "n") != Color(6, 6, 6, 255));
        assert(color_of("div[data-kind$=Box] { color: rgb(3, 3, 3); }", "n") != Color(3, 3, 3, 255));
        assert(color_of("div[title=ONE] { color: rgb(3, 3, 3); }", "o") != Color(3, 3, 3, 255));
    }
}