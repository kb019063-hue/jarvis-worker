// Phase 1791, finding 1791: the boundaries of task 1667 that
// Phases 1667 (placement) and 1696 (paint) did not hold to the page:
// the order-modified list in a column container, in wrapped lines
// (both wrap directions, both axes) and under `direction: rtl`.
// CSS Flexbox 1 §5.4: the items are placed in order-modified
// document order — sorted stably by `order` — in every direction
// and wrapping mode; row-reverse and column-reverse reverse the
// placement of that list, rtl reads the row's main axis right to
// left, and wrap-reverse stacks the first line at the cross-end.
// The first three containers are Phase 1667's own measured rows
// (Chromium 158, 300px row, 10px items): order 2 of 50px then order 1
// of 30px lands at x 30, 0; order 1, 1, 0 of 50/30/20 lands at 20, 70,
// 0; row-reverse with order -1, 0, 1 lands at 250, 220, 200. Paint
// order is Phase 1696's suite; `document.elementFromPoint` answers
// null in this engine for every element, so no hit test can measure
// it here.
TEST(flex_items_are_placed_in_order_modified_document_order) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.load(R"HTML(<!doctype html><html><head><meta charset="utf-8"><style>
body{margin:0;font:16px/20px monospace}
.f{display:flex;width:300px;margin-bottom:4px}
.f>div{height:10px}
</style></head><body>
<div class="f" id="fc1">
  <div id="a1" style="order:2;width:50px"></div><div id="b1" style="order:1;width:30px"></div>
</div>
<div class="f" id="fc2">
  <div id="a2" style="order:1;width:50px"></div><div id="b2" style="order:1;width:30px"></div><div id="c2" style="width:20px"></div>
</div>
<div class="f" id="fc3" style="flex-direction:row-reverse">
  <div id="a3" style="order:-1;width:50px"></div><div id="b3" style="width:30px"></div><div id="c3" style="order:1;width:20px"></div>
</div>
<div class="f" id="fc4" style="flex-direction:column">
  <div id="a4" style="order:2;width:30px;height:10px"></div><div id="b4" style="order:1;width:30px;height:20px"></div>
</div>
<div class="f" id="fc5" style="flex-wrap:wrap;width:100px">
  <div id="a5" style="order:3;width:40px"></div><div id="b5" style="order:1;width:40px"></div><div id="c5" style="order:2;width:40px"></div><div id="d5" style="order:0;width:40px"></div>
</div>
<div class="f" id="fc6" style="flex-direction:column-reverse">
  <div id="a6" style="order:1;width:30px;height:10px"></div><div id="b6" style="width:30px;height:20px"></div>
</div>
<div class="f" id="fc7">
  <div id="pA" style="order:2;width:100px;height:50px;position:relative;left:-50px"></div><div id="pB" style="order:1;width:100px;height:50px"></div>
</div>
<div class="f" id="fc8" style="flex-wrap:wrap-reverse;width:100px">
  <div id="a8" style="order:3;width:40px"></div><div id="b8" style="order:1;width:40px"></div><div id="c8" style="order:2;width:40px"></div><div id="d8" style="order:0;width:40px"></div>
</div>
<div class="f" id="fc9" style="flex-direction:column;flex-wrap:wrap;height:30px">
  <div id="a9" style="order:2;width:30px;height:20px"></div><div id="b9" style="width:30px;height:20px"></div><div id="c9" style="order:1;width:30px;height:20px"></div>
</div>
<div class="f" id="fc10" style="direction:rtl">
  <div id="a10" style="order:1;width:50px"></div><div id="b10" style="width:30px"></div>
</div>
</body></html>)HTML");
    JsInterpreter& js = page.js;
    const std::string rects = js.eval(R"JS(
        var out = [];
        var ids = ['a1','b1','c2','a2','b2','a3','b3','c3','b4','a4','d5','c5','b5','a5','a6','b6','pB','pA','b8','a8','d8','c8','b9','c9','a9','b10','a10'];
        var top = document.getElementById('fc1').getBoundingClientRect().top;
        for (var i = 0; i < ids.length; i++) { var r = document.getElementById(ids[i]).getBoundingClientRect(); out.push(ids[i] + ' ' + [r.left, r.top - top, r.width, r.height].join(',')); }
        out.join('\n');
    )JS").to_string();
    const std::string expected = R"TXT(a1 30,0,50,10
b1 0,0,30,10
c2 0,14,20,10
a2 20,14,50,10
b2 70,14,30,10
a3 250,28,50,10
b3 220,28,30,10
c3 200,28,20,10
b4 0,42,30,20
a4 0,62,30,10
d5 0,76,40,10
c5 0,86,40,10
b5 40,76,40,10
a5 40,86,40,10
a6 0,100,30,10
b6 0,110,30,20
pB 0,134,100,50
pA 50,134,100,50
b8 40,198,40,10
a8 40,188,40,10
d8 0,198,40,10
c8 0,188,40,10
b9 0,212,30,20
c9 100,212,30,20
a9 200,212,30,20
b10 270,246,30,10
a10 220,246,50,10)TXT";
    if (rects != expected) std::fprintf(stderr, "RECTS:\n%s\n--- expected:\n%s\n", rects.c_str(), expected.c_str());
    assert(rects == expected);
}
