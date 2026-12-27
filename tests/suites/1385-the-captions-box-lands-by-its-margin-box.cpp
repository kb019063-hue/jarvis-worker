// Phase 1385, finding 1385: a caption under `caption-side` was anchored
// by its content box where Chromium anchors its margin box, so a border,
// a padding or a margin on the caption pushed its border box the wrong
// way (a `border: 1px` caption below a 300px table read x -1.0, y 22.0
// against 0.0, 23.0; `margin: 5px 7px; padding: 2px 3px` read -4.0,
// 125.0 against 7.0, 133.0), the caption's stack under a bottom side was
// measured from the grid alone (24.0 against 25.0 on a 1px-bordered
// table), a collapsed border left the caption 298.0 wide against 300.0,
// and its text was not centered where the user-agent sheet centers it (a
// 55.2px `MMMM` span in a 300px caption read x 0.0 against 122.4). The
// margin box now starts where the flow puts it -- the table's border-box
// left and top for a top caption, the rows region's bottom for a bottom
// one, the stack ending at the table's border-box bottom -- the border
// box follows by the margin, border and padding it holds, the caption is
// laid at the table's border box (the grid plus the collapsed outside
// halves), and the user-agent sheet gives `caption` the centering
// Chromium's gives it.
//
// The oracle is Chromium 158.0.8127.0, measured on 23 December 2026
// with the install `tools/watch/chrome.sh` uses (`build/reference`).
// Every expected answer below is Chromium's. The page is eleven tables
// in a body of no width, `font-family: sans-serif; font-size: 16px` on
// each; each row reads one table's or caption's rectangle, or a computed
// `caption-side`.
//
// Still open, and not asserted here: a table's `width` is its border box
// in Chromium and its content box here (`width: 300px; border: 1px`
// reads 300.0 against 302.0 -- the three bordered table rectangles this
// page leaves out, whose captions follow the same compensation noted in
// `FloatTableLayout.cpp`); `text-align: -webkit-center` computes back as
// written in both engines but centers in Chromium only (the caption's
// own computed `text-align` reads `-webkit-center` there against `center`
// here, so that one row is left out too); and a span's text measures
// 41.1px here against 41.2px in Chromium with no caption involved at all
// (`inner` in a plain div) -- each a row of its own.
TEST(the_captions_box_lands_by_its_margin_box) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<body style="margin:0; width:800px">
<table id="sep" style="table-layout: fixed; width: 300px; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px; caption-side: bottom">
  <caption id="c1" style="border: 1px solid black">The caption</caption>
  <tr><td style="width: 50px; border: 1px solid black">x</td><td style="border: 1px solid black">y</td></tr>
</table><br>
<table id="col" style="table-layout: fixed; width: 300px; border-collapse: collapse; font-family: sans-serif; font-size: 16px; caption-side: bottom">
  <caption id="c2" style="border: 1px solid black">The caption</caption>
  <tr><td style="width: 50px; border: 2px solid black">x</td><td style="border: 2px solid black">y</td></tr>
</table><br>
<table id="mar" style="table-layout: fixed; width: 300px; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px; caption-side: top">
  <caption id="c3" style="border: 1px solid black; margin: 5px 7px; padding: 2px 3px">A much longer caption that wraps onto two lines for the probe</caption>
  <tr><td style="width: 50px; border: 1px solid black">x</td><td style="border: 1px solid black">y</td></tr>
</table><br>
<table id="inh" style="width: 200px; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px; caption-side: bottom">
  <caption id="c4"><span id="c4s">inner</span></caption>
  <tr><td style="border: 1px solid black">q</td></tr>
</table><br>
<table id="lr" style="width: 200px; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px; caption-side: left">
  <caption id="c5">Side</caption>
  <tr><td style="border: 1px solid black">q</td></tr>
</table>
<br>
<table id="b1" style="width: 300px; border: 1px solid black; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px; caption-side: bottom">
  <caption id="d1" style="border: 1px solid red">Cap</caption>
  <tr><td style="border: 1px solid black">x</td></tr>
</table><br>
<table id="b2" style="width: 300px; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px; caption-side: bottom">
  <caption id="d2" style="border: 1px solid red; margin-top: 5px">Cap</caption>
  <tr><td style="border: 1px solid black">x</td></tr>
</table><br>
<table id="b3" style="width: 300px; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px; caption-side: top">
  <caption id="d3" style="border: 1px solid red; margin-bottom: 5px">Cap</caption>
  <tr><td style="border: 1px solid black">x</td></tr>
