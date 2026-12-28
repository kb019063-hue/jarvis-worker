// Phase 717, finding 717: `textRendering` is live, and `optimizeSpeed` turns
// kerning off.
//
// The attribute was stored and read back but changed nothing: the same
// measurement came out of the shaper whatever it said. `fontKerning` decides
// explicitly when it is `none` or `normal`; an `auto` `fontKerning` follows
// `textRendering`, whose `optimizeSpeed` unkerns (CSS Text's text-rendering;
// `optimizeLegibility` and `geometricPrecision` keep it). "AV" carries a kern
// pair, and the assertions are differences, not numbers — the same shape the
// Phase 417 suite holds its `fontKerning` assertions to, so they hold for any
// face the host serves.
TEST(canvas_text_rendering_gates_kerning) {
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval("var c = document.createElement('canvas'); c.width = 300; c.height = 90;"
            "var ctx = c.getContext('2d');"
            "ctx.font = '40px sans-serif'; ctx.fontKerning = 'auto'; ctx.letterSpacing = '0px';"
            "var w = function () { return ctx.measureText('AV').width; };"
            "ctx.textRendering = 'auto';"
            "var autoW = w();"
            "ctx.textRendering = 'optimizeSpeed';"
            "var speedW = w();"
            "ctx.textRendering = 'auto'; ctx.fontKerning = 'none';"
            "var noneW = w();"
            "ctx.textRendering = 'optimizeSpeed'; ctx.fontKerning = 'normal';"
            "var speedNormalW = w();"
            "ctx.fontKerning = 'auto'; ctx.textRendering = 'optimizeLegibility';"
            "var legW = w();"
            "ctx.textRendering = 'geometricPrecision';"
            "var geoW = w();");

    // The speed answer is the unkerned advance: different from the kerned one,
    // and the same measurement `fontKerning: "none"` gives. Before this phase
    // every answer here was `autoW`, which is the defect.
    assert(js.eval("String(speedW !== autoW)").to_string() == "true");
    assert(js.eval("String(speedW === noneW)").to_string() == "true");
    // An explicit `fontKerning` wins over `textRendering` in both directions.
    assert(js.eval("String(speedNormalW === autoW)").to_string() == "true");
    assert(js.eval("String(noneW !== autoW)").to_string() == "true");
    // Legibility and geometric precision keep the kerned advance.
    assert(js.eval("String(legW === autoW)").to_string() == "true");
    assert(js.eval("String(geoW === autoW)").to_string() == "true");

    // And the painter follows the measurer: the drawn pair's ink is not
    // narrower when kerning is off, because the advance is wider.
    js.eval("ctx.textRendering = 'auto'; ctx.clearRect(0,0,300,90);"
            "ctx.fillStyle = '#ffffff'; ctx.fillText('AV', 10, 60);"
            "var d = ctx.getImageData(0,0,300,90).data; var mxAuto = 0;"
            "for (var y = 0; y < 90; y++) { for (var x = 0; x < 300; x++) {"
            " if (d[(y*300+x)*4+3] !== 0 && x > mxAuto) mxAuto = x; } }"
            "ctx.textRendering = 'optimizeSpeed'; ctx.clearRect(0,0,300,90);"
            "ctx.fillText('AV', 10, 60); d = ctx.getImageData(0,0,300,90).data; var mxSpeed = 0;"
            "for (var y = 0; y < 90; y++) { for (var x = 0; x < 300; x++) {"
            " if (d[(y*300+x)*4+3] !== 0 && x > mxSpeed) mxSpeed = x; } }");
    assert(js.eval("String(mxSpeed > mxAuto)").to_string() == "true");
}
