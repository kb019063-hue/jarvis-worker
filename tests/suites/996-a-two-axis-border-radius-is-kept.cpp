// Phase 996, finding 973 cause 2: `border-radius` keeps two radii per corner —
// `<h-list> / <v-list>`, each list one to four `<length-percentage>`s given to the
// four corners as `margin` gives its sides — and the four `border-*-radius`
// longhands carry the corner's pair, written as one value when the two agree.
// Both references accept the elliptical form through every door and read it back
// unchanged; a corner's pair is `50%` or `50% 25%`, never a negative length.
TEST(a_two_axis_border_radius_is_kept) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><body><div id=target></div><div id=four></div>");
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

        // ---- one list on each side of the slash, and the corners' pairs ----
        var a = box();
        a.setProperty('border-radius', '10px / 20px');
        ok('shorthand', a.getPropertyValue('border-radius'), '10px / 20px');
        ok('top-left pair', a.getPropertyValue('border-top-left-radius'), '10px 20px');
        ok('cssText', a.cssText, 'border-radius: 10px / 20px;');

        var b = box();
        b.setProperty('border-radius', '1px 2px / 3px 4px');
        ok('four and one', b.getPropertyValue('border-radius'), '1px 2px / 3px 4px');
        ok('top-left of four', b.getPropertyValue('border-top-left-radius'), '1px 3px');
        ok('top-right of four', b.getPropertyValue('border-top-right-radius'), '2px 4px');
        ok('bottom-right of four', b.getPropertyValue('border-bottom-right-radius'), '1px 3px');

        var c = box();
        c.setProperty('border-radius', '1px 2px 3px 4px / 5px');
        ok('one vertical for four', c.getPropertyValue('border-radius'), '1px 2px 3px 4px / 5px');
        ok('bottom-left of four by one', c.getPropertyValue('border-bottom-left-radius'), '4px 5px');

        var d = box();
        d.setProperty('border-radius', '5px / 1px 2px 3px 4px');
        ok('four vertical for one', d.getPropertyValue('border-radius'), '5px / 1px 2px 3px 4px');

        // ---- the same two lists are one value, and a circle is one value ----
        var e = box();
        e.setProperty('border-radius', '10px / 10px');
        ok('the same list twice', e.getPropertyValue('border-radius'), '10px');
        ok('the same list twice, longhand', e.getPropertyValue('border-top-left-radius'), '10px');

        var f = box();
        f.setProperty('border-radius', '50%');
        ok('a circle', f.getPropertyValue('border-radius'), '50%');
        ok('a circle, longhand', f.getPropertyValue('border-top-left-radius'), '50%');

        var g = box();
        g.setProperty('border-radius', '10px 20px');
        ok('two values are two corners', g.getPropertyValue('border-radius'), '10px 20px');
        ok('two values, top-right', g.getPropertyValue('border-top-right-radius'), '20px');

        var h = box();
        h.setProperty('border-radius', '0');
        ok('a bare zero is a length', h.getPropertyValue('border-radius'), '0px');

        // ---- the longhand alone keeps both of its radii ----
        var i = box();
        i.setProperty('border-top-left-radius', '50% 25%');
        ok('longhand pair', i.getPropertyValue('border-top-left-radius'), '50% 25%');
        ok('longhand pair, cssText', i.cssText, 'border-top-left-radius: 50% 25%;');
        ok('one longhand makes no shorthand', i.getPropertyValue('border-radius'), '');

        var j = box();
        j.setProperty('border-top-left-radius', '50% 50%');
        ok('a pair of one value', j.getPropertyValue('border-top-left-radius'), '50%');
        ok('a pair of one value, cssText', j.cssText, 'border-top-left-radius: 50%;');

        // ---- the four longhands, set one at a time, are a shorthand ----
        var k = box();
        k.setProperty('border-top-left-radius', '4px');
        k.setProperty('border-top-right-radius', '3px');
        k.setProperty('border-bottom-right-radius', '2px');
        k.setProperty('border-bottom-left-radius', '1px');
        ok('four longhands', k.getPropertyValue('border-radius'), '4px 3px 2px 1px');

        var l = box();
        l.setProperty('border-radius', '10px');
        l.setProperty('border-top-left-radius', '5px 6px');
        ok('a pair after a shorthand', l.getPropertyValue('border-radius'),
           '5px 10px 10px / 6px 10px 10px');

        // ---- what is refused is refused whole ----
        var m = box();
        m.setProperty('border-radius', '10px / -1px');
        ok('a negative vertical', m.getPropertyValue('border-radius'), '');
        var n = box();
        n.setProperty('border-radius', '10px / ');
        ok('a slash with nothing after it', n.getPropertyValue('border-radius'), '');
        var o = box();
        o.setProperty('border-radius', '10px / 20px / 30px');
        ok('two slashes', o.getPropertyValue('border-radius'), '');
        var p = box();
        p.setProperty('border-top-left-radius', '1px 2px 3px');
        ok('three radii on one corner', p.getPropertyValue('border-top-left-radius'), '');
        var q = box();
        q.setProperty('border-top-left-radius', '10');
        ok('a bare number is not a radius', q.getPropertyValue('border-top-left-radius'), '');

        // ---- a static calc is folded, and a var is kept ----
        var r = box();
        r.setProperty('border-radius', 'calc(1px + 2px) / 25%');
        ok('a folded calc', r.getPropertyValue('border-radius'), 'calc(3px) / 25%');

        // ---- the priority travels to both radii of every corner ----
        var s = box();
        s.setProperty('border-radius', '10px / 20px', 'important');
        ok('priority', s.getPropertyPriority('border-radius'), 'important');
        ok('priority on a corner', s.getPropertyPriority('border-top-left-radius'), 'important');
        ok('priority in cssText', s.cssText, 'border-radius: 10px / 20px !important;');

        // ---- in a rule and in the attribute, the same facts ----
        var sheet = new CSSStyleSheet();
        sheet.insertRule('x { border-radius: 1px 2px / 3px 4px }');
        ok('rule text', sheet.cssRules[0].cssText, 'x { border-radius: 1px 2px / 3px 4px; }');
        ok('rule corner', sheet.cssRules[0].style.getPropertyValue('border-top-left-radius'), '1px 3px');

        var t = document.createElement('p');
        t.setAttribute('style', 'border-radius: 50% / 25%');
        ok('attribute shorthand', t.style.getPropertyValue('border-radius'), '50% / 25%');
        ok('attribute corner', t.style.getPropertyValue('border-bottom-right-radius'), '50% 25%');

        // ---- the computed value keeps the two axes ----
        var u = document.createElement('div');
        document.body.appendChild(u);
        u.style.setProperty('border-radius', '50% / 25%');
        ok('computed shorthand', getComputedStyle(u).getPropertyValue('border-radius'), '50% / 25%');
        ok('computed corner', getComputedStyle(u).getPropertyValue('border-top-left-radius'), '50% 25%');

        var v = document.createElement('div');
        document.body.appendChild(v);
        v.style.setProperty('border-top-left-radius', '4px 6px');
        ok('computed pair', getComputedStyle(v).getPropertyValue('border-top-left-radius'), '4px 6px');
        ok('computed of the four corners', getComputedStyle(v).getPropertyValue('border-radius'),
           '4px 0px 0px / 6px 0px 0px');

        // ---- the computed value nobody set is a zero radius ----
        ok('unset computes 0px',
           getComputedStyle(document.getElementById('four')).getPropertyValue('border-radius'), '0px');
        ok('unset corner computes 0px',
           getComputedStyle(document.getElementById('four')).getPropertyValue('border-top-left-radius'), '0px');
    )JS");
    assert(js.eval("failures.join('; ')").to_string().empty());
}
