// Phase 1145, finding 1145: a `:has()` behind `:nth-child(… of …)` inside a
// `:has()` is refused, as the browser refuses it. #1133 gave the nested-`:has()`
// refusal to the argument's own lists — through `:not()`, `:is()` and
// `:where()` — and missed the `of` list of `:nth-child`, whose selector the
// engine still took for a selector: `div:has(p:nth-child(2 of :has(span)))`
// kept a rule of itself and matched, where Chromium 158 throws SyntaxError at
// every script door and keeps no rule of it (the page `hh` of task row 1116,
// 6 lines; trial of 16 December: mended 6 of 309, LOST 0).
//
// A `:has()` in the `of` list at the top level is no nesting and stays a
// selector, exactly as it was: `:nth-child(1 of :has(span))` matches, and the
// rule keeps its selectorText (probe against Chromium 158, same day). The
// refusal #1133 put through `:not()`/`:is()`/`:where()` is unchanged.
TEST(a_has_in_the_of_list_of_nth_child_is_refused_under_a_has) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!doctype html><html><head></head><body>"
        "<div id=a><p>one</p><span>two</span></div>"
        "<div id=b><i>x</i></div>"
        "</body></html>");
    js.notify_document_loaded();
    js.eval(R"JS(
        var failures = [];
        function ok(label, got, want) {
            if (String(got) !== String(want)) failures.push(label + ': ' + got + ' != ' + want);
        }
        function throws_sel(sel) {
            try { document.querySelector(sel); return 'no throw'; }
            catch (err) { return 'threw ' + err.name; }
        }
        function rules_with(sel) {
            var st = document.createElement('style');
            st.textContent = sel + ' { width: 7px }';
            document.head.appendChild(st);
            var n = st.sheet.cssRules.length;
            var t = n ? st.sheet.cssRules[0].selectorText : '(none)';
            st.remove();
            return n + ' | ' + t;
        }

        // ---- the nested `:has()` in the `of` list of a `:has()` is no
        // selector: every script door throws, the sheet keeps no rule ----
        ok('querySelector refuses the nested of-has',
           throws_sel('div:has(:nth-child(1 of :has(span)))'), 'threw SyntaxError');
        ok('matches refuses it',
           throws_sel('div:has(:nth-child(1 of :has(span)))'), 'threw SyntaxError');
        ok('closest refuses it',
           (function () {
               try { document.getElementById('b').closest('div:has(:nth-child(1 of :has(span)))'); return 'no throw'; }
               catch (err) { return 'threw ' + err.name; }
           })(), 'threw SyntaxError');
        ok('the last-child of-list either',
           throws_sel('div:has(:nth-last-child(1 of :has(span)))'), 'threw SyntaxError');
        ok('the sheet keeps no rule of it',
           rules_with('div:has(p:nth-child(2 of :has(span)))'), '0 | (none)');

        // ---- a `:has()` in the of-list at the top level is no nesting and
        // stays a selector, as the probe against Chromium 158 answered ----
        ok('a top-level of-has still matches',
           document.querySelector(':nth-child(1 of :has(span))').tagName, 'HTML');
        ok('the type beside it names the first div of those with a span',
           document.querySelector('div:nth-child(1 of :has(span))').id, 'a');
        ok('and the rule keeps its selector',
           rules_with('div:nth-child(1 of :has(span))'), '1 | div:nth-child(1 of :has(span))');
        ok('the of-has matches the element',
           document.getElementById('a').matches('div:nth-child(1 of :has(span))'), true);
        ok('the div without a span does not',
           document.getElementById('b').matches('div:nth-child(1 of :has(span))'), false);

        // ---- an `of` list without a `:has()` under a `:has()` stays a
        // selector, as it was ----
        ok('an of-list of a plain selector under a has stays',
           throws_sel('div:has(:nth-child(1 of p))'), 'no throw');
        ok('the sheet keeps its rule',
           rules_with('div:has(:nth-child(1 of p))'), '1 | div:has(:nth-child(1 of p))');

        // ---- the refusal #1133 put through the argument's other doors is
        // unchanged: not, is and where refuse a nested :has() whole ----
        ok('not refuses it',
           throws_sel('div:has(:not(:has(span)))'), 'threw SyntaxError');
        ok('is refuses it',
           throws_sel('div:has(:is(:has(span)))'), 'threw SyntaxError');
        ok('where refuses it',
           throws_sel('div:has(:where(:has(span)))'), 'threw SyntaxError');
        ok('the bare nesting refuses',
           throws_sel('div:has(:has(span))'), 'threw SyntaxError');
    )JS");
    auto failures = js.eval("failures.join('; ')").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty());
}
