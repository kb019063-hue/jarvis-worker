// Phase 1176: CSSGroupingRule owns the shared rule-list members, and concrete
// group rules inherit them rather than defining copies of their own.
TEST(css_grouping_rule_members_are_inherited) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>"
              "p{}"
              "@media print { i{} }"
              "@supports (display: grid) { b{} }"
              "@container (min-width: 1px) { em{} }"
              "@layer theme { strong{} }"
              "</style></head><body></body></html>");
    JsInterpreter& js = page.js;
    auto read = [&](const char* expression) { return js.eval(expression).to_string(); };

    assert(read("Object.getPrototypeOf(CSSStyleRule.prototype) === CSSGroupingRule.prototype") == "true");
    assert(read("Object.getPrototypeOf(CSSMediaRule.prototype) === CSSGroupingRule.prototype") == "true");
    assert(read("Object.getPrototypeOf(CSSSupportsRule.prototype) === CSSGroupingRule.prototype") == "true");
    assert(read("Object.getPrototypeOf(CSSContainerRule.prototype) === CSSGroupingRule.prototype") == "true");
    assert(read("Object.getPrototypeOf(CSSLayerBlockRule.prototype) === CSSGroupingRule.prototype") == "true");
    assert(read("Object.prototype.hasOwnProperty.call(CSSGroupingRule.prototype, 'cssRules')") == "true");
    assert(read("Object.prototype.hasOwnProperty.call(CSSGroupingRule.prototype, 'rules')") == "true");
    assert(read("Object.prototype.hasOwnProperty.call(CSSGroupingRule.prototype, 'insertRule')") == "true");
    assert(read("Object.prototype.hasOwnProperty.call(CSSGroupingRule.prototype, 'deleteRule')") == "true");

    assert(read("var rs = document.styleSheets[0].cssRules; rs[0] instanceof CSSGroupingRule") == "true");
    assert(read("rs[1] instanceof CSSGroupingRule") == "true");
    assert(read("rs[2] instanceof CSSGroupingRule") == "true");
    assert(read("rs[3] instanceof CSSGroupingRule") == "true");
    assert(read("rs[4] instanceof CSSGroupingRule") == "true");
    assert(read("rs[0].insertRule === CSSGroupingRule.prototype.insertRule") == "true");
    assert(read("rs[1].insertRule === CSSGroupingRule.prototype.insertRule") == "true");
    assert(read("rs[2].insertRule === CSSGroupingRule.prototype.insertRule") == "true");
    assert(read("rs[3].insertRule === CSSGroupingRule.prototype.insertRule") == "true");
    assert(read("rs[4].insertRule === CSSGroupingRule.prototype.insertRule") == "true");
    assert(read("rs[0].deleteRule === CSSGroupingRule.prototype.deleteRule") == "true");
    assert(read("rs[1].deleteRule === CSSGroupingRule.prototype.deleteRule") == "true");
    assert(read("rs[2].deleteRule === CSSGroupingRule.prototype.deleteRule") == "true");
    assert(read("rs[3].deleteRule === CSSGroupingRule.prototype.deleteRule") == "true");
    assert(read("rs[4].deleteRule === CSSGroupingRule.prototype.deleteRule") == "true");
    assert(read("var ps = [CSSStyleRule.prototype, CSSMediaRule.prototype,"
                "CSSSupportsRule.prototype, CSSContainerRule.prototype, CSSLayerBlockRule.prototype];"
                "var ks = ['cssRules', 'rules', 'insertRule', 'deleteRule']; var inherited = true;"
                "for (var i = 0; i < ps.length; i++) for (var j = 0; j < ks.length; j++)"
                "  if (Object.prototype.hasOwnProperty.call(ps[i], ks[j])) inherited = false;"
                "inherited") == "true");

    // The inherited members still operate on the concrete rule's child list.
    assert(read("var media = document.styleSheets[0].cssRules[1];"
                "media.insertRule('q{}', 0) + ':' + media.cssRules[0].selectorText") == "0:q");
    assert(read("media.deleteRule(0); media.cssRules.length") == "1");
    assert(read("var style = document.styleSheets[0].cssRules[0];"
                "style.insertRule('span{}', 0) + ':' + style.cssRules[0].selectorText") == "0:span");
    assert(read("style.deleteRule(0); style.cssRules.length") == "0");
}
