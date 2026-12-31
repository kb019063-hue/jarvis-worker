// Phase 941, finding 941: setting a canvas's width or height resets its 2D
// rendering context to its default state (HTML §4.12.5.1.1).
//
// Measured against Chromium 158 (tools/watch/try.sh):
//   * Setting `c.width` or `c.height` to any value — including its current
//     value — replaces the bitmap (transparent black, origin-clean), empties
//     the current default path and saved state stack, resets the CTM to
//     identity, drops the clip region, and restores every 2D drawing state
//     property (including `filter`, gradient/pattern paints, and the four
//     mirrored own JS properties `fillStyle`, `strokeStyle`, `lineWidth`,
//     `globalCompositeOperation`).
//   * Setting, changing, or removing the no-namespace `width`/`height` content
//     attribute on an HTML `<canvas>` (`setAttribute`, `setAttributeNS(null, …)`,
//     `removeAttribute`, `removeAttributeNS(null, …)`, `toggleAttribute`,
//     `Attr.value`) resizes the bitmap and resets the 2D context identically,
//     while removing an absent attribute, setting an unrelated or namespaced
//     attribute, changing CSS `style.width`/`style.height`, or reading
//     `c.width`/`c.height` leaves both bitmap and state untouched.
//   * `OffscreenCanvas.width`/`height` setters reset a 2D context too, whereas
//     `OffscreenCanvas.transferToImageBitmap()` replaces the bitmap without
//     resetting the 2D drawing state.
//   * `ctx.reset()` also resets `filter` (`"none"` and empty parsed list) and
//     clears the output bitmap to transparent black.

namespace {

std::string p941_pixel(JsInterpreter& js, const char* expr, int x, int y) {
    return js.eval(std::string("(function(){ var d = ") + expr +
                   ".getImageData(" + std::to_string(x) + ", " + std::to_string(y) +
                   ", 1, 1).data; return d[0] + ',' + d[1] + ',' + d[2] + ',' + d[3]; })()")
        .to_string();
}

void p941_dirty_context(JsInterpreter& js, const char* expr) {
    js.eval(std::string(R"((function(ctx){
        ctx.fillStyle = '#ff0000';
        ctx.strokeStyle = '#00ff00';
        ctx.lineWidth = 7;
        ctx.lineCap = 'round';
        ctx.lineJoin = 'bevel';
        ctx.miterLimit = 3;
        ctx.setLineDash([4, 2]);
        ctx.lineDashOffset = 5;
        ctx.globalAlpha = 0.4;
        ctx.globalCompositeOperation = 'lighter';
        ctx.font = '24px serif';
        ctx.textAlign = 'center';
        ctx.textBaseline = 'top';
        ctx.letterSpacing = '4px';
        ctx.wordSpacing = '6px';
        ctx.direction = 'rtl';
        ctx.fontKerning = 'none';
        ctx.fontStretch = 'condensed';
        ctx.fontVariantCaps = 'small-caps';
        ctx.textRendering = 'geometricPrecision';
        ctx.imageSmoothingEnabled = false;
        ctx.imageSmoothingQuality = 'high';
        ctx.shadowBlur = 9;
        ctx.shadowColor = 'rgb(1, 2, 3)';
        ctx.shadowOffsetX = 4;
        ctx.shadowOffsetY = -5;
        ctx.filter = 'blur(3px)';
        ctx.save();
        ctx.lineWidth = 11;
        ctx.fillStyle = '#123456';
        ctx.translate(3, 3);
        ctx.scale(2, 2);
        ctx.beginPath();
        ctx.rect(0, 0, 10, 10);
        ctx.clip();
        ctx.beginPath();
        ctx.moveTo(1, 1);
        ctx.lineTo(15, 1);
        ctx.lineTo(15, 15);
        ctx.closePath();
        ctx.fillRect(0, 0, 20, 20);
    })()") + expr + ");");
}

