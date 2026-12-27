// Phase 879, finding 879: parsing a declaration block keeps an `!important`
// declaration that a later normal one of the same property would replace. The
// values below were measured in jsdom 31.0.0 (the `style` attribute, the
// `cssText` write and the sheet rule's `cssText`); Phase 847's differential
// records the same answers from Chromium 158. A script's own `setProperty`
// still replaces, as CSSOM says, and is checked too.
TEST(a_later_normal_declaration_does_not_replace_an_important_one_in_a_block) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>879</title>"
        "<style>p.g { color: red !important; color: blue }</style></head><body>"
        "<p id=a style='color: red !important; color: blue'></p>"
        "<p id=c style='color: red !important; color: blue !important'></p>"
        "<p id=d style='color: red; color: blue !important'></p>"
        "<p id=s1 style='margin: 1px !important; margin: 2px'></p>"
        "<p id=s2 style='margin-top: 1px !important; margin: 2px'></p>"
        "<p id=v style='color: red !important; color: var(--c)'></p>"
        "<p id=g class=g></p>"
        "<p id=w style='color: red !important'></p>"
        "<p id=t></p>"
        "</body></html>");
    js.notify_document_loaded();
    auto ev = [&](const std::string& script) { return js.eval(script).to_string(); };
    auto css_text = [&](const char* id) {
        return ev(std::string("document.getElementById('") + id + "').style.cssText");
    };
    auto computed = [&](const char* id, const char* property) {
        return ev(std::string("getComputedStyle(document.getElementById('") + id +
                  "')).getPropertyValue('" + property + "')");
    };

    // The attribute: the important declaration is kept, the normal one is not.
    assert(css_text("a") == "color: red !important;");
    assert(ev("document.getElementById('a').style.getPropertyValue('color')") == "red");
    assert(computed("a", "color") == "rgb(255, 0, 0)");
    assert(css_text("c") == "color: blue !important;");
    assert(css_text("d") == "color: blue !important;");

    // A shorthand and a longhand of the same side: the important one stays.
    assert(css_text("s1") == "margin: 1px !important;");
    assert(ev("document.getElementById('s1').style.getPropertyValue('margin-top')") == "1px");
    // Chromium 158 puts the normal longhands of a block before its important
    // one (Phase 1445, CSSOM §6.2); jsdom 31 keeps the written order, which is
    // the answer this suite pinned until then.
    assert(css_text("s2") ==
           "margin-right: 2px; margin-bottom: 2px; margin-left: 2px; margin-top: 1px !important;");
    assert(computed("s2", "margin-top") == "1px");

    // A normal `var()` that comes later does not replace an important colour.
    assert(css_text("v") == "color: red !important;");
    assert(computed("v", "color") == "rgb(255, 0, 0)");

    // A sheet rule's own block is parsed the same way.
    assert(ev("document.styleSheets[0].cssRules[0].style.cssText") == "color: red !important;");
    assert(computed("g", "color") == "rgb(255, 0, 0)");

    // A `cssText` write is a block parse too.
    assert(ev("(function () { var e = document.getElementById('t');"
              " e.style.cssText = 'color: red !important; color: blue'; return e.style.cssText; })()")
           == "color: red !important;");
    assert(computed("t", "color") == "rgb(255, 0, 0)");

    // A script's own write replaces, as CSSOM says: an important colour set to
    // a normal one through `setProperty` becomes the normal one.
    assert(ev("(function () { var e = document.getElementById('w');"
              " e.style.setProperty('color', 'blue'); return e.style.cssText; })()")
           == "color: blue;");
    assert(computed("w", "color") == "rgb(0, 0, 255)");
}
