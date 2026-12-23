// Phase 1351, finding 1351: `table-layout: fixed` ran its algorithm for a
// table whose `width` was `auto`, dividing the containing block between the
// first row's columns -- a fixed table over an `x`/`yy` first row and a
// 45-`w` second read 800.0px here (columns 64.0/736.0) where Chromium 158
// lays the table out automatically, later rows and all: 628.9px with the
// first column 606.0px, the later row's word, the same answer a plain auto
// table gets. The fixed algorithm now engages only for a definite table
// width -- a length or a percentage (`width: 300px` keeps 54.0/246.0 over
// a fat later row, `width: 80%` keeps 640.0 in both) -- and every
// `width: auto` table, fixed or not, runs the automatic algorithm.
//
// The oracle is Chromium 158.0.8127.0, measured on 22 December 2026 with
// the install `tools/watch/chrome.sh` uses (`build/reference`). Every
// expected answer below is Chromium's. The page is twelve tables in a body
// of no width, `font-family: sans-serif; font-size: 16px` on each table;
// each row reads one table's or cell's rectangle, or a computed
// `table-layout`. No answer depends on the width of a glyph beyond the
// metrics those rectangles already carry.
//
// Still open, and not asserted here: a width keyword with `fixed` --
// Chromium resolves it and stays fixed (`width: min-content` + fixed
// reads 64.0, `width: fit-content` + fixed reads 86.9) where the
// automatic algorithm answers 628.9 -- because `width: min-content` and
// `width: max-content` do not parse here at all (a div of them computes
// 798px, the auto fill, against Chromium's 44.0625px/87.8125px);
// `max-width` does not clamp a fixed table (150.0 there against 300.0
// here); and a colspan first row distributes differently under the
// automatic algorithm (169.6 against 194.8, the same on a plain auto
// table before this change) -- each a row of its own.
TEST(table_layout_fixed_needs_a_definite_width) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<body style="margin:0; width:800px">
<table id="t1" style="table-layout: fixed; width: 300px; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px">
  <tr><td id="a1" style="width: 50px; border: 1px solid black">x</td><td id="a2" style="border: 1px solid black">y</td></tr>
  <tr><td id="b1" style="border: 1px solid black">wwwwwwwwwwwwwwwwwwwwwwwwwwww</td><td id="b2" style="border: 1px solid black">z</td></tr>
</table><br>
<table id="t2" style="table-layout: fixed; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px">
  <tr><td id="c1" style="width: 80px; border: 1px solid black">x</td><td id="c2" style="border: 1px solid black">yyyyyyyyyyyyyyyyyyyy</td></tr>
  <tr><td id="d1" style="border: 1px solid black">narrow</td><td id="d2" style="border: 1px solid black">z</td></tr>
</table><br>
<table id="t3" style="table-layout: auto; width: 300px; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px">
  <tr><td id="e1" style="width: 50px; border: 1px solid black">x</td><td id="e2" style="border: 1px solid black">y</td></tr>
  <tr><td id="f1" style="border: 1px solid black">wwwwwwwwwwwwwwwwwwwwwwwwwwww</td><td id="f2" style="border: 1px solid black">z</td></tr>
</table><br>
<table id="p1" style="table-layout: fixed; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px">
  <tr><td id="p1a" style="width: 60px; border: 1px solid black">x</td><td id="p1b" style="border: 1px solid black">yy</td></tr>
  <tr><td style="border: 1px solid black">wwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwww</td><td style="border: 1px solid black">z</td></tr>
</table><br>
<table id="p3" style="table-layout: fixed; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px">
  <tr><td id="p3a" style="border: 1px solid black">aa</td><td id="p3b" style="border: 1px solid black">bbbbbb</td></tr>
  <tr><td style="border: 1px solid black">q</td><td style="border: 1px solid black">r</td></tr>
</table><br>
<table id="p8" style="table-layout: fixed; border-collapse: separate; border-spacing: 4px; font-family: sans-serif; font-size: 16px">
  <tr><td id="p8a" style="width: 60px; border: 1px solid black">x</td><td id="p8b" style="border: 1px solid black">yy</td></tr>
</table><br>
<table id="pct" style="table-layout: fixed; width: 100%; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px">
  <tr><td id="pcta" style="width: 25%; border: 1px solid black">x</td><td id="pctb" style="border: 1px solid black">y</td></tr>
  <tr><td style="border: 1px solid black">wwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwww</td><td style="border: 1px solid black">z</td></tr>
</table><br>
<table id="pcol" style="table-layout: fixed; border-collapse: collapse; width: 300px; font-family: sans-serif; font-size: 16px">
  <tr><td id="pcola" style="width: 50px; border: 2px solid black">x</td><td id="pcolb" style="border: 2px solid black">y</td></tr>
  <tr><td style="border: 2px solid black">wwwwwwwwwwwwwwwwwwwwwwwwwwwwww</td><td style="border: 2px solid black">z</td></tr>
