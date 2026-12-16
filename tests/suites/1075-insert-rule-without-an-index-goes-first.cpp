// Phase 1075: `insertRule` with no index inserts at 0, as CSSOM gives the
// index a default of 0 (Chromium 158 and jsdom 31 agree). Before the phase the
// rule was appended. An explicit index is unchanged.
TEST(insert_rule_without_an_index_goes_first) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>p{color:red}</style></head>"
              "<body><p>test</p></body></html>");
    JsInterpreter& js = page.js;
    js.eval("var sheet = document.styleSheets[0];");
    // No index: the new rule is first, and the old one follows it.
    assert(js.eval("sheet.insertRule('q{color:blue}')").to_string() == "0");
    assert(js.eval("sheet.cssRules.length").to_string() == "2");
    assert(js.eval("sheet.cssRules[0].selectorText").to_string() == "q");
    assert(js.eval("sheet.cssRules[1].selectorText").to_string() == "p");
    // A second rule with no index is first again: the newest is always at 0.
    assert(js.eval("sheet.insertRule('r{color:green}')").to_string() == "0");
    assert(js.eval("sheet.cssRules[0].selectorText + sheet.cssRules[1].selectorText + sheet.cssRules[2].selectorText").to_string() == "rqp");
    // An explicit index is where it was asked to go.
    assert(js.eval("sheet.insertRule('s{color:black}', 1)").to_string() == "1");
    assert(js.eval("sheet.cssRules[1].selectorText").to_string() == "s");
    // An index past the end is still an error, and nothing is inserted.
    assert(js.eval("(function () { try { sheet.insertRule('t{}', 9); return 'ok'; } catch (e) { return e.name; } })()").to_string() == "IndexSizeError");
    assert(js.eval("sheet.cssRules.length").to_string() == "4");
    // Inside a group rule the default is the same.
    js.eval("sheet.insertRule('@media all { a { color: red } }', 0); var group = sheet.cssRules[0];");
    assert(js.eval("group.insertRule('b{color:red}')").to_string() == "0");
    assert(js.eval("group.cssRules[0].selectorText").to_string() == "b");
    // An `@import` with no index goes to 0 like every other rule, and is a
    // rule of the sheet now (task 947): Chromium 158 answers 0 and puts it in
    // front of the style rules it could not have followed. The bridge that
    // sent it to the end is gone with the rest of the engine's reason for it.
    assert(js.eval("sheet.insertRule('@import url(x.css);')").to_string() == "0");
    assert(js.eval("sheet.cssRules[0].constructor.name").to_string() == "CSSImportRule");
    assert(js.eval("sheet.insertRule('@import url(y.css);', undefined)").to_string() == "0");
    assert(js.eval("sheet.cssRules[0].href + sheet.cssRules[1].href").to_string() == "y.cssx.css");
    // Behind anything but an import it is still refused by position: the two
    // imports are at 0 and 1, the `@media` rule is at 2.
    assert(js.eval("sheet.cssRules[2].constructor.name").to_string() == "CSSMediaRule");
    assert(js.eval("(function () { try { sheet.insertRule('@import url(z.css);', 3); return 'ok'; } catch (e) { return e.name; } })()").to_string() == "HierarchyRequestError");
    // An empty sheet: the one rule is at 0 either way.
    js.eval("var empty = new CSSStyleSheet();");
    assert(js.eval("empty.insertRule('p{}')").to_string() == "0");
    assert(js.eval("empty.cssRules.length").to_string() == "1");
}
