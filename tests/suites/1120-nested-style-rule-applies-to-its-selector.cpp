// Phase 1120: a style rule nested in a style rule (CSS Nesting) is a rule. Its
// declarations apply to its own selector, so width, min-width and max-width
// take effect on the child, and the parent keeps its own. The same rules
// written flat are the reference: each nested page must compute what its flat
// page computes.
TEST(nested_style_rule_applies_to_its_selector) {
    using namespace litebird;
    const char* body = "<div id='p' class='p'><div id='c' class='c'></div></div>";
    auto computed = [&](const char* css, const char* id, const char* prop) {
        TestPage page(TestPage::WithUrl{});
        page.load(std::string("<!doctype html><style>") + css + "</style>" + body);
        return page.js.eval(std::string("getComputedStyle(document.getElementById('") + id + "'))." + prop).to_string();
    };

    // The bare form: `.c` inside `.p` is `.p .c`. Its width, min-width and
    // max-width reach the child; the parent's width is its own.
    const char* nested = ".p { width: 40px; height: 40px; .c { width: 10px; height: 10px; min-width: 4px; max-width: 8px } }";
    const char* flat   = ".p { width: 40px; height: 40px } .p .c { width: 10px; height: 10px; min-width: 4px; max-width: 8px }";
    assert(computed(nested, "c", "width") == computed(flat, "c", "width"));
    assert(computed(nested, "c", "width") == "8px");
    assert(computed(nested, "c", "height") == "10px");
    assert(computed(nested, "c", "minWidth") == "4px");
    assert(computed(nested, "c", "maxWidth") == "8px");
    assert(computed(nested, "p", "width") == "40px");
    assert(computed(nested, "p", "height") == "40px");

    // The parent's width is not taken by a nested width written after it.
    assert(computed(".p { width: 40px; .c { width: 10px } height: 40px }", "p", "width") == "40px");

    // `&` is the parent, so `&.r` on the same element is `.p.r`.
    const char* amp = ".p { width: 40px; height: 40px; &.r { min-width: 30px } }";
    TestPage page(TestPage::WithUrl{});
    page.load(std::string("<!doctype html><style>") + amp + "</style><div id='p' class='p r'></div>");
    assert(page.js.eval("getComputedStyle(document.getElementById('p')).minWidth").to_string() == "30px");

    // A nested rule's own rules nest in turn: `.p .c .k`.
    assert(computed(".p { width: 40px; height: 40px; .c { .k { width: 10px } } }", "c", "width") == computed(".p { width: 40px; height: 40px } .p .c .k { width: 10px }", "c", "width"));

    // A nested rule is not a rule of the sheet: `cssRules` lists the parent
    // alone, and the sheet's indexes do not move for it.
    {
        TestPage page(TestPage::WithUrl{});
        page.load("<!doctype html><style id='s'>.p { width: 40px; .c { width: 10px } height: 40px } .q { width: 5px }</style>" + std::string(body));
        assert(page.js.eval("document.getElementById('s').sheet.cssRules.length").to_string() == "2");
        assert(page.js.eval("document.getElementById('s').sheet.cssRules[0].selectorText").to_string() == ".p");
        assert(page.js.eval("document.getElementById('s').sheet.cssRules[1].selectorText").to_string() == ".q");
        // The nested rule still styles the child, and the parent's style holds
        // only what comes before its first nested rule.
        assert(page.js.eval("getComputedStyle(document.getElementById('c')).width").to_string() == "10px");
        assert(page.js.eval("document.getElementById('s').sheet.cssRules[0].style.height").to_string() == "");
        assert(page.js.eval("document.getElementById('s').sheet.cssRules[0].style.width").to_string() == "40px");
    }

    // A declaration after a nested rule still applies to the parent.
    assert(computed(".p { width: 40px; .c { width: 10px } height: 40px }", "p", "height") == "40px");

    // Whitespace and comments before a custom property are not a nested block:
    // `--x: { a: b }` is a declaration of the rule, not a nested rule. The
    // layout parser's brace bug is a separate task and is not checked here.
    {
        TestPage page(TestPage::WithUrl{});
        page.load("<!doctype html><style id='s'>.p { /* lead */ --x: { a: b } }</style>" + std::string(body));
        assert(page.js.eval("document.getElementById('s').sheet.cssRules.length").to_string() == "1");
        assert(page.js.eval("document.getElementById('s').sheet.cssRules[0].style.getPropertyValue('--x')").to_string() == "{ a: b }");
    }
}
