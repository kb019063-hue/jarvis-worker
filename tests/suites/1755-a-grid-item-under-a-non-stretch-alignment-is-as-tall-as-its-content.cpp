// Phase 1755, finding 1755: the block-axis half of task
// 1661-justify-items-centres-an-empty-auto-item (Phase 1713 did the
// inline axis): a grid item whose `height` is `auto` and whose
// alignment in its row is not `stretch` is as tall as its content,
// and the alignment places that box in the row. The measurements
// below transpose Phase 1713's table: a 300px grid with
// `grid-template-rows: auto 50px`, a 30px first item and a second
// item in the 50px row, which runs from y = 30 to y = 80 (its middle
// is 55). Chromium 158's empty item under `center` is at y = 55 with
// height 0; `start` at the row's start (30), `end` at its far edge
// (80), and `align-self: end` does the same for one item.
TEST(a_grid_item_under_a_non_stretch_alignment_is_as_tall_as_its_content) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.load(R"HTML(<!doctype html><html><head><meta charset="utf-8"><style>
body{margin:0;font:16px/20px monospace}
.g{display:grid;grid-template-rows:auto 50px;width:300px;margin-bottom:4px}
.g>div:first-child{width:30px;height:30px}
</style></head><body>
<div class="g" id="gc" style="align-items:center">
  <div></div><div id="ec"></div>
</div>
<div class="g" id="gs" style="align-items:start">
  <div></div><div id="es"></div>
</div>
<div class="g" id="ge" style="align-items:end">
  <div></div><div id="ee"></div>
</div>
<div class="g" id="gself">
  <div></div><div id="eself" style="align-self:end"></div>
</div>
<div class="g" id="gtext" style="align-items:center">
  <div></div><div id="etext">hi</div>
</div>
<div class="g" id="gh" style="align-items:center">
  <div></div><div id="eh" style="height:40px"></div>
</div>
<div class="g" id="gp" style="align-items:center">
  <div></div><div id="ep" style="height:50%"></div>
</div>
<div class="g" id="gd">
  <div></div><div id="ed"></div>
</div>
<div class="g" id="gsib" style="align-items:center;grid-template-columns:100px 100px;grid-template-rows:auto">
  <div style="height:50px"></div><div id="esib"></div>
</div>
<div class="g" id="gselfv" style="grid-template-columns:100px 100px;grid-template-rows:auto">
  <div style="height:50px"></div><div id="eselfv" style="align-self:center"></div>
</div>
<div class="g" id="gm" style="align-items:center">
  <div></div><div id="em" style="margin:10px 0"></div>
</div>
<div class="g" id="gchild" style="align-items:center">
  <div></div><div id="echild"><div style="height:30px"></div></div>
</div>
<div class="g" id="gspan" style="align-items:center;grid-template-rows:20px 20px">
  <div></div><div></div><div id="espan" style="grid-row:span 2"></div>
</div>
<div class="g" id="gfr" style="align-items:center;height:200px;grid-template-rows:1fr 1fr">
  <div></div><div id="efr"></div>
</div>
<div id="gbase" style="display:grid;grid-template-columns:100px 100px;grid-template-rows:50px;width:300px;margin-bottom:4px;font:16px/20px monospace">
  <div id="tbase" style="align-self:baseline">hi</div><div id="ebase" style="align-self:baseline"></div>
</div>
<div id="ggrow" style="display:grid;grid-template-columns:100px 100px;width:300px;font:16px/20px monospace">
  <div id="grow1" style="height:30px;align-self:baseline"></div><div id="grow2" style="align-self:baseline">hi<br>hi</div>
</div>
</body></html>)HTML");
    JsInterpreter& js = page.js;
    const std::string rects = js.eval(R"JS(
        var out = [];
        var ids = ['ec','es','ee','eself','etext','eh','ep','ed','esib','eselfv','em','echild','espan','efr','tbase','ebase','grow1','grow2'];
        var top = document.getElementById('gc').getBoundingClientRect().top;
        for (var i = 0; i < ids.length; i++) { var r = document.getElementById(ids[i]).getBoundingClientRect(); out.push(ids[i] + ' ' + [r.left, r.top - top, r.width, r.height].join(',')); }
        out.join('\n');
    )JS").to_string();
    const std::string expected = R"TXT(ec 0,55,300,0
es 0,114,300,0
ee 0,248,300,0
eself 0,332,300,0
etext 0,381,300,20
eh 0,455,300,40
ep 0,546.5,300,25
ed 0,618,300,50
esib 100,697,100,0
eselfv 100,751,100,0
em 0,835,300,0
echild 0,904,300,30
espan 0,998,300,0
efr 0,1159.5,300,0
tbase 0,1206,100,20
ebase 100,1221,100,0
grow1 0,1260,100,30
grow2 100,1275,100,40)TXT";
    if (rects != expected) std::fprintf(stderr, "RECTS:\n%s\n--- expected:\n%s\n", rects.c_str(), expected.c_str());
    assert(rects == expected);
}
