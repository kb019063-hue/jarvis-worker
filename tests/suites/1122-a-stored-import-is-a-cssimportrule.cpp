// Phase 1122, finding 1122: a stored @import is a CSSImportRule with the
// surface Chromium 158 answers, an import stands only where the rule before
// it is an import, and EOF closes a string or a url() function.
TEST(a_stored_import_is_a_cssimportrule_and_stands_only_among_imports) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head></head><body><p>test</p></body></html>");
    JsInterpreter& js = page.js;
    js.eval("function attempt(s, t, i) { try { var r = s.insertRule(t, i); return 'ok@' + r; } catch(e) { return e.name; } }"
            "function names(s) { return Array.from(s.cssRules).map(function(r){return r.constructor.name;}).join(','); }"
            "function fresh(t) { var st = document.createElement('style'); st.textContent = t; document.head.appendChild(st); return st.sheet; }"
            "var sheet = fresh('p{color:red}');");

    // An EOF-closed string and an EOF-closed url() are complete imports
    // (Chromium 158): each is taken at the front of the sheet, and the
    // second one stands behind the first (Chromium 158, task 853).
    assert(js.eval("attempt(sheet, '@import \"x.css', 0)").to_string() == "ok@0");
    assert(js.eval("names(sheet)").to_string() == "CSSImportRule,CSSStyleRule");
    assert(js.eval("attempt(sheet, '@import url(y.css', 1)").to_string() == "ok@1");
    assert(js.eval("names(sheet)").to_string() == "CSSImportRule,CSSImportRule,CSSStyleRule");

    // The rule is a CSSImportRule: type 3, href the URL as written, an
    // empty media list, null styleSheet for the file that is not there,
    // and the serialisation `@import url("x.css");`.
    assert(js.eval("sheet.cssRules[0].constructor.name").to_string() == "CSSImportRule");
    assert(js.eval("sheet.cssRules[0].type").to_string() == "3");
    assert(js.eval("sheet.cssRules[0].href").to_string() == "x.css");
    assert(js.eval("sheet.cssRules[0].media.mediaText").to_string() == "");
    assert(js.eval("sheet.cssRules[0].styleSheet === null ? 'null' : 'not null'").to_string() == "null");
    assert(js.eval("sheet.cssRules[0].cssText").to_string() == "@import url(\"x.css\");");

    // A media query tail is kept as written, in cssText and in media.
    assert(js.eval("(function(){ var s = fresh('p{}'); s.insertRule('@import \"m.css\" screen and (min-width: 1px);', 0);"
                   "var r = s.cssRules[0]; return JSON.stringify(r.cssText) + '|' + r.media.mediaText + '|' + r.href; })()")
               .to_string() == "\"@import url(\\\"m.css\\\") screen and (min-width: 1px);\"|screen and (min-width: 1px)|m.css");

    // An import stands only where the rule before it is an import: among
    // imports it is taken, after a style rule it is HierarchyRequestError.
    assert(js.eval("(function(){ var s = fresh('p{color:red}');"
                   "return [attempt(s, '@import \"a.css\";', 0), attempt(s, '@import \"b.css\";', 1),"
                   " attempt(s, 'p{color:blue}', 2), attempt(s, '@import \"c.css\";', 3)].join(','); })()")
               .to_string() == "ok@0,ok@1,ok@2,HierarchyRequestError");
    // Before a `@namespace` rule an import is taken; behind one it is
    // refused — the probe's own order: index 1 of [namespace, style] first,
    // then index 0 of that sheet again.
    assert(js.eval("(function(){ var s = fresh('@namespace url(n); p{}');"
                   "return attempt(s, '@import \"f.css\";', 1); })()")
               .to_string() == "HierarchyRequestError");
    assert(js.eval("(function(){ var s = fresh('@namespace url(n); p{}');"
                   "return attempt(s, '@import \"e.css\";', 0) + ' ' + names(s); })()")
               .to_string() == "ok@0 CSSImportRule,CSSNamespaceRule,CSSStyleRule");

    // The sheet's own text stores a top-level import ahead of its rules,
    // and drops one the browser drops: after a style rule and after a
    // `@namespace`.
    assert(js.eval("names(fresh('@import \"a.css\"; p{color:red}'))").to_string() == "CSSImportRule,CSSStyleRule");
    assert(js.eval("(function(){ var s = fresh('@import \"a.css\"; p{}'); return s.cssRules[0].cssText; })()")
               .to_string() == "@import url(\"a.css\");");
    assert(js.eval("names(fresh('p{color:red} @import \"b.css\";'))").to_string() == "CSSStyleRule");
    assert(js.eval("names(fresh('@namespace url(n); @import \"d.css\"; p{}'))")
               .to_string() == "CSSNamespaceRule,CSSStyleRule");

    // A constructed sheet takes no import at any index, and the import
    // loads nothing: the styled rule still styles with one in the sheet.
    assert(js.eval("attempt(new CSSStyleSheet(), '@import \"x.css\";', 0)").to_string() == "SyntaxError");
    {
        js.eval("var s = fresh('@import \"z.css\"; p{color:rgb(1,2,3)}')");
        assert(js.eval("getComputedStyle(document.querySelector('p')).color").to_string() == "rgb(1, 2, 3)");
        js.eval("var t2 = document.createElement('style');"
                "t2.textContent = 'p{color:rgb(4,5,6)}';"
                "document.head.appendChild(t2)");
        assert(js.eval("getComputedStyle(document.querySelector('p')).color").to_string() == "rgb(4, 5, 6)");
    }
}
