// Phase 1000's return of 15 December 2026 (the Lander's note 7759833802): a
// `cssText` held `background-position: ;` -- a declaration with no value -- on
// fifty lines of Junco's neighbour page, where no `var()` was in play. A layer
// the declaration named no component of leaves a hole in the stored lists, and
// the hole was written out as an empty declaration. The browser writes an empty
// value only where a `var()` was substituted.
//
// The shapes below are the ones the return named: a shorthand of two or more
// layers followed by `background-image` written as `none`, as `none, none`, or
// removed, and `background: red` followed by a list in `background-repeat` or
// `background-position`; and a hole in each of the other components.
TEST(no_csstext_declaration_is_empty_beside_a_layer_that_named_no_component) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><div id='host'></div></body></html>");
    JsInterpreter& js = page.js;
    js.eval("var e=document.getElementById('host');"
            "function text(setup){ e.removeAttribute('style'); setup(); return e.style.cssText; }");

    const char* const cases[] = {
        "e.style.background='red'; e.style.backgroundRepeat='no-repeat, repeat-x';",
        "e.style.background='red'; e.style.backgroundPosition='left top, right bottom';",
        "e.style.background='none, red'; e.style.backgroundImage='none';",
        "e.style.background='none, red'; e.style.backgroundImage='none, none';",
        "e.style.background='url(a.png), blue'; e.style.backgroundImage='none';",
        "e.style.background='url(a.png), blue'; e.style.removeProperty('background-image');",
        "e.style.background='url(a.png), red'; e.style.removeProperty('background-position');",
        "e.style.background='url(a.png), red'; e.style.removeProperty('background-size');",
        "e.style.background='url(a.png) no-repeat right bottom / cover, linear-gradient(red, blue) fixed, blue'",
    };
    for (const char* setup : cases) {
        const std::string css = js.eval(std::string("text(function(){ ") + setup + " })").to_string();
        // No declaration of the text is `name: ;` -- a name followed by nothing.
        assert(css.find(": ;") == std::string::npos);
    }
    // A custom property with no value *is* a value (CSS Variables 1 §2), and an
    // empty value a `var()` substituted is written as such: both stand.
    // (`setProperty('--x','')` removes it, as CSSOM says; the attribute is how
    // an empty custom property is written.)
    js.eval("e.setAttribute('style','--x: ')");
    assert(js.eval("e.style.cssText").to_string() == "--x: ;");
    js.eval("e.removeAttribute('style'); e.style.background='var(--b, red)'; e.style.backgroundRepeat='no-repeat, repeat-x'");
    assert(js.eval("e.style.cssText").to_string().find(": ;") == std::string::npos);
}
