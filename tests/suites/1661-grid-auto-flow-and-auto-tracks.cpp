// Phase 1661, finding 1661: `grid-auto-flow` places the auto items column by column for
// `column` and back-fills for `dense`, and an `auto` track is content-sized, so `justify-content`
// distributes the space such a track leaves (CSS Grid §7.7, §8.5, §7.2.3, §12.6). Until this
// phase the flow was never read, and `auto` was a `1fr`. Every rectangle here is Chromium 158's,
// read on `.scratch-next/fg/suite.html` and `suite.js` (not committed), relative to the grid A.
TEST(grid_auto_flow_places_columns_and_auto_tracks_size_to_content) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.load(R"HTML(<!doctype html><html><head><meta charset="utf-8"><style>
body{margin:0;font:16px/20px monospace;width:300px}
.g{display:grid;width:300px;margin-bottom:4px;background:#eee}
.g>div{height:10px}
#A{grid-template-columns:40px 40px;grid-auto-flow:column;grid-template-rows:20px}
#B{grid-template-columns:40px;grid-template-rows:20px 20px;grid-auto-flow:column}
#C{grid-template-rows:20px 20px;grid-auto-flow:column}
#D{grid-template-columns:auto auto;justify-content:center}
#E{grid-template-columns:auto auto;justify-content:space-between}
#F{grid-template-columns:auto auto;justify-content:end}
#G{grid-template-columns:50px 50px 50px;grid-auto-rows:10px}
#H{grid-template-columns:50px 50px 50px;grid-auto-rows:10px;grid-auto-flow:row dense}
#I{grid-template-columns:50px 50px 50px;grid-auto-rows:10px;grid-auto-flow:row}
#J{grid-template-columns:40px 40px;grid-auto-flow:column;grid-template-rows:20px 20px}
</style></head><body>
<div class="g" id="A"><div id="A1"></div><div id="A2"></div><div id="A3"></div></div>
<div class="g" id="B"><div id="B1"></div><div id="B2"></div><div id="B3"></div><div id="B4"></div><div id="B5"></div></div>
<div class="g" id="C"><div id="C1"></div><div id="C2"></div><div id="C3"></div><div id="C4"></div><div id="C5"></div></div>
<div class="g" id="D"><div id="D1" style="width:30px"></div><div id="D2" style="width:20px"></div></div>
<div class="g" id="E"><div id="E1" style="width:40px"></div><div id="E2" style="width:20px"></div></div>
<div class="g" id="F"><div id="F1" style="width:40px"></div><div id="F2" style="width:20px"></div></div>
<div class="g" id="G"><div id="G1" style="grid-column:span 3"></div><div id="G2" style="grid-column:span 2"></div><div id="G3"></div></div>
<div class="g" id="H"><div id="H1"></div><div id="H2" style="grid-column:span 3"></div><div id="H3"></div></div>
<div class="g" id="I"><div id="I1"></div><div id="I2" style="grid-column:span 3"></div><div id="I3"></div></div>
<div class="g" id="J"><div id="J1"></div><div id="J2"></div><div id="J3"></div></div>
</body></html>)HTML");
    JsInterpreter& js = page.js;
    const std::string rects = js.eval(R"JS(
        var out = [];
        var ids = ['A1','A2','A3','B1','B2','B3','B4','B5','C1','C2','C3','C4','C5','D1','D2','E1','E2','F1','F2','G1','G2','G3','H1','H2','H3','I1','I2','I3','J1','J2','J3'];
        function OUT(s) { out.push(s); }
        for (var i = 0; i < ids.length; i++) { var r = document.getElementById(ids[i]).getBoundingClientRect(); OUT(ids[i] + ' ' + [r.left, r.top - document.getElementById('A').getBoundingClientRect().top, r.width, r.height].join(',')); }
        out.join('\n');
    )JS").to_string();
    const std::string expected = R"TXT(A1 0,0,40,10
A2 40,0,40,10
A3 80,0,220,10
B1 0,24,40,10
B2 0,44,40,10
B3 40,24,130,10
B4 40,44,130,10
B5 170,24,130,10
C1 0,68,100,10
C2 0,88,100,10
C3 100,68,100,10
C4 100,88,100,10
C5 200,68,100,10
D1 125,112,30,10
D2 155,112,20,10
E1 0,126,40,10
E2 280,126,20,10
F1 240,140,40,10
F2 280,140,20,10
G1 0,154,150,10
G2 0,164,100,10
G3 100,164,50,10
H1 0,178,50,10
H2 0,188,150,10
H3 50,178,50,10
I1 0,202,50,10
I2 0,212,150,10
I3 0,222,50,10
J1 0,236,40,10
J2 0,256,40,10
J3 40,236,40,10)TXT";
    if (rects != expected) std::fprintf(stderr, "RECTS:\n%s\n--- expected:\n%s\n", rects.c_str(), expected.c_str());
    assert(rects == expected);
}
