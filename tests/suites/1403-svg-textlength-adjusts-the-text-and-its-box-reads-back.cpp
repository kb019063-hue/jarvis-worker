// Phase 1403, finding 1403: an SVG `textLength` reached neither the pen
// nor the box. `textLength="200"` on a `<text>` whose natural advance is
// 82.0px rendered at its natural width where Chromium 158.0.8127.0
// renders at 200.0 (spacing and `lengthAdjust="spacingAndGlyphs"` both),
// `textLength="40"` on an eight-glyph run was not compressed to 40.0,
// `text-anchor="middle"` with `textLength="300"` put the box at x -31.0
// against -140.0, a run under a `<tspan textLength>` pushed nothing after
// it (the follower of a `textLength="60"` run started at 123.5 against
// 125.4), and every `<text>` box read `0.0,0.0,0.0,0.0` against
// `10.0,13.0,200.0,46.0` -- even with no `textLength` at all, where
// Chromium reads `10.0,133.0,82.0,46.0` -- while an SVG `<rect>` read
// `10.0,10.0,100.0,40.0` in both. The `textLength` IDL property was
// `undefined` against `[object SVGAnimatedLength]`.
//
// The adjustment now reaches the pen and the box: `spacing` adds the
// difference between the declared and natural advances to the gaps
// between the glyphs (and one `per_gap` past the last, where Chromium's
// pen lands), `spacingAndGlyphs` scales the run about its start, a run of
// one glyph under `spacing` keeps its natural advance while under
// `spacingAndGlyphs` it scales, a `textLength` that is not positive is
// not an adjustment at all, `text-anchor` measures the adjusted extent,
// the text box reads back the font's rounded ascent and descent around
// the adjusted advance -- reaching as far as the ink when the ink reaches
// further -- and a `<tspan>`'s box is its share of the run its root
// `<text>` lays out, pen included.
//
// The oracle is Chromium 158.0.8127.0, measured on 23 December 2026
// with the install `tools/watch/chrome.sh` uses (`build/reference`).
// Every expected answer below is Chromium's. The page is one `<svg>` of
// twenty-five `<text>` elements in a body of no width, each reading one
// rectangle or one `textLength` property.
//
// Still open, and not asserted here: `getComputedTextLength`,
// `getExtentOfChar` and `getStartPositionOfChar` are not functions here
// at all (each a row of its own -- the per-character positions a
// `textLength` shifts are readable there and not here); `lengthAdjust`'s
// IDL property is `undefined` against Chromium's
// `[object SVGAnimatedEnumeration]` (the attribute reads
// `spacingAndGlyphs` in both, which is what this page asserts); and an
// absent `textLength` answers `0` in `baseVal.value` against the natural
// advance Chromium gives it (82.21875px for `ZZZ` there, and that number
// is not even its own `measureText` answer, so the honest value here is
// left to its own row).
TEST(svg_textlength_adjusts_the_text_and_its_box_reads_back) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<body style="margin:0; width:800px">
<svg width="760" height="1300" xmlns="http://www.w3.org/2000/svg">
  <text id="t1" x="10" y="50" font-family="sans-serif" font-size="40" textLength="200">ABC</text>
  <text id="t2" x="10" y="110" font-family="sans-serif" font-size="40" textLength="200" lengthAdjust="spacingAndGlyphs">ABC</text>
  <text id="t3" x="10" y="170" font-family="sans-serif" font-size="40">ABC</text>
  <text id="t4" x="10" y="230" font-family="sans-serif" font-size="40" textLength="40">ABCDEFGH</text>
  <text id="t5" x="10" y="290" font-family="sans-serif" font-size="40" textLength="300" text-anchor="middle">ABC</text>
  <text id="u1" x="10" y="350" font-family="sans-serif" font-size="40" textLength="10">A</text>
  <text id="u2" x="10" y="410" font-family="sans-serif" font-size="40" textLength="100" lengthAdjust="spacingAndGlyphs">A</text>
  <text id="w1" x="10" y="470" font-family="sans-serif" font-size="40" textLength="0">ABC</text>
  <text id="w2" x="10" y="530" font-family="sans-serif" font-size="40" textLength="-50">ABC</text>
  <text id="x1" x="10" y="590" font-family="sans-serif" font-size="40">AB<tspan id="x1s" textLength="60">CD</tspan>E</text>
  <text id="x2" x="10" y="650" font-family="sans-serif" font-size="40">AB<tspan id="x2s">CD</tspan>E</text>
  <text id="x3" x="10" y="710" font-family="sans-serif" font-size="40">ABCD</text>
  <text id="z1" x="10" y="770" font-family="sans-serif" font-size="40"><tspan id="z1s" textLength="40" lengthAdjust="spacingAndGlyphs">AB</tspan>C</text>
  <text id="z2" x="10" y="830" font-family="sans-serif" font-size="40"><tspan id="z2s" textLength="100">ABC</tspan>E</text>
  <text id="z3" x="10" y="890" font-family="sans-serif" font-size="40">AB<tspan id="z3s" textLength="100" lengthAdjust="spacingAndGlyphs">CD</tspan>E</text>
  <text id="z4" x="10" y="950" font-family="sans-serif" font-size="40" textLength="40">AA</text>
  <text id="z5" x="10" y="1010" font-family="sans-serif" font-size="40" textLength="100" lengthAdjust="spacingAndGlyphs">AA</text>
  <text id="z6" x="10" y="1070" font-family="sans-serif" font-size="40" textLength="80">AA</text>
  <text id="m1" x="10" y="1130" font-family="sans-serif" font-size="40" textLength="120">ABC</text>
  <text id="n1" x="10" y="1190" font-family="sans-serif" font-size="16">A</text>
  <text id="n2" x="200" y="1190" font-family="sans-serif" font-size="100">ABC</text>