</table><br>
<table id="t1" style="width: 300px; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px; caption-side: top">
  <caption id="e1"><span id="e1s">MMMM</span></caption>
  <tr><td style="border: 1px solid black">x</td></tr>
</table><br>
<table id="t2" style="width: 300px; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px; caption-side: top">
  <caption id="e2"><span id="e2s">The caption</span></caption>
  <tr><td style="border: 1px solid black">x</td></tr>
</table><br>
<table id="t3" style="width: 300px; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px; caption-side: top">
  <caption id="e3"><span id="e3s">Side</span></caption>
  <tr><td style="border: 1px solid black">x</td></tr>
</table>
<br>
<table id="g1" style="width: 300px; border: 1px solid black; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px; caption-side: top">
  <caption id="f1" style="border: 1px solid red">Cap</caption>
  <tr><td style="border: 1px solid black">x</td></tr>
</table><br>
<table id="g2" style="width: 300px; border: 1px solid black; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px; caption-side: top">
  <caption id="f2" style="border: 1px solid red; margin-top: 5px; margin-left: 7px">Cap</caption>
  <tr><td style="border: 1px solid black">x</td></tr>
</table><br>
<table id="g3" style="width: 300px; border-collapse: collapse; font-family: sans-serif; font-size: 16px; caption-side: top">
  <caption id="f3" style="border: 1px solid red">Cap</caption>
  <tr><td style="border: 2px solid black">x</td></tr>
</table>
)HTML";

    const char* const MEASURE = R"JS((function() {
  var out = [];
  function rect(id) { var e = document.getElementById(id); if (!e) return 'missing'; var b = e.getBoundingClientRect(); return [b.x.toFixed(1), b.y.toFixed(1), b.width.toFixed(1), b.height.toFixed(1)].join(','); }
  ['sep','c1','col','c2','mar','c3','inh','c4','lr','c5','d1','b2','d2','b3','d3','t1','e1s','t2','e2s','t3','e3s','f1','f2','g3','f3'].forEach(function (id) { out.push(id + ' rect => ' + rect(id)); });
  out.push('c1 side => ' + getComputedStyle(document.getElementById('c1')).captionSide);
  out.push('c4s side (inherited) => ' + getComputedStyle(document.getElementById('c4s')).captionSide);
  out.push('c5 side (left) => ' + getComputedStyle(document.getElementById('c5')).captionSide);
  out.push('td side (inherited) => ' + getComputedStyle(document.querySelector('#sep td')).captionSide);
  return out.join('\n');
})())JS";

    const char* const EXPECTED[] = {
        "sep rect => 0.0,0.0,300.0,44.0",
        "c1 rect => 0.0,23.0,300.0,21.0",
        "col rect => 0.0,63.0,300.0,46.0",
        "c2 rect => 0.0,88.0,300.0,21.0",
        "mar rect => 0.0,128.0,300.0,77.0",
        "c3 rect => 7.0,133.0,286.0,44.0",
        "inh rect => 0.0,224.0,200.0,42.0",
        "c4 rect => 0.0,247.0,200.0,19.0",
        "lr rect => 0.0,285.0,200.0,42.0",
        "c5 rect => 0.0,285.0,200.0,19.0",
        "d1 rect => 0.0,371.0,300.0,21.0",
        "b2 rect => 0.0,411.0,300.0,49.0",
        "d2 rect => 0.0,439.0,300.0,21.0",
        "b3 rect => 0.0,479.0,300.0,49.0",
        "d3 rect => 0.0,479.0,300.0,21.0",
        "t1 rect => 0.0,547.0,300.0,42.0",
        "e1s rect => 122.4,547.0,55.2,19.0",
        "t2 rect => 0.0,608.0,300.0,42.0",
        "e2s rect => 102.9,608.0,94.3,19.0",
        "t3 rect => 0.0,669.0,300.0,42.0",
        "e3s rect => 132.7,669.0,34.6,19.0",
        "f1 rect => 0.0,730.0,300.0,21.0",
        "f2 rect => 7.0,800.0,293.0,21.0",
        "g3 rect => 0.0,865.0,300.0,46.0",
        "f3 rect => 0.0,865.0,300.0,21.0",
        "c1 side => bottom",
        "c4s side (inherited) => bottom",
        "c5 side (left) => top",
        "td side (inherited) => bottom",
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
            std::cerr << "caption-side: got " << line << ", want " << want << "\n";
            ++wrong;
        }
        if (end == std::string::npos) break;
        at = end + 1;
    }
    std::cerr << "caption-side: " << (asked - wrong) << " of " << asked << " rows answered as Chromium 158\n";
    assert(wrong == 0);
}
