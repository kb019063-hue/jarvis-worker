// Phase 1159, finding 1159: a CSSStyleDeclaration takes %Array.prototype.values%
// as its @@iterator, so spread and for...of list the declared property names.
// Chromium 158 and jsdom 31 agree on every line below.
TEST(css_style_declaration_is_iterable) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><html><body><div id=d></div></body></html>");
    js.notify_document_loaded();
    js.eval(R"JS(
        var failures = [];
        function eq(label, got, want) {
            if (String(got) !== String(want)) failures.push(label + ': ' + got + ' != ' + want);
        }
        var d = document.getElementById('d');
        eq('empty spread', JSON.stringify([...d.style]), '[]');
        d.style.setProperty('color', 'red');
        d.style.margin = '0';
        var want = 'color,margin-top,margin-right,margin-bottom,margin-left';
        eq('spread', [...d.style].join(','), want);
        eq('Array.from', Array.from(d.style).join(','), want);
        var n = 0, names = [];
        for (var p of d.style) { n++; names.push(p); }
        eq('for-of count', n, 5);
        eq('for-of names', names.join(','), want);
        eq('iterator type', typeof d.style[Symbol.iterator], 'function');
        eq('iterator is Array.values', d.style[Symbol.iterator] === [].values, true);
        eq('not an own property', Object.prototype.hasOwnProperty.call(d.style, Symbol.iterator), false);
        var it = d.style[Symbol.iterator]();
        eq('first next', JSON.stringify(it.next()), '{"value":"color","done":false}');
        eq('indexed read still works', d.style[0], 'color');
        eq('length still works', d.style.length, 5);
    )JS");
    auto failures = js.eval("failures.join('; ')").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    if (!failures.empty()) std::abort();
}
