// Phase 717, finding 717: a filter value's `ex` is the referencing element's
// font's x-height, not half an em.
//
// §4.12.5.1.1 resolves a filter's lengths against the canvas element's
// computed style, so `blur(1ex)` is the x-height of the face the element's
// `font-family` names at its `font-size` — measured the same way the spacing
// parser now measures its ex, through the environment the filter parser
// already resolves `em` and `rem` against. The x-height is not asserted as a
// number: the suite measures it (whole pixels, on any host's face) with the
// spacing parser at the same font, and asks the filter's ex to agree with it
// and to differ from the half-em blur, which is exact and font-free.
TEST(canvas_filter_ex_is_the_element_fonts_x_height) {
    TestPage page;
    JsInterpreter& js = page.js;

    js.load_page("<!DOCTYPE html><body><canvas id='cv' width='120' height='80' "
                 "style=\"font-size: 64px; font-family: sans-serif;\"></canvas></body>");
    js.notify_document_loaded();
    // The element's font is 64px, so the half-em reading is exactly 32px —
    // and the x-height is measured where the ink is: a plain context at the
    // same font, whose `1ex` letter spacing *is* the x-height.
    js.eval("var probe = document.createElement('canvas'); probe.width = 300; probe.height = 60;"
            "var pctx = probe.getContext('2d');"
            "pctx.font = '64px sans-serif';"
            // One character, because since Phase 1483 the canvas spaces every
            // character the last one included: `a` at `1ex` is exactly one gap,
            // where `ab` would be two and this reading double the x-height.
            "var pb = (function(){ pctx.letterSpacing = '0px'; return pctx.measureText('a').width; })();"
            "var px_ = (function(){ pctx.letterSpacing = '1ex'; return pctx.measureText('a').width; })();"
            "window.xh = px_ - pb;"
            "var ctx = document.getElementById('cv').getContext('2d');"
            "var draw = function () { ctx.filter = 'none'; ctx.clearRect(0,0,120,80);"
            "ctx.fillStyle = '#ffffff'; ctx.fillRect(35, 25, 50, 30); };"
            "var snap = function (filter) { draw(); ctx.filter = filter;"
            "ctx.fillStyle = '#000000'; ctx.fillRect(55, 35, 10, 10);"
            "return Array.from(ctx.getImageData(0,0,120,80).data).join(','); };"
            "window.exImg = snap('blur(1ex)');"
            "window.halfemImg = snap('blur(32px)');"
            "window.xhImg = snap('blur(' + window.xh + 'px)');"
            "window.noneImg = snap('none');"
            "var eq = function (a, b) { return a === b; };");

    // Not a trivial pass: the measurement is a whole-pixel x-height, not half
    // an em, and a blur really blurs.
    assert(js.eval("String(window.xh > 0 && window.xh === Math.round(window.xh))").to_string() == "true");
    assert(js.eval("String(window.xh !== 32)").to_string() == "true");
    assert(js.eval("eq(window.exImg, window.noneImg)").to_string() == "false");
    // The ex blur is the x-height blur and is not the half-em one: before this
    // phase `blur(1ex)` and `blur(32px)` were the same image, which is the
    // defect.
    assert(js.eval("eq(window.exImg, window.xhImg)").to_string() == "true");
    assert(js.eval("eq(window.exImg, window.halfemImg)").to_string() == "false");
}
