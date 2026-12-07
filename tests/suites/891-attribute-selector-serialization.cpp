// Phase 891, finding 891: CSSOM writes attribute values as strings without
// changing the selector used for matching.
TEST(attribute_selector_values_are_serialized_as_strings) {
    using namespace litebird;
    // The lexical pass must not treat a bracket in a string, comment, or
    // escaped identifier as an attribute selector.
    assert(serialize_selector_attribute_values(":not([a='x']):is([b=foo], [c~=bar i])") ==
           ":not([a=\"x\"]):is([b=\"foo\"], [c~=\"bar\" i])");
    assert(serialize_selector_attribute_values("[*|lang='en'][|x=foo][ns|x='v']") ==
           "[*|lang=\"en\"][|x=\"foo\"][ns|x=\"v\"]");
    assert(serialize_selector_attribute_values("[a='a\"b'][b='a\\'b'][c='\\41 BC']") ==
           "[a=\"a\\\"b\"][b=\"a'b\"][c=\"ABC\"]");
    assert(serialize_selector_attribute_values("[a=\\31 a][b='a]b'][c='\\a x']") ==
           "[a=\"1a\"][b=\"a]b\"][c=\"\\a x\"]");
    assert(serialize_selector_attribute_values(":unknown('[a=foo]') /* [b=bar] */ .\\[x [present]") ==
           ":unknown('[a=foo]') /* [b=bar] */ .\\[x [present]");
    assert(serialize_selector_attribute_values("[broken='not closed]") == "[broken='not closed]");

    TestPage page;
    page.load("<!doctype html><html><head><style>"
              "[data-x='one'] { color: red; } "
              "@media screen { :not([data-other='two']) { background-color: blue; } }"
              "</style></head><body><div data-x='one'></div></body></html>");
    JsInterpreter& js = page.js;
    assert(js.eval("var sheet = document.styleSheets[0]; var r = sheet.cssRules[0]; r.selectorText").to_string() == "[data-x=\"one\"]");
    assert(js.eval("r.cssText").to_string() == "[data-x=\"one\"] { color: red; }");
    assert(js.eval("sheet.cssRules[1].cssRules[0].selectorText").to_string() == ":not([data-other=\"two\"])");
    assert(js.eval("document.querySelectorAll(r.selectorText).length").to_string() == "1");
    assert(js.eval("getComputedStyle(document.querySelector('div')).color").to_string() == "rgb(255, 0, 0)");
    js.eval("r.selectorText = \"[data-x='two']\"");
    assert(js.eval("r.selectorText").to_string() == "[data-x=\"two\"]");
    assert(js.eval("r.cssText").to_string() == "[data-x=\"two\"] { color: red; }");
    assert(js.eval("document.querySelectorAll(r.selectorText).length").to_string() == "0");
    assert(js.eval("getComputedStyle(document.querySelector('div')).color").to_string() != "rgb(255, 0, 0)");
    js.eval("sheet.insertRule('[data-x=one] { color: green; }', 0)");
    // Chromium quotes identifiers; jsdom 31 preserves them.
    assert(js.eval("sheet.cssRules[0].selectorText").to_string() == "[data-x=\"one\"]");
    assert(js.eval("sheet.cssRules[0].cssText").to_string() == "[data-x=\"one\"] { color: green; }");
}
