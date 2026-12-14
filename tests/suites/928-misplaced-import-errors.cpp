// Phase 928: a recognized @import in the wrong place is a hierarchy error,
// but syntax and index errors retain their own precedence.
TEST(misplaced_import_reports_a_hierarchy_error) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>p{color:red}</style></head>"
              "<body><p>test</p></body></html>");
    JsInterpreter& js = page.js;
    js.eval("var sheet = document.styleSheets[0];"
            "function attempt(s, t, i) { try { s.insertRule(t, i); return 'ok'; } catch(e) { return e.name; } }");
    assert(js.eval("attempt(sheet, '@import \"x.css\";', 1)").to_string() == "HierarchyRequestError");
    assert(js.eval("attempt(sheet, '@IMPORT url(x.css);', 1)").to_string() == "HierarchyRequestError");
    assert(js.eval("attempt(sheet, '/*before*/ @import url(\"x.css\") screen; /*after*/', 1)").to_string() == "HierarchyRequestError");
    assert(js.eval("attempt(sheet, '@import \"x.css\"', 1)").to_string() == "HierarchyRequestError");
    assert(js.eval("attempt(sheet, '@import url();', 1)").to_string() == "HierarchyRequestError");
    assert(js.eval("attempt(sheet, '@import \"x.css\" (min-width: 1px);', 1)").to_string() == "HierarchyRequestError");
    assert(js.eval("attempt(sheet, '@import;', 1)").to_string() == "SyntaxError");
    assert(js.eval("attempt(sheet, '@import x;', 1)").to_string() == "SyntaxError");
    assert(js.eval("attempt(sheet, '@import url(foo bar);', 1)").to_string() == "SyntaxError");
    assert(js.eval("attempt(sheet, '@import \"x.css\"; p{}', 1)").to_string() == "SyntaxError");
    assert(js.eval("attempt(sheet, '@import \"x.css\";;', 1)").to_string() == "SyntaxError");
    assert(js.eval("attempt(sheet, '@important \"x.css\";', 1)").to_string() == "SyntaxError");
    assert(js.eval("attempt(sheet, '@import \"x.css\";', 99)").to_string() == "IndexSizeError");
    assert(js.eval("attempt(sheet, '@import;', 99)").to_string() == "IndexSizeError");
    assert(js.eval("sheet.cssRules.length").to_string() == "1");
    assert(js.eval("sheet.cssRules[0].selectorText").to_string() == "p");
    js.eval("sheet.insertRule('@media all {}', 0); var group = sheet.cssRules[0]");
    assert(js.eval("attempt(group, '@import \"x.css\";', 0)").to_string() == "HierarchyRequestError");
    assert(js.eval("attempt(group, '@import;', 0)").to_string() == "SyntaxError");
    assert(js.eval("attempt(group, '@import \"x.css\";', 9)").to_string() == "IndexSizeError");
    assert(js.eval("group.cssRules.length").to_string() == "0");
    js.eval("var constructed = new CSSStyleSheet(); constructed.insertRule('p{}', 0)");
    assert(js.eval("attempt(constructed, '@import \"x.css\";', 1)").to_string() == "SyntaxError");
    assert(js.eval("constructed.cssRules.length").to_string() == "1");
    // A legal import at the front of an ordinary sheet is taken — Chromium
    // 158 counts it (Lander's ins page, #1007) — and the rule stands in the
    // list as itself; loading and CSSImportRule remain separate work.
    assert(js.eval("attempt(sheet, '@import \"x.css\";', 0)").to_string() == "ok");
}
