// Phase 975, finding 975: two translucent layers composite in premultiplied
// space, and the low-alpha cases are where that shows.
//
// Every constant here was measured against Chromium 158 on a **fresh canvas
// per case**, so each answer is the clean first draw. That matters: Chromium's
// answer for a stacked composite changes after a couple of redraws on one
// canvas (114 at first, 109 later, for the same drawing). Its first answer is
// the one that matches a premultiplied model, which is the model this engine
// implements -- so this is not copying a quirk, it is agreeing with the
// arithmetic the quirk is a rounding of.
TEST(two_translucent_layers_composite_in_premultiplied_space) {
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        var ctxs = [];
        function draw(i, bottom, top) {
            var c = document.createElement('canvas');
            c.width = 8;
            c.height = 8;
            document.body.appendChild(c);
            var x = c.getContext('2d');
            x.fillStyle = bottom;
            x.fillRect(0, 0, 8, 8);
            x.fillStyle = top;
            x.fillRect(0, 0, 8, 8);
            ctxs[i] = x;
        }
        function px(i) {
            var d = ctxs[i].getImageData(4, 4, 1, 1).data;
            return [d[0], d[1], d[2], d[3]].join(',');
        }
    )JS");

    // The case that was furthest out: two layers at alpha 0.1. Straight alpha
    // gave 114,68,52 here; premultiplied gives Chromium's 114,68,47.
    js.eval("draw(0, 'rgba(17,34,51,0.1)', 'rgba(200,100,50,0.1)')");
    assert(js.eval("px(0)").to_string() == "114,68,47,49");
    js.eval("draw(1, 'rgba(17,34,51,0.1)', 'rgba(240,10,120,0.1)')");
    assert(js.eval("px(1)").to_string() == "135,21,83,49");

    // The same two layers a quarter and a half opaque.
    js.eval("draw(2, 'rgba(17,34,51,0.25)', 'rgba(200,100,50,0.5)')");
    assert(js.eval("px(2)").to_string() == "163,86,49,160");
    js.eval("draw(3, 'rgba(17,34,51,0.5)', 'rgba(200,100,50,0.5)')");
    assert(js.eval("px(3)").to_string() == "138,77,50,192");

    // A faint layer under a stronger one, and the other way round: the
    // premultiplied sum is not symmetric, and neither is the answer.
    js.eval("draw(4, 'rgba(17,34,51,0.1)', 'rgba(200,100,50,0.75)')");
    assert(js.eval("px(4)").to_string() == "194,98,49,198");
    js.eval("draw(5, 'rgba(200,100,50,0.5)', 'rgba(240,10,120,0.1)')");
    assert(js.eval("px(5)").to_string() == "206,83,61,141");

    // Where the two models agree, they still agree: a transparent layer over an
    // opaque one, and one opaque over a translucent one.
    js.eval("draw(6, 'rgba(255,0,0,0.5)', 'rgba(0,0,255,1)')");
    assert(js.eval("px(6)").to_string() == "0,0,255,255");
    js.eval("draw(7, 'rgba(255,0,0,1)', 'rgba(0,0,255,0.5)')");
    assert(js.eval("px(7)").to_string() == "127,0,128,255");
    // The classic pair, in the order drawn: half blue, then half red over it.
    js.eval("draw(8, 'rgba(0,0,255,0.5)', 'rgba(255,0,0,0.5)')");
    assert(js.eval("px(8)").to_string() == "170,0,85,192");

    // Three layers: the sum keeps adding in premultiplied space, which is what
    // makes a stack of faint layers accumulate the way a browser's does.
    js.eval(R"JS(
        var c3 = document.createElement('canvas');
        c3.width = 8;
        c3.height = 8;
        document.body.appendChild(c3);
        var x3 = c3.getContext('2d');
        x3.fillStyle = 'rgba(17,34,51,0.25)';
        x3.fillRect(0, 0, 8, 8);
        x3.fillStyle = 'rgba(200,100,50,0.25)';
        x3.fillRect(0, 0, 8, 8);
        x3.fillStyle = 'rgba(240,10,120,0.25)';
        x3.fillRect(0, 0, 8, 8);
        var d3 = x3.getImageData(4, 4, 1, 1).data;
    )JS");
    assert(js.eval("([d3[0], d3[1], d3[2], d3[3]].join(','))").to_string() == "172,47,81,148");

    // A pixel that never saw a translucent layer is untouched, so the change is
    // in the composite and not a tint over the whole canvas.
    js.eval("draw(9, 'rgba(17,34,51,1)', 'rgba(200,100,50,1)')");
    assert(js.eval("px(9)").to_string() == "200,100,50,255");

    // `globalAlpha` is **not** folded into the colour's alpha byte before the
    // source is premultiplied. `rgb(200,100,50)` at `globalAlpha = 0.75` is 191
    // as a byte, and `50 * 191 / 255` is 37, where `50 * 0.75` is 37.5 and
    // reads back one higher. This is the case the landing session lost.
    js.eval(R"JS(
        function ga(i, bottom, alpha, top) {
            var c = document.createElement('canvas');
            c.width = 8;
            c.height = 8;
            document.body.appendChild(c);
            var x = c.getContext('2d');
            x.fillStyle = bottom;
            x.fillRect(0, 0, 8, 8);
            x.globalAlpha = alpha;
            x.fillStyle = top;
            x.fillRect(0, 0, 8, 8);
            ctxs[i] = x;
        }
    )JS");
    js.eval("ga(10, 'rgba(255,0,0,0.5)', 0.75, 'rgb(200,100,50)')");
    assert(js.eval("px(10)").to_string() == "208,86,43,223");
    js.eval("ga(11, 'rgba(255,0,0,0.5)', 0.99, 'rgb(200,100,50)')");
    assert(js.eval("px(11)").to_string() == "201,99,50,254");
    js.eval("ga(12, 'rgba(255,0,0,0.5)', 0.75, 'rgb(1,2,3)')");
    assert(js.eval("px(12)").to_string() == "38,2,2,223");
    // Both at once: `globalAlpha` and an alpha on the colour itself.
    js.eval("ga(13, 'rgba(200,100,50,0.5)', 0.5, 'rgba(17,34,51,0.75)')");
    assert(js.eval("px(13)").to_string() == "99,64,51,176");

    // A pixel's coverage is a **lerp between the destination and the whole
    // blend**, not a scale on the source alpha. A diagonal edge is where the
    // two differ: this pixel is half covered, and the two models are one apart.
    js.eval(R"JS(
        function covered(i, bottom, top) {
            var c = document.createElement('canvas');
            c.width = 8;
            c.height = 8;
            document.body.appendChild(c);
            var x = c.getContext('2d');
            if (bottom) {
                x.fillStyle = bottom;
                x.fillRect(0, 0, 8, 8);
            }
            x.beginPath();
            x.moveTo(0, 0);
            x.lineTo(8, 0);
            x.lineTo(8, 8);
            x.closePath();
            x.fillStyle = top;
            x.fill();
            ctxs[i] = x;
        }
    )JS");
    js.eval("covered(14, 'rgba(200,100,50,0.5)', 'rgba(17,34,51,0.75)')");
    assert(js.eval("px(14)").to_string() == "100,64,51,176");
    js.eval("covered(15, null, 'rgba(200,100,50,0.5)')");
    assert(js.eval("px(15)").to_string() == "199,100,52,64");

    // A clip is **not** a lerp: it scales the source alpha before the blend,
    // which is why a half-covered clip edge reads a half-alpha pixel.
    js.eval(R"JS(
        var c16 = document.createElement('canvas');
        c16.width = 40;
        c16.height = 40;
        document.body.appendChild(c16);
        var x16 = c16.getContext('2d');
        x16.beginPath();
        x16.rect(3.5, 0, 10, 10);
        x16.clip();
        x16.fillStyle = 'blue';
        x16.fillRect(0, 0, 10, 10);
    )JS");
    assert(js.eval("([x16.getImageData(3,3,1,1).data[3], x16.getImageData(3,3,1,1).data[2]].join(','))").to_string() == "128,255");
}
