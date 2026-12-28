// Phase 922, finding 922: `CSS.supports` was a stub. The two-argument form
// answered `true` for every property and every value a page passed
// (`args.size() >= 2 && !value.empty()`), and the one-argument form answered
// `false` for every condition -- so a page that asked whether a rule would
// apply and then wrote it took the wrong branch either way.
//
// What is pinned here is the change's own invariant, on `main`'s parser: a
// declaration's answer is the style layer's answer (the same grammars that
// decide whether a rule keeps the declaration), a condition's answer is the
// at-rule's, and a `@supports` block applies in the cascade exactly when
// `CSS.supports` says it would. The mends that are still being carried over
// from this head's earlier parser -- the value grammars of `font-weight`,
// `content` and the rest -- are pinned by the suites that already own those
// grammars, not here; what this suite holds is the wiring, and the reading of
// a declaration's text that the two-argument form does before it asks.
//
// The at-rule is read through `DocumentStyles::build_resolver`, the cascade
// layout and paint use: a sheet's `@supports` blocks are flattening into their
// children for `getComputedStyle` yet (the group-rule object model of the
// table's row 14, open), so that surface is not the oracle for this.
TEST(css_supports_reads_the_engines_own_answers) {
    using namespace litebird;

    struct Pair {
        const char* property;
        const char* value;
    };
    const Pair pairs[] = {
        {"display", "grid"},
        {"display", "nonsense"},
        {"bogus-prop", "1"},
        {"background-clip", "text"},
        {"-webkit-background-clip", "text"},
        {"text-indent", "1em"},
        {"--x", "1"},
        {"flex-wrap", "wrap"},
        {"flex-wrap", "sideways"},
        {"color", "red"},
        {"color", "nonsense"},
        {"width", "1px"},
        {"width", "var(--x)"},
        {"margin", "var(--x, 1px)"},
        {"content", "\"a\""},
    };

    std::string css;
    for (std::size_t i = 0; i < std::size(pairs); ++i) {
        css += "@supports (" + std::string(pairs[i].property) + ": " + pairs[i].value + ") {";
        css += " #p" + std::to_string(i) + " { color: rgb(1, 2, 3) } }";
    }
    css +=
        "@supports (display: grid) { #g { color: rgb(1, 2, 3) } }"
        "@supports (display: nonsense) { #n { color: rgb(1, 2, 3) } }"
        "@supports not garbage { #x { color: rgb(1, 2, 3) } }"
        "@supports (not garbage) { #x2 { color: rgb(1, 2, 3) } }"
        "@supports not (display: nonsense) { #y { color: rgb(1, 2, 3) } }"
        "@supports (display: grid) and (color: red) { #a { color: rgb(1, 2, 3) } }"
        "@supports (display: grid) or (bogus-prop: 1) { #o { color: rgb(1, 2, 3) } }"
        "@supports selector(div > p) { #s { color: rgb(1, 2, 3) } }"
        "@supports not foo(bar) { #t { color: rgb(1, 2, 3) } }";

    std::string html = "<!doctype html><html><head><style>" + css + "</style></head><body>";
    for (std::size_t i = 0; i < std::size(pairs); ++i) html += "<div id=p" + std::to_string(i) + "></div>";
    html +=
        "<div id=g></div><div id=n></div><div id=x></div><div id=x2></div><div id=y></div>"
        "<div id=a></div><div id=o></div><div id=s></div><div id=t></div></body></html>";

    auto document = HtmlParser::parse(html);
    StyleResolver resolver = DocumentStyles::build_resolver(*document, nullptr, 800.0f, 600.0f);
    auto applies = [&](const std::string& id) {
        const auto element = document->get_element_by_id(id);
        assert(element);
        const ComputedStyle style = resolver.resolve_style(element);
        return style.color.r == 1 && style.color.g == 2 && style.color.b == 3;
    };

    TestPage page;
    page.load("<!doctype html><html><body><p>x</p></body></html>");
    JsInterpreter& js = page.js;
    const auto escaped = [](const std::string& text, char quote) {
        std::string out;
        for (const char c : text) {
            if (c == '\\' || c == quote) out += '\\';
            out += c;
        }
        return out;
    };
    auto supports = [&](const std::string& property, const std::string& value) {
        return js.eval("CSS.supports('" + escaped(property, '\'') + "', '" + escaped(value, '\'') + "')")
                   .to_string() == "true";
    };
    auto supports_condition = [&](const std::string& condition) {
        return js.eval("CSS.supports(\"" + escaped(condition, '"') + "\")").to_string() == "true";
    };
    // 1. A declaration's answer is the engine's: the two surfaces agree, and a
    //    property the engine does not have is not supported at all.
    for (std::size_t i = 0; i < std::size(pairs); ++i) {
        const std::string property = pairs[i].property;
        const std::string value = pairs[i].value;
        assert(supports(property, value) == applies("p" + std::to_string(i)));
    }
    assert(!supports("bogus-prop", "1"));
    assert(!supports("display", ""));
    assert(supports("--x", "1"));
    assert(!supports("color", ""));

    // 2. The condition grammar the at-rule uses: `not` over a bare word is
    //    refused rather than negated into true (`(not garbage)` is false in
    //    Chromium 158 and keeps no block), `not(…)` is a function token and
    //    general-enclosed, and a chain is one operator throughout.
    assert(applies("g"));
    assert(!applies("n"));
    assert(!applies("x"));
    assert(!applies("x2"));
    assert(applies("y"));
    assert(applies("a"));
    assert(applies("o"));
    assert(applies("s"));
    assert(applies("t"));
    assert(!supports_condition("(not garbage)"));
    assert(!supports_condition("not garbage"));
    assert(supports_condition("not (display: nonsense)"));
    assert(!supports_condition("(display: nonsense) and (color: red)"));
    assert(supports_condition("(display: grid) or (bogus-prop: 1)"));
    assert(!supports_condition("selector(a, b)"));
    assert(supports_condition("selector(div > p)"));
    assert(supports_condition("(display: grid !important)"));

    // 3. The two-argument form reads the pair as a declaration's text: escapes
    //    decoded and comments gone, as a rule's reader does.
    assert(supports("color", "v\\61r(--x)"));
    assert(supports("width", "var(--x, /* ) */ red)"));
    assert(!supports("--x", "var()"));
    assert(!supports("--x", "var(x)"));
    assert(!supports("--x", "url(var(--x))"));
    assert(!supports("--x", ""));

    // 4. No arguments is a TypeError (WebIDL `supports(CSSOMString, CSSOMString)`).
    assert(js.eval("(function () { try { CSS.supports(); return 'no throw'; } catch (e) { return e.name; } })()")
               .to_string() == "TypeError");
}
