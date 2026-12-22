// Phase 1335: the row's verification. The row "The layout never reads
// `aspect-ratio`: a box with a definite width takes no height from its
// ratio" (task 1267's layout half) was written when nothing in the layout
// named the property: `width: 200px; aspect-ratio: 16/9` took its content's
// height, where CSS Sizing 4 §5.1 gives it 112.5. Phase 1279 claimed the
// same task's layout half in the watch that landed while this claim was
// being worked, landed first, and struck the row; this phase's own layout
// came out of the tree, and what the claim had that the landing did not
// stayed: the measurement, and this suite. It pins the row's page on the
// tree as it stands — a definite width and an auto height is the ratio
// high, a definite height and an auto width is as wide as the ratio makes
// it, a block whose width fills its containing block is that wide over the
// ratio, the min/max-height clamps still win, the ratio follows
// `box-sizing` (a border-box 200 wide is 112.5 tall with 10px of padding
// and a 5px border, not 82.5), a replaced element is sized by the
// property's ratio where it names one and not `auto` (`aspect-ratio: 4/1`
// on a 120 by 60 picture is 120 by 30), and `auto 4/1` keeps the picture's
// own. The page is Chromium 158.0.8127.0's own answers, measured on this
// suite's exact page beside this file (tools/watch/chrome.sh) and answered
// by the engine to the tenth of a pixel, the four pictures static in the
// page (a script-built picture is not decoded at measure time in either
// browser) and displayed `block` in their wrappers, so that the page's `y`s
// are the same on both sides without the
// inline line-box descent under a picture. The tree of divs is built by
// script, as suite 994 builds its: a `TestPage` that loads a whole page
// never re-runs its layout for a tree it already laid out empty; appending
// to `document.body` does.
TEST(the_layout_reads_aspect_ratio) {
    using namespace litebird;
    TestPage page(TestPage::Built([](litebird::Document& d) {
        d.set_url("https://example.test/");
    }));
    page.load(R"HTML(
<div style="width:800px;position:relative;display:flow-root"><img id="i1" style="display:block" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAHgAAAA8CAIAAAAiz+n/AAAAsElEQVR4nO3OQQ0AIAADsfk3DS7o40gqoDvb94AfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0Rcvf8Fha+JLF4AAAAASUVORK5CYII="></div>
<div style="width:800px;position:relative;display:flow-root"><img id="i2" style="display:block;aspect-ratio:4/1" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAHgAAAA8CAIAAAAiz+n/AAAAsElEQVR4nO3OQQ0AIAADsfk3DS7o40gqoDvb94AfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0Rcvf8Fha+JLF4AAAAASUVORK5CYII="></div>
<div style="width:800px;position:relative;display:flow-root"><img id="i3" style="display:block;aspect-ratio:auto 4/1" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAHgAAAA8CAIAAAAiz+n/AAAAsElEQVR4nO3OQQ0AIAADsfk3DS7o40gqoDvb94AfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0Rcvf8Fha+JLF4AAAAASUVORK5CYII="></div>
<div style="width:800px;position:relative;display:flow-root"><img id="i4" style="display:block;width:200px;aspect-ratio:4/1" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAHgAAAA8CAIAAAAiz+n/AAAAsElEQVR4nO3OQQ0AIAADsfk3DS7o40gqoDvb94AfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0T4QYQfRPhBhB9E+EGEH0Rcvf8Fha+JLF4AAAAASUVORK5CYII="></div>
</body></html>)HTML");
    JsInterpreter& js = page.js;
    js.eval(R"JS(
document.documentElement.setAttribute('style', 'margin:0');
document.body.setAttribute('style', 'margin:0;width:800px');
function el(tag, attrs, text) {
    var e = document.createElement(tag);
    for (var k in attrs) e.setAttribute(k, attrs[k]);
    if (text !== undefined) e.textContent = text;
    return e;
}
var store = {};
function measure(id, build) {
    var w = el('div', { style: 'width:800px;position:relative;display:flow-root' });
    var host = build();
    w.appendChild(host);
    document.body.appendChild(w);
    var r = host.getBoundingClientRect();
    store[id] = Math.round(r.width * 1000) / 1000 + 'x' + Math.round(r.height * 1000) / 1000 + '@' + Math.round(r.y * 10) / 10;
}
function readimg(id) {
    var r = document.getElementById(id).getBoundingClientRect();
    store[id] = Math.round(r.width * 1000) / 1000 + 'x' + Math.round(r.height * 1000) / 1000 + '@' + Math.round(r.y * 10) / 10;
}
measure('b1', function () { return el('div', { id: 'b1', style: 'width:200px;aspect-ratio:16/9' }); });
measure('b2', function () { return el('div', { id: 'b2', style: 'height:90px;aspect-ratio:16/9' }); });
measure('b3', function () { return el('div', { id: 'b3', style: 'aspect-ratio:16/9' }); });
measure('b4', function () { return el('div', { id: 'b4', style: 'width:200px;aspect-ratio:auto 16/9' }); });
measure('b5', function () { return el('div', { id: 'b5', style: 'width:200px;aspect-ratio:auto' }); });
measure('b6', function () { return el('div', { id: 'b6', style: 'width:200px;aspect-ratio:1' }); });
measure('b7', function () { return el('div', { id: 'b7', style: 'width:200px;aspect-ratio:16/9;max-height:50px' }); });
measure('b8', function () { return el('div', { id: 'b8', style: 'width:200px;aspect-ratio:16/9;min-height:150px' }); });
measure('b10', function () { return el('div', { id: 'b10', style: 'box-sizing:border-box;width:200px;padding:10px;border:5px solid;aspect-ratio:16/9' }); });
measure('w50', function () { return el('div', { id: 'w50', style: 'width:50%;aspect-ratio:2/1' }); });
var inner = el('span', { id: 'b11', style: 'display:block;width:50%;aspect-ratio:2/1' });
var outer = el('span', { id: 's1', style: 'display:inline-block' });
outer.appendChild(inner);
var wq = el('div', { style: 'width:800px;position:relative;display:flow-root' });
wq.appendChild(outer);
document.body.appendChild(wq);
readimg('i1'); readimg('i2'); readimg('i3'); readimg('i4');
var rq = outer.getBoundingClientRect();
store['s1'] = Math.round(rq.width * 1000) / 1000 + 'x' + Math.round(rq.height * 1000) / 1000 + '@' + Math.round(rq.y * 10) / 10;
var ri = inner.getBoundingClientRect();
store['b11'] = Math.round(ri.width * 1000) / 1000 + 'x' + Math.round(ri.height * 1000) / 1000 + '@' + Math.round(ri.y * 10) / 10;

store['cb1'] = getComputedStyle(document.getElementById('b1')).aspectRatio;
store['cb4'] = getComputedStyle(document.getElementById('b4')).aspectRatio;
store['cb5'] = getComputedStyle(document.getElementById('b5')).aspectRatio;
store['ci2'] = getComputedStyle(document.getElementById('i2')).aspectRatio;
)JS");
    assert(js.eval("store['b1']").to_string() == "200x112.5@200");
    assert(js.eval("store['b2']").to_string() == "160x90@312.5");
    assert(js.eval("store['b3']").to_string() == "800x450@402.5");
    assert(js.eval("store['b4']").to_string() == "200x112.5@852.5");
    assert(js.eval("store['b5']").to_string() == "200x0@965");
    assert(js.eval("store['b6']").to_string() == "200x200@965");
    assert(js.eval("store['b7']").to_string() == "200x50@1165");
    assert(js.eval("store['b8']").to_string() == "200x150@1215");
    assert(js.eval("store['b10']").to_string() == "200x112.5@1365");
    assert(js.eval("store['w50']").to_string() == "400x200@1477.5");
    assert(js.eval("store['i1']").to_string() == "120x60@0");
    assert(js.eval("store['i2']").to_string() == "120x30@60");
    assert(js.eval("store['i3']").to_string() == "120x60@90");
    assert(js.eval("store['i4']").to_string() == "200x50@150");
    assert(js.eval("store['s1']").to_string() == "0x0@1692.5");
    assert(js.eval("store['b11']").to_string() == "0x0@1692.5");
    assert(js.eval("store['cb1']").to_string() == "16 / 9");
    assert(js.eval("store['cb4']").to_string() == "auto 16 / 9");
    assert(js.eval("store['cb5']").to_string() == "auto");
    assert(js.eval("store['ci2']").to_string() == "4 / 1");
}
