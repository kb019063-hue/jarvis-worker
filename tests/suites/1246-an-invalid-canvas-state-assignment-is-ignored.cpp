// Phase 1246, finding 1246: an invalid canvas drawing-state assignment is
// ignored, and the state keeps the value it had.
//
// Canvas 2D §4.12.5.1 gives `fillStyle` and `strokeStyle` a CSS colour,
// `lineWidth` a number that must be finite and positive, and
// `globalCompositeOperation` one of the compositing modes. A value outside the
// attribute's set is not an error — the IDL setter ignores it — so
// `x.fillStyle = 'bogus'` leaves the colour where it was, and, with the state
// intact, a later `save()`/`restore()` reads back the browser's value.
//
// It was not that here: `Color::parse` cannot fail (it answers black for
// anything), `lineWidth` stored whatever it was given, and the compositing
// name was stored as written. The renderer's state was then corrupted, and
// phase 1209's mirror synchronizer could only refuse to copy it — the wrong
// answer stayed in the drawing state itself.
//
// Every answer below was read from Chromium 158 through
// `tools/watch/chrome.sh` on the page and script of this phase's probe, on
// `main` 66cf073 and on this head.
TEST(an_invalid_canvas_state_assignment_is_ignored) {
    using namespace litebird;

    TestPage page;
    page.load("<!doctype html><html><body><div id=a></div></body></html>");
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        function fresh() {
            var c = document.createElement('canvas');
            c.width = 8; c.height = 8;
            return c.getContext('2d');
        }
        function offscreen() { return new OffscreenCanvas(8, 8).getContext('2d'); }
        function px(x) { return Array.prototype.join.call(x.getImageData(2, 2, 1, 1).data, ','); }
        function gradient(x) {
            var g = x.createLinearGradient(0, 0, 8, 0);
            g.addColorStop(0, 'red');
            g.addColorStop(1, 'red');
            return g;
        }
    )JS");

    // 1. A colour attribute given something that is not a colour keeps the
    //    colour it had -- a string that parses as none, a number, the empty
    //    string, null -- and the paint is still the old one.
    for (const auto& [make, name] : {std::pair<const char*, const char*>{"fresh", "fillStyle"},
                                     {"fresh", "strokeStyle"},
                                     {"offscreen", "fillStyle"},
                                     {"offscreen", "strokeStyle"}}) {
        js.eval(std::string("x=") + make + "();x['" + name + "']='#ff0000';");
        const auto original = js.eval(std::string("x['") + name + "']").to_string();
        assert(original == "#ff0000");
        for (const char* bogus : {"'bogus'", "'not a colour'", "5", "''", "null"}) {
            js.eval(std::string("x['") + name + "']=" + bogus + ";");
            assert(js.eval(std::string("x['") + name + "']").to_string() == original);
        }
        // The renderer's own colour is the untouched one, not black.
        const auto context = js.eval("x").canvas_context();
        const Color paint = std::string(name) == "fillStyle" ? context->fill_style : context->stroke_style;
        assert(paint.r == 255 && paint.g == 0 && paint.b == 0 && paint.a == 255);
    }

    // And the drawing still paints the colour that was ignored over.
    js.eval("x=fresh();x.fillStyle='#ff0000';x.fillStyle='bogus';x.fillRect(0,0,8,8);");
    assert(js.eval("px(x)").to_string() == "255,0,0,255");

    // A gradient or a pattern is a paint too, and an invalid colour neither
    // replaces it nor drops it: the object that was set still reads back.
    js.eval("x=fresh();g=gradient(x);x.fillStyle=g;x.fillStyle='bogus';");
    assert(js.eval("x.fillStyle===g").is_truthy());

    // 2. A translucent colour is not rewritten: the pixels keep the alpha.
    js.eval("x=fresh();x.fillStyle='rgba(255, 0, 0, 0.5)';x.fillRect(0,0,8,8);");
    assert(js.eval("px(x)").to_string() == "255,0,0,128");

    // 3. `lineWidth` takes a finite number greater than zero: zero, a negative
    //    number, NaN and Infinity are ignored, and a number written as a
    //    string is converted and taken.
    js.eval("x=fresh();x.lineWidth=4;");
    for (const char* bogus : {"0", "-2", "NaN", "Infinity", "-Infinity"}) {
        js.eval(std::string("x.lineWidth=") + bogus + ";");
        assert(js.eval("x.lineWidth").to_number() == 4.0);
    }
    js.eval("x.lineWidth='7';");
    assert(js.eval("x.lineWidth").to_number() == 7.0);
    js.eval("x=fresh();x.lineWidth=4;x.save();x.lineWidth=0;x.lineWidth=9;x.restore();");
    assert(js.eval("x.lineWidth").to_number() == 4.0);

    // 4. `globalCompositeOperation` takes the compositing modes and nothing
    //    else: an unknown name is ignored, `clear` is a mode, and a name this
    //    browser's canvas does not have (`plus-lighter`, a CSS one) is not.
    js.eval("x=fresh();x.globalCompositeOperation='multiply';");
    for (const char* bogus : {"'bogus'", "'source-over '", "'MULTIPLY'", "'plus-lighter'", "''"}) {
        js.eval(std::string("x.globalCompositeOperation=") + bogus + ";");
        assert(js.eval("x.globalCompositeOperation").to_string() == "multiply");
    }
    js.eval("x=fresh();x.globalCompositeOperation='clear';");
    assert(js.eval("x.globalCompositeOperation").to_string() == "clear");
    js.eval("x=fresh();x.globalCompositeOperation='multiply';x.save();x.globalCompositeOperation='bogus';x.restore();");
    assert(js.eval("x.globalCompositeOperation").to_string() == "multiply");

    // 5. The state stack is what a restore reads: an invalid assignment after
    //    a save leaves the saved value alone, and one before it does not take
    //    the value into the frame.
    js.eval("x=fresh();x.fillStyle='#ff0000';x.save();x.fillStyle='#00ff00';x.fillStyle='bogus';x.restore();");
    assert(js.eval("x.fillStyle").to_string() == "#ff0000");
    js.eval("x=fresh();x.fillStyle='#ff0000';x.fillStyle='bogus';x.save();x.fillStyle='#00ff00';x.restore();");
    assert(js.eval("x.fillStyle").to_string() == "#ff0000");
    js.eval("x=offscreen();x.fillStyle='#ff0000';x.save();x.fillStyle='#00ff00';x.fillStyle='bogus';x.restore();");
    assert(js.eval("x.fillStyle").to_string() == "#ff0000");
    js.eval("x=offscreen();x.strokeStyle='#00ff00';x.strokeStyle='bogus';x.save();x.restore();");
    assert(js.eval("x.strokeStyle").to_string() == "#00ff00");
    js.eval("x=offscreen();x.lineWidth=4;x.lineWidth=0;x.save();x.restore();");
    assert(js.eval("x.lineWidth").to_number() == 4.0);
    js.eval("x=offscreen();x.globalCompositeOperation='multiply';x.globalCompositeOperation='bogus';x.save();x.restore();");
    assert(js.eval("x.globalCompositeOperation").to_string() == "multiply");

    // 6. A valid assignment after an invalid one still takes, and paints.
    js.eval("x=fresh();x.fillStyle='#ff0000';x.fillStyle='bogus';x.fillStyle='#0000ff';x.fillRect(0,0,8,8);");
    assert(js.eval("px(x)").to_string() == "0,0,255,255");
}
