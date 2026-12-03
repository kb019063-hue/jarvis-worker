// Phase 677, finding 677: a shape drawn far outside the canvas casts its
// offset shadow onto it — the offset is never clamped away.
//
// Found against Skia (Dunlin's independent comparison on PR #676): on a
// 20x16 canvas, `shadowOffsetX = -99990` with `fillRect(100000, 3, 4, 4)`
// paints red at x = 10..13, because the shadow of the source rectangle lands
// at [100000 - 99990, 100004 - 99990) = [10, 14). The first cut of this phase
// clamped the offset to a window around the canvas and lost exactly that
// shadow. The shadow-relevant region now travels with the true offset — it is
// always canvas + 2 * reach wide, wherever it sits — so distant geometry and
// distant offsets cancel out instead of being refused.
TEST(canvas_shadow_huge_offset_roundtrip) {
    TestPage page;
    JsInterpreter& js = page.js;

    // The Skia case, sharp: the shadow of the far-off rectangle lands on the
    // canvas, opaque, exactly where the arithmetic puts it.
    js.eval("var c = document.createElement('canvas'); c.width = 20; c.height = 16;"
            "var ctx = c.getContext('2d');"
            "function px(x,y) { var d = ctx.getImageData(0,0,20,16).data;"
            "var i = (y*20+x)*4; return d[i] + ',' + d[i+1] + ',' + d[i+2] + ',' + d[i+3]; }");
    js.eval("ctx.shadowColor = 'red'; ctx.shadowOffsetX = -99990;"
            "ctx.fillRect(100000, 3, 4, 4);");
    assert(js.eval("px(10,3)").to_string() == "255,0,0,255");
    assert(js.eval("px(13,6)").to_string() == "255,0,0,255");
    // One past each edge of the landed shadow: nothing.
    assert(js.eval("px(14,3)").to_string() == "0,0,0,0");
    assert(js.eval("px(10,7)").to_string() == "0,0,0,0");
    assert(js.eval("px(9,3)").to_string() == "0,0,0,0");

    // And it is the same shadow its on-canvas translation casts: canvas B
    // draws the rectangle where the offset would put it, with no offset, and
    // every pixel outside B's rectangle must agree pixel for pixel — blur 2
    // included, so the reach-padded region at a distant offset is exercised.
    js.eval("var c2 = document.createElement('canvas'); c2.width = 20; c2.height = 16;"
            "var ctx2 = c2.getContext('2d');"
            "ctx2.shadowColor = 'red'; ctx2.shadowBlur = 2; ctx2.shadowOffsetX = -99990;"
            "ctx2.fillRect(100000, 3, 4, 4);"
            "var cb = document.createElement('canvas'); cb.width = 20; cb.height = 16;"
            "var ctxB = cb.getContext('2d');"
            "ctxB.shadowColor = 'red'; ctxB.shadowBlur = 2;"
            "ctxB.fillRect(10, 3, 4, 4);"
            "var mismatches = function () { var da = ctx2.getImageData(0,0,20,16).data;"
            "var db = ctxB.getImageData(0,0,20,16).data; var bad = 0;"
            "for (var y = 0; y < 16; y++) { for (var x = 0; x < 20; x++) {"
            "  if (x >= 10 && x < 14 && y >= 3 && y < 7) continue;"
            "  var i = (y*20+x)*4;"
            "  if (da[i] !== db[i] || da[i+1] !== db[i+1] || da[i+2] !== db[i+2] || da[i+3] !== db[i+3]) bad++; } }"
            "return bad; }");
    assert(js.eval("mismatches()").to_string() == "0");

    // The same on an OffscreenCanvas, which shares this pipeline.
    js.eval("var oc = new OffscreenCanvas(20, 16);"
            "var octx = oc.getContext('2d');"
            "octx.shadowColor = 'red'; octx.shadowOffsetX = -99990;"
            "octx.fillRect(100000, 3, 4, 4);"
            "function opx(x,y) { var d = octx.getImageData(0,0,20,16).data;"
            "var i = (y*20+x)*4; return d[i] + ',' + d[i+1] + ',' + d[i+2] + ',' + d[i+3]; }");
    assert(js.eval("opx(10,3)").to_string() == "255,0,0,255");
    assert(js.eval("opx(14,3)").to_string() == "0,0,0,0");
}
