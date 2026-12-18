// Phase 1121: an `@import` is a rule of the sheet, with the interface CSSOM
// gives it, and the position it may stand in is the browser's.
//
// Task 947 asked this after Phase 928 could name a misplaced import and after
// Phases 1075, 1109 and 1007 made a rule of every other statement. What was
// left was that `@import url(x.css)` in a sheet's text made no rule at all,
// that `insertRule` of one stood as a `key_text` echo rather than a
// `CSSImportRule`, and that the three orders an import obeys were not kept.
//
// Every string here is Chromium 158's, asked in `probe/p`, `probe/q`,
// `probe/n`, `probe/n2` and `probe/n3` while the phase was made: 21, 180, 15,
// 21 and 10 lines, 0 differing after the change, where `main` differs on 17,
// 53, 7, 21 and 8.
TEST(a_sheets_import_rule) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head></head><body><p id=p>x</p></body></html>");
    JsInterpreter& js = page.js;
    js.eval("var d = document.head;"
            "function fresh(text) {"
            "  var o = document.querySelectorAll('style');"
            "  for (var i = 0; i < o.length; i++) o[i].remove();"
            "  var st = document.createElement('style'); st.textContent = text; d.appendChild(st); return st.sheet;"
            "}"
            "function kinds(s) { return Array.prototype.map.call(s.cssRules, function (r) {"
            "  return r.constructor.name; }).join(','); }"
            "function att(f) { try { var v = f(); return v === undefined ? 'undefined' : String(v); }"
            "  catch (e) { return 'threw ' + e.name; } }");
    auto read = [&](const char* expression) { return js.eval(expression).to_string(); };

    // ---- a sheet's own text: a top-of-sheet import is a rule -------------
    assert(read("kinds(fresh('@import url(x.css);'))") == "CSSImportRule");
    assert(read("kinds(fresh('@import url(x.css); #b { width: 12px }'))") ==
           "CSSImportRule,CSSStyleRule");
    assert(read("kinds(fresh('@import url(x.css); @import url(y.css); #b{}'))") ==
           "CSSImportRule,CSSImportRule,CSSStyleRule");
    // An import after a style rule is dropped, and the sheet holds one rule
    // fewer — the browser drops it rather than keeping a rule that is not
    // there.
    assert(read("kinds(fresh('#b { width: 12px } @import url(x.css);'))") == "CSSStyleRule");
    // A `@layer` statement may precede it.
    assert(read("kinds(fresh('@layer a, b; @import url(x.css); #b{}'))") ==
           "CSSLayerStatementRule,CSSImportRule,CSSStyleRule");

    // ---- the CSSImportRule's own members ---------------------------------
    assert(read("fresh('@import url(x.css);').cssRules[0].type") == "3");
    assert(read("fresh('@import url(x.css);').cssRules[0].href") == "x.css");
    assert(read("fresh(\"@import 'q.css'; #b{}\").cssRules[0].href") == "q.css");
    assert(read("fresh('@import url(x.css);').cssRules[0].cssText") == "@import url(\"x.css\");");
    assert(read("fresh(\"@import 'q.css'; #b{}\").cssRules[0].cssText") == "@import url(\"q.css\");");
    // The media list is the query written after the URL, not the sheet's own.
    assert(read("fresh('@import url(x.css) screen; #b{}').cssRules[0].media.mediaText") == "screen");
    assert(read("fresh('@import url(x.css) screen; #b{}').cssRules[0].cssText") ==
           "@import url(\"x.css\") screen;");
    assert(read("fresh('@import url(x.css) screen and (min-width: 1px);').cssRules[0].media.mediaText") ==
           "screen and (min-width: 1px)");
    // A sheet stands behind it even when nothing came back: the browser hands
    // an empty sheet rather than `null` for an import that failed to load
    // (measured, Chromium 158: an import of a file that is not there answers a
    // `CSSStyleSheet` whose rules cannot be read from a `file:` page). Phase
    // 1166 reads it, so the sheet is there and holds nothing.
    assert(read("fresh('@import url(x.css);').cssRules[0].styleSheet === null") == "false");
    assert(read("fresh('@import url(x.css);').cssRules[0].styleSheet.cssRules.length") == "0");
    // `url()` names the empty URL, which the browser takes as a rule.
    assert(read("fresh('@import url();').cssRules[0].href") == "");
    assert(read("fresh('@import url();').cssRules[0].cssText") == "@import url(\"\");");

    // ---- insertRule: the index, and the positions it may stand in --------
    // No index means 0 for every rule, an `@import` included: the browser
    // puts it in front of the style rules it could not have followed.
    assert(read("att(function () { var s = fresh('p{color:red}');"
                "  var r = s.insertRule('@import url(x.css);'); return r + ' ' + kinds(s); })") ==
           "0 CSSImportRule,CSSStyleRule");
    assert(read("att(function () { var s = fresh('');"
                "  return s.insertRule('@import url(x.css);', 0) + ' ' + kinds(s); })") ==
           "0 CSSImportRule");
    assert(read("att(function () { var s = fresh('p{color:red}');"
                "  return s.insertRule('@import url(y.css);', undefined) + ' ' + kinds(s); })") ==
           "0 CSSImportRule,CSSStyleRule");
    // Behind anything but another import it is refused by position.
    assert(read("att(function () { var s = fresh('p{color:red}');"
                "  return s.insertRule('@import url(x.css);', 1); })") == "threw HierarchyRequestError");
    assert(read("att(function () { var s = fresh('@layer one, two; p{}');"
                "  return s.insertRule('@import url(x.css);', 1); })") ==
           "1");
    // A layer statement must stay before imports: the default index (0) is
    // refused when a statement stands first, while index 1 after it is taken.
    assert(read("att(function () { var s = fresh('@layer a; @namespace url(http://x/); .a{}');"
                "  return s.insertRule('@import url(n.css);'); })") ==
           "threw HierarchyRequestError");
    assert(read("att(function () { var s = fresh('@layer a; @namespace url(http://x/); .a{}');"
                "  return s.insertRule('@import url(n.css);', 1) + ' ' + kinds(s); })") ==
           "1 CSSLayerStatementRule,CSSImportRule,CSSNamespaceRule,CSSStyleRule");
    assert(read("att(function () { var s = fresh('@layer a, b; @import url(old.css); .a{}');"
                "  return s.insertRule('@import url(new.css);', 1) + ' ' + kinds(s); })") ==
           "1 CSSLayerStatementRule,CSSImportRule,CSSImportRule,CSSStyleRule");
    // A later layer statement does not block a new import before existing
    // imports, where the browser takes it at the default index 0.
    assert(read("att(function () { var s = fresh('@import url(old.css); @layer z; .a{}');"
                "  return s.insertRule('@import url(new.css);') + ' ' + kinds(s); })") ==
           "0 CSSImportRule,CSSImportRule,CSSLayerStatementRule,CSSStyleRule");
    // The index and the syntax keep their precedence over the position.
    assert(read("att(function () { var s = fresh('p{color:red}');"
                "  return s.insertRule('@import url(x.css);', 9); })") == "threw IndexSizeError");
    assert(read("att(function () { var s = fresh('p{color:red}');"
                "  return s.insertRule('@import url(x.css);', 1) && 0; })") == "threw HierarchyRequestError");
    // A constructed sheet takes none at all — CSSOM has no loader for one —
    // and the browser answers SyntaxError.
    assert(read("att(function () { return new CSSStyleSheet().insertRule('@import url(x.css);', 0); })") ==
           "threw SyntaxError");
    assert(read("att(function () { var c = new CSSStyleSheet();"
                "  c.replaceSync('@import url(x.css); .a { width: 10px }'); return kinds(c); })") ==
           "CSSStyleRule");
    // Inside a group it cannot stand.
    assert(read("att(function () { var s = fresh('@media all { }');"
                "  return s.cssRules[0].insertRule('@import url(x.css);', 0); })") ==
           "threw HierarchyRequestError");
    // `@import x;` and its kin are a SyntaxError wherever they stand, and a
    // comment around a good one is trivia, not part of the rule.
    assert(read("att(function () { var s = fresh(''); return s.insertRule('@import x;', 0); })") ==
           "threw SyntaxError");
    assert(read("att(function () { var s = fresh(''); return s.insertRule('@import;', 0); })") ==
           "threw SyntaxError");
    assert(read("att(function () { var s = fresh(''); return s.insertRule('@import \"x.css\"; p{}', 0); })") ==
           "threw SyntaxError");
    assert(read("att(function () { var s = fresh('');"
                "  s.insertRule('/*b*/ @import url(\"x.css\") screen; /*a*/');"
                "  return s.cssRules[0].cssText; })") == "@import url(\"x.css\") screen;");
    assert(read("att(function () { var s = fresh('');"
                "  s.insertRule('@import url(A.css) screen;', 0);"
                "  return s.cssRules[0].href + ' ' + s.cssRules[0].media.mediaText; })") == "A.css screen");

    // ---- @namespace: the statement, and its stricter order ---------------
    assert(read("kinds(fresh('@namespace svg url(x); p{}'))") == "CSSNamespaceRule,CSSStyleRule");
    assert(read("kinds(fresh('@namespace url(x); p{}'))") == "CSSNamespaceRule,CSSStyleRule");
    assert(read("fresh('@namespace svg url(x);').cssRules[0].prefix") == "svg");
    assert(read("fresh('@namespace svg url(x);').cssRules[0].namespaceURI") == "x");
    assert(read("fresh('@namespace svg url(x);').cssRules[0].cssText") ==
           "@namespace svg url(\"x\");");
    // A prelude with anything after the URL is no rule at all: the browser
    // drops `@namespace svg url(x) screen;` and its sheet keeps the style
    // rule alone.
    assert(read("kinds(fresh('@namespace svg url(x) screen; p{}'))") == "CSSStyleRule");
    // `insertRule` takes one in an empty sheet and after an import, and
    // refuses one where a style rule stands anywhere or before an import —
    // the browser's two answers for the list it would make.
    assert(read("att(function () { var s = fresh('');"
                "  return s.insertRule('@namespace svg url(x);', 0) + ' ' + kinds(s); })") ==
           "0 CSSNamespaceRule");
    assert(read("att(function () { var s = fresh('@import url(i.css);');"
                "  return s.insertRule('@namespace a url(z);', 1) + ' ' + kinds(s); })") ==
           "1 CSSImportRule,CSSNamespaceRule");
    assert(read("att(function () { var s = fresh('p{color:red}');"
                "  return s.insertRule('@namespace a url(z);', 0); })") == "threw InvalidStateError");
    assert(read("att(function () { var s = fresh('@import url(i.css);');"
                "  return s.insertRule('@namespace a url(z);', 0); })") == "threw InvalidStateError");
    // And the other way round: nothing but an import or another namespace may
    // be put in front of one. A `@layer` statement may.
    assert(read("att(function () { var s = fresh('@namespace svg url(x);');"
                "  return s.insertRule('q{}', 0); })") == "threw HierarchyRequestError");
    assert(read("att(function () { var s = fresh('@namespace svg url(x);');"
                "  return s.insertRule('@media all {}', 0); })") == "threw HierarchyRequestError");
    assert(read("att(function () { var s = fresh('@namespace svg url(x);');"
                "  return s.insertRule('@layer a;', 0) + ' ' + kinds(s); })") ==
           "0 CSSLayerStatementRule,CSSNamespaceRule");
    assert(read("att(function () { var s = fresh('@namespace svg url(x);');"
                "  return s.insertRule('@import url(i.css);', 0) + ' ' + kinds(s); })") ==
           "0 CSSImportRule,CSSNamespaceRule");
    // `@namespace svg url(x) screen;` is a SyntaxError in `insertRule`, where
    // the same text in a sheet is dropped.
    assert(read("att(function () { var s = fresh('');"
                "  return s.insertRule('@namespace svg url(x) screen;', 0); })") == "threw SyntaxError");

    // ---- deleteRule: a namespace is not the sheet's while a rule follows -
    assert(read("att(function () { var s = fresh('@namespace svg url(x); p{}');"
                "  return s.deleteRule(0); })") == "threw InvalidStateError");
    assert(read("att(function () { var s = fresh('@namespace svg url(x); p{}');"
                "  s.deleteRule(1); return kinds(s); })") == "CSSNamespaceRule");
    assert(read("att(function () { var s = fresh('@namespace svg url(x);');"
                "  s.deleteRule(0); return kinds(s); })") == "");
    // A style rule is the sheet's to delete as it always was.
    assert(read("att(function () { var s = fresh('p{} q{}');"
                "  s.deleteRule(0); return kinds(s); })") == "CSSStyleRule");
}
