// Phase 1719, finding 1719: `justify-content: normal` is its own
// value, apart from `start`. In a grid, normal stretches auto tracks
// with the container's free space (Grid §12.6, Align §10) and start
// leaves them at content width; sharing one value made the engine
// stretch under `start` too. Flex reads normal as flex-start, as
// before. Rectangles are Chromium's (the probe of task 1661), read
// against the first grid.
TEST(justify_content_normal_stretches_auto_tracks) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.load(R"HTML(<!doctype html><html><head><meta charset="utf-8"><style>
body{margin:0;font:16px/20px monospace;width:300px}
.g{display:grid;width:300px;margin-bottom:4px;background:#eee}
.g>div{height:10px;width:30px}
#S{grid-template-columns:auto auto;justify-content:start}
#N{grid-template-columns:auto auto;justify-content:normal}
#D{grid-template-columns:auto auto}
#F{grid-template-columns:auto auto;justify-content:flex-start}
#P{grid-template-columns:auto auto;place-content:start}
#Q{grid-template-columns:auto auto;place-content:stretch}
.f{display:flex;width:300px;margin-bottom:4px;background:#eee}
.f>div{height:10px}
#X{justify-content:normal}
#Y{justify-content:start}
</style></head><body>
<div class="g" id="S"><div id="S1"></div><div id="S2" style="width:90px"></div></div>
<div class="g" id="N"><div id="N1"></div><div id="N2" style="width:90px"></div></div>
<div class="g" id="D"><div id="D1"></div><div id="D2" style="width:90px"></div></div>
<div class="g" id="F"><div id="F1"></div><div id="F2" style="width:90px"></div></div>
<div class="g" id="P"><div id="P1"></div><div id="P2" style="width:90px"></div></div>
<div class="g" id="Q"><div id="Q1"></div><div id="Q2" style="width:90px"></div></div>
<div class="f" id="X"><div id="X1" style="width:30px"></div><div id="X2" style="width:90px"></div></div>
<div class="f" id="Y"><div id="Y1" style="width:30px"></div><div id="Y2" style="width:90px"></div></div>
</body></html>)HTML");
    JsInterpreter& js = page.js;
    const std::string rects = js.eval(R"JS(
        var out = [];
        var ids = ['S1','S2','N1','N2','D1','D2','F1','F2','P1','P2','Q1','Q2','X1','X2','Y1','Y2'];
        var top = document.getElementById('S').getBoundingClientRect().top;
        for (var i = 0; i < ids.length; i++) { var r = document.getElementById(ids[i]).getBoundingClientRect(); out.push(ids[i] + ' ' + [r.left, r.top - top, r.width, r.height].join(',')); }
        out.push('computed=' + getComputedStyle(document.getElementById('S')).justifyContent + '/' +
                 getComputedStyle(document.getElementById('N')).justifyContent + '/' +
                 getComputedStyle(document.getElementById('D')).justifyContent);
        out.join('\n');
    )JS").to_string();
    const std::string expected = R"TXT(S1 0,0,30,10
S2 30,0,90,10
N1 0,14,30,10
N2 120,14,90,10
D1 0,28,30,10
D2 120,28,90,10
F1 0,42,30,10
F2 30,42,90,10
P1 0,56,30,10
P2 30,56,90,10
Q1 0,70,30,10
Q2 120,70,90,10
X1 0,84,30,10
X2 30,84,90,10
Y1 0,98,30,10
Y2 30,98,90,10
computed=start/normal/normal)TXT";
    if (rects != expected) std::fprintf(stderr, "RECTS:\n%s\n--- expected:\n%s\n", rects.c_str(), expected.c_str());
    assert(rects == expected);
}
