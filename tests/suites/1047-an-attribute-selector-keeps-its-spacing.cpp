// Phase 1047, finding 1047: the selector text of a CSSStyleRule is the parsed
// selector, not the characters written. A bracket keeps no space of its own, the
// matcher and the value have none between them, a flag follows one space, and a
// presence test is `[name]`. Matching uses the stored selector and is unchanged.
TEST(an_attribute_selector_keeps_its_spacing) {
    using namespace litebird;
    assert(serialize_selector_attribute_values("[ data-x = '1' ]") == "[data-x=\"1\"]");
    assert(serialize_selector_attribute_values("[data-x=\"1\"  I]") == "[data-x=\"1\" i]");
    assert(serialize_selector_attribute_values("[ data-x ]") == "[data-x]");
    assert(serialize_selector_attribute_values("p:not([ data-x ]) [ a|=b ]") == "p:not([data-x]) [a|=\"b\"]");

    TestPage page;
    page.load("<!doctype html><html><head><style>"
              "[ data-x = '1' ] { color: rgb(1, 2, 3); } "
              "p:not([ data-x ]) { color: rgb(4, 5, 6); } "
              "p[ data-x = '2' i ] { font-size: 9px; }"
              "</style></head><body><p data-x='1'>a</p><p data-x='2'>b</p><p>c</p></body></html>");
    JsInterpreter& js = page.js;
    assert(js.eval("document.styleSheets[0].cssRules[0].selectorText").to_string() == "[data-x=\"1\"]");
    assert(js.eval("document.styleSheets[0].cssRules[1].selectorText").to_string() == "p:not([data-x])");
    assert(js.eval("document.styleSheets[0].cssRules[2].selectorText").to_string() == "p[data-x=\"2\" i]");
    assert(js.eval("getComputedStyle(document.querySelectorAll('p')[0]).color").to_string() == "rgb(1, 2, 3)");
    assert(js.eval("getComputedStyle(document.querySelectorAll('p')[1]).fontSize").to_string() == "9px");
    assert(js.eval("getComputedStyle(document.querySelectorAll('p')[2]).color").to_string() == "rgb(4, 5, 6)");
}
