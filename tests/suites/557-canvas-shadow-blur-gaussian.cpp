// Phase 557, finding 557: Canvas `shadowBlur` uses a Gaussian with half-value sigma.
//
// The shadow path used three box passes and rounded `shadowBlur / 2` to an
// integer radius. The Canvas mapping is a standard deviation of half the value,
// and it must retain fractions. A one-pixel source makes the resulting discrete
// Gaussian weights observable away from the source shape.
TEST(canvas_shadow_blur_uses_gaussian_weights_and_fractional_sigma) {
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval("var c = document.createElement('canvas'); c.width = 24; c.height = 24;"
            "var ctx = c.getContext('2d');"
            "function alphaAt(x,y) { var d = ctx.getImageData(0,0,24,24).data;"
            "return d[(y*24+x)*4+3]; }");
    js.eval("ctx.shadowColor = '#000000'; ctx.shadowBlur = 2;"
            "ctx.shadowOffsetX = 4; ctx.shadowOffsetY = 4;"
            "ctx.fillStyle = '#ffffff'; ctx.fillRect(5,5,1,1);");

    // shadowBlur=2 means sigma=1. The normalized 7-tap Gaussian gives a
    // one-pixel impulse alpha 41 at the centre, 25 axially, 15 diagonally, and
    // 5 two pixels away. The (4,4) offset keeps every sample off the white
    // source shape so these are shadow-only pixels.
    assert(js.eval("alphaAt(9,9)").to_string() == "41");
    assert(js.eval("alphaAt(10,9)").to_string() == "25");
    assert(js.eval("alphaAt(10,10)").to_string() == "15");
    assert(js.eval("alphaAt(11,9)").to_string() == "5");
    assert(js.eval("alphaAt(5,5)").to_string() == "255");

    // A half-sized sigma is not rounded up to a one-pixel box radius:
    // shadowBlur=1 means sigma=0.5 and produces a sharper Gaussian impulse.
    js.eval("var c2 = document.createElement('canvas'); c2.width = 24; c2.height = 24;"
            "ctx = c2.getContext('2d'); ctx.shadowColor = '#000000';"
            "ctx.shadowBlur = 1; ctx.shadowOffsetX = 4; ctx.shadowOffsetY = 4;"
            "ctx.fillStyle = '#ffffff'; ctx.fillRect(5,5,1,1);");
    assert(js.eval("alphaAt(9,9)").to_string() == "158");
    assert(js.eval("alphaAt(10,9)").to_string() == "21");
    assert(js.eval("alphaAt(10,10)").to_string() == "3");
}
