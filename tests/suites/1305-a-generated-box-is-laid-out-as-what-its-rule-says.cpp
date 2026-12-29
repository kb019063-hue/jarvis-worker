// Phase 1305: a generated box is laid out as what its own rule says, and the
// row's page answers like Chromium 158 on the main of 20 December. The row
// (task 972) was written on 8 December, when `display: block`, a height, a
// vertical margin, `list-item`, `table`, the clearfix's `clear: both` and a
// floated generated box all did nothing on `::before` and `::after`; Phases
// 990 (a block-level generated box is in the element's flow, with the
// clearance a clearfix asks), 1129 (a generated box with no text that is
// floated or positioned has a box) and 1263 (a line is only as high as the
// inline-block on it) carried the layout to the browser, and this suite pins
// the row's whole table on the tree that landed -- every number below is
// Chromium 158's own, measured on this suite's exact page beside this file
// (tools/watch/chrome.sh, page and script beside this file's numbers) and
// answered by the engine to the pixel. Phase 1575 adds the float's own
// rectangle to the pins (finding 1305): the used size the computed style
// answers for a floated generated box was measured in the generic serif
// face and at a flat 1.25em line, where layout takes the default face and
// the face's own line height. The tree
// is built by script, as suite 994 builds its: a `TestPage` that loads a
// whole page never re-runs its layout for a tree it already laid out empty;
// appending to `document.body` does.
TEST(a_generated_box_is_laid_out_as_what_its_rule_says) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        document.body.setAttribute('style', 'margin:0;width:800px');
        document.documentElement.setAttribute('style', 'margin:0');
        function el(tag, attrs, text) {
            var e = document.createElement(tag);
            for (var k in attrs) e.setAttribute(k, attrs[k]);
            if (text !== undefined) e.textContent = text;
            return e;
        }
        function rule(s) { document.head.appendChild(el('style', {}, s)); }
        var store = {};
        function measure(name, build) {
            var w = el('div', { style: 'width:800px;position:relative;display:flow-root' });
            var host = build(w);
            w.appendChild(host);
            document.body.appendChild(w);
            var r = host.getBoundingClientRect();
            store[name] = Math.round(r.width) + 'x' + Math.round(r.height) + '@' + Math.round(r.y);
        }
        measure('clearfix', function (w) {
            rule('.x0::after { content: ""; display: block; clear: both }');
            var h = el('div', { class: 'x0' });
            h.appendChild(el('div', { style: 'float:left;width:50px;height:40px' }));
            return h;
        });
        measure('block-before', function (w) {
            rule('.a1::before { content: "x"; display: block }');
            var h = el('div', { class: 'a1' });
            h.appendChild(el('div', {}, 'one'));
            return h;
        });
        measure('block-after-hw', function (w) {
            rule('.a2::after { content: "y"; display: block; height: 30px; width: 50px }');
            var h = el('div', { class: 'a2' });
            h.appendChild(el('div', {}, 'one'));
            return h;
        });
        measure('block-before-h', function (w) {
            rule('.a3::before { content: ""; display: block; height: 20px }');
            var h = el('div', { class: 'a3' });
            h.appendChild(el('div', {}, 'one'));
            return h;
        });
        measure('block-before-m', function (w) {
            rule('.a4::before { content: "m"; display: block; margin: 10px 0; text-align: right }');
            var h = el('div', { class: 'a4' });
            h.appendChild(el('div', {}, 'one'));
            return h;
        });
        measure('list-item', function (w) {
            rule('.a5::before { content: "li"; display: list-item }');
            var h = el('div', { class: 'a5' });
            h.appendChild(el('div', {}, 'one'));
            return h;
        });
        measure('table', function (w) {
            rule('.a6::before { content: "tb"; display: table }');
            var h = el('div', { class: 'a6' });
            h.appendChild(el('div', {}, 'one'));
            return h;
        });
        measure('inline-block', function (w) {
            rule('.a7::before { content: "ib"; display: inline-block; width: 40px; height: 20px }');
            return el('div', { class: 'a7' });
        });
        measure('flexhost', function (w) {
            rule('.a8::before { content: "1" } .a8::after { content: "3" }');
            return el('div', { class: 'a8', style: 'display:flex' });
        });
        rule('.a9::after { content: "ab"; position: absolute; right: 0; top: 0 }');
        rule('.b1::before { content: "fl"; float: right }');
        var abs = el('div', { class: 'a9' });
        abs.appendChild(el('div', {}, 'one'));
        var absr = el('div', { style: 'width:800px;position:relative;display:flow-root' });
        absr.appendChild(abs);
        document.body.appendChild(absr);
        var flr = el('div', { style: 'width:800px;position:relative;display:flow-root' });
        flr.appendChild(el('div', { class: 'b1' }));
        flr.appendChild(el('div', {}, 'one'));
        document.body.appendChild(flr);
        // Phase 1575: the float's own rectangle (finding 1305) -- the used
        // size `getComputedStyle` answers for the floated box itself, on
        // the default face and on declared ones.
        rule('.c1::before { content: "fl"; float: right }');
        rule('.d1::before { content: "fl"; float: right }');
        rule('.e1::before { content: "fl"; float: right; font-family: initial }');
        rule('.f1::before { content: "fl"; float: right; line-height: 18px }');
        var mono = el('div', { class: 'c1', style: 'font-family:monospace;font-size:10px' });
        var monor = el('div', { style: 'width:800px;position:relative;display:flow-root' });
        monor.appendChild(mono); document.body.appendChild(monor);
        var ser = el('div', { class: 'd1', style: 'font-family:serif' });
        var serr = el('div', { style: 'width:800px;position:relative;display:flow-root' });
        serr.appendChild(ser); document.body.appendChild(serr);
        var ini = el('div', { class: 'e1', style: 'font-family:monospace;font-size:10px' });
        var inir = el('div', { style: 'width:800px;position:relative;display:flow-root' });
        inir.appendChild(ini); document.body.appendChild(inir);
        var lh = el('div', { class: 'f1' });
        var lhr = el('div', { style: 'width:800px;position:relative;display:flow-root' });
        lhr.appendChild(lh); document.body.appendChild(lhr);
        function rect(id) {
            var b = document.getElementById(id).getBoundingClientRect();
            return Math.round(b.x) + ',' + Math.round(b.y) + ',' + Math.round(b.width) + ',' + Math.round(b.height);
        }
        function rectOf(e) {
            var b = e.getBoundingClientRect();
            return Math.round(b.x) + ',' + Math.round(b.y) + ',' + Math.round(b.width) + ',' + Math.round(b.height);
        }
    )JS");
    // The table's nine lines: the host is the browser's size, in the order
    // the wrappers stand in. Chromium 158 answers all nine as pinned.
    assert(js.eval("store['clearfix']").to_string() == "800x40@0");
    assert(js.eval("store['block-before']").to_string() == "800x38@40");
    assert(js.eval("store['block-after-hw']").to_string() == "800x49@78");
    assert(js.eval("store['block-before-h']").to_string() == "800x39@127");
    assert(js.eval("store['block-before-m']").to_string() == "800x48@176");
    assert(js.eval("store['list-item']").to_string() == "800x38@224");
    assert(js.eval("store['table']").to_string() == "800x38@262");
    assert(js.eval("store['inline-block']").to_string() == "800x20@300");
    assert(js.eval("store['flexhost']").to_string() == "800x19@320");
    // An absolutely positioned generated box is placed: its host keeps the
    // one line of `one`, and the pseudo answers its content (Phase 930).
    assert(js.eval("rectOf(document.querySelector('.a9'))").to_string() == "0,339,800,19");
    assert(js.eval("getComputedStyle(document.querySelector('.a9'), '::after').content")
               .to_string() == "\"ab\"");
    // A floated generated box paints and no longer costs its element a line:
    // Chromium 158 gives the empty `.b1` a 0-high host at the wrapper's top,
    // with `one` on the line beside the float. (The float itself is the
    // engine's painted `fl` at the right edge -- `tools/watch/try.sh
    // --paint`, and the phase's page.)
    assert(js.eval("rectOf(document.querySelector('.b1'))").to_string() == "0,358,800,0");
    assert(js.eval("rectOf(document.querySelector('.b1').nextElementSibling)")
               .to_string() == "0,358,800,19");
    assert(js.eval("getComputedStyle(document.querySelector('.b1'), '::before').content")
               .to_string() == "\"fl\"");
    // Phase 1575 (finding 1305): the float's own rectangle. The readout
    // measured it in the computed `font-family`'s initial "serif" -- the
    // generic serif face -- where layout measures the same text in the
    // default face, and took `line-height: normal` for a flat 1.25em
    // where layout takes the face's own metrics: `10.6719px` by `20px`
    // asserted here before, `10.0781px` by `19px` in Chromium 158, a real
    // floated element's numbers. A declared family already agreed with
    // layout and still does (generic serif at 10.6719px, now 19px high);
    // monospace's normal line is 11px at 10px, not 12.5px; `initial` on
    // the pseudo takes the default face as layout does; a stated
    // line-height was already right and stays so.
    assert(js.eval("getComputedStyle(document.querySelector('.b1'), '::before').width")
               .to_string() == "10.0781px");
    assert(js.eval("getComputedStyle(document.querySelector('.b1'), '::before').height")
               .to_string() == "19px");
    assert(js.eval("getComputedStyle(document.querySelector('.c1'), '::before').width")
               .to_string() == "12.041px");
    assert(js.eval("getComputedStyle(document.querySelector('.c1'), '::before').height")
               .to_string() == "11px");
    assert(js.eval("getComputedStyle(document.querySelector('.d1'), '::before').width")
               .to_string() == "10.6719px");
    assert(js.eval("getComputedStyle(document.querySelector('.d1'), '::before').height")
               .to_string() == "19px");
    assert(js.eval("getComputedStyle(document.querySelector('.e1'), '::before').width")
               .to_string() == "6.29883px");
    assert(js.eval("getComputedStyle(document.querySelector('.e1'), '::before').height")
               .to_string() == "11px");
    assert(js.eval("getComputedStyle(document.querySelector('.f1'), '::before').width")
               .to_string() == "10.0781px");
    assert(js.eval("getComputedStyle(document.querySelector('.f1'), '::before').height")
               .to_string() == "18px");
}