void p941_assert_default_state(JsInterpreter& js, const char* expr) {
    const std::string g(expr);
    assert(js.eval(g + ".fillStyle").to_string() == "#000000");
    assert(js.eval(g + ".strokeStyle").to_string() == "#000000");
    assert(js.eval(g + ".lineWidth").to_string() == "1");
    assert(js.eval(g + ".lineCap").to_string() == "butt");
    assert(js.eval(g + ".lineJoin").to_string() == "miter");
    assert(js.eval(g + ".miterLimit").to_string() == "10");
    assert(js.eval(g + ".getLineDash().join(',')").to_string().empty());
    assert(js.eval(g + ".lineDashOffset").to_string() == "0");
    assert(js.eval(g + ".globalAlpha").to_string() == "1");
    assert(js.eval(g + ".globalCompositeOperation").to_string() == "source-over");
    assert(js.eval(g + ".font").to_string() == "10px sans-serif");
    assert(js.eval(g + ".textAlign").to_string() == "start");
    assert(js.eval(g + ".textBaseline").to_string() == "alphabetic");
    assert(js.eval(g + ".letterSpacing").to_string() == "0px");
    assert(js.eval(g + ".wordSpacing").to_string() == "0px");
    assert(js.eval(g + ".direction").to_string() == "inherit");
    assert(js.eval(g + ".fontKerning").to_string() == "auto");
    assert(js.eval(g + ".fontStretch").to_string() == "normal");
    assert(js.eval(g + ".fontVariantCaps").to_string() == "normal");
    assert(js.eval(g + ".textRendering").to_string() == "auto");
    assert(js.eval(g + ".imageSmoothingEnabled").to_string() == "true");
    assert(js.eval(g + ".imageSmoothingQuality").to_string() == "low");
    assert(js.eval(g + ".shadowBlur").to_string() == "0");
    assert(js.eval(g + ".shadowOffsetX + ',' + " + g + ".shadowOffsetY").to_string() == "0,0");
    assert(js.eval(g + ".shadowColor.indexOf('rgba(0, 0, 0, 0') === 0").to_string() == "true");
    assert(js.eval(g + ".filter").to_string() == "none");
    assert(js.eval("(function(m){ return [m.a,m.b,m.c,m.d,m.e,m.f].join(','); })(" + g + ".getTransform())")
               .to_string() == "1,0,0,1,0,0");
    assert(js.eval(g + ".isPointInPath(5, 5)").to_string() == "false");
    assert(js.eval(g + ".isPointInStroke(5, 1)").to_string() == "false");
    // Saved state stack was emptied, not popped: restore() must not resurrect pre-resize state.
    js.eval(g + ".restore();");
    assert(js.eval(g + ".lineWidth").to_string() == "1");
    assert(js.eval(g + ".fillStyle").to_string() == "#000000");
    assert(p941_pixel(js, expr, 0, 0) == "0,0,0,0");
}

} // namespace