</svg>)HTML";

    const char* const MEASURE = R"JS((function() {
  var out = [];
  function rect(id) { var e = document.getElementById(id); if (!e) return 'missing'; var b = e.getBoundingClientRect(); return [b.x.toFixed(1), b.y.toFixed(1), b.width.toFixed(1), b.height.toFixed(1)].join(','); }
  ['t1','t2','t3','t4','t5','u1','u2','w1','w2','x1','x1s','x2','x2s','x3','z1','z1s','z2','z2s','z3','z3s','z4','z5','z6','n1','n2'].forEach(function (id) { out.push(id + ' rect => ' + rect(id)); });
  out.push('t1 attr => ' + document.getElementById('t1').getAttribute('textLength'));
  out.push('t2 adjust attr => ' + document.getElementById('t2').getAttribute('lengthAdjust'));
  out.push('t1 prop => ' + document.getElementById('t1').textLength);
  out.push('t1 baseVal => ' + document.getElementById('t1').textLength.baseVal.value);
  var m1 = document.getElementById('m1');
  m1.setAttribute('textLength', '150');
  out.push('m1 after setAttribute => ' + m1.textLength.baseVal.value + ' ' + rect('m1'));
  m1.setAttribute('textLength', '120');
  out.push('m1 back => ' + rect('m1'));
  return out.join('\n');
})())JS";

    const char* const EXPECTED[] = {
        "t1 rect => 10.0,13.0,200.0,46.0",
        "t2 rect => 10.0,73.0,200.0,46.0",
        "t3 rect => 10.0,133.0,82.0,46.0",
        "t4 rect => 10.0,193.0,40.0,46.0",
        "t5 rect => -140.0,253.0,300.0,46.0",
        "u1 rect => 10.0,313.0,28.0,46.0",
        "u2 rect => 10.0,373.0,102.3,46.0",
        "w1 rect => 10.0,433.0,82.0,46.0",
        "w2 rect => 10.0,493.0,82.0,46.0",
        "x1 rect => 10.0,553.0,140.6,46.0",
        "x1s rect => 64.1,553.0,60.0,46.0",
        "x2 rect => 10.0,613.0,138.1,46.0",
        "x2s rect => 64.1,613.0,58.7,46.0",
        "x3 rect => 10.0,673.0,112.8,46.0",
        "z1 rect => 10.0,733.0,67.9,46.0",
        "z1s rect => 10.0,733.0,40.0,46.0",
        "z2 rect => 10.0,793.0,134.3,46.0",
        "z2s rect => 10.0,793.0,100.0,46.0",
        "z3 rect => 10.0,853.0,179.4,46.0",
        "z3s rect => 64.1,853.0,100.0,46.0",
        "z4 rect => 10.0,913.0,40.6,46.0",
        "z5 rect => 10.0,973.0,101.1,46.0",
        "z6 rect => 10.0,1033.0,80.6,46.0",
        "n1 rect => 10.0,1175.0,11.0,19.0",
        "n2 rect => 200.0,1097.0,205.1,117.0",
        "t1 attr => 200",
        "t2 adjust attr => spacingAndGlyphs",
        "t1 prop => [object SVGAnimatedLength]",
        "t1 baseVal => 200",
        "m1 after setAttribute => 150 10.0,1093.0,150.0,46.0",
        "m1 back => 10.0,1093.0,120.0,46.0",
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
            std::cerr << "textLength: got " << line << ", want " << want << "\n";
            ++wrong;
        }
        if (end == std::string::npos) break;
        at = end + 1;
    }
    std::cerr << "textLength: " << (asked - wrong) << " of " << asked
              << " rows answered as Chromium 158\n";
    assert(wrong == 0);
}
