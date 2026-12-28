// Phase 1144, finding 1144: `:is()` and `:where()` parse forgiving selector
// lists, drop invalid items and pseudo-elements while retaining valid siblings
// (falling back to valid empty lists that match nothing), propagate `:has()`
// nesting through `:nth-[last-]child(... of ...)`, canonicalize `selectorText`
// of surviving branches, and keep matching/specificity parity between script
// APIs and the cascade.
TEST(is_and_where_forgive) {
    auto eval_page = [](const std::string& html_body, const std::string& css, const std::string& expr) -> std::string {
        TestPage page(TestPage::WithUrl{});
        const std::string doc =
            "<!DOCTYPE html><html><head><style>" + css +
            "</style></head><body>" + html_body + "</body></html>";
        page.load(doc);
        return page.js.eval(expr).to_string();
    };

    const std::string dom = "<div id=\"a\" class=\"k\" lang=\"en\"><p><span></span></p></div><div id=\"zz\"></div>";

    // 1. Row 162 core selectors: invalid arguments inside `:is()` / `:where()`
    //    drop individually instead of rejecting the outer selector, and nested
    //    `:has()` / pseudo-elements are dropped inside `:is()` / `:where()`.
    struct RowCase {
        const char* selector;
        const char* expected_sel_text;
        bool matches_a;
        const char* expected_width;
    };
    const RowCase row_cases[] = {
        {":is(:bogus, div)", ":is(div)", true, "7px"},
        {":where(:bogus, div)", ":where(div)", true, "7px"},
        {":is(div:has(), div)", ":is(div)", true, "7px"},
        {":where(div:has(p::before), div)", ":where(div)", true, "7px"},
        {":is(div:bogus(x), div)", ":is(div)", true, "7px"},
        {":where(div::bogus, div)", ":where(div)", true, "7px"},
        {":is(:bogus)", ":is()", false, "not"},
        {":where(:bogus)", ":where()", false, "not"},
        {":is(div:has(p:has()))", ":is()", false, "not"},
        {":is(div:has(p::before))", ":is()", false, "not"},
        {"div:has(:is(:bogus, p))", "div:has(:is(p))", true, "7px"},
        {"div:has(:where(:bogus), p)", "div:has(:where(), p)", true, "7px"},
        {"div:has(:is(p, :has(span)))", "div:has(:is(p))", true, "7px"},
        {"div:has(:where(p, :has(span)))", "div:has(:where(p))", true, "7px"},
        {"div:has(:is(:is(:has(span)), p))", "div:has(:is(:is(), p))", true, "7px"},
        {"div:has(:is(p, :not(:has(span))))", "div:has(:is(p))", true, "7px"},
        {"div:has(:is(:has(span)))", "div:has(:is())", false, "not"},
        {"div:has(:where(:has(span)))", "div:has(:where())", false, "not"},
        {"div:has(:is(p:has(span)))", "div:has(:is())", false, "not"},
        {"div:not(:is(:bogus))", "div:not(:is())", true, "7px"},
        {"div:not(:where(:bogus))", "div:not(:where())", true, "7px"},
        {"div:not(:is())", "div:not(:is())", true, "7px"},
        {"div:not(:where())", "div:not(:where())", true, "7px"},
        {"div:not(:is(div::before))", "div:not(:is())", true, "7px"},
        {"div:is(.k, )", "div:is(.k)", true, "7px"},
        {"div:is(, .k)", "div:is(.k)", true, "7px"},
        {"div:where(.k,,div)", "div:where(.k, div)", true, "7px"},
        {"div:is(p >, .k)", "div:is(.k)", true, "7px"},
        {"div:is(> p, .k)", "div:is(.k)", true, "7px"},
    };
    for (const RowCase& c : row_cases) {
        const std::string css = std::string(c.selector) + " { width: 7px; } #zz { width: 1px; }";
        const std::string script =
            "var a = document.getElementById('a');"
            "var q = document.querySelector(" + std::string("'") + c.selector + "');"
            "var m = a.matches(" + std::string("'") + c.selector + "');"
            "var cl = a.closest(" + std::string("'") + c.selector + "');"
            "var ss = document.styleSheets[0];"
            "var r = ss.cssRules;"
            "var w = getComputedStyle(a).width;"
            "(q ? q.id : 'null') + '|' + (m ? '1' : '0') + '|' + (cl ? cl.id : 'null') + '|' + r.length + '|' + r[0].selectorText + '|' + (w === '7px' ? '7px' : 'not')";
        const std::string expected =
            std::string(c.matches_a ? "a|1|a|2|" : "null|0|null|2|") +
            c.expected_sel_text + "|" + c.expected_width;
        assert(eval_page(dom, css, script) == expected);

        StyleSheet parsed = CssParser::parse(css);
        assert(parsed.rules.size() == 2);
        SelectorList list;
        assert(SelectorList::parse(c.selector, list));
    }

    // 2. Pseudo-elements are invalid inside ALL functional pseudo-classes
    //    (Selectors 4 §3.2): forgiven/dropped inside `:is()`/`:where()`, and
    //    rejected outright by `:not()`, `:has()`, `:host()`, `:host-context()`.
    {
        const char* dropped_pe_args[] = {
            "div:is(div::before)",
            "div:is(div:before)",
            "div:is(div::after)",
            "div:is(div:after)",
            "div:is(p::first-line)",
            "div:is(p:first-line)",
            "div:is(div::first-letter)",
            "div:is(div:first-letter)",
            "div:is(div::selection)",
            "div:is(div::part(x))",
            "div:is(div::slotted(p))",
            "div:is(::backdrop)",
            "div:where(::backdrop)",
        };
        for (const char* sel : dropped_pe_args) {
            SelectorList list;
            assert(SelectorList::parse(sel, list));
            const std::string res = eval_page(
                dom, std::string(sel) + " { width: 7px; }",
                "var ss = document.styleSheets[0];"
                "var a = document.getElementById('a');"
                "document.querySelectorAll('" + std::string(sel) + "').length + '|' + "
                "ss.cssRules.length + '|' + ss.cssRules[0].selectorText + '|' + getComputedStyle(a).width");
            const std::string expected_empty =
                std::string(sel).find(":where(") != std::string::npos ? "div:where()" : "div:is()";
            assert(res.rfind("0|1|" + expected_empty + "|", 0) == 0);
            assert(res.find("|7px") == std::string::npos);
        }

        const char* kept_sibling_pe[] = {
            "div:is(div::before, .k)",
            "div:is(p::first-line, .k)",
            "div:is(div::part(x), .k)",
            "div:is(div::slotted(p), .k)",
        };
        for (const char* sel : kept_sibling_pe) {
            const std::string res = eval_page(
                dom, std::string(sel) + " { width: 7px; }",
                "var ss = document.styleSheets[0];"
                "document.querySelector('" + std::string(sel) + "').id + '|' + ss.cssRules[0].selectorText");
            assert(res == "a|div:is(.k)");
        }

        const char* non_forgiving_pe[] = {
            "div:not(p::first-line)",
            "div:not(::selection)",
            "div:not(::part(x))",
            "div:has(p::first-line)",
            "div:has(::selection)",
            ":host(div::before)",
            ":host-context(div::after)",
            "div:matches(.k, :bogus)",
            "div:matches(:bogus)",
        };
        for (const char* sel : non_forgiving_pe) {
            SelectorList list;
            assert(!SelectorList::parse(sel, list));
            StyleSheet parsed = CssParser::parse(std::string(sel) + " { width: 7px; }");
            assert(parsed.rules.empty());
        }
    }

    // 3. Nested `:has()` propagation through `:nth-[last-]child(... of ...)`
    //    and valid `:is()` inside `:nth-child(... of ...)`.
    {
        SelectorList bad;
        assert(!SelectorList::parse("div:has(:nth-child(1 of :has(span)))", bad));
        assert(!SelectorList::parse("div:has(:nth-last-child(1 of p:has(span)))", bad));
        StyleSheet bad_sheet = CssParser::parse("div:has(:nth-child(1 of :has(span))) { width: 7px; }");
        assert(bad_sheet.rules.empty());

        const std::string res = eval_page(
            "<div id=\"wrap\"><span class=\"k\"></span><b></b></div>",
            "span:nth-child(1 of :is(.k, :bogus)) { width: 9px; }",
            "var s = document.querySelector('span:nth-child(1 of :is(.k, :bogus))');"
            "var r = document.styleSheets[0].cssRules[0];"
            "(s ? s.className : 'null') + '|' + r.selectorText + '|' + getComputedStyle(s).width");
        assert(res == "k|span:nth-child(1 of :is(.k))|9px");
    }

    // 4. Parenthesis/bracket/brace stack, strings, escapes, and comments.
    {
        // Valid escaped closing paren & quoted closing paren inside `:is()`
        {
            SelectorList list;
            assert(SelectorList::parse("div:is(div\\), .k)", list));
            StyleSheet s = CssParser::parse("div:is(div\\), .k) { width: 7px; }");
            assert(s.rules.size() == 1);
            assert(eval_page(dom, "div:is(div\\), .k) { width: 7px; }",
                             "document.querySelector('div:is(div\\\\), .k)').id + '|' + "
                             "document.styleSheets[0].cssRules[0].selectorText") == "a|div:is(div\\), .k)");
        }
        {
            const std::string sel = "div:is(div[a=\")\"], .k)";
            SelectorList list;
            assert(SelectorList::parse(sel, list));
            StyleSheet s = CssParser::parse(sel + " { width: 7px; }");
            assert(s.rules.size() == 1);
            const std::string res = eval_page(
                dom, sel + " { width: 7px; }",
                "document.querySelector('div:is(div[a=\")\"], .k)').id + '|' + "
                "document.styleSheets[0].cssRules[0].selectorText");
            assert(res == "a|div:is(div[a=\")\"], .k)");
        }

        // Unbalanced brackets/parens or unclosed quotes remain invalid selectors
        const char* malformed[] = {
            "div:is([x))",
            "div:is([x), .k)",
            "div:is(\"bad)",
            "div:is([x)",
            "div:is(div\\)",
        };
        for (const char* sel : malformed) {
            SelectorList list;
            assert(!SelectorList::parse(sel, list));
            StyleSheet s = CssParser::parse(std::string(sel) + " { width: 7px; }");
            assert(s.rules.empty());
        }

        // Unbalanced/extra tokens isolated inside a forgiving item drop only that item
        const char* drop_bad_item[] = {
            "div:is([x=1], .k)",
            "div:is(div(x), .k)",
            "div:is((x), .k)",
            "div:is(], .k)",
            "div:is(:bogus(a, b), .k)",
        };
        for (const char* sel : drop_bad_item) {
            SelectorList list;
            assert(SelectorList::parse(sel, list));
            StyleSheet s = CssParser::parse(std::string(sel) + " { width: 7px; }");
            assert(s.rules.size() == 1);
            const std::string res = eval_page(
                dom, std::string(sel) + " { width: 7px; }",
                "document.querySelector('" + std::string(sel) + "').id + '|' + "
                "document.styleSheets[0].cssRules[0].selectorText + '|' + "
                "getComputedStyle(document.getElementById('a')).width");
            assert(res == "a|div:is(.k)|7px");
        }

        // Comments: `div/**/.k` collapses without whitespace (`div.k`), while
        // `div/**/p` stays separated across a token boundary (invalid compound).
        SelectorList comment_compound;
        assert(SelectorList::parse("div:is(div/**/.k)", comment_compound));
        assert(!comment_compound.empty());
        assert(serialize_selector_attribute_values("div:is(div/**/.k)") == "div:is(div.k)");
        SelectorList comment_split;
        assert(SelectorList::parse("div:is(div/**/p)", comment_split));
        assert(!comment_split.empty());
        assert(serialize_selector_attribute_values("div:is(div/**/p)") == "div:is()");
        StyleSheet split_sheet = CssParser::parse("div:is(div/**/p) { width: 7px; }");
        assert(split_sheet.rules.size() == 1);
        assert(eval_page(dom, "", "document.querySelectorAll('div:is(div/**/p)').length + '|' + document.querySelectorAll('div:is(div/**/.k)').length") == "0|1");
    }

    // 5. `selectorText` canonicalization, setter, and `@namespace` preservation.
    {
        struct SerCase {
            const char* input;
            const char* expected;
        };
        const SerCase ser_cases[] = {
            {"div:IS(:bogus, .k)", "div:is(.k)"},
            {"div:WHERE(:bogus, .k)", "div:where(.k)"},
            {"div:is(  span  +  p  ,  :bogus  )", "div:is(span + p)"},
            {"div:is(a>b, c + d)", "div:is(a > b, c + d)"},
            {"div:is(#a, .k[lang=en])", "div:is(#a, .k[lang=\"en\"])"},
            {"div:is(:has(>p), .k)", "div:is(:has(> p), .k)"},
            {"div:is(:nth-child(2n+1), .k)", "div:is(:nth-child(2n+1), .k)"},
        };
        for (const SerCase& sc : ser_cases) {
            const std::string res = eval_page(
                dom, std::string(sc.input) + " { width: 7px; }",
                "document.styleSheets[0].cssRules[0].selectorText");
            assert(res == sc.expected);
        }

        // `selectorText` setter updates `:is()` with forgiving canonicalization
        assert(eval_page(
            dom, "div { width: 7px; }",
            "var r = document.styleSheets[0].cssRules[0];"
            "r.selectorText = 'div:is(:bogus, .k)';"
            "r.selectorText") == "div:is(.k)");

        // `@namespace` prefixes survive forgiving serialization inside `:is()`
        assert(eval_page(
            dom, "@namespace svg \"http://www.w3.org/2000/svg\"; div:is(svg|g, :bogus) { width: 7px; }",
            "document.styleSheets[0].cssRules[1].selectorText") == "div:is(svg|g)");
    }

    // 6. Specificity of forgiving `:is()` / `:where()` and empty `:not(:is())`.
    {
        // `div:is(:bogus, #a)` has specificity (1,0,1), beating `div.k` (0,1,1)
        assert(eval_page(dom, "div:is(:bogus, #a) { width: 11px; } div.k { width: 22px; }",
                         "getComputedStyle(document.getElementById('a')).width") == "11px");
        // `div:where(:bogus, #a)` has specificity (0,0,1), tying `div` and losing to `.k`
        assert(eval_page(dom, "div:where(:bogus, #a) { width: 11px; } div { width: 22px; }",
                         "getComputedStyle(document.getElementById('a')).width") == "22px");
        // `div:not(:is(:bogus))` has specificity (0,0,1): beats `*` (0,0,0), loses to `.k` (0,1,0)
        assert(eval_page(dom, "div:not(:is(:bogus)) { width: 11px; } * { width: 22px; }",
                         "getComputedStyle(document.getElementById('a')).width") == "11px");
        assert(eval_page(dom, "div:not(:is(:bogus)) { width: 11px; } .k { width: 22px; }",
                         "getComputedStyle(document.getElementById('a')).width") == "22px");

        // `insertRule` accepts forgiving lists and drops unclosed/invalid ones
        assert(eval_page(
            dom, "",
            "var s = document.createElement('style'); document.head.appendChild(s);"
            "s.sheet.insertRule('div:is(:bogus, .k) { width: 13px; }', 0);"
            "var thrown = false; try { s.sheet.insertRule('div:is([x), .k) { width: 1px; }', 1); } catch (e) { thrown = e.name === 'SyntaxError'; }"
            "s.sheet.cssRules.length + '|' + s.sheet.cssRules[0].selectorText + '|' + thrown") == "1|div:is(.k)|true");
    }

    // 7. Shadow DOM `:host(:is(...))` and depth-guard resilience.
    {
        TestPage page(TestPage::WithUrl{});
        page.load("<!DOCTYPE html><html><body><div id=\"host\" class=\"k\"></div></body></html>");
        const std::string res = page.js.eval(
            "var h = document.getElementById('host');"
            "var sr = h.attachShadow({ mode: 'open' });"
            "sr.innerHTML = '<style>:host(:is(.k, :bogus)) { width: 19px; } :host(:is(::before)) { height: 29px; }</style><span>x</span>';"
            "var st = sr.querySelector('style');"
            "st.sheet.cssRules.length + '|' + st.sheet.cssRules[0].selectorText + '|' + st.sheet.cssRules[1].selectorText + '|' + getComputedStyle(h).width"
        ).to_string();
        assert(res == "2|:host(:is(.k))|:host(:is())|19px");

        // Deeply nested `:is()` returns cleanly without overflowing stack
        std::string deep = ":bogus";
        for (int i = 0; i < 128; ++i) deep = ":is(" + deep + ")";
        SelectorList deep_list;
        (void)SelectorList::parse(deep, deep_list);
    }
}
