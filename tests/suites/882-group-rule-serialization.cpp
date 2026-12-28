// Phase 882: jsdom 31.0.0 and Chromium 158 agree on these group strings.
// A nested group's own lines are not re-indented by its parent. Keyframes
// differ between the references and are deliberately outside this suite.
TEST(group_rule_serialization) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>"
              "@media print {}"
              "@media screen { p { color: red } div { color: blue } }"
              "@media print { @media screen { p { color: red } } }"
              "@container (min-width: 10px) { p { color: red } }"
              "@container (min-width: 10px) {}"
              "</style></head><body><p>text</p></body></html>");
    assert(page.js.eval("document.styleSheets[0].cssRules[0].cssText").to_string() == "@media print {\n}");
    assert(page.js.eval("document.styleSheets[0].cssRules[1].cssText").to_string() ==
           "@media screen {\n  p { color: red; }\n  div { color: blue; }\n}");
    assert(page.js.eval("document.styleSheets[0].cssRules[2].cssText").to_string() ==
           "@media print {\n  @media screen {\n  p { color: red; }\n}\n}");
    assert(page.js.eval("document.styleSheets[0].cssRules[2].cssRules[0].cssText").to_string() ==
           "@media screen {\n  p { color: red; }\n}");
    assert(page.js.eval("document.styleSheets[0].cssRules[3].cssText").to_string() ==
           "@container (min-width: 10px) {\n  p { color: red; }\n}");
    assert(page.js.eval("document.styleSheets[0].cssRules[4].cssText").to_string() ==
           "@container (min-width: 10px) {\n}");
    page.js.eval("document.styleSheets[0].insertRule('@media print { em { color: blue } }', 0)");
    assert(page.js.eval("document.styleSheets[0].cssRules[0].cssText").to_string() ==
           "@media print {\n  em { color: blue; }\n}");
    page.js.eval("document.styleSheets[0].cssRules[0].cssRules[0].style.color = 'red'");
    assert(page.js.eval("document.styleSheets[0].cssRules[0].cssText").to_string() ==
           "@media print {\n  em { color: red; }\n}");
}
