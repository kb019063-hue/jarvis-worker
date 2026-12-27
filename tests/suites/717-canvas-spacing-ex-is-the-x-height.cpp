// Phase 717, finding 717: an `ex` length is the font's x-height, not half an em.
//
// The spacing parser resolved `ex` as `0.5em`, which is right only where the
// face's lowercase happens to be half the point size. The parser now measures
// the x-height the way `decoration_lines` measures it for the decoration
// painter — the ink of the face's `x` at the size it will be drawn — so the
// assertions are relative: the engine's own measurements, whatever face the
// host serves, never a number one font happens to answer.
TEST(canvas_spacing_ex_is_the_x_height_not_half_an_em) {
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval("var c = document.createElement('canvas'); c.width = 400; c.height = 160;"
            "var ctx = c.getContext('2d');"
            // One character, because since Phase 1483 the canvas spaces every
            // character the last one included, so `a` at `1ex` is one gap and
            // `ab` would be two.
            "var w = function (spacing) { ctx.letterSpacing = spacing;"
            "return ctx.measureText('a').width; };"
            "ctx.font = '48px sans-serif';"
            "var base48 = w('0px'); var ex48 = w('1ex') - base48;"
            "var halfem48 = w('0.5em') - base48;"
            "ctx.font = '96px sans-serif';"
            "var base96 = w('0px'); var ex96 = w('1ex') - base96;"
            "var halfem96 = w('0.5em') - base96;");

    // Not a trivial pass: the spacing really is applied at all.
    assert(js.eval("String(ex48 > 0)").to_string() == "true");
    // The half-em reading is exact — `em` is the font size, so half of one at
    // 48px is 24.0000 and at 96px is 48.0000, on every host.
    assert(js.eval("halfem48.toFixed(4)").to_string() == "24.0000");
    assert(js.eval("halfem96.toFixed(4)").to_string() == "48.0000");
    // The ex is the measured x-height: whole pixels (the ink is measured off
    // the rasterised glyph), and not the half-em number — before this phase
    // the two were the same measurement, which is the defect.
    assert(js.eval("String(ex48 === Math.round(ex48))").to_string() == "true");
    assert(js.eval("String(ex48 !== halfem48)").to_string() == "true");
    assert(js.eval("String(ex96 === Math.round(ex96))").to_string() == "true");
    assert(js.eval("String(ex96 !== halfem96)").to_string() == "true");
    // The x-height grows with the font: twice the size is not the same ex.
    assert(js.eval("String(ex96 !== ex48)").to_string() == "true");

    // The word spacing resolves its `ex` through the same parser, so it takes
    // the same measured x-height the letter spacing took.
    js.eval("ctx.font = '48px sans-serif'; ctx.letterSpacing = '0px';"
            "var wb = (function(){ ctx.wordSpacing = '0px'; return ctx.measureText('a b').width; })();"
            "var wex = (function(){ ctx.wordSpacing = '1ex'; return ctx.measureText('a b').width; })();");
    assert(js.eval("String((wex - wb).toFixed(4) === ex48.toFixed(4))").to_string() == "true");
}
