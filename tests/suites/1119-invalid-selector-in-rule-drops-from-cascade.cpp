// Phase 1119, finding 1119: invalid selectors — including :not() holding a
// non-selector — are dropped from the cascade sheet just as CSSOM drops them,
// and valid :nth-[last-]child(... of ...) selectors match with Selectors 4
// specificity.
TEST(invalid_selector_in_rule_drops_from_cascade) {
    auto run_width_case = [](const std::string& html_body, const std::string& rule_css) -> std::string {
        TestPage page(TestPage::WithUrl{});
        const std::string doc =
            "<!DOCTYPE html><html><head><style>" + rule_css +
            " #d { width: 3px; }</style></head><body>" + html_body +
            "<div id=\"d\"></div></body></html>";
        page.load(doc);
        return page.js.eval(
            "var a = document.getElementById('a');"
            "var ss = document.styleSheets[0];"
            "ss.cssRules.length + '|' + getComputedStyle(a).width"
        ).to_string();
    };

    // 1. Row 161 core selectors and hh control selectors: dropped from both
    //    sheet.cssRules (1 rule: #d) and cascade styling (width != 7px).
    const std::string hh_dom = "<div id=\"a\"><p><span></span></p></div>";
    const char* dropped_not_cases[] = {
        "div:not(:bogus)",
        "div:not(:has())",
        "div:not(:has(p::before))",
        "div:not(:has(:bogus))",
        "div:not(:has(:has(span)))",
        ":not(div:has(p:has(span)))",
        "div:not()",
        "div:not( )",
        "div:not(p, :bogus)",
        "div:not(p:bogus(x))",
        "div:not(::bogus)",
        "div:not(::before)",
        "div:not(:backdrop)",
        "div:not(:has(p, :bogus))",
        "div:not(div:nth-child(1 of :bogus))",
        "div:not(div:not(:bogus))",
        "div:not(:nth-child(bad))",
        "div:not(:lang(\"en\"))",
        "div:not(:lang(en, fr))",
        "div:not(:host(.a, .b))",
        "div:not(:host(:has(i)))",
        "div:not(:host(:bogus))",
        "div:not([bad=])",
        "div:not(div#)",
        "div:not(div.)",
        "div:not(div..a)",
        "div:not(> p)",
        "div:not(:hover):not(:bogus)",
        "p:not(:bogus) span",
        "div > p:not(:bogus)",
        "body div:not(:bogus)",
    };
    for (const char* sel : dropped_not_cases) {
        const std::string res = run_width_case(hh_dom, std::string(sel) + " { width: 7px; }");
        assert(res.rfind("1|", 0) == 0);
        assert(res != "1|7px");
        StyleSheet parsed = CssParser::parse(std::string(sel) + " { width: 7px; }");
        assert(parsed.rules.empty());
    }

    // Unclosed parenthesis at EOF / before rule block is also dropped.
    {
        StyleSheet unclosed = CssParser::parse("div:not(p { width: 7px; }");
        assert(unclosed.rules.empty());
    }

    // 2. Valid :not(...) rules remain active and style the element.
    const char* kept_not_cases[] = {
        "div:not(.other)",
        "div:not(:hover)",
        "div:not(:has(i))",
        "div:not(:is(p::before))",
        "div:not(:nth-child(1 of p))",
        "div:not(*:has(i))",
        "div:not([data-missing=\"y\"])",
    };
    for (const char* sel : kept_not_cases) {
        const std::string res = run_width_case(hh_dom, std::string(sel) + " { width: 7px; }");
        assert(res == "2|7px");
    }

    // 3. Other non-selector arguments and invalid syntax in CssParser:
    //    :has(), :nth-[last-]child(... of ...), :nth-of-type(... of ...),
    //    :lang(), :host(), bare functional names, unknown pseudos, empty #/.,
    //    malformed attributes, and dangling/leading/double combinators.
    const char* other_invalid[] = {
        "div:has()",
        "div:has(:bogus)",
        "div:has(p, :bogus)",
        "div:has(p::before)",
        "div:has(:has(span))",
        "div:nth-child()",
        "div:nth-child(1 of :bogus)",
        "div:nth-last-child(1 of :bogus)",
        "div:nth-child(bad of p)",
        "div:nth-child(1 of)",
        "div:nth-of-type(1 of p)",
        "div:lang()",
        "div:lang(\"en\")",
        "div:lang(en, fr)",
        "div:host()",
        "div:host(.a, .b)",
        "div:host(:has(i))",
        "div:not",
        "div:has",
        "div:is",
        "div:where",
        "div:bogus",
        "div:bogus(x)",
        "div::bogus",
        "div::before(x)",
        "div::not(p)",
        "div:hover(x)",
        "div#",
        "div.",
        "div..a",
        "div[bad=]",
        "div[=a]",
        "div[]",
        "div[unclosed",
        "> div",
        "div >",
        "div > + p",
    };
    for (const char* sel : other_invalid) {
        StyleSheet parsed = CssParser::parse(std::string(sel) + " { width: 7px; }");
        assert(parsed.rules.empty());
        const std::string res = run_width_case(hh_dom, std::string(sel) + " { width: 7px; }");
        assert(res.rfind("1|", 0) == 0);
        assert(res != "1|7px");
    }

    // 4. Valid :nth-child(... of ...) and :nth-last-child(... of ...) work in
    //    the cascade and compute Selectors 4 specificity (1 class + S).
    {
        TestPage page(TestPage::WithUrl{});
        page.load(
            "<!DOCTYPE html><html><head><style>"
            "p.item { width: 12px; }"
            "p:nth-child(1 of p.item) { width: 7px; }"
            "p.item:nth-last-child(1 of .item) { height: 9px; }"
            "</style></head><body>"
            "<span class=\"other\"></span>"
            "<p id=\"p1\" class=\"item\"></p>"
            "<p id=\"p2\" class=\"item\"></p>"
            "</body></html>");
        assert(page.js.eval("getComputedStyle(document.getElementById('p1')).width").to_string() == "7px");
        assert(page.js.eval("getComputedStyle(document.getElementById('p2')).width").to_string() == "12px");
        assert(page.js.eval("getComputedStyle(document.getElementById('p2')).height").to_string() == "9px");
    }

    // 5. :focus-visible does not match unfocused elements, and :dir(ltr)/:dir(rtl)
    //    follows the nearest ltr/rtl ancestor (defaulting to ltr) while
    //    rejecting non-directionality arguments such as :dir(sideways) / :dir().
    {
        const std::string fv = run_width_case(hh_dom, "div:focus-visible { width: 7px; }");
        assert(fv.rfind("2|", 0) == 0 && fv != "2|7px");
        const std::string dir_ltr = run_width_case(hh_dom, "div:dir(ltr) { width: 7px; }");
        assert(dir_ltr == "2|7px");
        const std::string dir_rtl = run_width_case(hh_dom, "div:dir(rtl) { width: 7px; }");
        assert(dir_rtl.rfind("2|", 0) == 0 && dir_rtl != "2|7px");
        const std::string dir_sideways = run_width_case(hh_dom, "div:dir(sideways) { width: 7px; }");
        assert(dir_sideways.rfind("2|", 0) == 0 && dir_sideways != "2|7px");
        const std::string dir_empty = run_width_case(hh_dom, "div:dir() { width: 7px; }");
        assert(dir_empty.rfind("2|", 0) == 0 && dir_empty != "2|7px");

        TestPage dir_page(TestPage::WithUrl{});
        dir_page.load(
            "<!DOCTYPE html><html><head><style>"
            "p:dir(rtl) { width: 7px; }"
            "p:dir(ltr) { height: 9px; }"
            "</style></head><body>"
            "<div dir=\"rtl\"><p id=\"r1\" dir=\"invalid\"></p><p id=\"l1\" dir=\"LTR\"></p></div>"
            "<div id=\"host\" dir=\"rtl\"></div>"
            "</body></html>");
        assert(dir_page.js.eval("getComputedStyle(document.getElementById('r1')).width").to_string() == "7px");
        assert(dir_page.js.eval("getComputedStyle(document.getElementById('r1')).height").to_string() != "9px");
        assert(dir_page.js.eval("getComputedStyle(document.getElementById('l1')).height").to_string() == "9px");
        assert(dir_page.js.eval("getComputedStyle(document.getElementById('l1')).width").to_string() != "7px");
        assert(dir_page.js.eval(
            "var h = document.getElementById('host');"
            "var sr = h.attachShadow({ mode: 'open' });"
            "sr.innerHTML = '<style>span:dir(rtl) { display: block; width: 11px; }</style><span id=\"s\"></span>';"
            "getComputedStyle(sr.getElementById('s')).width"
        ).to_string() == "11px");
    }

    // 6. Shadow DOM stylesheets also drop invalid :not() rules.
    {
        TestPage page(TestPage::WithUrl{});
        page.load("<!DOCTYPE html><html><body><div id=\"host\"></div></body></html>");
        const std::string res = page.js.eval(
            "var h = document.getElementById('host');"
            "var sr = h.attachShadow({ mode: 'open' });"
            "sr.innerHTML = '<style>div:not(:bogus) { width: 7px; }</style><div id=\"inner\"></div>';"
            "var inner = sr.getElementById('inner');"
            "sr.querySelector('style').sheet.cssRules.length + '|' + getComputedStyle(inner).width"
        ).to_string();
        assert(res.rfind("0|", 0) == 0 && res != "0|7px");
    }

    // 7. Regression guards: valid attribute empty string, stray ';' recovery,
    //    776 ::backdrop sibling selector retention, and :is(:bogus) matching none.
    {
        StyleSheet valid_empty_attr = CssParser::parse("div[data-x=\"\"] { width: 7px; }");
        assert(valid_empty_attr.rules.size() == 1);

        StyleSheet stray_semi = CssParser::parse("p { color: red }; div { width: 7px; }");
        assert(stray_semi.rules.size() == 2);

        StyleSheet backdrop_comma = CssParser::parse("::backdrop span, dialog::backdrop { opacity: 0.5 }");
        assert(backdrop_comma.rules.size() == 1 && backdrop_comma.rules[0].selectors.size() == 1);

        StyleSheet is_pseudo_elem = CssParser::parse("div:is(p::before) { width: 7px; }");
        assert(is_pseudo_elem.rules.size() == 1);
        const std::string is_pseudo_width = run_width_case(hh_dom, "div:is(p::before) { width: 7px; }");
        assert(is_pseudo_width.rfind("2|", 0) == 0 && is_pseudo_width != "2|7px");

        const std::string is_bogus = run_width_case(hh_dom, "div:is(:bogus) { width: 7px; }");
        assert(is_bogus != "1|7px" && is_bogus != "2|7px");
    }
}
