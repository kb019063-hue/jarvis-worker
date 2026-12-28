// Phase 1176: CSSGroupingRule owns the common group-rule API. Condition rules
// inherit through CSSConditionRule; CSSStyleRule keeps its browser-specific API.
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

    // CSSOM's concrete inheritance chain includes CSSConditionRule for the
    // three rules that carry conditionText.
    assert(read("Object.getPrototypeOf(CSSStyleRule.prototype) === CSSRule.prototype") == "true");
    assert(read("Object.getPrototypeOf(CSSMediaRule.prototype) === CSSConditionRule.prototype") == "true");
    assert(read("Object.getPrototypeOf(CSSSupportsRule.prototype) === CSSConditionRule.prototype") == "true");
    assert(read("Object.getPrototypeOf(CSSContainerRule.prototype) === CSSConditionRule.prototype") == "true");
    assert(read("Object.getPrototypeOf(CSSConditionRule.prototype) === CSSGroupingRule.prototype") == "true");
    assert(read("Object.getPrototypeOf(CSSLayerBlockRule.prototype) === CSSGroupingRule.prototype") == "true");

    assert(read("Object.prototype.hasOwnProperty.call(CSSGroupingRule.prototype, 'cssRules')") == "true");
    assert(read("Object.prototype.hasOwnProperty.call(CSSGroupingRule.prototype, 'insertRule')") == "true");
    assert(read("Object.prototype.hasOwnProperty.call(CSSGroupingRule.prototype, 'deleteRule')") == "true");
    assert(read("Object.prototype.hasOwnProperty.call(CSSGroupingRule.prototype, 'rules')") == "false");
    assert(read("Object.prototype.hasOwnProperty.call(CSSConditionRule.prototype, 'conditionText')") == "true");

    assert(read("var rs = document.styleSheets[0].cssRules; rs[0] instanceof CSSGroupingRule") == "false");
    assert(read("rs[1] instanceof CSSGroupingRule") == "true");
    assert(read("rs[2] instanceof CSSGroupingRule") == "true");
    assert(read("rs[3] instanceof CSSGroupingRule") == "true");
    assert(read("rs[4] instanceof CSSGroupingRule") == "true");
    assert(read("rs[0].insertRule === CSSGroupingRule.prototype.insertRule") == "false");
    assert(read("rs[1].insertRule === CSSGroupingRule.prototype.insertRule") == "true");
    assert(read("rs[2].insertRule === CSSGroupingRule.prototype.insertRule") == "true");
    assert(read("rs[3].insertRule === CSSGroupingRule.prototype.insertRule") == "true");
    assert(read("rs[4].insertRule === CSSGroupingRule.prototype.insertRule") == "true");
    assert(read("rs[1].deleteRule === CSSGroupingRule.prototype.deleteRule") == "true");
    assert(read("rs[2].deleteRule === CSSGroupingRule.prototype.deleteRule") == "true");
    assert(read("rs[3].deleteRule === CSSGroupingRule.prototype.deleteRule") == "true");
    assert(read("rs[4].deleteRule === CSSGroupingRule.prototype.deleteRule") == "true");
    assert(read("Object.prototype.hasOwnProperty.call(CSSStyleRule.prototype, 'insertRule')") == "true");
    assert(read("Object.prototype.hasOwnProperty.call(CSSStyleRule.prototype, 'deleteRule')") == "true");
    assert(read("!Object.prototype.hasOwnProperty.call(CSSMediaRule.prototype, 'insertRule') &&"
                "!Object.prototype.hasOwnProperty.call(CSSSupportsRule.prototype, 'insertRule') &&"
                "!Object.prototype.hasOwnProperty.call(CSSContainerRule.prototype, 'insertRule') &&"
                "!Object.prototype.hasOwnProperty.call(CSSLayerBlockRule.prototype, 'insertRule')") == "true");
    assert(read("!Object.prototype.hasOwnProperty.call(CSSMediaRule.prototype, 'conditionText') &&"
                "!Object.prototype.hasOwnProperty.call(CSSSupportsRule.prototype, 'conditionText') &&"
                "!Object.prototype.hasOwnProperty.call(CSSContainerRule.prototype, 'conditionText')") == "true");

    // The inherited members still operate on the concrete rule's child list.
    assert(read("var media = document.styleSheets[0].cssRules[1];"
                "media.insertRule('q{}', 0) + ':' + media.cssRules[0].selectorText") == "0:q");
    assert(read("media.deleteRule(0); media.cssRules.length") == "1");
    assert(read("var style = document.styleSheets[0].cssRules[0];"
                "style.insertRule('span{}', 0) + ':' + style.cssRules[0].selectorText") == "0:span");
    assert(read("style.deleteRule(0); style.cssRules.length") == "0");
}
