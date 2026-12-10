// Phase 922, finding 922: `CSS.supports` was a stub. The two-argument form
// answered `true` for every property and every value a page passed
// (`args.size() >= 2 && !value.empty()`), and the one-argument form answered
// `false` for every condition -- so a page that asked whether a rule would
// apply and then wrote it took the wrong branch either way. Both forms now go
// to the evaluator `@supports` itself uses (CSSOM §3.2, CSS Conditional Rules
// 3 §3).
//
// The pins: the answers a declaration deserves (a property the engine does not
// have, a value its grammar refuses, a custom property, an empty value); the
// condition grammar (`not`, `and`, `or`, parentheses, `selector()`), and `not`
// over bare text refused rather than negated into true; the `TypeError` of no
// arguments; and -- the invariant the change is for -- that a `@supports` rule
// applies in the layout cascade exactly when `CSS.supports` says it would, over
// a table that includes the declarations the at-rule's list had lost.
//
// The at-rule is read through `DocumentStyles::build_resolver`, the cascade
// layout and paint use. `getComputedStyle` reads a sheet whose `@supports`
// blocks are still flattened into their children (the group-rule object model
// of the table's row 14, open), so it is not the oracle for this: that the two
// script surfaces disagree with layout there is older than this phase and is
// said in the finding rather than pinned as an answer.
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
        "@supports selector(div > p) { #s { color: rgb(1, 2, 3) } }";

    std::string html = "<!doctype html><html><head><style>" + css + "</style></head><body>";
    for (std::size_t i = 0; i < std::size(pairs); ++i) html += "<div id=p" + std::to_string(i) + "></div>";
    html +=
        "<div id=g></div><div id=n></div><div id=x></div><div id=x2></div><div id=y></div>"
        "<div id=a></div><div id=o></div><div id=s></div></body></html>";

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
    auto supports = [&](const std::string& property, const std::string& value) {
        return js.eval("CSS.supports('" + property + "', '" + value + "')").to_string() == "true";
    };
    auto supports_condition = [&](const std::string& condition) {
        return js.eval("CSS.supports(\"" + condition + "\")").to_string() == "true";
    };

    // 1. A declaration's answer. The value is the engine's grammar, and a
    //    property it does not have is not supported at all -- which the stub
    //    said yes to.
    assert(supports("display", "grid"));
    assert(!supports("display", "nonsense"));
    assert(!supports("bogus-prop", "1"));
    assert(supports("--x", "1"));
    assert(!supports("color", ""));
    assert(!supports("display", ""));
    assert(supports("flex-wrap", "wrap"));
    assert(!supports("flex-wrap", "sideways"));
    // The names `supports_declaration`'s list had drifted behind the cascade
    // by -- 28 of the 147 declarations `StyleResolver::apply_longhand` reads
    // were not in it, so the answer was false for a declaration the cascade
    // applies. WPT's own feature-tests (`CSS.supports(property, value)` as the
    // gate in `css/support/computed-testcommon.js`) lost 73 subtests the moment
    // the stub stopped lying, which is how the drift was found.
    assert(supports("background-clip", "text"));
    assert(supports("-webkit-background-clip", "text"));
    assert(supports("text-indent", "1em"));
    assert(supports("grid-auto-columns", "1px"));
    assert(supports("grid-auto-rows", "auto"));
    assert(supports("grid-auto-flow", "row"));
    assert(supports("grid", "none"));
    assert(supports("grid-template", "none"));
    assert(supports("-webkit-align-items", "center"));
    assert(supports("caption-side", "bottom"));
    assert(supports("table-layout", "fixed"));

    // 2. A condition. Before this phase every one of these was false.
    assert(supports_condition("(display: grid)"));
    assert(!supports_condition("(display: nonsense)"));
    assert(!supports_condition("(bogus-prop: 1)"));
    assert(supports_condition("not (display: nonsense)"));
    assert(supports_condition("(display: grid) and (color: red)"));
    assert(supports_condition("(display: grid) or (bogus-prop: 1)"));
    assert(supports_condition("selector(div > p)"));
    assert(supports_condition("( (display: grid) )"));
    // `not` over bare text is not a condition; negating "nothing parses" made
    // it true, in the at-rule as well as here.
    assert(!supports_condition("not garbage"));
    assert(!supports_condition("garbage"));
    assert(!supports_condition(""));
    // The shape of the grammar, not only its terms (the landing session's page
    // of 10 December found the three of these that answered true): `and`, `or`
    // and `not` are not mixed without a layer of parentheses; `not` is followed
    // by a space, so `not(` is one function token, a `<general-enclosed>`, and
    // false; and `selector()` takes one selector, not a list.
    assert(!supports_condition("(display: grid) and (display: flex) or (display: block)"));
    assert(supports_condition("((display: grid) and (display: flex)) or (bogus-prop: 1)"));
    assert(supports_condition("(display: grid) and ((color: red) or (bogus-prop: 1))"));
    assert(!supports_condition("not(display: nonsense)"));
    assert(supports_condition("not (display: nonsense)"));
    assert(!supports_condition("not (display: nonsense) and (color: red)"));
    assert(supports_condition("(not (display: nonsense)) and (color: red)"));
    assert(!supports_condition("selector(a, b)"));
    assert(supports_condition("selector(div > p)"));
    assert(supports_condition("(display: grid !important)"));

    // 3. The at-rule applies what the script is told. Each of these is a rule
    //    whose condition `CSS.supports` was asked above; layout must agree.
    assert(applies("g"));
    assert(!applies("n"));
    assert(!applies("x"));
    assert(!applies("x2"));
    assert(applies("y"));
    assert(applies("a"));
    assert(applies("o"));
    assert(applies("s"));

    // 4. The invariant this phase exists for: the two surfaces agree, for every
    //    pair. The pairs include names the list had lost (`background-clip`,
    //    `-webkit-background-clip`, `text-indent`): the at-rule's answer and the
    //    cascade's agreement is what is pinned, not any one answer.
    for (std::size_t i = 0; i < std::size(pairs); ++i) {
        const bool probe = applies("p" + std::to_string(i));
        const bool asked = supports(pairs[i].property, pairs[i].value);
        const bool asked_one = supports_condition("(" + std::string(pairs[i].property) + ": " +
                                                  pairs[i].value + ")");
        assert(probe == asked);
        assert(probe == asked_one);
        // The function the at-rule itself calls answers the same as the
        // function the script calls: one evaluator, two surfaces.
        assert(asked == CssParser::supports_condition(std::string("(") + pairs[i].property + ": " +
                                                      pairs[i].value + ")"));
    }

    // 5. The style object's side: a declaration `style.setProperty(p, v)` keeps
    //    is one the engine has, and the answer may not be false of it (CSS
    //    Conditional Rules 3's "Definition of support": supported is what the
    //    processor accepts within a
    //    style rule). The list is the one the review measured -- the names the
    //    style object keeps that the cascade's own list never had.
    const std::string disagreements = js.eval(R"JS(
(function () {
  var pairs = [
    ['writing-mode', 'vertical-rl'], ['writing-mode', 'vertical-lr'], ['writing-mode', 'sideways-rl'],
    ['writing-mode', 'horizontal-tb'], ['aspect-ratio', '16 / 9'], ['aspect-ratio', 'auto'],
    ['display', 'flow-root'], ['display', 'ruby'], ['display', 'block flex'],
    ['object-fit', 'cover'], ['object-position', 'center'], ['text-overflow', 'ellipsis'],
    ['word-break', 'break-all'], ['overflow-wrap', 'anywhere'], ['inline-size', '1px'],
    ['margin-inline', '1px'], ['inset-inline-start', '1px'], ['block-size', '1px'],
    ['clip-path', 'circle(5px)'], ['column-count', '2'], ['columns', '2'], ['text-shadow', '1px 1px red'],
    ['translate', '1px'], ['rotate', '45deg'], ['scale', '2'], ['zoom', '2'],
    ['mix-blend-mode', 'multiply'], ['fill', 'red'], ['stroke', 'red'],
    ['hyphens', 'auto'], ['accent-color', 'red'], ['mask', 'none'], ['content-visibility', 'auto'],
    ['touch-action', 'auto'], ['overscroll-behavior', 'auto'], ['scroll-snap-type', 'x'],
    ['font-size-adjust', 'none'], ['font-stretch', 'normal'], ['font-feature-settings', 'normal'],
    ['-webkit-line-clamp', '2'], ['-webkit-user-select', 'none'], ['-webkit-text-fill-color', 'red'],
    ['-webkit-transition', 'none'], ['-webkit-box-orient', 'vertical'], ['-webkit-text-size-adjust', '100%'],
    ['-webkit-tap-highlight-color', 'red'], ['-moz-appearance', 'none'],
    ['will-change', 'opacity'], ['isolation', 'isolate'], ['resize', 'both'], ['tab-size', '4'],
    ['background-clip', 'text'], ['-webkit-background-clip', 'text'], ['text-indent', '1em'],
    ['grid-auto-columns', '1px'], ['caption-side', 'bottom'], ['table-layout', 'fixed'],
    ['display', 'nonsense'], ['bogus-prop', '1'], ['color', '']
  ];
  var d = document.createElement('div');
  document.body.appendChild(d);
  var bad = [];
  pairs.forEach(function (p) {
    d.style.cssText = '';
    d.style.setProperty(p[0], p[1]);
    var kept = d.style.length > 0;
    if (CSS.supports(p[0], p[1]) !== kept) bad.push(p[0] + ': ' + p[1] + ' supports=' + CSS.supports(p[0], p[1]) + ' kept=' + kept);
  });
  return bad.join('; ');
})()
)JS").to_string();
    assert(disagreements.empty());

    // 6. No arguments is a TypeError (WebIDL `supports(CSSOMString, CSSOMString)`).
    assert(js.eval("(function () { try { CSS.supports(); return 'no throw'; } catch (e) { return e.name; } })()")
               .to_string() == "TypeError");
}
