// Phase 1264, finding 1264: attribute selectors resolve namespace prefixes
// against their stylesheet and CSSOM drops the explicit empty prefix.
TEST(attribute_selector_namespaces_resolve_and_serialize) {
    using namespace litebird;

    SelectorNamespaces namespaces;
    namespaces.prefixes["p"] = "urn:attributes";
    SelectorList parsed;
    assert(SelectorList::parse("[p|code='x']", parsed, &namespaces));
    assert(!SelectorList::parse("[unknown|code='x']", parsed, &namespaces));
    assert(serialize_selector_attribute_values("[|code='x']", &namespaces) == "[code=\"x\"]");

    TestPage page;
    page.load("<!doctype html><html><head><style>"
              "@namespace svg url(http://www.w3.org/2000/svg);"
              "@namespace xlink url(http://www.w3.org/1999/xlink);"
              "svg|a[xlink|href='#target'] { color: rgb(12, 34, 56); }"
              "[xlink|href] { background-color: rgb(21, 43, 65); }"
              "[*|href] { font-size: 17px; }"
              "[|href] { line-height: 19px; }"
              "</style></head><body><svg><a id='namespaced' xlink:href='#target'></a>"
              "<a id='plain' href='#target'></a></svg></body></html>");
    JsInterpreter& js = page.js;
    assert(js.eval("document.styleSheets[0].cssRules.length").to_string() == "6");
    assert(js.eval("document.styleSheets[0].cssRules[2].selectorText").to_string() ==
           "svg|a[xlink|href=\"#target\"]");
    assert(js.eval("document.styleSheets[0].cssRules[5].selectorText").to_string() == "[href]");
    assert(js.eval("getComputedStyle(document.querySelector('#namespaced')).color").to_string() == "rgb(12, 34, 56)");
    assert(js.eval("getComputedStyle(document.querySelector('#namespaced')).backgroundColor").to_string() ==
           "rgb(21, 43, 65)");
    assert(js.eval("getComputedStyle(document.querySelector('#namespaced')).fontSize").to_string() == "17px");
    assert(js.eval("getComputedStyle(document.querySelector('#namespaced')).lineHeight").to_string() == "normal");
    assert(js.eval("getComputedStyle(document.querySelector('#plain')).color").to_string() != "rgb(12, 34, 56)");
    assert(js.eval("getComputedStyle(document.querySelector('#plain')).backgroundColor").to_string() !=
           "rgb(21, 43, 65)");
    assert(js.eval("getComputedStyle(document.querySelector('#plain')).fontSize").to_string() == "17px");
    assert(js.eval("getComputedStyle(document.querySelector('#plain')).lineHeight").to_string() == "19px");

    js.eval("document.styleSheets[0].cssRules[3].selectorText = \"[xlink|href='#target']\"");
    assert(js.eval("document.styleSheets[0].cssRules[3].selectorText").to_string() ==
           "[xlink|href=\"#target\"]");
    assert(js.eval("getComputedStyle(document.querySelector('#namespaced')).backgroundColor").to_string() ==
           "rgb(21, 43, 65)");
}
