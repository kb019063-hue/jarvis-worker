// Phase 1256, finding 1256: CSSStyleRule.style is [SameObject], including
// after edits, GC, sheet changes and removal of the rule that owns it.
TEST(a_rule_keeps_its_style_collection) {
    TestPage page;
    page.load("<!doctype html><html><head><style id='sheet'>"
              ".a { color: red; width: 10px; } .b { height: 20px; }"
              "</style></head><body></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };
    const std::string setup =
        "var sheet = document.getElementById('sheet').sheet;"
        " var rule = sheet.cssRules[0]; var style = rule.style;";
    assert(ask(setup + "return style === rule.style;") == "true");
    assert(ask(setup +
               "style.setProperty('opacity', '0.5');"
               " return [style === rule.style, rule.style.length, rule.style.item(2)].join('|');") ==
           "true|3|opacity");
    assert(ask(setup +
               "rule.style.cssText = 'height: 7px; color: blue;';"
               " return [style === rule.style, style.length, style.item(0), style[1],"
               " String(style[2])].join('|');") == "true|2|height|color|undefined");
    assert(ask(setup +
               "var other = sheet.cssRules[1].style;"
               " gc(); return [style === rule.style, style !== other].join('|');") == "true|true");
    assert(ask(setup +
               "sheet.insertRule('.c { width: 8px; }', 0);"
               " return [style === rule.style, style === sheet.cssRules[1].style].join('|');") ==
           "true|true");
    assert(ask("var sheet = document.getElementById('sheet').sheet;"
               " var rule = sheet.cssRules[1], style = rule.style;"
               " sheet.deleteRule(1); gc(); style.setProperty('width', '9px');"
               " return [style === rule.style, rule.style.getPropertyValue('width')].join('|');") ==
           "true|9px");
}
