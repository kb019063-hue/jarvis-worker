// Phase 1387: the row's verification. The row "A non-empty `Range` has no
// client rectangles or bounding box" (task 1346's note) was true literally:
// both stubs answered an empty list and a zero box for every range. This
// phase implements CSSOM View §11's `getClientRects`/`getBoundingClientRect`
// on `Range` and this suite pins the row's page on the tree as it stands,
// which is Chromium 158.0.8127.0's own answers, measured on this suite's
// exact page beside this file (tools/watch/chrome.sh) and answered by the
// engine to the hundredth of a pixel: one rect per line for the text a range
// covers (the slices of one node on one line merge into one rect, across a
// gap in the fragments the selection still covers — the second space of
// `ab  cd` is collapsed away and no fragment carries it), the box of the
// outermost styled inline the range wholly covers before the rects of what
// it contains (`<b>ab</b> cd ef` from before the `b` is three rects, the
// range `[b,0,b,1]` whose boundaries sit on the b's edges is the text's
// alone, and of `<b><i>xy</i></b>` only the outer b's box shows), an
// inline-block's border box beside the text after it, a zero-width rect for
// a `br` (a range from the start of `ab` to the end of the text `ab` in
// `ab<br>cd` is the one text rect — the br and the second line join only
// once the range reaches past the node — and a range whose only content is
// the br answers the br's caret), a collapsed range's one zero-width
// line-tall caret rect, one rect per line box a wrapped line spreads the
// covered text over, and the bounding box as the union of the rects. Rect
// edges are LayoutUnits: a rect's left edge floors to 1/64 px and its right
// edge ceils, so the `cd` of `abcd` from offset 1 is 19.28 wide where the
// whole node's rect of the same letters is 19.27. Not pinned here, measured
// where the engines disagree: an empty undecorated span's zero-width rect
// (the engine gives the span no fragment and no box to synthesize from,
// where the browser answers `0,w 0x19` beside the text), the width of a
// centered line's rect when the centering offset is not LayoutUnit-exact
// (the browser floors the line's origin to 1/64 first; the engine centers
// exactly, so `centered text here`'s `text` is 38.55 wide there and 38.53
// here, its x the same to the tenth), and an inline picture's y (the engine
// lays an inline replaced fragment out at the line top where the browser
// baseline-aligns it — the picture's own `getBoundingClientRect` disagrees
// the same way, so that is the layout's and not the rectangles').
TEST(a_non_empty_range_answers_its_client_rectangles_and_bounding_box) {
    using namespace litebird;
    TestPage page(TestPage::Built([](litebird::Document& d) {
        d.set_url("https://example.test/");
    }));
    page.load(R"HTML(
<style>html,body{margin:0;padding:0}body{width:800px;font:16px/19px monospace}</style>
<div id="c1">abcd</div>
<div id="c2"><b>ab</b> cd ef</div>
<div id="c3" style="width:50px">abcd efgh ijkl</div>
<div id="c4">ab<br>cd</div>
<div id="c5">ab  cd</div>
<div id="c6"><span style="display:inline-block;width:40px;height:20px"></span>tail</div>
<div id="c7">abcd</div>
<div id="c8">ab</div>
<div id="c9">cd</div>
<div id="c10" style="text-align:center;width:200px">abcd</div>
<div id="c11"><b><i>xy</i></b></div>
<div id="c12"><b style="padding-left:10px">xy</b></div>
</body></html>)HTML");
    JsInterpreter& js = page.js;
    js.eval(R"JS(
var store = {};
function rectsOf(a, ao, b, bo) {
  var r = document.createRange();
  r.setStart(a, ao); r.setEnd(b, bo);
  var out = [];
  var rects = r.getClientRects();
  for (var i = 0; i < rects.length; i++) {
    var q = rects[i];
    out.push(Math.round(q.x*100)/100 + ',' + Math.round(q.y*100)/100 + ' ' + Math.round(q.width*100)/100 + 'x' + Math.round(q.height*100)/100);
  }
  return out.join(' ; ');
}
function boundsOf(a, ao, b, bo) {
  var r = document.createRange();
  r.setStart(a, ao); r.setEnd(b, bo);
  var q = r.getBoundingClientRect();
  return Math.round(q.x*100)/100 + ',' + Math.round(q.y*100)/100 + ' ' + Math.round(q.width*100)/100 + 'x' + Math.round(q.height*100)/100;
}
function T(id) { return document.getElementById(id).firstChild; }
store['c1a'] = rectsOf(T('c1'), 1, T('c1'), 3);
store['c1b'] = rectsOf(T('c1'), 0, T('c1'), 4);
store['c2a'] = rectsOf(T('c2').firstChild ? document.querySelector('#c2 b').firstChild : null, 0, document.getElementById('c2').childNodes[1], 2);
store['c2b'] = rectsOf(document.getElementById('c2'), 0, document.getElementById('c2'), 2);
store['c2c'] = rectsOf(document.querySelector('#c2 b'), 0, document.querySelector('#c2 b'), 1);
store['c3a'] = rectsOf(T('c3'), 6, T('c3'), 14);
store['c3b'] = rectsOf(T('c3'), 0, T('c3'), 14);
store['c4a'] = rectsOf(T('c4'), 0, T('c4'), 2);
store['c4b'] = rectsOf(document.getElementById('c4'), 1, document.getElementById('c4'), 2);
store['c5a'] = rectsOf(T('c5'), 0, T('c5'), 6);
store['c6a'] = rectsOf(document.getElementById('c6'), 0, document.getElementById('c6'), 2);
store['c6b'] = boundsOf(document.getElementById('c6'), 0, document.getElementById('c6'), 2);
store['c7a'] = rectsOf(T('c7'), 2, T('c7'), 2);
store['c8a'] = rectsOf(T('c8'), 0, T('c9'), 2);
store['c10a'] = rectsOf(T('c10'), 1, T('c10'), 3);
store['c11a'] = rectsOf(document.getElementById('c11'), 0, document.getElementById('c11'), 1);
store['c12a'] = rectsOf(document.getElementById('c12'), 0, document.getElementById('c12'), 1);
store['c2bB'] = boundsOf(document.getElementById('c2'), 0, document.getElementById('c2'), 2);
store['c3aB'] = boundsOf(T('c3'), 6, T('c3'), 14);
store['c8aB'] = boundsOf(T('c8'), 0, T('c9'), 2);
store['c12aB'] = boundsOf(document.getElementById('c12'), 0, document.getElementById('c12'), 1);
)JS");
    assert(js.eval("store['c1a']").to_string() == "9.63,0 19.28x19");
    assert(js.eval("store['c1b']").to_string() == "0,0 38.53x19");
    assert(js.eval("store['c2a']").to_string() == "0,19 19.27x19 ; 19.27,19 19.27x19");
    assert(js.eval("store['c2b']").to_string() == "0,19 19.27x19 ; 0,19 19.27x19 ; 19.27,19 57.8x19");
    assert(js.eval("store['c2c']").to_string() == "0,19 19.27x19");
    assert(js.eval("store['c3a']").to_string() == "9.63,57 28.91x19 ; 0,76 38.53x19");
    assert(js.eval("store['c3b']").to_string() == "0,38 38.53x19 ; 0,57 38.53x19 ; 0,76 38.53x19");
    assert(js.eval("store['c4a']").to_string() == "0,95 19.27x19");
    assert(js.eval("store['c4b']").to_string() == "19.27,95 0x19");
    assert(js.eval("store['c5a']").to_string() == "0,133 48.17x19");
    assert(js.eval("store['c6a']").to_string() == "0,152 40x20 ; 40,157 38.53x19");
    assert(js.eval("store['c6b']").to_string() == "0,152 78.53x24");
    assert(js.eval("store['c7a']").to_string() == "19.27,176 0x19");
    assert(js.eval("store['c8a']").to_string() == "0,195 19.27x19 ; 0,214 19.27x19");
    assert(js.eval("store['c10a']").to_string() == "90.36,233 19.28x19");
    assert(js.eval("store['c11a']").to_string() == "0,252 19.27x19 ; 0,252 19.27x19");
    assert(js.eval("store['c12a']").to_string() == "0,271 29.27x19 ; 10,271 19.27x19");
    assert(js.eval("store['c2bB']").to_string() == "0,19 77.06x19");
    assert(js.eval("store['c3aB']").to_string() == "0,57 38.53x38");
    assert(js.eval("store['c8aB']").to_string() == "0,195 19.27x38");
    assert(js.eval("store['c12aB']").to_string() == "0,271 29.27x19");
}
