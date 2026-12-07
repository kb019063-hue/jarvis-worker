// Phase 875, finding 875: Chromium 158 and jsdom 31 agree that an empty
// CSSStyleRule is written with one space inside its braces, whether it came
// from a sheet, insertRule, or a CSSStyleDeclaration write.
TEST(empty_style_rule_has_one_space) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>"
              "p{} div { } em { /* comment */ } strong { color: red; } "
              "aside { imaginary-property: 2px; } "
              "@media screen { span { } b { color: blue; } }"
              "</style></head><body><p>hello</p></body></html>");
    JsInterpreter& js = page.js;
    assert(js.eval("var rs = document.styleSheets[0].cssRules; rs[0].cssText").to_string() == "p { }");
    assert(js.eval("rs[1].cssText").to_string() == "div { }");
    assert(js.eval("rs[2].cssText").to_string() == "em { }");
    assert(js.eval("rs[3].cssText").to_string() == "strong { color: red; }");
    assert(js.eval("rs[4].cssText").to_string() == "aside { }");
    assert(js.eval("rs[5].cssRules[0].cssText").to_string() == "span { }");
    assert(js.eval("rs[5].cssRules[1].cssText").to_string() == "b { color: blue; }");

    js.eval("var r = rs[0]; r.style.setProperty('color', 'red')");
    assert(js.eval("r.cssText").to_string() == "p { color: red; }");
    js.eval("r.style.removeProperty('color')");
    assert(js.eval("r.cssText").to_string() == "p { }");
    js.eval("r.style.cssText = 'color: blue'");
    assert(js.eval("r.cssText").to_string() == "p { color: blue; }");
    js.eval("r.style.cssText = ''");
    assert(js.eval("r.cssText").to_string() == "p { }");
    js.eval("document.styleSheets[0].insertRule('article {}', 0)");
    assert(js.eval("document.styleSheets[0].cssRules[0].cssText").to_string() == "article { }");
}