TEST(setting_canvas_width_or_height_resets_transform_and_full_2d_state) {
    TestPage page;
    JsInterpreter& js = page.js;

    // Task 935 exact repro: same width and different width.
    js.eval("var c1 = document.createElement('canvas'); c1.width = 20; c1.height = 20;"
            "var x1 = c1.getContext('2d');"
            "x1.translate(3, 3); c1.width = 20; x1.fillStyle = '#00f'; x1.fillRect(5, 5, 8, 8);");
    assert(p941_pixel(js, "x1", 5, 5) == "0,0,255,255");
    assert(p941_pixel(js, "x1", 13, 13) == "0,0,0,0");
    assert(js.eval("c1.getContext('2d') === x1").to_string() == "true");

    js.eval("var c2 = document.createElement('canvas'); c2.width = 20; c2.height = 20;"
            "var x2 = c2.getContext('2d');"
            "x2.translate(3, 3); c2.width = 21; x2.fillStyle = '#00f'; x2.fillRect(5, 5, 8, 8);");
    assert(p941_pixel(js, "x2", 5, 5) == "0,0,255,255");
    assert(p941_pixel(js, "x2", 13, 13) == "0,0,0,0");

    // Full drawing state reset on setting same width and on setting same height.
    js.eval("var c3 = document.createElement('canvas'); c3.width = 20; c3.height = 20;"
            "var x3 = c3.getContext('2d');");
    p941_dirty_context(js, "x3");
    js.eval("c3.width = 20;");
    p941_assert_default_state(js, "x3");

    js.eval("var c4 = document.createElement('canvas'); c4.width = 20; c4.height = 20;"
            "var x4 = c4.getContext('2d');");
    p941_dirty_context(js, "x4");
    js.eval("c4.height = 20;");
    p941_assert_default_state(js, "x4");

    // Complex transforms (rotate, scale, transform, setTransform) and sequential resizes.
    js.eval("var c5 = document.createElement('canvas'); c5.width = 20; c5.height = 20;"
            "var x5 = c5.getContext('2d');"
            "x5.rotate(Math.PI / 2); x5.scale(3, 4); x5.transform(1, 2, 3, 4, 5, 6);"
            "c5.width = 20;");
    assert(js.eval("(function(m){ return [m.a,m.b,m.c,m.d,m.e,m.f].join(','); })(x5.getTransform())")
               .to_string() == "1,0,0,1,0,0");
    js.eval("x5.translate(3, 3); c5.height = 20; x5.translate(2, 2);"
            "x5.fillStyle = '#0000ff'; x5.fillRect(1, 1, 4, 4);");
    assert(p941_pixel(js, "x5", 2, 2) == "0,0,0,0");
    assert(p941_pixel(js, "x5", 3, 3) == "0,0,255,255");
    assert(p941_pixel(js, "x5", 6, 6) == "0,0,255,255");
    assert(p941_pixel(js, "x5", 7, 7) == "0,0,0,0");

    // Painted effects actually clear: filter, globalAlpha, GCO, shadow, lineWidth, clip, path.
    js.eval("var cf = document.createElement('canvas'); cf.width = 20; cf.height = 20;"
            "var xf = cf.getContext('2d');"
            "xf.filter = 'invert(1)'; xf.globalAlpha = 0.2; xf.globalCompositeOperation = 'destination-over';"
            "xf.shadowColor = '#ff0000'; xf.shadowOffsetX = 6; xf.lineWidth = 10;"
            "xf.save(); xf.beginPath(); xf.rect(0, 0, 2, 2); xf.clip(); xf.save();"
            "xf.beginPath(); xf.rect(0, 0, 20, 20);"
            "cf.width = 20; xf.restore();");
    // Cleared path paints nothing.
    js.eval("xf.fillStyle = '#00ff00'; xf.fill();");
    assert(p941_pixel(js, "xf", 10, 10) == "0,0,0,0");
    // Unclipped, opaque, source-over, unfiltered, no shadow.
    js.eval("xf.fillStyle = '#0000ff'; xf.fillRect(2, 2, 4, 4);"
            "xf.fillStyle = '#ff0000'; xf.fillRect(2, 2, 4, 4);");
    assert(p941_pixel(js, "xf", 3, 3) == "255,0,0,255");
    assert(p941_pixel(js, "xf", 9, 3) == "0,0,0,0");

    // Gradient and pattern paints reset to #000000 and paint opaque black.
    js.eval("var cg = document.createElement('canvas'); cg.width = 20; cg.height = 20;"
            "var xg = cg.getContext('2d');"
            "var lg = xg.createLinearGradient(0, 0, 20, 0); lg.addColorStop(0, '#ff0000'); lg.addColorStop(1, '#00ff00');"
            "xg.fillStyle = lg; xg.strokeStyle = lg; cg.width = 20;");
    assert(js.eval("xg.fillStyle === lg || xg.strokeStyle === lg").to_string() == "false");
    assert(js.eval("xg.fillStyle + ',' + xg.strokeStyle").to_string() == "#000000,#000000");
    js.eval("xg.fillRect(0, 0, 4, 4);");
    assert(p941_pixel(js, "xg", 2, 2) == "0,0,0,255");

    js.eval("var ps = document.createElement('canvas'); ps.width = 2; ps.height = 2;"
            "var px = ps.getContext('2d'); px.fillStyle = '#ff0000'; px.fillRect(0, 0, 2, 2);"
            "var pat = xg.createPattern(ps, 'repeat');"
            "xg.fillStyle = pat; xg.strokeStyle = pat; cg.height = 20;");
    assert(js.eval("xg.fillStyle === pat || xg.strokeStyle === pat").to_string() == "false");
    assert(js.eval("xg.fillStyle + ',' + xg.strokeStyle").to_string() == "#000000,#000000");
    js.eval("xg.fillRect(0, 0, 4, 4);");
    assert(p941_pixel(js, "xg", 2, 2) == "0,0,0,255");

    // Path2D survives resize and uses the reset transform and fillStyle.
    js.eval("var cp = document.createElement('canvas'); cp.width = 20; cp.height = 20;"
            "var xp = cp.getContext('2d');"
            "var p2d = new Path2D(); p2d.rect(2, 2, 6, 6);"
            "xp.translate(10, 10); xp.fillStyle = '#ff0000'; cp.width = 20; xp.fill(p2d);");
    assert(p941_pixel(js, "xp", 3, 3) == "0,0,0,255");
    assert(p941_pixel(js, "xp", 13, 13) == "0,0,0,0");

    // New save/restore pairs after resize still work while pre-resize stack is gone.
    js.eval("var cs = document.createElement('canvas'); cs.width = 20; cs.height = 20;"
            "var xs = cs.getContext('2d');"
            "xs.fillStyle = '#ff0000'; xs.save(); xs.lineWidth = 9; xs.save();"
            "cs.width = 20;"
            "xs.fillStyle = '#00ff00'; xs.save(); xs.fillStyle = '#0000ff'; xs.lineWidth = 4;"
            "xs.restore();");
    assert(js.eval("xs.fillStyle + ',' + xs.lineWidth").to_string() == "#00ff00,1");
    js.eval("xs.restore(); xs.restore();");
    assert(js.eval("xs.fillStyle + ',' + xs.lineWidth").to_string() == "#00ff00,1");

    // measureText reflects reset font/spacing.
    js.eval("var cm1 = document.createElement('canvas'); var xm1 = cm1.getContext('2d');"
            "var cm2 = document.createElement('canvas'); var xm2 = cm2.getContext('2d');"
            "xm2.font = '32px serif'; xm2.letterSpacing = '10px'; xm2.wordSpacing = '20px';"
            "cm2.width = 300;");
    assert(js.eval("xm1.measureText('ab cd').width === xm2.measureText('ab cd').width").to_string() == "true");

    // ctx.reset() clears both filter (getter + painted effect) and output bitmap.
    js.eval("var cr = document.createElement('canvas'); cr.width = 20; cr.height = 20;"
            "var xr = cr.getContext('2d');"
            "xr.fillStyle = '#ff0000'; xr.fillRect(0, 0, 20, 20);"
            "xr.filter = 'invert(1)'; xr.reset();");
    assert(js.eval("xr.filter").to_string() == "none");
    assert(p941_pixel(js, "xr", 5, 5) == "0,0,0,0");
    js.eval("xr.fillStyle = '#ff0000'; xr.fillRect(0, 0, 10, 10);");
    assert(p941_pixel(js, "xr", 5, 5) == "255,0,0,255");
    // --- Attribute mutations, WebGL resize, cross-document/SVG, OffscreenCanvas, C++ API ---
    js.eval(R"(
        function probeAttr(fn) {
            var c = document.createElement('canvas');
            c.width = 20; c.height = 20;
            var x = c.getContext('2d');
            x.translate(3, 3);
            x.fillStyle = '#ff0000';
            x.fillRect(0, 0, 10, 10);
            fn(c, x);
            var d = x.getImageData(3, 3, 1, 1).data;
            return c.width + 'x' + c.height + '|' + x.getTransform().e + '|' + x.fillStyle + '|' +
                   d[0] + ',' + d[1] + ',' + d[2] + ',' + d[3];
        }
    )");

    // No-namespace width/height mutations reset and resize (even same or invalid values).
    assert(js.eval("probeAttr(function(c){ c.setAttribute('width', '25'); })").to_string() == "25x20|0|#000000|0,0,0,0");
    assert(js.eval("probeAttr(function(c){ c.setAttribute('width', '20'); })").to_string() == "20x20|0|#000000|0,0,0,0");
    assert(js.eval("probeAttr(function(c){ c.setAttribute('height', '25'); })").to_string() == "20x25|0|#000000|0,0,0,0");
    assert(js.eval("probeAttr(function(c){ c.setAttribute('height', '20'); })").to_string() == "20x20|0|#000000|0,0,0,0");
    assert(js.eval("probeAttr(function(c){ c.setAttribute('WIDTH', '20'); })").to_string() == "20x20|0|#000000|0,0,0,0");
    assert(js.eval("probeAttr(function(c){ c.setAttribute('width', 'abc'); })").to_string() == "300x20|0|#000000|0,0,0,0");
    assert(js.eval("probeAttr(function(c){ c.setAttribute('width', '-5'); })").to_string() == "300x20|0|#000000|0,0,0,0");
    assert(js.eval("probeAttr(function(c){ c.setAttribute('width', '20.9'); })").to_string() == "20x20|0|#000000|0,0,0,0");
    assert(js.eval("probeAttr(function(c){ c.setAttribute('width', ' 20'); })").to_string() == "20x20|0|#000000|0,0,0,0");
    assert(js.eval("probeAttr(function(c){ c.setAttributeNS(null, 'width', '20'); })").to_string() == "20x20|0|#000000|0,0,0,0");
    assert(js.eval("probeAttr(function(c){ c.removeAttribute('width'); })").to_string() == "300x20|0|#000000|0,0,0,0");
    assert(js.eval("probeAttr(function(c){ c.removeAttribute('height'); })").to_string() == "20x150|0|#000000|0,0,0,0");
    assert(js.eval("probeAttr(function(c){ c.removeAttributeNS(null, 'width'); })").to_string() == "300x20|0|#000000|0,0,0,0");
    assert(js.eval("probeAttr(function(c){ c.toggleAttribute('width'); })").to_string() == "300x20|0|#000000|0,0,0,0");
    assert(js.eval("probeAttr(function(c){ c.getAttributeNode('width').value = '20'; })").to_string() == "20x20|0|#000000|0,0,0,0");

    // Unrelated, foreign-namespace, uppercase NS, CSS style, and getters do NOT reset.
    assert(js.eval("probeAttr(function(c){ c.setAttribute('data-x', '1'); })").to_string() == "20x20|3|#ff0000|255,0,0,255");
    assert(js.eval("probeAttr(function(c){ c.setAttributeNS('http://example.com', 'width', '30'); })").to_string() == "20x20|3|#ff0000|255,0,0,255");
    assert(js.eval("probeAttr(function(c){ c.setAttributeNS('http://example.com', 'width', '30'); c.removeAttributeNS('http://example.com', 'width'); })").to_string() == "20x20|3|#ff0000|255,0,0,255");
    assert(js.eval("probeAttr(function(c){ c.setAttributeNS(null, 'WIDTH', '25'); })").to_string() == "20x20|3|#ff0000|255,0,0,255");
    assert(js.eval("probeAttr(function(c){ c.style.width = '50px'; c.style.height = '60px'; })").to_string() == "20x20|3|#ff0000|255,0,0,255");
    assert(js.eval("probeAttr(function(c){ void (c.width + c.height); })").to_string() == "20x20|3|#ff0000|255,0,0,255");

    // Removing an absent attribute does not reset; setting an invalid value when absent does.
    js.eval("var ca = document.createElement('canvas'); var xa = ca.getContext('2d');"
            "xa.translate(3, 3); xa.fillStyle = '#ff0000'; ca.removeAttribute('width');");
    assert(js.eval("xa.getTransform().e + '|' + xa.fillStyle").to_string() == "3|#ff0000");
    js.eval("ca.setAttribute('width', 'abc');");
    assert(js.eval("xa.getTransform().e + '|' + xa.fillStyle").to_string() == "0|#000000");

    // setAttribute / removeAttribute genuinely expand the backing bitmap.
    js.eval("var ce = document.createElement('canvas'); ce.width = 20; ce.height = 20;"
            "var xe = ce.getContext('2d'); ce.setAttribute('width', '40');"
            "xe.fillStyle = '#00ff00'; xe.fillRect(35, 5, 4, 4);");
    assert(p941_pixel(js, "xe", 36, 6) == "0,255,0,255");
    js.eval("ce.removeAttribute('width'); xe.fillStyle = '#00ff00'; xe.fillRect(250, 5, 4, 4);");
    assert(p941_pixel(js, "xe", 251, 6) == "0,255,0,255");

    // Zero, default, and over-RasterBudget widths reset cleanly without crash or OOM.
    js.eval("var cz = document.createElement('canvas'); cz.width = 20; cz.height = 20;"
            "var xz = cz.getContext('2d'); xz.translate(4, 5); xz.fillStyle = '#ff0000';"
            "cz.width = 0;");
    assert(js.eval("cz.width + '|' + xz.getTransform().e + '|' + xz.fillStyle").to_string() == "0|0|#000000");
    js.eval("xz.translate(4, 5); cz.width = 100000000;");
    assert(js.eval("xz.getTransform().e + '|' + xz.fillStyle").to_string() == "0|#000000");
    js.eval("cz.width = 20; xz.fillStyle = '#0000ff'; xz.fillRect(1, 1, 3, 3);");
    assert(p941_pixel(js, "xz", 2, 2) == "0,0,255,255");

    // Attribute resize also cleans a tainted bitmap (origin-clean = true).
    {
        auto tdoc = HtmlParser::parse(
            "<!doctype html><html><body><canvas id='tainted941' width='10' height='10'></canvas></body></html>");
        JsInterpreter tjs;
        tjs.set_document(tdoc);
        auto tainted = tdoc->get_element_by_id("tainted941");
        assert(tainted != nullptr);
        tjs.eval("var tx = document.getElementById('tainted941').getContext('2d'); tx.translate(2, 2);");
        tainted->canvas_context()->set_origin_clean(false);
        assert(!tainted->canvas_context()->origin_clean());
        tjs.eval("document.getElementById('tainted941').setAttribute('width', '10');");
        assert(tainted->canvas_context()->origin_clean());
        assert(tjs.eval("tx.getTransform().e").to_string() == "0");
    }

    // WebGL drawing buffer updates on both IDL and setAttribute resize.
    js.eval("var wc = document.createElement('canvas'); wc.width = 16; wc.height = 12;"
            "var gl = wc.getContext('webgl');");
    assert(js.eval("gl.drawingBufferWidth + 'x' + gl.drawingBufferHeight").to_string() == "16x12");
    js.eval("wc.width = 24; wc.setAttribute('height', '18');");
    assert(js.eval("gl.drawingBufferWidth + 'x' + gl.drawingBufferHeight").to_string() == "24x18");

    // Cross-document canvas & non-HTML SVG <canvas>.
    js.eval("var d2 = document.implementation.createHTMLDocument('t');"
            "var dc = d2.createElement('canvas'); dc.width = 20; dc.height = 20;"
            "var dx = dc.getContext('2d'); dx.translate(5, 5); dx.fillStyle = '#ff0000';"
            "dc.width = 20;");
    assert(js.eval("dx.getTransform().e + '|' + dx.fillStyle").to_string() == "0|#000000");
    js.eval("dx.translate(5, 5); dc.setAttribute('height', '20');");
    assert(js.eval("dx.getTransform().e + '|' + dx.fillStyle").to_string() == "0|#000000");
    js.eval("var sc = document.createElementNS('http://www.w3.org/2000/svg', 'canvas');"
            "sc.setAttribute('width', '10'); sc.removeAttribute('width');");

    // OffscreenCanvas: width/height reset 2D state; transferToImageBitmap clears bitmap only.
    js.eval("var oc = new OffscreenCanvas(20, 20); var ox = oc.getContext('2d');"
            "var og = ox.createLinearGradient(0, 0, 10, 0); og.addColorStop(0, '#f00'); og.addColorStop(1, '#0f0');"
            "ox.translate(3, 3); ox.fillStyle = og; ox.filter = 'invert(1)'; ox.fillRect(0, 0, 10, 10);"
            "oc.width = 20;");
    assert(js.eval("ox.getTransform().e + '|' + ox.fillStyle + '|' + ox.filter").to_string() == "0|#000000|none");
    assert(p941_pixel(js, "ox", 3, 3) == "0,0,0,0");

    js.eval("ox.translate(3, 3); ox.fillStyle = '#ff0000'; oc.height = 25;");
    assert(js.eval("ox.getTransform().e + '|' + ox.fillStyle").to_string() == "0|#000000");

    js.eval("var oc2 = new OffscreenCanvas(20, 20); var ox2 = oc2.getContext('2d');"
            "ox2.translate(3, 3); ox2.fillStyle = '#ff0000'; ox2.fillRect(0, 0, 10, 10);"
            "var bmp = oc2.transferToImageBitmap();");
    assert(js.eval("ox2.getTransform().e + '|' + ox2.fillStyle").to_string() == "3|#ff0000");
    assert(p941_pixel(js, "ox2", 3, 3) == "0,0,0,0");

    // Direct C++ API: reset_drawing_state preserves bitmap; reset() clears it.
    CanvasRenderingContext2D direct(8, 8);
    direct.fill_style = Color(255, 0, 0, 255);
    direct.filter_source = "invert(1)";
    direct.translate(2.0f, 3.0f);
    direct.fill_rect(0, 0, 4, 4);
    assert(direct.image_data()->pixels[3 * 8 + 2] != 0u);
    direct.reset_drawing_state();
    assert(direct.filter_source == "none" && direct.filter_list.empty());
    assert(direct.current_transform().e == 0.0f && direct.current_transform().f == 0.0f);
    assert(direct.image_data()->pixels[3 * 8 + 2] != 0u);
    direct.reset();
    assert(direct.image_data()->pixels[3 * 8 + 2] == 0u);
}
