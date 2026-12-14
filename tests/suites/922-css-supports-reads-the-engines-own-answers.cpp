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
        "@supports selector(div > p) { #s { color: rgb(1, 2, 3) } }"
        // A function this engine does not know is a `<general-enclosed>`, false
        // as a feature, so `not` of it is true and the rule applies -- as it does
        // in Chromium (the landing session's page, 10 December: this rule stopped
        // applying).
        "@supports not foo(bar) { #t { color: rgb(1, 2, 3) } }"
        "@supports not font-format(nonsense) { #u { color: rgb(1, 2, 3) } }";

    std::string html = "<!doctype html><html><head><style>" + css + "</style></head><body>";
    for (std::size_t i = 0; i < std::size(pairs); ++i) html += "<div id=p" + std::to_string(i) + "></div>";
    html +=
        "<div id=g></div><div id=n></div><div id=x></div><div id=x2></div><div id=y></div>"
        "<div id=a></div><div id=o></div><div id=s></div><div id=t></div><div id=u></div></body></html>";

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
    // A condition can carry a quote of its own (`(content: "a")`), so it goes
    // into the script as an escaped string literal and not as it is written.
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
    assert(applies("t"));
    assert(applies("u"));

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

    // 6. The review's page and the 589 lines that sent this back (the landing
    //    session, 10 December): a condition is true when the engine's own parser
    //    takes the declaration -- the name as the style object knows it *and*
    //    the value -- and not when it only knows the name. Every answer below
    //    was the other one on head 42d80c2 and is Chromium 158's.
    assert(!supports_condition("(color: nonsense)"));
    assert(!supports_condition("(width: -1px)"));
    assert(!supports_condition("(width: -moz-fit-content)"));
    assert(!supports_condition("(margin: red)"));
    assert(!supports_condition("(z-index: 1.5)"));
    assert(!supports_condition("(font: 12px)"));
    assert(!supports_condition("(border: 1px 1px)"));
    assert(!supports_condition("(margin: 1px 2px 3px 4px 5px)"));
    assert(!supports_condition("(opacity: nonsense)"));
    assert(!supports_condition("(order: 1.5)"));
    assert(!supports_condition("(line-height: -1)"));
    // The value a property still refuses on its own: `font-weight` is a number
    // in [1, 1000] (CSS Fonts 4 §2.2), and 1001 and 0 are not weights.
    assert(!supports_condition("(font-weight: 1001)"));
    assert(!supports_condition("(font-weight: 0)"));
    assert(supports_condition("(font-weight: 1000)"));
    // `aspect-ratio` is a `<ratio>`: a slash with nothing after it is none, and
    // `content` takes a list of strings and functions, not a bare ident.
    assert(!supports_condition("(aspect-ratio: 16 /)"));
    assert(supports_condition("(aspect-ratio: 16 / 9)"));
    assert(supports_condition("(aspect-ratio: auto 16 / 9)"));
    assert(!supports_condition("(content: a)"));
    assert(supports_condition("(content: \"a\")"));
    assert(supports_condition("(content: \"a\" / \"alt\")"));
    // The wrong `true` used to go on through `and`, `or` and `not`.
    assert(!supports_condition("(display: grid) and (color: nonsense)"));
    assert(!supports_condition("(color: nonsense) or (display: bogus)"));
    assert(supports_condition("not (color: nonsense)"));
    assert(!supports_condition("not (not (color: nonsense))"));
    assert(!supports_condition("(color: nonsense) and (--v: anything)"));
    // A `;` outside every block is not part of a value, and a block is closed by
    // its own kind: none of these five is a declaration.
    assert(!supports_condition("(width: 1px;)"));
    assert(!supports_condition("(width: 1px; height: 1px)"));
    assert(!supports_condition("(--a: [)"));
    assert(!supports_condition("(--a: ])"));
    assert(!supports_condition("(--a: ;)"));
    // A custom property's name is a `<dashed-ident>` and its value is any token
    // sequence, empty included: `(--v:)` is a declaration, which is why
    // `not (--v:)` is false.
    assert(!supports_condition("(--: x)"));
    assert(!supports_condition("(--a b: x)"));
    assert(supports_condition("(--v:)"));
    assert(!supports_condition("not (--v:)"));
    assert(supports_condition("(--v: anything)"));
    // A `<general-enclosed>` is false as a feature and `not` of it is true.
    assert(!supports_condition("(foo)"));
    assert(supports_condition("not (foo)"));
    assert(supports_condition("not foo(bar)"));
    assert(supports_condition("not font-format(nonsense)"));
    // `:has()` may not be nested (Selectors 4 §4.5).
    assert(!supports_condition("selector(a:has(:has(b)))"));
    assert(supports_condition("selector(div:has(a))"));
    // A math function has to parse: `calc(1px + )` is not a length, and a form
    // the folder cannot read -- a `var()`, an `env()`, a nesting deeper than it
    // reads -- stays for the cascade, which is Phase 932's rule.
    assert(!supports_condition("(width: calc(1px + ))"));
    assert(supports_condition("(width: calc(100% - 10px))"));
    assert(supports_condition("(width: calc(var(--x) * 2))"));
    // The twenty-two `-webkit-` names the style object takes as other names for
    // its own properties: `CSS.supports` did not know one of them.
    assert(supports("-webkit-flex", "inherit"));
    assert(supports("-webkit-border-radius", "1px"));
    assert(supports("-webkit-box-shadow", "1px 1px red"));
    assert(supports("-webkit-align-items", "center"));
    assert(supports("-webkit-user-select", "none"));
    assert(supports("-webkit-appearance", "none"));
    assert(supports("-webkit-background-clip", "text"));
    assert(supports("-webkit-text-size-adjust", "100%"));
    assert(supports("-webkit-tap-highlight-color", "red"));
    assert(supports("-webkit-line-clamp", "2"));
    assert(supports("-webkit-text-fill-color", "red"));
    assert(supports("-webkit-transform", "rotate(45deg)"));
    assert(supports("-webkit-transition", "none"));
    assert(supports("-webkit-justify-content", "center"));
    assert(supports("-webkit-border-top-left-radius", "4px"));
    assert(supports("-webkit-align-self", "center"));
    assert(supports("-webkit-flex-grow", "1"));
    assert(supports("-webkit-flex-shrink", "1"));
    assert(supports("-webkit-flex-wrap", "wrap"));
    assert(supports("-webkit-order", "1"));
    assert(supports("-webkit-flex-basis", "auto"));
    assert(supports("-webkit-animation", "1s"));
    // The one-argument form asks the same question as the two-argument form.
    const Pair same_question[] = {
        {"-webkit-flex", "inherit"}, {"color", "nonsense"}, {"color", "red"}, {"border-block", "1px"},
    };
    for (const Pair& pair : same_question) {
        assert(supports(pair.property, pair.value) ==
               supports_condition("(" + std::string(pair.property) + ": " + pair.value + ")"));
    }
    // `counter-set` is a property the cascade reads (`StyleResolver`), and the
    // style object did not know its name. Its grammar came with the eleventh
    // declaration the landing session's page of 11 December named: `1` is an
    // integer and no counter, and `w 1` is a counter and its integer.
    assert(supports("counter-set", "none"));
    assert(supports("counter-set", "w"));
    assert(supports("counter-set", "w 1"));
    assert(supports("counter-set", "w 1 v 2"));
    assert(!supports("counter-set", "1"));
    assert(!supports("counter-set", "0"));

    // 7. One answer behind every door, the person's rule of 11 December: the
    //    query in both forms, the `@supports` block in a sheet (asked of the
    //    cascade layout uses, `applies` above), and whether a rule keeps the
    //    declaration -- `style.setProperty`, and a rule's own `cssText` after
    //    `insertRule`. The query asked the store's door and not the one a rule's
    //    text goes through, so `outline: 1px 1px`, `overflow: 1px 1px`,
    //    `columns: 1px 1px`, `place-items: 1px 1px`, `border-image: url(a.png)
    //    30` and `background: red red` were true here and refused by every rule
    //    this engine writes (and by Chromium 158).
    const Pair refusals[] = {
        {"outline", "1px 1px"},   {"overflow", "1px 1px"},        {"columns", "1px 1px"},
        {"place-items", "1px 1px"}, {"border-image", "url(a.png) 30"}, {"background", "red red"},
    };
    for (const Pair& pair : refusals) {
        const std::string condition = "(" + std::string(pair.property) + ": " + pair.value + ")";
        assert(!supports_condition(condition));
        assert(!supports(pair.property, pair.value));
    }

    const std::string doors = js.eval(R"JS(
(function () {
  var pairs = [
    ['color', 'red'], ['color', 'nonsense'], ['display', 'grid'], ['display', 'nonsense'],
    ['outline', '1px 1px'], ['overflow', '1px 1px'], ['columns', '1px 1px'],
    ['place-items', '1px 1px'], ['border-image', 'url(a.png) 30'], ['background', 'red red'],
    ['border-block', '1px'], ['accent-color', '1px'], ['zoom', '1px 1px'],
    ['word-wrap', 'break-word'], ['aspect-ratio', '1px 1px'], ['width', '1px 1px'],
    ['font', '12px'], ['font', '12px serif'], ['-webkit-flex', 'inherit'], ['--x', '1']
  ];
  var style = document.createElement('style');
  document.head.appendChild(style);
  var sheet = style.sheet;
  var bad = [];
  pairs.forEach(function (p) {
    var d = document.createElement('div');
    document.body.appendChild(d);
    d.style.setProperty(p[0], p[1]);
    var kept = d.style.length > 0;
    var rule = false;
    try {
      var idx = sheet.insertRule('#q { ' + p[0] + ': ' + p[1] + ' }', 0);
      rule = sheet.cssRules[idx].style.length > 0;
      sheet.deleteRule(idx);
    } catch (e) { rule = false; }
    var asked = CSS.supports(p[0], p[1]);
    var askedOne = CSS.supports('(' + p[0] + ': ' + p[1] + ')');
    if (!(asked === askedOne && asked === kept && kept === rule)) {
      bad.push(p[0] + ': ' + p[1] + ' query=' + asked + ' one=' + askedOne + ' kept=' + kept + ' rule=' + rule);
    }
  });
  return bad.join('; ');
})()
)JS").to_string();
    assert(doors.empty());

    // 8. The empty custom property is the one case the doors part on, and the
    //    browser parts on it in the same place: `--x:` is a declaration in a
    //    rule and true in the condition form, `CSS.supports('--x', '')` is
    //    false (CSSOM's two-argument form reads an empty value as no
    //    declaration), a space is a value, and `setProperty('--x', '')`
    //    removes the property (CSSOM §2: an empty value is a removal).
    assert(!supports("--x", ""));
    assert(supports("--x", " "));
    assert(supports_condition("(--x: )"));
    assert(js.eval("(function () { var d = document.createElement('div');"
                   " d.style.setProperty('--x', '1'); d.style.setProperty('--x', '');"
                   " return d.style.length; })()")
               .to_string() == "0");

    // 9. The eleven declarations the landing session's page of 11 December
    //    (sup3, comment 7614265987 in #922) found lost: a CSS-wide keyword and a
    //    `var()` are declarations whatever a property's grammar is (CSS Values 4
    //    §2.1, §2.2), so `aspect-ratio: inherit`, `aspect-ratio: var(--x)` and
    //    `content: inherit` are kept by a rule and by `setProperty`, as they are
    //    in Chromium 158 and on `main`; and the eight values of `counter-set`
    //    that a rule kept where the browser and `main` refuse them are refused.
    const Pair kept_eleven[] = {
        {"aspect-ratio", "inherit"}, {"aspect-ratio", "var(--x)"}, {"content", "inherit"},
    };
    for (const Pair& pair : kept_eleven) {
        assert(supports(pair.property, pair.value));
        assert(CssParser::supports_condition(std::string("(") + pair.property + ": " + pair.value + ")"));
    }
    const char* refused_counters[] = {
        "0", "1px", "-1px", "1.5", "50%", "calc(1px)", "\"s\"", "1px 1px 1px 1px 1px",
    };
    for (const char* value : refused_counters) {
        assert(!supports("counter-set", value));
        assert(!CssParser::supports_condition(std::string("(counter-set: ") + value + ")"));
    }
    // The same over the page's own doors, for those eleven: a rule keeps what
    // `setProperty` keeps and the query asks about the same declaration.
    const std::string eleven_doors = js.eval(R"JS(
(function () {
  var kept = [['aspect-ratio', 'inherit'], ['aspect-ratio', 'var(--x)'], ['content', 'inherit']];
  var refused = ['0', '1px', '-1px', '1.5', '50%', 'calc(1px)', '"s"', '1px 1px 1px 1px 1px'];
  var style = document.createElement('style');
  document.head.appendChild(style);
  var sheet = style.sheet, d = document.createElement('div'), bad = [];
  document.body.appendChild(d);
  function doors(p, v) {
    var rule = false;
    try {
      var idx = sheet.insertRule('#q { ' + p + ': ' + v + ' }', 0);
      rule = sheet.cssRules[idx].style.length > 0;
      sheet.deleteRule(idx);
    } catch (e) { rule = false; }
    d.removeAttribute('style');
    d.style.setProperty(p, v);
    var kept = d.style.length > 0;
    d.removeAttribute('style');
    var a = CSS.supports(p, v), b = CSS.supports('(' + p + ': ' + v + ')');
    return [a, b, rule, kept];
  }
  function check(p, v, want) {
    var got = doors(p, v);
    for (var i = 0; i < got.length; i++) {
      if (got[i] !== want) bad.push(p + ': ' + v + ' door ' + i + ' is ' + got[i]);
    }
  }
  kept.forEach(function (pv) { check(pv[0], pv[1], true); });
  refused.forEach(function (v) { check('counter-set', v, false); });
  return bad.join('; ');
})()
)JS").to_string();
    assert(eleven_doors.empty());

    // 10. The sixth review's three pages (the landing session's note of 11
    //     December 2026): a value that *has* a `var()` in it is a declaration of
    //     any property whatever stands beside it (CSS Variables 1 §3) -- kept by
    //     a rule, by `setProperty` and by the query, which `sup4` found dropped
    //     for `aspect-ratio`, `content` and `counter-set`; a `var()` §3's
    //     grammar refuses is refused by all three (`var()`, `var(x)`,
    //     `var(--x --y)`), and so is `counter-set: default` (`default` is
    //     excluded from `<custom-ident>`, CSS Values 4 §3.1); a function or a
    //     string the end of the input closes is kept, and its text is the
    //     browser's (`content: url(x` reads `url("x")`, `content: counter(a\()`
    //     keeps its escaped parenthesis, `content: "abc" /* open` reads
    //     `"abc"`).
    const std::string mend_doors = js.eval(R"JS(
(function () {
  var kept = [['aspect-ratio', 'var(--x) inherit'], ['aspect-ratio', 'calc(var(--x) + 1px)'],
              ['content', 'var(--x) inherit'], ['counter-set', 'var(--x) inherit'],
              ['counter-set', 'var(--x, 1)'], ['counter-set', 'n var(--x)'],
              ['counter-set', 'var(--x) 1px'], ['width', 'var(--x) 1px'],
              ['content', 'counter(a\\( )'], ['content', 'counter(a\\()'],
              ['content', 'attr(x'], ['content', 'url("x'],
              ['content', '"abc" /* open']];
  var refused = [['counter-set', 'default'], ['counter-set', 'default 1'],
                 ['counter-set', 'a default'], ['counter-set', 'var()'],
                 ['counter-set', 'var(x)'], ['counter-set', 'var(--x --y)'],
                 ['counter-set', 'var(--)']];
  var style = document.createElement('style');
  document.head.appendChild(style);
  var sheet = style.sheet, d = document.createElement('div'), bad = [];
  document.body.appendChild(d);
  function doors(p, v) {
    var rule = false;
    try {
      var idx = sheet.insertRule('#q { ' + p + ': ' + v + ' }', 0);
      rule = sheet.cssRules[idx].style.length > 0;
      sheet.deleteRule(idx);
    } catch (e) { rule = false; }
    var st = document.createElement('style');
    st.textContent = '#q { ' + p + ': ' + v + ' }';
    document.head.appendChild(st);
    var rule2 = st.sheet.cssRules[0].style.length > 0;
    document.head.removeChild(st);
    d.removeAttribute('style');
    d.style.setProperty(p, v);
    var kept = d.style.length > 0;
    d.removeAttribute('style');
    return [rule, rule2, kept];
  }
  function check(p, v, want) {
    var got = doors(p, v);
    for (var i = 0; i < got.length; i++) {
      if (got[i] !== want) bad.push(p + ': ' + v + ' door ' + i + ' is ' + got[i]);
    }
  }
  kept.forEach(function (pv) { check(pv[0], pv[1], true); });
  refused.forEach(function (pv) { check(pv[0], pv[1], false); });
  // `content: url(x` is kept by the setter (and reads `url("x")`) and refused
  // by a rule: a rule's value carries the sheet's `}` inside the unclosed
  // `url(`, which makes a bad-url token, while the end of the input closes the
  // setter's (Chromium 158, both).
  var url_rule = document.createElement('style');
  url_rule.textContent = '#q { content: url(x }';
  document.head.appendChild(url_rule);
  if (url_rule.sheet.cssRules[0].style.length !== 0) bad.push('rule keeps content: url(x');
  document.head.removeChild(url_rule);
  d.removeAttribute('style');
  d.style.setProperty('content', 'url(x');
  if (d.style.getPropertyValue('content') !== 'url("x")') bad.push('content: url(x reads ' + d.style.getPropertyValue('content'));
  d.removeAttribute('style');
  d.style.setProperty('content', '"abc" /* open');
  if (d.style.getPropertyValue('content') !== '"abc"') bad.push('content: comment reads ' + d.style.getPropertyValue('content'));
  d.removeAttribute('style');
  d.style.setProperty('counter-set', 'var(--x) inherit');
  if (d.style.getPropertyValue('counter-set') !== 'var(--x) inherit') bad.push('counter-set keeps ' + d.style.getPropertyValue('counter-set'));
  d.removeAttribute('style');
  return bad.join('; ');
})()
)JS").to_string();
    assert(mend_doors.empty());

    // The query answers for those too: a value that has a `var()` in it, and
    // the four `counter-set` forms both references refuse.
    assert(supports("aspect-ratio", "var(--x) inherit"));
    assert(supports("content", "var(--x) inherit"));
    assert(supports("counter-set", "var(--x) inherit"));
    assert(supports("width", "var(--x) 1px"));
    assert(!supports("counter-set", "default"));
    assert(!supports("counter-set", "var()"));
    assert(!supports("counter-set", "var(x)"));
    assert(!supports("counter-set", "var(--x --y)"));
    assert(CssParser::supports_condition("(counter-set: var(--x) inherit)"));
    assert(!CssParser::supports_condition("(counter-set: default)"));

    // 11. The seventh review's `var` page (the landing session's note of 12
    //     December 2026, 442 property/value cases and 1,769 answers): what a
    //     `var()` is made of, and where one is not. A comment is no part of a
    //     variable name (`var(--x/**/)` is `var(--x)`, kept by rule and by
    //     `setProperty`); a `var()` inside a `url()` token is no substitution
    //     and the declaration is invalid (`color: url(var(--x))` is refused by
    //     Chromium 158); a `)` with nothing open is an error token, so
    //     `counter-set: var(--x))` is refused; `var(` with no name is refused;
    //     a string is not a var-function (`position: "var(--x)"` is refused,
    //     and a comment is not one either: `position: /*var(--x)*/ 1px`); a
    //     `var(` whose name is the last thing in the value is a var-function
    //     the end of the input closes, so `margin-left: var(--n` with no `--n`
    //     computes to 0px and the declaration is kept as written; and a `!`
    //     inside a block still open is part of the value, not a priority
    //     (`#t { width: var(--u !important` declares nothing).
    {
        const std::string var_doors = js.eval(R"JS((function () {
  var bad = [];
  var d = document.createElement('div');
  document.body.appendChild(d);
  function ruleKeeps(prop, value) {
    var st = document.createElement('style');
    st.textContent = '#vv { ' + prop + ':' + value + '}';
    document.head.appendChild(st);
    var keeps = st.sheet.cssRules[0].style.length > 0;
    document.head.removeChild(st);
    return keeps;
  }
  if (!ruleKeeps('content', 'var(--x/**/)')) bad.push('rule drops var(--x/**/)');
  d.removeAttribute('style');
  d.style.setProperty('content', 'var(--x/**/)');
  if (d.style.getPropertyValue('content') !== 'var(--x/**/)') bad.push('setProperty var(--x/**/) reads ' + d.style.getPropertyValue('content'));
  d.removeAttribute('style');
  if (ruleKeeps('color', 'url(var(--x))')) bad.push('rule keeps url(var(--x))');
  d.style.setProperty('color', 'url(var(--x))');
  if (d.style.length !== 0) bad.push('setProperty keeps url(var(--x))');
  d.removeAttribute('style');
  if (ruleKeeps('counter-set', 'var(--x))')) bad.push('rule keeps var(--x))');
  d.style.setProperty('counter-set', 'var(--x))');
  if (d.style.length !== 0) bad.push('setProperty keeps var(--x))');
  d.removeAttribute('style');
  if (ruleKeeps('display', 'var(')) bad.push('rule keeps var(');
  d.style.setProperty('display', 'var(');
  if (d.style.length !== 0) bad.push('setProperty keeps var(');
  d.removeAttribute('style');
  if (ruleKeeps('position', '"var(--x)"')) bad.push('rule keeps "var(--x)"');
  d.style.setProperty('position', '"var(--x)"');
  if (d.style.length !== 0) bad.push('setProperty keeps "var(--x)"');
  d.removeAttribute('style');
  if (ruleKeeps('position', '/*var(--x)*/ 1px')) bad.push('rule keeps /*var(--x)*/ 1px');
  d.style.setProperty('position', '/*var(--x)*/ 1px');
  if (d.style.length !== 0) bad.push('setProperty keeps /*var(--x)*/ 1px');
  d.removeAttribute('style');
  d.setAttribute('style', 'margin-left: var(--n');
  if (d.style.getPropertyValue('margin-left') !== 'var(--n') bad.push('bare var reads ' + d.style.getPropertyValue('margin-left'));
  if (getComputedStyle(d).marginLeft !== '0px') bad.push('bare var computes ' + getComputedStyle(d).marginLeft);
  d.removeAttribute('style');
  d.setAttribute('style', '--n: 5px; margin-left: var(--n');
  if (getComputedStyle(d).marginLeft !== '5px') bad.push('bare var with a value computes ' + getComputedStyle(d).marginLeft);
  d.removeAttribute('style');
  var st = document.createElement('style');
  st.textContent = '#vv { width: var(--u !important';
  document.head.appendChild(st);
  if (st.sheet.cssRules.length && st.sheet.cssRules[0].style.length !== 0) bad.push('var(--u !important declares ' + st.sheet.cssRules[0].style.getPropertyValue('width'));
  document.head.removeChild(st);
  return bad.join('; ');
})())JS").to_string();
        assert(var_doors.empty());
    }

    // 12. The eighth review's `near` page (the landing session's note of 13
    //     December 2026, 624 cases and 2,497 graded answers): nested blocks and
    //     functions, strings, comments, escaped names, malformed and EOF
    //     closures. A `{...}` block of a fallback is a token of it, not a
    //     closer (`var(--x, {red})` is kept); an `env()` argument holds no
    //     substitution (`color: env(var(--x))` is no declaration); the end of
    //     the input closes a `var()` left open, so `setProperty` keeps
    //     `var(--x, var(--y)` and `var(--x,`, and a rule refuses them because
    //     the sheet's `}` then stands after the name; a `!` inside a block
    //     still open is part of the value; and a value's `[]`-unbalanced
    //     question splits by door -- `CSS.supports('--x', 'calc[1px')` is true
    //     and the condition form `(--x: calc[1px)` is false, as Chromium 158
    //     has both.
    {
        const std::string near_doors = js.eval(R"JS((function () {
  var bad = [];
  var d = document.createElement('div');
  document.body.appendChild(d);
  function ruleKeeps(prop, value) {
    var st = document.createElement('style');
    st.textContent = '#nn { ' + prop + ':' + value + '}';
    document.head.appendChild(st);
    var keeps = st.sheet.cssRules[0].style.length > 0;
    document.head.removeChild(st);
    return keeps;
  }
  if (!ruleKeeps('color', 'var(--x, {red})')) bad.push('rule drops var(--x, {red})');
  d.setAttribute('style', '');
  d.style.setProperty('color', 'var(--x, {red})');
  if (d.style.getPropertyValue('color') !== 'var(--x, {red})') bad.push('setProperty var(--x, {red}) reads ' + d.style.getPropertyValue('color'));
  d.removeAttribute('style');
  if (ruleKeeps('color', 'env(var(--x))')) bad.push('rule keeps env(var(--x))');
  d.style.setProperty('color', 'env(var(--x))');
  if (d.style.length !== 0) bad.push('setProperty keeps env(var(--x))');
  d.removeAttribute('style');
  d.style.setProperty('color', 'var(--x, var(--y)');
  if (d.style.getPropertyValue('color') !== 'var(--x, var(--y)') bad.push('setProperty var(--x, var(--y) reads ' + d.style.getPropertyValue('color'));
  d.style.setProperty('font-family', 'var(--x,');
  if (d.style.getPropertyValue('font-family') !== 'var(--x,') bad.push('setProperty var(--x, reads ' + d.style.getPropertyValue('font-family'));
  d.removeAttribute('style');
  if (ruleKeeps('color', 'var(--x, var(--y)')) bad.push('rule keeps var(--x, var(--y)');
  var st2 = document.createElement('style');
  st2.textContent = '#nn { width: var(--u !important';
  document.head.appendChild(st2);
  if (st2.sheet.cssRules.length && st2.sheet.cssRules[0].style.length !== 0) bad.push('var(--u !important declares');
  document.head.removeChild(st2);
  if (!CSS.supports('--x', 'calc[1px')) bad.push('supports two arguments calc[1px');
  if (!CSS.supports('--x', '(')) bad.push('supports two arguments (');
  if (CSS.supports('--x', 'a]')) bad.push('supports two arguments a]');
  if (CSS.supports('(--x: calc[1px)')) bad.push('condition calc[1px');
  if (!CSS.supports('(--x: var(--u)')) bad.push('condition var(--u');
  if (!CSS.supports('(--x: ()')) bad.push('condition ()');
  return bad.join('; ');
})())JS").to_string();
        assert(near_doors.empty());
    }

    // 13. The `tokens` page of 13 December: an `env()` fallback may hold a
    // `var()`, a `var()` may not be `env()`'s name, and an escape that spells
    // a delimiter inside a `var()` value is a token of the fallback and not
    // the close of the `var(` (all four answers are Chromium 158's).
    {
        const std::string tokens = js.eval(
            R"JS((function () {
  var bad = [];
  var d = document.createElement('div');
  document.body.appendChild(d);
  function ruleKeeps(prop, value) {
    var st = document.createElement('style');
    st.textContent = '#dd { ' + prop + ': ' + value + ' }';
    document.head.appendChild(st);
    var keeps = st.sheet.cssRules[0].style.length > 0;
    document.head.removeChild(st);
    return keeps;
  }
  if (!ruleKeeps('width', 'env(foo, var(--missing))')) bad.push('rule drops env(foo, var(--missing))');
  d.style.setProperty('width', 'env(foo, var(--missing))');
  if (d.style.getPropertyValue('width') !== 'env(foo, var(--missing))')
    bad.push('setProperty env(foo, var(--missing)) reads ' + d.style.getPropertyValue('width'));
  d.removeAttribute('style');
  if (ruleKeeps('width', 'env(var(--missing))')) bad.push('rule keeps env(var(--missing))');
  if (!ruleKeeps('display', 'var(--missing, \\29 red)')) bad.push('rule drops var(--missing, \\29 red)');
  d.style.setProperty('display', 'var(--missing, \\29 red)');
  if (d.style.getPropertyValue('display') !== 'var(--missing, \\29 red)')
    bad.push('setProperty display reads ' + d.style.getPropertyValue('display'));
  if (getComputedStyle(d).display !== 'inline')
    bad.push('computed display from var(--missing, \\29 red) is ' + getComputedStyle(d).display);
  d.removeAttribute('style');
  if (!ruleKeeps('color', 'v\\61r(--x)')) bad.push('rule drops v\\61r(--x)');
  d.style.setProperty('color', 'v\\61r(--x)');
  // Chromium 158 reads the value back as written (`v\\61r(--x)`); this engine
  // and `main` read the decoded name (`var(--x)`): the same declared var()
  // function, a serialization difference noted in the phase document.
  if (d.style.length !== 1 || d.style.getPropertyValue('color') !== 'var(--x)')
    bad.push('setProperty v\\61r(--x) reads ' + d.style.getPropertyValue('color'));
  d.removeAttribute('style');
  document.body.removeChild(d);
  return bad.join('; ');
})())JS").to_string();
        assert(tokens.empty());
    }

    // 15. The escaped-token page of 13 December: an escape is one token in a
    // declaration's text, so a `\)` or a `\]` inside a `var()` name is not the
    // close of anything; a value that holds a `url()` keeps its escapes in a
    // rule, a setter and a query alike; an unquoted url's content is read with
    // its escapes decoded; and a comment inside an unquoted `url()` is content
    // of the url token, not a comment (all answers are Chromium 158's).
    {
        const std::string escaped = js.eval(
            R"JS((function () {
  var bad = [];
  var d = document.createElement('div');
  document.body.appendChild(d);
  function ruleValue(prop, value) {
    var st = document.createElement('style');
    st.textContent = '#ee { ' + prop + ': ' + value + ' }';
    document.head.appendChild(st);
    var v = st.sheet.cssRules[0].style.length ? st.sheet.cssRules[0].style.getPropertyValue(prop) : null;
    document.head.removeChild(st);
    return v;
  }
  if (!CSS.supports('width', 'var(--x\\\))')) bad.push('supports two arguments var(--x\\))');
  if (!CSS.supports('width', 'var(--x\\2c y)')) bad.push('supports two arguments var(--x\\2c y)');
  if (!CSS.supports('(width: var(--x\\))')) bad.push('condition (width: var(--x\\))');
  if (ruleValue('color', 'var(--x, url(a\\ b))') !== 'var(--x, url(a\\ b))')
    bad.push('rule var(--x, url(a\\ b)) reads ' + ruleValue('color', 'var(--x, url(a\\ b))'));
  if (ruleValue('color', 'var(--x, url(a/*q*/b))') !== 'var(--x, url(a/*q*/b))')
    bad.push('rule var(--x, url(a/*q*/b)) reads ' + ruleValue('color', 'var(--x, url(a/*q*/b))'));
  if (ruleValue('background', 'url(/*x*/a)') !== 'url("/*x*/a")')
    bad.push('rule url(/*x*/a) reads ' + ruleValue('background', 'url(/*x*/a)'));
  d.style.setProperty('content', 'url(a\\ b)');
  if (d.style.getPropertyValue('content') !== 'url("a b")')
    bad.push('setProperty content url(a\\ b) reads ' + d.style.getPropertyValue('content'));
  d.removeAttribute('style');
  d.style.setProperty('content', 'url(a\\28 b)');
  if (d.style.getPropertyValue('content') !== 'url("a(b")')
    bad.push('setProperty content url(a\\28 b) reads ' + d.style.getPropertyValue('content'));
  d.removeAttribute('style');
  d.style.setProperty('content', 'url(/*x*/a)');
  if (d.style.getPropertyValue('content') !== 'url("/*x*/a")')
    bad.push('setProperty content url(/*x*/a) reads ' + d.style.getPropertyValue('content'));
  d.removeAttribute('style');
  document.body.removeChild(d);
  return bad.join('; ');
})())JS").to_string();
        assert(escaped.empty());
    }

    // 14. No arguments is a TypeError (WebIDL `supports(CSSOMString, CSSOMString)`).
    assert(js.eval("(function () { try { CSS.supports(); return 'no throw'; } catch (e) { return e.name; } })()")
               .to_string() == "TypeError");
}
