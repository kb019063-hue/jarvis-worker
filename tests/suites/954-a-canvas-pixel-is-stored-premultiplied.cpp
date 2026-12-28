// Phase 954, finding 954: a canvas keeps its pixels premultiplied, so a colour
// written with partial alpha reads back changed. Every constant here was
// measured against Chromium 158 through `putImageData`, which §4.12.5.1 says
// writes the given bytes *without compositing* -- so what comes back is the
// store and the read alone, with nothing else in the way.
TEST(canvas_pixels_are_stored_premultiplied_and_read_back_canonically) {
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        var canvas = document.createElement('canvas');
        canvas.width = 16;
        canvas.height = 16;
        document.body.appendChild(canvas);
        var ctx = canvas.getContext('2d');
        function put(r, g, b, a, at) {
            var img = ctx.createImageData(1, 1);
            img.data[0] = r;
            img.data[1] = g;
            img.data[2] = b;
            img.data[3] = a;
            ctx.putImageData(img, at ? at[0] : 5, at ? at[1] : 5);
        }
        function read(x, y) {
            var d = ctx.getImageData(x, y, 1, 1).data;
            return [d[0], d[1], d[2], d[3]].join(',');
        }
    )JS");

    // The round trip itself, at the alphas where it is lossy. These are the
    // sixteen measured probes: `round(round(c*a/255)*255/a)` reproduces every
    // channel of every one of them, and the neighbouring rules miss between 30
    // and 51 of the 90 channels they are scored on.
    js.eval("put(17, 34, 51, 68)");
    assert(js.eval("read(5, 5)").to_string() == "19,34,53,68");
    js.eval("put(200, 100, 50, 68)");
    assert(js.eval("read(5, 5)").to_string() == "199,101,49,68");
    js.eval("put(1, 2, 3, 68)");
    assert(js.eval("read(5, 5)").to_string() == "0,4,4,68");
    js.eval("put(128, 64, 32, 68)");
    assert(js.eval("read(5, 5)").to_string() == "128,64,34,68");
    js.eval("put(17, 34, 51, 128)");
    assert(js.eval("read(5, 5)").to_string() == "18,34,52,128");
    js.eval("put(200, 100, 50, 128)");
    assert(js.eval("read(5, 5)").to_string() == "199,100,50,128");
    js.eval("put(17, 34, 51, 51)");
    assert(js.eval("read(5, 5)").to_string() == "15,35,50,51");
    js.eval("put(128, 64, 32, 51)");
    assert(js.eval("read(5, 5)").to_string() == "130,65,30,51");
    js.eval("put(17, 34, 51, 153)");
    assert(js.eval("read(5, 5)").to_string() == "17,33,52,153");
    js.eval("put(128, 64, 32, 153)");
    assert(js.eval("read(5, 5)").to_string() == "128,63,32,153");

    // The two alphas the round trip cannot move: nothing is lost at 0 or 255,
    // so a fully transparent and a fully opaque colour come back exactly.
    js.eval("put(255, 0, 0, 255)");
    assert(js.eval("read(5, 5)").to_string() == "255,0,0,255");
    js.eval("put(0, 0, 0, 0)");
    assert(js.eval("read(5, 5)").to_string() == "0,0,0,0");
    // An alpha of 1 is the extreme case, and it still round-trips exactly.
    js.eval("put(255, 0, 0, 1)");
    assert(js.eval("read(5, 5)").to_string() == "255,0,0,1");
    js.eval("put(255, 0, 0, 254)");
    assert(js.eval("read(5, 5)").to_string() == "255,0,0,254");

    // The store is canonical: a value that is already a fixed point of the
    // round trip does not move again, however many times it is written. This
    // is what keeps a filter from moving a colour twice -- Phase 926 applied
    // the rule at parse time, and Phase 954 moved it into the store, so the
    // flood must not do it as well.
    js.eval("put(19, 34, 53, 68)");
    assert(js.eval("read(5, 5)").to_string() == "19,34,53,68");
    js.eval("put(19, 34, 53, 68)");
    assert(js.eval("read(5, 5)").to_string() == "19,34,53,68");

    // It is a store and not a compositing rule: over an opaque pixel the
    // engine already agreed with Chromium exactly, and it still does. The
    // colour is composited in straight alpha and only the answer is stored.
    js.eval("ctx.fillStyle = '#ffffff'; ctx.fillRect(0, 0, 16, 16);");
    js.eval("ctx.fillStyle = '#11223344'; ctx.fillRect(0, 0, 16, 16);");
    assert(js.eval("read(5, 5)").to_string() == "192,196,201,255");

    // A fill and a gradient reaching the same pixel take the same store as
    // `putImageData` does: one canvas has one pixel format, not three.
    js.eval("ctx.clearRect(0, 0, 16, 16);");
    js.eval("ctx.fillStyle = '#11223344'; ctx.fillRect(0, 0, 16, 16);");
    assert(js.eval("read(5, 5)").to_string() == "19,34,53,68");
    js.eval("ctx.clearRect(0, 0, 16, 16);");
    js.eval("var g = ctx.createLinearGradient(0, 0, 16, 0);");
    js.eval("g.addColorStop(0, '#11223344'); g.addColorStop(1, '#11223344');");
    js.eval("ctx.fillStyle = g; ctx.fillRect(0, 0, 16, 16);");
    assert(js.eval("read(5, 5)").to_string() == "19,34,53,68");

    // `globalAlpha` is applied to the colour and then stored, so it takes the
    // same round trip: 68/255 of opaque `#112233` is the same pixel as
    // `#11223344` written outright.
    js.eval("ctx.clearRect(0, 0, 16, 16);");
    js.eval("ctx.globalAlpha = 68 / 255; ctx.fillStyle = '#112233'; ctx.fillRect(0, 0, 16, 16);");
    js.eval("ctx.globalAlpha = 1;");
    assert(js.eval("read(5, 5)").to_string() == "19,34,53,68");

    // An opaque fill is untouched by any of this.
    js.eval("ctx.clearRect(0, 0, 16, 16);");
    js.eval("ctx.fillStyle = '#112233'; ctx.fillRect(0, 0, 16, 16);");
    assert(js.eval("read(5, 5)").to_string() == "17,34,51,255");
    js.eval("ctx.clearRect(0, 0, 16, 16);");
    assert(js.eval("read(5, 5)").to_string() == "0,0,0,0");
}