</table><br>
<table id="k2" style="table-layout: fixed; min-width: 500px; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px">
  <tr><td id="k2a" style="width: 60px; border: 1px solid black">x</td><td style="border: 1px solid black">yy</td></tr>
  <tr><td style="border: 1px solid black">wwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwww</td><td style="border: 1px solid black">z</td></tr>
</table><br>
<table id="m2" style="table-layout: auto; width: fit-content; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px">
  <tr><td id="m2a" style="width: 60px; border: 1px solid black">x</td><td style="border: 1px solid black">yy</td></tr>
  <tr><td style="border: 1px solid black">wwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwww</td><td style="border: 1px solid black">z</td></tr>
</table><br>
<table id="m4" style="table-layout: auto; width: 300px; max-width: 150px; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px">
  <tr><td id="m4a" style="width: 60px; border: 1px solid black">x</td><td style="border: 1px solid black">yy</td></tr>
  <tr><td style="border: 1px solid black">wwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwww</td><td style="border: 1px solid black">z</td></tr>
</table><br>
<table id="m5" style="table-layout: auto; width: 300px; min-width: 450px; border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px">
  <tr><td id="m5a" style="width: 60px; border: 1px solid black">x</td><td style="border: 1px solid black">yy</td></tr>
  <tr><td style="border: 1px solid black">wwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwww</td><td style="border: 1px solid black">z</td></tr>
</table><br>
<table id="x1" style="border-collapse: separate; border-spacing: 0; font-family: sans-serif; font-size: 16px">
  <tr><td id="x1a" style="width: 60px; border: 1px solid black">x</td><td style="border: 1px solid black">yy</td></tr>
  <tr><td style="border: 1px solid black">wwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwww</td><td style="border: 1px solid black">z</td></tr>
</table>
)HTML";

    const char* const MEASURE = R"JS((function() {
  var out = [];
  function rect(id) { var e = document.getElementById(id); if (!e) return 'missing'; var b = e.getBoundingClientRect(); return b.x.toFixed(1) + ',' + b.width.toFixed(1); }
  ['t1','a1','a2','b1','b2','t2','c1','c2','d1','d2','t3','e1','e2','f1','f2','p1','p1a','p1b','p3','p3a','p3b','p8','p8a','p8b','pct','pcta','pctb','pcol','pcola','pcolb','k2','k2a','m2','m2a','m4','m4a','m5','m5a','x1','x1a'].forEach(function (id) { out.push(id + ' rect => ' + rect(id)); });
  out.push('t1 table-layout => ' + getComputedStyle(document.getElementById('t1')).tableLayout);
  out.push('t3 table-layout => ' + getComputedStyle(document.getElementById('t3')).tableLayout);
  return out.join('\n');
})())JS";

    const char* const EXPECTED[] = {
        "t1 rect => 0.0,300.0",
        "a1 rect => 0.0,54.0",
        "a2 rect => 54.0,246.0",
        "b1 rect => 0.0,54.0",
        "b2 rect => 54.0,246.0",
        "t2 rect => 0.0,277.4",
        "c1 rect => 0.0,84.0",
        "c2 rect => 84.0,193.4",
        "d1 rect => 0.0,84.0",
        "d2 rect => 84.0,193.4",
        "t3 rect => 0.0,383.9",
        "e1 rect => 0.0,370.4",
        "e2 rect => 370.4,13.5",
        "f1 rect => 0.0,370.4",
        "f2 rect => 370.4,13.5",
        "p1 rect => 0.0,1335.5",
        "p1a rect => 0.0,1312.6",
        "p1b rect => 1312.6,22.9",
        "p3 rect => 0.0,88.5",
        "p3a rect => 0.0,23.6",
        "p3b rect => 23.6,64.9",
        "p8 rect => 0.0,98.9",
        "p8a rect => 4.0,64.0",
        "p8b rect => 72.0,22.9",
        "pct rect => 0.0,800.0",
        "pcta rect => 0.0,204.0",
        "pctb rect => 204.0,596.0",
        "pcol rect => 0.0,300.0",
        "pcola rect => 1.0,54.0",
        "pcolb rect => 55.0,244.0",
        "k2 rect => 0.0,628.9",
        "k2a rect => 0.0,606.0",
        "m2 rect => 0.0,628.9",
        "m2a rect => 0.0,606.0",
        "m4 rect => 0.0,628.9",
        "m4a rect => 0.0,606.0",
        "m5 rect => 0.0,628.9",
        "m5a rect => 0.0,606.0",
        "x1 rect => 0.0,1335.5",
        "x1a rect => 0.0,1312.6",
        "t1 table-layout => fixed",
        "t3 table-layout => auto",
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
            std::cerr << "table layout: got " << line << ", want " << want << "\n";
            ++wrong;
        }
        if (end == std::string::npos) break;
        at = end + 1;
    }
    std::cerr << "table layout: " << (asked - wrong) << " of " << asked << " rows answered as Chromium 158\n";
    assert(wrong == 0);
}
