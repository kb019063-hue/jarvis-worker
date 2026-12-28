// Phase 1109: a group rule is a rule of the sheet, holding rules of its own.
// `@supports`, `@layer` and `@container` were flattened into the parent's list
// before this phase -- an `@supports` block's rules were the sheet's own -- so
// `cssRules[0]` was the `p` inside it and the group had no object at all.
// What the row's "Still open" named is what this covers: the `@keyframes`
// serialization and the group-rule object models for `@supports` and `@layer`
// (the `@media`/`@container` text was Phase 882's). Every string here is
// Chromium 158's, asked of the reference on the pages `g`, `g2` and `g3` in
// this phase's write-up, and jsdom 31.0.0 has no CDDL for the layer rules at
// all, so the reference is Chromium alone and the write-up says so.
TEST(a_group_rule_is_a_rule_of_its_own) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head></head><body><div id=h></div></body></html>");
    JsInterpreter& js = page.js;
    js.eval("var s = document.createElement('style');"
            "document.head.appendChild(s);"
            "function first(text) { s.textContent = text; return s.sheet.cssRules[0]; }");
    auto read = [&](const char* expression) { return js.eval(expression).to_string(); };

    // ---- @supports is a CSSSupportsRule with its own cssRules -------------
    assert(read("first('@supports (display: grid) { p { color: red } }').type") == "12");
    assert(read("first('@supports (display: grid) { p { color: red } }').constructor.name") ==
           "CSSSupportsRule");
    assert(read("first('@supports (display: grid) { p { color: red } }').cssRules.length") == "1");
    assert(read("first('@supports (display: grid) { p { color: red } }').cssRules[0].selectorText") == "p");
    // The condition text is the prelude, and the text is CSSOM's: two-space
    // indent per line, the closing brace on a line of its own.
    assert(read("first('@supports (display: grid) { p { color: red } }').conditionText") ==
           "(display: grid)");
    assert(read("first('@supports (display: grid) { p { color: red } }').cssText") ==
           "@supports (display: grid) {\n  p { color: red; }\n}");
    // An empty one is the prelude and the two braces, with no line inside.
    assert(read("first('@supports not (display: grid) { }').cssText") ==
           "@supports not (display: grid) {\n}");
    // `not` is part of the condition, as written.
    assert(read("first('@supports not (display: grid) { }').conditionText") == "not (display: grid)");

    // ---- @layer has two forms, and each is a rule ------------------------
    // The block form: a CSSLayerBlockRule, named or not, with its children.
    assert(read("first('@layer base { p { color: red } }').constructor.name") == "CSSLayerBlockRule");
    assert(read("first('@layer base { p { color: red } }').name") == "base");
    assert(read("first('@layer base { p { color: red } }').cssRules.length") == "1");
    assert(read("first('@layer base { p { color: red } }').cssText") ==
           "@layer base {\n  p { color: red; }\n}");
    // With no name the rule is the same kind and its name is empty.
    assert(read("first('@layer { p { color: red } }').constructor.name") == "CSSLayerBlockRule");
    assert(read("first('@layer { p { color: red } }').name") == "");
    assert(read("first('@layer { p { color: red } }').cssText") == "@layer {\n  p { color: red; }\n}");
    // The statement form is no block: a CSSLayerStatementRule with a name list.
    assert(read("first('@layer a, b;').constructor.name") == "CSSLayerStatementRule");
    assert(read("first('@layer a, b;').nameList.length") == "2");
    assert(read("first('@layer a, b;').nameList[0] + ',' + first('@layer a, b;').nameList[1]") == "a,b");
    assert(read("first('@layer a, b;').cssText") == "@layer a, b;");

    // ---- @keyframes: one frame per line, and `from`/`to` are percentages --
    // CSSOM 6.4.10 makes a keyframe's keyText its percentage: `from` reads
    // back `0%`, and the block writes each frame on a line of its own.
    assert(read("first('@keyframes k { from { opacity: 0 } to { opacity: 1 } }').cssRules[0].keyText") ==
           "0%");
    assert(read("first('@keyframes k { from { opacity: 0 } to { opacity: 1 } }').cssRules[1].keyText") ==
           "100%");
    assert(read("first('@keyframes k { from { opacity: 0 } to { opacity: 1 } }').cssText") ==
           "@keyframes k { \n  0% { opacity: 0; }\n  100% { opacity: 1; }\n}");
    // An empty block has no line inside it.
    assert(read("first('@keyframes k { }').cssText") == "@keyframes k { \n}");
    // An empty frame is one space in the braces.
    assert(read("first('@keyframes k { 0%{} 100%{} }').cssText") ==
           "@keyframes k { \n  0% { }\n  100% { }\n}");
    // `50.5%` keeps the text it was written with, and a list keeps its order.
    assert(read("first('@keyframes k { 0%, 50.5% { opacity: 0 } }').cssRules[0].keyText") == "0%, 50.5%");
    // The at-keyword is written back as it was.
    assert(read("first('@-webkit-keyframes k { from { opacity: 0 } }').cssText") ==
           "@-webkit-keyframes k { \n  0% { opacity: 0; }\n}");
    // A name the page quoted is serialized as an identifier, space escaped.
    assert(read("first('@keyframes \"quoted name\" { 0% { opacity: 0 } }').cssText") ==
           "@keyframes quoted\\ name { \n  0% { opacity: 0; }\n}");

    // ---- a group inside a group, and the sheet's own count ----------------
    // The nesting is the object model's: each level is a rule in its parent's
    // list, and the sheet holds one rule where it held the flattened two.
    assert(read("first('@supports (display: grid) { @layer a { p { color: red } } }').cssRules[0]"
                ".constructor.name") == "CSSLayerBlockRule");
    assert(read("first('@supports (display: grid) { @layer a { p { color: red } } }').cssRules[0]"
                ".cssRules[0].selectorText") == "p");
    assert(read("s.textContent = '@supports (display: grid) { p { color: red } q { color: blue } }';"
                "s.sheet.cssRules.length") == "1");
    // A style rule holds a `cssRules` of its own now (CSSOM 6.4.7): empty,
    // because a nested style rule is not parsed.
    assert(read("first('@layer a { p { color: red } }').cssRules[0].cssRules.length") == "0");

    // ---- the cascade still looks into both blocks ------------------------
    // The rules inside a `@supports` block and an `@layer` block apply, as
    // they did when the block's rules were the sheet's own. jsdom agrees with
    // Chromium on this and on nothing else in the layer rules.
    page.load("<!doctype html><html><head><style>"
              "@supports (display: grid) { #a { color: rgb(1, 2, 3) } }"
              "@layer base { #b { color: rgb(4, 5, 6) } }"
              "@layer base { @supports (display: grid) { #c { color: rgb(7, 8, 9) } } }"
              "</style></head><body><p id=a>x</p><p id=b>x</p><p id=c>x</p></body></html>");
    assert(js.eval("getComputedStyle(document.getElementById('a')).color").to_string() == "rgb(1, 2, 3)");
    assert(js.eval("getComputedStyle(document.getElementById('b')).color").to_string() == "rgb(4, 5, 6)");
    assert(js.eval("getComputedStyle(document.getElementById('c')).color").to_string() == "rgb(7, 8, 9)");
}
