// Phase 1310, finding 1310: a box under `zoom: 2` was laid out at its
// declared size in the page's pixels instead of twice it, its computed
// `width` read the page's pixels back as the element's own, and every
// used-value reader (`offsetWidth`, `clientWidth`, `offsetTop`, ...) and
// every border and outline width ignored the zoom entirely
// (docs/tasks/1248-orphans-and-widows-are-integers-with-a-floor.md).
//
// The style now carries lengths in painted pixels -- every length scaled
// by the element's effective zoom, the product of the `zoom` up the tree
// -- the layout runs in those, and the readers divide them back by the
// same number. A border or an outline is the exception in both
// directions: it paints in whole pixels of the page (CSS UI 4 section
// 3.2), so the layout carries its width floored to one -- `1.5px` is
// `1px` where a padding of `1.5px` keeps its half, and a positive width
// that floors to nothing still paints the pixel it was declared as -- and
// the computed value answers that floor in the element's own units:
// `border-width: 3px` under `zoom: 0.5` reads `2px`, `5px` under
// `zoom: 1.5` reads `4.66667px`, and `0.4px` reads `1px` at any zoom.
// An offset is a position, not a width, and keeps its declared
// sub-pixel value; a border nobody drew reads `0px` whatever its zoom,
// and the generated box inside a zoomed parent is sized in the parent's
// pixels.
//
// The oracle is Chromium 158.0, measured on 21 December 2026 with the
// install `tools/watch/chrome.sh` uses (`build/reference`). Every
// expected answer below is Chromium's. The page is eight boxes in a body
// of no width, `font: 16px/20px monospace`; each row reads one box's
// rectangle, its computed sizes and its border and outline widths. No
// answer depends on the width of a glyph.
//
// Still open, and not asserted here: `min-width` computed reads `auto`
// where Chromium reads `0px` (no zoom involved), `scrollWidth` does not
// count content that overflows the padding box, and the engine's number
// parser refuses a leading-dot `.5` where CSS Syntax 3 allows one --
// each a row of its own.
TEST(a_box_under_zoom_keeps_its_own_size) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
body { margin: 0; font: 16px/20px monospace; }
/* 1: a box under zoom: 2 keeps its own size (row 153) */
#z { zoom: 2; position: relative; width: 100px; height: 40px; margin: 5px 7px; padding: 3px 4px;
     border-top: 2px solid red; outline-width: 3px; outline-offset: 2px; font-size: 14px; }
