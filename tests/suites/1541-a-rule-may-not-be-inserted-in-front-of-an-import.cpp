// Phase 1541, finding 1541: a rule could be inserted in front of an `@import`.
//
// An `@import` precedes every rule but the leading `@layer` statements, so
// CSSOM §6.4.2's insertion step refuses a rule that would stand in front of one
// with a **`HierarchyRequestError`** — and refuses a rule that would stand in
// front of a `@namespace` the same way, which this engine already did.
//
// Measured against Chromium 158.0.8127.0 on 28 December 2026: twenty
// insertions, each into a sheet of its own, `kinds` being the rule list after
// the call.
TEST(a_rule_may_not_be_inserted_in_front_of_an_import) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><body><p>x</p></body>");
    page.js.eval(R"JS(
        // [name, the sheet's text, the rule to insert, the index, constructed, the answer]
        var cases = [
            ["style0Import", "@import url(a.css);", "p { color: red }", 0, false, "throw HierarchyRequestError CSSImportRule"],
            ["media0Import", "@import url(a.css);", "@media print { }", 0, false, "throw HierarchyRequestError CSSImportRule"],
            ["supports0Import", "@import url(a.css);", "@supports (display: grid) { }", 0, false, "throw HierarchyRequestError CSSImportRule"],
            ["keyframes0Import", "@import url(a.css);", "@keyframes k { from { opacity: 0 } }", 0, false, "throw HierarchyRequestError CSSImportRule"],
            ["fontface0Import", "@import url(a.css);", "@font-face { font-family: x; src: url(x.woff) }", 0, false, "throw HierarchyRequestError CSSImportRule"],
            ["container0Import", "@import url(a.css);", "@container (min-width: 1px) { p { color: red } }", 0, false, "throw HierarchyRequestError CSSImportRule"],
            ["style1ImportStyleStyle", "@import url(a.css);p { color: red }q { color: blue }", "b { color: black }", 1, false, "ok 1 CSSImportRule,CSSStyleRule,CSSStyleRule,CSSStyleRule"],
            ["style2ImportStyle", "@import url(a.css);p { color: red }", "b { color: black }", 2, false, "ok 2 CSSImportRule,CSSStyleRule,CSSStyleRule"],
            ["layer0Import", "@import url(a.css);", "@layer a;", 0, false, "ok 0 CSSLayerStatementRule,CSSImportRule"],
            ["layer1ImportStyle", "@import url(a.css);p { color: red }", "@layer b;", 1, false, "ok 1 CSSImportRule,CSSLayerStatementRule,CSSStyleRule"],
            ["import1Style", "p { color: red }", "@import url(a.css);", 1, false, "throw HierarchyRequestError CSSStyleRule"],
            ["style0Namespace", "@namespace svg url(http://www.w3.org/2000/svg);", "p { color: red }", 0, false, "throw HierarchyRequestError CSSNamespaceRule"],
            ["style1ImportNamespace", "@import url(a.css);@namespace svg url(http://www.w3.org/2000/svg);", "p { color: red }", 1, false, "throw HierarchyRequestError CSSImportRule,CSSNamespaceRule"],
            ["style2ImportNamespace", "@import url(a.css);@namespace svg url(http://www.w3.org/2000/svg);", "p { color: red }", 2, false, "ok 2 CSSImportRule,CSSNamespaceRule,CSSStyleRule"],
            ["namespace0Import", "@import url(a.css);", "@namespace svg url(http://www.w3.org/2000/svg);", 0, false, "throw InvalidStateError CSSImportRule"],
            ["import0Namespace", "@namespace svg url(http://www.w3.org/2000/svg);", "@import url(a.css);", 0, false, "ok 0 CSSImportRule,CSSNamespaceRule"],
            ["import0Layer", "@layer x; @import url(a.css);", "@import url(a.css);", 0, false, "throw HierarchyRequestError CSSLayerStatementRule,CSSImportRule"],
            ["charset1", "p { color: red }", "@charset \"utf-8\";", 1, false, "throw SyntaxError CSSStyleRule"],
            ["importConstructed", "", "@import url(a.css);", 0, true, "throw SyntaxError "],
            ["indexPastEnd", "p { color: red }", "q { color: blue }", 5, false, "throw IndexSizeError CSSStyleRule"],
        ];
        var failures = [];
        function kinds(sheet) {
            return Array.prototype.map.call(sheet.cssRules, function (r) { return r.constructor.name; }).join(',');
        }
        for (var i = 0; i < cases.length; i++) {
            var name = cases[i][0], text = cases[i][1], rule = cases[i][2], index = cases[i][3];
            var sheet;
            if (cases[i][4]) {
                sheet = new CSSStyleSheet();
            } else {
                var st = document.createElement('style');
                document.head.appendChild(st);
                if (text) st.textContent = text;
                sheet = st.sheet;
            }
            var answer;
            try {
                var at = sheet.insertRule(rule, index);
                answer = 'ok ' + at + ' ' + kinds(sheet);
            } catch (e) {
                answer = 'throw ' + (e && e.name) + ' ' + kinds(sheet);
            }
            if (answer !== cases[i][5]) failures.push(name + ': ' + answer + ' not ' + cases[i][5]);
        }
        window.__failures = failures.join('; ');
        window.__checks = cases.length;
    )JS");
    auto failures = page.js.eval("window.__failures").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty());
    assert(static_cast<int>(page.js.eval("window.__checks").to_number()) == 20);
}
