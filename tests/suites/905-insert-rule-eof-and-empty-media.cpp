// Phase 905: EOF closes a CSS block, and an empty media query means all.
TEST(insert_rule_accepts_eof_and_empty_media) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>p { color: green }</style></head>"
              "<body><p>hello</p></body></html>");
    JsInterpreter& js = page.js;
    assert(js.eval("var sheet = document.styleSheets[0]; var p = document.querySelector('p'); "
                   "sheet.insertRule('p { color: red', 1)").to_string() == "1");
    assert(js.eval("sheet.cssRules[1].cssText").to_string() == "p { color: red; }");
    assert(js.eval("getComputedStyle(p).color").to_string() == "rgb(255, 0, 0)");
    assert(js.eval("sheet.insertRule('@media { p { color: blue', 2)").to_string() == "2");
    assert(js.eval("var media = sheet.cssRules[2]; media.media.mediaText").to_string() == "");
    assert(js.eval("media.cssRules.length").to_string() == "1");
    assert(js.eval("media.cssRules[0].selectorText").to_string() == "p");
    assert(js.eval("media.cssText").to_string() == "@media  {\n  p { color: blue; }\n}");
    assert(js.eval("getComputedStyle(p).color").to_string() == "rgb(0, 0, 255)");
    assert(js.eval("media.insertRule('p { color: purple', 1)").to_string() == "1");
    assert(js.eval("media.cssRules[1].parentRule === media").to_string() == "true");
    assert(js.eval("getComputedStyle(p).color").to_string() == "rgb(128, 0, 128)");
    js.eval("media.deleteRule(1)");
    assert(js.eval("getComputedStyle(p).color").to_string() == "rgb(0, 0, 255)");
    assert(js.eval("sheet.insertRule('aside {', 0)").to_string() == "0");
    assert(js.eval("sheet.cssRules[0].cssText").to_string() == "aside { }");
    assert(js.eval("sheet.insertRule('@media{}', 0)").to_string() == "0");
    assert(js.eval("sheet.cssRules[0].cssRules.length").to_string() == "0");
    assert(js.eval("sheet.insertRule('b { color:red } /* tail */', 0)").to_string() == "0");
    assert(js.eval("sheet.insertRule('b { content: \"}\"; color: blue }', 0)").to_string() == "0");
    assert(js.eval("sheet.cssRules[0].style.color").to_string() == "blue");
    assert(js.eval("sheet.cssRules[0].style.content").to_string() == "\"}\"");
    assert(js.eval("sheet.insertRule('i { color: red; /* } */ background: blue }', 0)").to_string() == "0");
    assert(js.eval("sheet.cssRules[0].style.backgroundColor").to_string() == "blue");
    assert(js.eval("sheet.insertRule('em { color: red; /* unclosed', 0)").to_string() == "0");
    assert(js.eval("sheet.cssRules[0].style.color").to_string() == "red");
    js.eval("function failure(t, index) { try { sheet.insertRule(t, index); return 'none'; } catch(e) { return e.name; } }");
    assert(js.eval("failure('p', 0)").to_string() == "SyntaxError");
    assert(js.eval("failure('p; q {}', 0)").to_string() == "SyntaxError");
    assert(js.eval("failure(';p{}', 0)").to_string() == "SyntaxError");
    assert(js.eval("failure('p {} q {}', 0)").to_string() == "SyntaxError");
    assert(js.eval("failure('p {}}', 0)").to_string() == "SyntaxError");
    assert(js.eval("failure('@mediafoo {}', 0)").to_string() == "SyntaxError");
    assert(js.eval("failure('p {', 999)").to_string() == "IndexSizeError");
}