/* 2: a box under zoom: 0.5 */
#h { zoom: 0.5; width: 100px; height: 40px; outline-width: 5px; }
/* 3: fractional zoom borders and outlines */
#f1 { zoom: 0.5; width: 100px; height: 40px; border: 3px solid red; padding: 3px; outline-width: 5px; outline-offset: 5px; }
#f2 { zoom: 1.5; width: 100px; height: 40px; border: 3px solid red; outline-width: 5px; outline-offset: 5px; }
#f3 { width: 100px; height: 40px; border-top-style: solid; border-top-width: 1.5px; }
#f4 { zoom: 0.5; width: 100px; height: 40px; border-top-style: solid; border-top-width: 1px; }
/* 4: an undrawn border under zoom, and the generated box inside a zoomed parent */
#u { zoom: 2; width: 80px; height: 30px; }
#u::before { content: "x"; display: block; }
/* 5: an outline nobody declared reads medium, floored by the zoom */
#m { zoom: 1.5; width: 50px; height: 20px; }
/* 6: an invalid zoom declaration does not undo the valid one before it */
.nest { zoom: 2; width: 300px; }
.nest > div { zoom: 0.5; width: 100px; height: 40px; }
#d_neg { zoom: -1; }
#d_px { zoom: 10px; }
#d_bad { zoom: bogus; }
/* 7: a negative offset truncates toward zero */
#o1 { zoom: 0.5; width: 100px; height: 40px; outline-style: solid; outline-offset: -2.5px; outline-width: 3px; }
#o2 { zoom: 0.5; width: 100px; height: 40px; outline-style: solid; outline-offset: -3px; outline-width: 3px; }
/* 8: the computed border and outline asked before any layout has run */
#a1 { zoom: 1.5; width: 100px; height: 40px; outline-style: solid; outline-width: 5px; }
#b1 { zoom: 0.5; width: 100px; height: 40px; border-top-style: solid; border-top-width: 3px; }
</style>
<div id="z">z</div>
<div id="h">h</div>
<div id="f1">1</div>
<div id="f2">2</div>
<div id="f3">3</div>
<div id="f4">4</div>
<div id="u">u</div>
<div id="m">m</div>
<div class="nest"><div id="d_neg">n</div><div id="d_px">p</div><div id="d_bad">b</div></div>
<div id="o1">o</div>
<div id="o2">o</div>
<div id="a1">a</div>
<div id="b1">b</div>
)HTML";

    const char* const MEASURE = R"JS((function () {
  function OUT(s) { return s; }
  function cs(id, prop) { return getComputedStyle(document.getElementById(id)).getPropertyValue(prop); }
  function rect(id) { var r = document.getElementById(id).getBoundingClientRect();
    return r.width.toFixed(2) + 'x' + r.height.toFixed(2); }
  var out = [];
  // Asked first, before anything has forced a layout: the effective zoom
  // rides on the element and must be there when the computed value reads it.
  out.push('nolayout ow=' + cs('a1','outline-width') + ' bw=' + cs('b1','border-top-width'));
  var z = document.getElementById('z');
  out.push('z rect=' + rect('z') + ' cw=' + cs('z','width') + ' off=' + z.offsetWidth + 'x' + z.offsetHeight +
      ' client=' + z.clientWidth + 'x' + z.clientHeight + ' ot=' + z.offsetTop + ' ol=' + z.offsetLeft +
      ' bw=' + cs('z','border-top-width') + ' ow=' + cs('z','outline-width') + ' oo=' + cs('z','outline-offset'));
  out.push('h rect=' + rect('h') + ' cw=' + cs('h','width') + ' ow=' + cs('h','outline-width'));
  out.push('f1 rect=' + rect('f1') + ' bw=' + cs('f1','border-top-width') + ' ow=' + cs('f1','outline-width') +
      ' oo=' + cs('f1','outline-offset') + ' pad=' + cs('f1','padding-left'));
  out.push('f2 rect=' + rect('f2') + ' bw=' + cs('f2','border-top-width') + ' ow=' + cs('f2','outline-width') +
      ' oo=' + cs('f2','outline-offset'));
  out.push('f3 rect=' + rect('f3') + ' bw=' + cs('f3','border-top-width'));
  out.push('f4 rect=' + rect('f4') + ' bw=' + cs('f4','border-top-width'));
  out.push('u bw=' + cs('u','border-top-width') +
      ' before=' + getComputedStyle(document.getElementById('u'), '::before').width);
  out.push('m ow=' + cs('m','outline-width'));
  out.push('cascade d_neg rect=' + rect('d_neg') + ' cs.zoom=' + cs('d_neg','zoom') +
      ' d_px rect=' + rect('d_px') + ' d_bad rect=' + rect('d_bad'));
  out.push('offsets c=' + cs('o1','outline-offset') + ' d=' + cs('o2','outline-offset'));
  return out.join('\n');
})())JS";

    const char* const EXPECTED[] = {
        "nolayout ow=4.66667px bw=2px",
        "z rect=216.00x96.00 cw=100px off=108x48 client=108x46 ot=5 ol=7 bw=2px ow=3px oo=2px",
        "h rect=50.00x20.00 cw=100px ow=4px",
        "f1 rect=55.00x25.00 bw=2px ow=4px oo=4px pad=3px",
        "f2 rect=158.00x68.00 bw=2.66667px ow=4.66667px oo=4.66667px",
        "f3 rect=100.00x41.00 bw=1px",
        "f4 rect=50.00x21.00 bw=2px",
        "u bw=0px before=80px",
        "m ow=2.66667px",
        "cascade d_neg rect=100.00x40.00 cs.zoom=0.5 d_px rect=100.00x40.00 d_bad rect=100.00x40.00",
        "offsets c=-2px d=-2px",
    };

    // A document that holds this page and nothing else: the page `TestPage`
    // loads for itself would leave a second `html` element behind, which the
    // layout does not build.
    TestPage page(TestPage::WithUrl{});
    page.load(PAGE);
    const std::string got = page.js.eval(MEASURE).to_string();

    int wrong = 0;
    int asked = 0;
    std::size_t at = 0;
    for (const char* expected : EXPECTED) {
        const std::string want(expected);
        const std::size_t end = got.find('\n', at);
        const std::string line =
            got.substr(at, end == std::string::npos ? std::string::npos : end - at);
        ++asked;
        if (line != want) {
            std::cerr << "zoom layout: got " << line << ", want " << want << "\n";
            ++wrong;
        }
        if (end == std::string::npos) break;
        at = end + 1;
    }
    std::cerr << "zoom layout: " << (asked - wrong) << " of " << asked << " rows answered as Chromium 158\n";
    assert(wrong == 0);
}
