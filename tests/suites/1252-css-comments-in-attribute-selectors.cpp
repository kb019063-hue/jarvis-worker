// Phase 1252, finding 1252: CSS comments separate selector tokens without
// becoming whitespace, and CSSOM serialization removes the comments.
TEST(css_comments_inside_attribute_selectors_are_ignored) {
    using namespace litebird;

    assert(serialize_selector_attribute_values("[data-x/**/='v']") == "[data-x=\"v\"]");
    assert(serialize_selector_attribute_values("[data-x /* name */ = /* value */ 'v' /* flag */ i]") ==
           "[data-x=\"v\" i]");
    assert(serialize_selector_attribute_values("[data-x='v'/**/i]") == "[data-x=\"v\" i]");
    assert(serialize_selector_attribute_values("[data-x='a/*literal*/b']") ==
           "[data-x=\"a/*literal*/b\"]");
    assert(serialize_selector_attribute_values("div/**/.x") == "div.x");
    assert(serialize_selector_attribute_values("div/*comment*/ .x") == "div .x");
    assert(serialize_selector_attribute_values(":is([data-x/**/='v'], .x)") ==
           ":is([data-x=\"v\"], .x)");

    SelectorList parsed;
    assert(SelectorList::parse("[data-x/**/='v']", parsed));
    assert(SelectorList::parse("div/**/.x", parsed));
    assert(SelectorList::parse("div/*comment*/ .x", parsed));
    assert(!SelectorList::parse("[data-/*split*/x='v']", parsed));
    assert(!SelectorList::parse("div/**/span", parsed));

    TestPage page;
    page.load("<!doctype html><html><head></head><body><div id='root'><span id='target' class='x' data-x='v' data-attr='a/*literal*/b'></span><span id='upper' class='x' data-x='V'></span></div></body></html>");
    JsInterpreter& js = page.js;
    assert(js.eval("document.querySelectorAll(\"[data-x/**/='v']\").length").to_string() == "1");
    assert(js.eval("document.querySelectorAll(\"[data-x /*name*/ = /*value*/ 'v' /*flag*/ i]\").length").to_string() == "2");
    assert(js.eval("document.querySelectorAll(\"[data-x='v'/**/i]\").length").to_string() == "2");
    assert(js.eval("document.querySelectorAll(\"[data-attr='a/*literal*/b']\").length").to_string() == "1");
    assert(js.eval("document.querySelectorAll('div/**/.x').length").to_string() == "0");
    assert(js.eval("document.querySelectorAll('div/*comment*/ .x').length").to_string() == "2");
    assert(js.eval("(()=>{try{document.querySelectorAll('[data-/*split*/x=\\\"v\\\"]');return 'accepted'}catch(e){return e.name}})()").to_string() == "SyntaxError");

    js.eval("var style = document.createElement('style');"
            "style.textContent = '[data-x/*name*/=/*value*/\"v\"/*tail*/] { color: rgb(11, 12, 13); }';"
            "document.head.appendChild(style);");
    assert(js.eval("style.sheet.cssRules[0].selectorText").to_string() == "[data-x=\"v\"]");
    assert(js.eval("style.sheet.cssRules[0].cssText").to_string() ==
           "[data-x=\"v\"] { color: rgb(11, 12, 13); }");
    assert(js.eval("getComputedStyle(document.querySelector('#target')).color").to_string() == "rgb(11, 12, 13)");

    js.eval("style.textContent = '/* prefix */ [data-x/**/=\"v\"] /* suffix */ { color: rgb(11, 12, 13); }';");
    assert(js.eval("style.sheet.cssRules[0].selectorText").to_string() == "[data-x=\"v\"]");
    assert(js.eval("style.sheet.cssRules[0].cssText").to_string() ==
           "[data-x=\"v\"] { color: rgb(11, 12, 13); }");
}
