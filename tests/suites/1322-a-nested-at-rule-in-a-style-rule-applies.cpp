// Phase 1322: an at-rule nested in a style rule (CSS Nesting) applies what it
// holds. `@media`, `@supports` and `@container` written inside a rule were
// dropped with their block; now their condition is asked and their block's
// declarations and nested rules select what the rule that holds it selects.
// The same rules written flat are the reference: each nested page must compute
// what its flat page computes. Both cascades are asked — the computed style's
// own and the one that lays out — so a fix to one alone fails here.
TEST(nested_at_rule_in_a_style_rule_applies) {
    using namespace litebird;
    const char* body = "<div id='p' class='p'><div id='c' class='c'></div></div>";
    auto computed = [&](const char* css, const char* id, const char* prop) {
        TestPage page(TestPage::WithUrl{});
        page.load(std::string("<!doctype html><style>") + css + "</style>" + body);
        return page.js.eval(std::string("getComputedStyle(document.getElementById('") + id + "'))." + prop).to_string();
    };

    // Declarations in a nested `@media` apply to the rule's own subject, and
    // a nested style rule in one selects within it: `.p .c`, gated on the
    // query. The flat pair is the same page written out.
    const char* nested = ".p { width: 40px; height: 40px; @media (min-width: 1px) { background: blue; .c { background: red; width: 10px; height: 10px } } }";
    const char* flat   = ".p { width: 40px; height: 40px } @media (min-width: 1px) { .p { background: blue } .p .c { background: red; width: 10px; height: 10px } }";
    assert(computed(nested, "p", "backgroundColor") == computed(flat, "p", "backgroundColor"));
    assert(computed(nested, "p", "backgroundColor") == "rgb(0, 0, 255)");
    assert(computed(nested, "c", "backgroundColor") == "rgb(255, 0, 0)");
    assert(computed(nested, "c", "width") == "10px");
    assert(computed(nested, "c", "height") == "10px");

    // The layout cascade says the same: the child's box is 10 by 10 where a
    // dropped block left it its parent's width.
    {
        TestPage page(TestPage::WithUrl{});
        page.load(std::string("<!doctype html><style>") + nested + "</style>" + body);
        assert(page.js.eval("document.getElementById('c').getBoundingClientRect().width").to_string() == "10");
    }

    // A query that does not hold applies nothing, and one written with `and`
    // and `or` is asked as a whole.
    assert(computed(".p { width: 40px; @media (min-width: 99999px) { background: red } }", "p", "backgroundColor")
           == "rgba(0, 0, 0, 0)");
    assert(computed(".p { width: 40px; @media (min-width: 1px) and (max-width: 2px) { background: red } }", "p", "backgroundColor")
           == "rgba(0, 0, 0, 0)");
    assert(computed(".p { width: 40px; @media (min-width: 99999px), (min-width: 1px) { background: blue } }", "p", "backgroundColor")
           == "rgb(0, 0, 255)");

    // `@supports` is asked as the top level asks it: a declaration the engine
    // takes holds, one it does not takes the block out.
    assert(computed(".p { width: 40px; @supports (width: 1px) { background: lime } }", "p", "backgroundColor")
           == "rgb(0, 255, 0)");
    assert(computed(".p { width: 40px; @supports (nonsense: 1) { background: red } }", "p", "backgroundColor")
           == "rgba(0, 0, 0, 0)");

    // `@container` is asked of the query container: the nearest inline-size
    // ancestor decides, and with none the feature is unknown and applies
    // nothing (CSS Conditional 5 §5.4).
    {
        TestPage page(TestPage::WithUrl{});
        page.load("<!doctype html><style>.w { container-type: inline-size; width: 500px }"
                  ".p { width: 40px; @container (min-width: 400px) { background: black } }</style>"
                  "<div class='w'><div id='p' class='p'></div></div>");
        assert(page.js.eval("getComputedStyle(document.getElementById('p')).backgroundColor").to_string() == "rgb(0, 0, 0)");
    }
    assert(computed(".p { width: 40px; @container (min-width: 400px) { background: red } }", "p", "backgroundColor")
           == "rgba(0, 0, 0, 0)");

    // A group nested in a group is asked both conditions.
    assert(computed(".p { width: 40px; @media (min-width: 1px) { @supports (width: 1px) { background: teal } } }", "p", "backgroundColor")
           == "rgb(0, 128, 128)");
    assert(computed(".p { width: 40px; @media (min-width: 1px) { @supports (nonsense: 1) { background: red } } }", "p", "backgroundColor")
           == "rgba(0, 0, 0, 0)");
    assert(computed(".p { width: 40px; @media (min-width: 99999px) { @supports (width: 1px) { background: red } } }", "p", "backgroundColor")
           == "rgba(0, 0, 0, 0)");

    // Source order decides a tie, whichever side of the nested at-rule the
    // declaration is written on: CSS Nesting's nested declarations rule.
    assert(computed(".p { width: 40px; @media (min-width: 1px) { background: blue } background: lime }", "p", "backgroundColor")
           == "rgb(0, 255, 0)");
    assert(computed(".p { width: 40px; background: lime; @media (min-width: 1px) { background: blue } }", "p", "backgroundColor")
           == "rgb(0, 0, 255)");
    // The same in the layout cascade: the widths are what the layout computed.
    assert(computed(".p { width: 40px; @media (min-width: 1px) { width: 66px } width: 77px }", "p", "width") == "77px");
    assert(computed(".p { width: 77px; @media (min-width: 1px) { width: 66px } }", "p", "width") == "66px");

    // A nested at-rule is not a rule of the sheet: `cssRules` lists the rule
    // that holds it alone, its index does not move, and the rule's `style`
    // holds what it declares before the nested item.
    {
        TestPage page(TestPage::WithUrl{});
        page.load("<!doctype html><style id='s'>.p { width: 40px; @media (min-width: 1px) { background: blue } height: 40px }"
                  ".q { width: 5px }</style>" + std::string(body));
        assert(page.js.eval("document.getElementById('s').sheet.cssRules.length").to_string() == "2");
        assert(page.js.eval("document.getElementById('s').sheet.cssRules[0].selectorText").to_string() == ".p");
        assert(page.js.eval("document.getElementById('s').sheet.cssRules[1].selectorText").to_string() == ".q");
        assert(page.js.eval("document.getElementById('s').sheet.cssRules[0].style.width").to_string() == "40px");
        assert(page.js.eval("document.getElementById('s').sheet.cssRules[0].style.height").to_string() == "");
        // The declarations after the nested at-rule still style the subject.
        assert(page.js.eval("getComputedStyle(document.getElementById('p')).height").to_string() == "40px");
    }

    // An at-rule the engine knows no nested form for is dropped with its
    // block, and its contents leak into nothing: `@layer` nested in a rule is
    // not applied here, and neither is what its block holds.
    assert(computed(".p { width: 40px; @layer base { background: red } }", "p", "backgroundColor")
           == "rgba(0, 0, 0, 0)");

    // The nesting depth limit is the nested style rule's: past it a block is
    // skipped whole, and what came before it still applies.
    {
        std::string css = ".p { width: 40px; ";
        for (int i = 0; i < 70; ++i) css += "@media (min-width: 1px) { ";
        css += "background: blue; ";
        for (int i = 0; i < 70; ++i) css += "} ";
        css += "}";
        TestPage page(TestPage::WithUrl{});
        page.load("<!doctype html><style>" + css + "</style>" + std::string(body));
        assert(page.js.eval("getComputedStyle(document.getElementById('p')).width").to_string() == "40px");
    }
}
