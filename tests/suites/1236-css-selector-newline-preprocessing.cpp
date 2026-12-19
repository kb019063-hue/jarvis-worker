// Phase 1236, finding 1236: CSS Syntax preprocessing is shared by selector
// parsing and the CSSStyleRule selector serializer.
TEST(css_selector_newlines_are_preprocessed_before_parsing_and_serializing) {
    using namespace litebird;

    const std::string crlf = std::string("[data-x=\"a\\") + "\r\n" + "b\"]";
    const std::string cr = std::string("[data-x=\"a\\") + "\r" + "b\"]";
    const std::string form_feed = std::string("[data-x=\"a\\") + "\f" + "b\"]";
    assert(serialize_selector_attribute_values(crlf) == "[data-x=\"ab\"]");
    assert(serialize_selector_attribute_values(cr) == "[data-x=\"ab\"]");
    assert(serialize_selector_attribute_values(form_feed) == "[data-x=\"ab\"]");
    const std::string null_code_point = std::string("[data-x='a") + '\0' + "b']";
    assert(serialize_selector_attribute_values(null_code_point) ==
           std::string("[data-x=\"a") + "\xef\xbf\xbd" + "b\"]");

    SelectorList parsed;
    assert(SelectorList::parse(crlf, parsed));

    TestPage page;
    page.load("<!doctype html><html><head></head><body><div id='target' data-x='ab'></div></body></html>");
    JsInterpreter& js = page.js;
    js.eval("var style = document.createElement('style');"
            "var css = '[data-x=\"a' + String.fromCharCode(92) + "
            "String.fromCharCode(13, 10) + 'b\"] { color: rgb(7, 8, 9) }';"
            "style.textContent = css; document.head.appendChild(style);");
    assert(js.eval("style.sheet.cssRules.length").to_string() == "1");
    assert(js.eval("style.sheet.cssRules[0].selectorText").to_string() == "[data-x=\"ab\"]");
    assert(js.eval("style.sheet.cssRules[0].cssText").to_string() ==
           "[data-x=\"ab\"] { color: rgb(7, 8, 9); }");
    assert(js.eval("document.querySelector('#target').matches(style.sheet.cssRules[0].selectorText)").to_string() == "true");
    assert(js.eval("getComputedStyle(document.querySelector('#target')).color").to_string() == "rgb(7, 8, 9)");
}
