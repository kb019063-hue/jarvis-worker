// Phase 1260, finding 1260: subpixel canvas edge coverage, 4x MSAA, shader-AA
// compositing, single-rect clip tracking, and pixel-centre gradient sampling.

namespace {

std::string px(JsInterpreter& js, const char* ctx_name, int x, int y) {
    return js.eval(std::string("Array.prototype.join.call(") + ctx_name +
                   ".getImageData(" + std::to_string(x) + ", " +
                   std::to_string(y) + ", 1, 1).data, ',')")
        .to_string();
}

} // namespace

TEST(canvas_subpixel_coverage_and_aa) {
    TestPage page;
    JsInterpreter& js = page.js;

    // 1. Axis-aligned fractional fillRect: corner, edge, interior, sub-1px bloat,
    //    and globalAlpha folding before premultiplication.
    {
        js.eval("var c = document.createElement('canvas'); c.width = 8; c.height = 8;"
                "var g = c.getContext('2d'); g.fillStyle = 'rgb(200, 100, 50)';"
                "g.fillRect(0.5, 0.5, 4, 4);");
        assert(px(js, "g", 0, 0) == "199,100,50,128");
        assert(px(js, "g", 2, 0) == "199,100,50,128");
        assert(px(js, "g", 2, 2) == "200,100,50,255");
        assert(px(js, "g", 4, 2) == "199,100,50,128");

        js.eval("g.clearRect(0, 0, 8, 8); g.globalAlpha = 0.5; g.fillRect(0.5, 0.5, 4, 4);");
        assert(px(js, "g", 0, 0) == "199,100,52,64");
        assert(px(js, "g", 2, 0) == "199,100,52,64");
        assert(px(js, "g", 2, 2) == "199,100,50,128");

        // Sub-1px thin fillRect matches Chromium fillrect.js sweep.
        js.eval("g.globalAlpha = 1; g.fillStyle = '#fff'; g.fillRect(0, 0, 8, 8);"
                "g.fillStyle = 'rgb(200, 100, 50)'; g.fillRect(3.25, 1, 0.5, 4);");
        assert(px(js, "g", 3, 2) == "228,178,152,255");
        assert(px(js, "g", 2, 2) == "255,255,255,255");

        // Left fractional edge sweep at 0.25 / 0.5 / 0.75 (control.js / fillrect.js).
        js.eval("g.fillStyle = '#fff'; g.fillRect(0, 0, 8, 8);"
                "g.fillStyle = 'rgb(200, 100, 50)'; g.fillRect(3.25, 0, 4, 4);");
        assert(px(js, "g", 3, 2) == "214,139,101,255");
        js.eval("g.fillStyle = '#fff'; g.fillRect(0, 0, 8, 8);"
                "g.fillStyle = 'rgb(200, 100, 50)'; g.fillRect(3.75, 0, 4, 4);");
        assert(px(js, "g", 3, 2) == "241,216,204,255");
    }

    // 2. Partial-coverage clearRect scales premultiplied destination by (1 - cov).
    {
        js.eval("g.fillStyle = '#fff'; g.fillRect(0, 0, 8, 8); g.clearRect(0.5, 0.5, 4, 4);");
        assert(px(js, "g", 0, 0) == "255,255,255,128");
        assert(px(js, "g", 2, 0) == "255,255,255,128");
        assert(px(js, "g", 2, 2) == "0,0,0,0");

        js.eval("g.clearRect(0, 0, 8, 8); g.fillStyle = 'rgba(200, 100, 50, 0.5)'; g.fillRect(0, 0, 8, 8);"
                "g.clearRect(0.5, 0.5, 4, 4);");
        assert(px(js, "g", 0, 0) == "199,100,48,64");
        assert(px(js, "g", 2, 2) == "0,0,0,0");
    }

    // 3. Linear gradients sample at pixel centres (px + 0.5, py + 0.5).
    {
        js.eval("g.clearRect(0, 0, 8, 8);"
                "var lg = g.createLinearGradient(0, 0, 8, 0);"
                "lg.addColorStop(0, 'rgba(255, 0, 0, 1)');"
                "lg.addColorStop(1, 'rgba(0, 0, 255, 0)');"
                "g.fillStyle = lg; g.fillRect(0, 0, 8, 8);");
        assert(px(js, "g", 0, 1) == "239,0,16,239");
        assert(px(js, "g", 4, 1) == "112,0,143,112");
    }

    // 4. strokeRect & 1-segment strokes (per-edge quad L1 AA with q16).
    {
        js.eval("g.clearRect(0, 0, 8, 8); g.strokeStyle = 'rgb(200, 100, 50)';"
                "g.lineWidth = 1; g.strokeRect(1, 1, 5, 5);");
        assert(px(js, "g", 1, 1) == "199,100,50,128");
        assert(px(js, "g", 3, 1) == "199,100,50,128");
        assert(px(js, "g", 0, 3) == "199,100,50,128");

        js.eval("g.clearRect(0, 0, 8, 8); g.strokeRect(1.5, 1.5, 5, 5);");
        assert(px(js, "g", 1, 3) == "200,100,50,255");
        assert(px(js, "g", 3, 3) == "0,0,0,0");

        js.eval("g.fillStyle = '#fff'; g.fillRect(0, 0, 8, 8);"
                "g.strokeStyle = 'rgba(0, 128, 255, 0.9)'; g.lineWidth = 1;"
                "g.beginPath(); g.moveTo(0, 4); g.lineTo(8, 4); g.stroke();");
        assert(px(js, "g", 3, 3) == "140,198,255,255");
        assert(px(js, "g", 3, 4) == "140,198,255,255");
    }

    // 5. Rotated CTM quad AA & standalone full-circle analytic L1 finite-difference AA
    //    (both small r=3 and large r=12 interior-span fast path).
    {
        js.eval("g.clearRect(0, 0, 8, 8); g.save();"
                "g.translate(4, 4); g.rotate(Math.PI / 4);"
                "g.fillStyle = 'rgb(200, 100, 50)'; g.fillRect(-2, -2, 4, 4); g.restore();");
        assert(px(js, "g", 4, 4) == "200,100,50,255");
        assert(px(js, "g", 2, 3) == "200,100,50,233");

        js.eval("g.clearRect(0, 0, 8, 8); g.fillStyle = 'rgb(200, 100, 50)';"
                "g.beginPath(); g.arc(4, 4, 3, 0, 2 * Math.PI); g.fill();");
        assert(px(js, "g", 1, 4) == "201,100,51,207");
        assert(px(js, "g", 4, 4) == "200,100,50,255");

        js.eval("var c40 = document.createElement('canvas'); c40.width = 40; c40.height = 40;"
                "var g40 = c40.getContext('2d'); g40.fillStyle = 'rgb(10, 20, 30)';"
                "g40.beginPath(); g40.arc(20, 20, 12, 0, 2 * Math.PI); g40.fill();");
        assert(px(js, "g40", 20, 20) == "10,20,30,255");
        assert(px(js, "g40", 8, 20) == "10,20,30,250");
        assert(px(js, "g40", 7, 20) == "18,18,36,14");
    }

    // 6. 4x MSAA diagonal polygon edge & single-rect clip + save/restore + empty clip
    //    + OffscreenCanvas shadow capture parity.
    {
        js.eval("g.clearRect(0, 0, 8, 8); g.fillStyle = 'rgba(200, 100, 50, 0.5)'; g.fillRect(0, 0, 8, 8);"
                "g.fillStyle = 'rgb(200, 100, 50)';"
                "g.beginPath(); g.moveTo(0, 0); g.lineTo(8, 0); g.lineTo(0, 8); g.closePath(); g.fill();");
        assert(px(js, "g", 3, 4) == "199,100,50,192");
        assert(px(js, "g", 1, 1) == "200,100,50,255");

        // Single-rect fractional clip + nested clip intersection + restore + empty clip.
        js.eval("g.clearRect(0, 0, 8, 8); g.save();"
                "g.beginPath(); g.rect(0.5, 0.5, 4, 4); g.clip();"
                "g.fillStyle = 'rgb(200, 100, 50)'; g.fillRect(0, 0, 8, 8);");
        assert(px(js, "g", 0, 0) == "199,100,50,128");
        assert(px(js, "g", 2, 0) == "199,100,50,128");
        assert(px(js, "g", 2, 2) == "200,100,50,255");
        assert(px(js, "g", 5, 5) == "0,0,0,0");

        js.eval("g.save(); g.beginPath(); g.rect(2, 2, 4, 4); g.clip();"
                "g.clearRect(0, 0, 8, 8); g.fillStyle = 'rgb(0, 128, 255)'; g.fillRect(0, 0, 8, 8);");
        // (1, 1) lies outside the inner [2, 6] clip so clearRect left the outer fill intact.
        assert(px(js, "g", 1, 1) == "200,100,50,255");
        assert(px(js, "g", 3, 3) == "0,128,255,255");
        assert(px(js, "g", 4, 4) == "40,121,214,160");

        js.eval("g.restore(); g.fillStyle = 'rgb(10, 20, 30)'; g.fillRect(1, 1, 2, 2);");
        assert(px(js, "g", 1, 1) == "10,20,30,255");

        js.eval("g.beginPath(); g.clip(); g.fillStyle = 'rgb(255, 0, 0)'; g.fillRect(0, 0, 8, 8);");
        assert(px(js, "g", 2, 2) == "10,20,30,255");
        js.eval("g.restore();");

        // OffscreenCanvas parity: fractional clip + ShadowCapture path.
        js.eval("var oc = new OffscreenCanvas(16, 8); var og = oc.getContext('2d');"
                "og.save(); og.beginPath(); og.rect(0.5, 0.5, 4, 4); og.clip();"
                "og.fillStyle = 'rgb(200, 100, 50)'; og.fillRect(0, 0, 8, 8);");
        assert(px(js, "og", 0, 0) == "199,100,50,128");
        assert(px(js, "og", 2, 2) == "200,100,50,255");
        js.eval("og.restore(); og.clearRect(0, 0, 16, 8);"
                "og.shadowColor = 'rgba(0, 0, 0, 0.5)'; og.shadowOffsetX = 4;"
                "og.fillStyle = 'rgb(200, 100, 50)'; og.fillRect(0.5, 0.5, 3, 7);");
        assert(px(js, "og", 0, 0) == "199,100,50,128");
        assert(px(js, "og", 5, 2) == "0,0,0,128");
    }
}
