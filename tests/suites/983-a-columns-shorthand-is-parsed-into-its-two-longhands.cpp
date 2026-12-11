// Phase 983, finding 973 cause 1: `columns` is `column-width || column-count`, so
// the shorthand is parsed into its two longhands, serialised width first, and the
// shorthand is assembled from them only when it was written. Both references answer
// `''` when the reader set the two longhands one at a time, and compute `auto` for
// a `columns` nobody set.
TEST(a_columns_shorthand_is_parsed_into_its_two_longhands) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><body><div id=target></div>");
    js.notify_document_loaded();
    js.eval(R"JS(
        var failures = [];
        function ok(label, got, want) {
            if (String(got) !== String(want)) failures.push(label + ': ' + got + ' != ' + want);
        }
        function box() {
            var d = document.createElement('div');
            document.body.appendChild(d);
            return d.style;
        }

        // ---- the shorthand is reordered, and sets both longhands ----
        var s = box();
        s.setProperty('columns', '2 100px');
        ok('count then width, shorthand', s.getPropertyValue('columns'), '100px 2');
        ok('count then width, count', s.getPropertyValue('column-count'), '2');
        ok('count then width, width', s.getPropertyValue('column-width'), '100px');
        ok('count then width, cssText', s.cssText, 'columns: 100px 2;');

        var t = box();
        t.setProperty('columns', '100px 2');
        ok('width then count, shorthand', t.getPropertyValue('columns'), '100px 2');

        var u = box();
        u.setProperty('columns', '2');
        ok('count alone', u.getPropertyValue('columns'), '2');
        ok('count alone, width defaults to auto', u.getPropertyValue('column-width'), 'auto');

        var v = box();
        v.setProperty('columns', 'auto 100px');
        ok('auto width', v.getPropertyValue('columns'), '100px');
        ok('auto width, longhand', v.getPropertyValue('column-width'), '100px');

        // ---- refusals, and the bare zero that is a length ----
        var w = box();
        w.setProperty('columns', '2 3');
        ok('two counts refused', w.getPropertyValue('columns'), '');
        var x = box();
        x.setProperty('columns', '-1px');
        ok('negative width refused', x.getPropertyValue('columns'), '');
        var y = box();
        y.setProperty('columns', '1.5');
        ok('a fraction is not a count', y.getPropertyValue('columns'), '');
        var z = box();
        z.setProperty('columns', '0');
        ok('a bare zero is a length', z.getPropertyValue('columns'), '0px');
        ok('a bare zero, longhand', z.getPropertyValue('column-width'), '0px');
        ok('a bare zero leaves the count auto', z.getPropertyValue('column-count'), 'auto');

        // ---- a shorthand is assembled only when it was written ----
        var a = box();
        a.setProperty('column-width', '10px');
        a.setProperty('column-count', '3');
        ok('longhands alone do not make a shorthand', a.getPropertyValue('columns'), '');
        ok('longhands alone stay listed', a.cssText, 'column-width: 10px; column-count: 3;');

        // ---- and the computed value nobody set is `auto` ----
        ok('unset computes auto',
           getComputedStyle(document.getElementById('target')).getPropertyValue('columns'), 'auto');

        // ---- in a rule and in the attribute, the same two facts ----
        var sheet = new CSSStyleSheet();
        sheet.insertRule('x { columns: 2 100px }');
        ok('rule text', sheet.cssRules[0].cssText, 'x { columns: 100px 2; }');
        ok('rule longhand', sheet.cssRules[0].style.getPropertyValue('column-count'), '2');

        var p = document.createElement('p');
        p.setAttribute('style', 'columns: 3 20em');
        ok('attribute shorthand', p.style.getPropertyValue('columns'), '20em 3');
        ok('attribute longhand', p.style.getPropertyValue('column-width'), '20em');

        // ---- the priority travels with both longhands ----
        var q = box();
        q.setProperty('columns', '100px 2', 'important');
        ok('priority', q.getPropertyPriority('columns'), 'important');
        ok('priority in cssText', q.cssText, 'columns: 100px 2 !important;');
    )JS");
    assert(js.eval("failures.join('; ')").to_string().empty());
}
