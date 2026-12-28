// Phase 1209: restoring offscreen state updates engine mirrors, not setters.
TEST(offscreen_state_restore_preserves_mirrors_and_shadows) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        function fresh() {return new OffscreenCanvas(8,8).getContext('2d');}
        var x=fresh();
        x.fillStyle='#ff0000';x.strokeStyle='rgba(255, 0, 0, 0.5)';
        x.lineWidth=2;x.globalCompositeOperation='copy';x.save();
        x.fillStyle='#00ff00';x.strokeStyle='#00ff00';x.lineWidth=3;x.globalCompositeOperation='xor';x.restore();
    )JS");
    assert(js.eval("x.fillStyle").to_string() == "#ff0000");
    assert(js.eval("x.strokeStyle").to_string() == "rgba(255, 0, 0, 0.5)");
    assert(js.eval("x.lineWidth").to_number() == 2);
    assert(js.eval("x.globalCompositeOperation").to_string() == "copy");
    js.eval("x.fillRect(0,0,8,8)");
    assert(js.eval("Array.prototype.join.call(x.getImageData(2,2,1,1).data,',')").to_string() == "255,0,0,255");
    js.eval(R"JS(
        x=fresh();x.fillStyle='rgba(255,0,0,0.5)';x.save();x.fillStyle='#00ff00';x.restore();x.fillRect(0,0,8,8);
    )JS");
    assert(js.eval("x.getImageData(2,2,1,1).data[3]").to_number() == 128);
    js.eval(R"JS(
        x=fresh();x.fillStyle='#ff0000';x.save();x.fillStyle='#00ff00';x.save();x.fillStyle='#0000ff';x.restore();
    )JS");
    assert(js.eval("x.fillStyle").to_string() == "#00ff00");
    js.eval("x.restore()");assert(js.eval("x.fillStyle").to_string() == "#ff0000");
    for (const char* definition : {"{value:'author',writable:true,configurable:true}",
                                   "{get:function(){return 'author';},configurable:true}",
                                   "{value:'author',writable:false,configurable:false}"}) {
        js.eval(std::string("x=fresh();x.fillStyle='#ff0000';x.save();x.fillStyle='#00ff00';Object.defineProperty(x,'fillStyle',") + definition + ");x.restore();");
        assert(js.eval("x.fillStyle").to_string() == "author");
    }
    js.eval("x=fresh();x.fillStyle='red';x.fillStyle='not-a-colour';x.save();x.fillStyle='#ff0000';x.restore();");
    assert(js.eval("x.fillStyle").to_string() == "#ff0000");
    js.eval("x.lineWidth=0;x.save();x.lineWidth=1;x.restore();");
    assert(js.eval("x.lineWidth").to_number() == 1);
    js.eval("x.globalCompositeOperation='invalid';x.save();x.globalCompositeOperation='source-over';x.restore();");
    assert(js.eval("x.globalCompositeOperation").to_string() == "source-over");
    // Numeric conversion and wide-gamut readback had browser-correct answers
    // by coincidence before this repair; don't replace them with an unrelated
    // composite value or a narrowed sRGB serialization.
    js.eval("x=fresh();x.lineWidth='3';x.save();x.lineWidth='3';x.restore();");
    assert(js.eval("x.lineWidth").to_string() == "3");
    js.eval("x=fresh();x.fillStyle='color(display-p3 1 0 0)';x.save();x.fillStyle='color(display-p3 1 0 0)';x.restore();");
    assert(js.eval("x.fillStyle").to_string() == "color(display-p3 1 0 0)");
    js.eval("x=fresh();x.lineWidth=0.1;x.save();x.lineWidth=3;x.restore();");
    assert(js.eval("x.lineWidth").to_number() == static_cast<double>(static_cast<float>(0.1)));
    js.eval("var a=fresh(),b=fresh();a.fillStyle='#ff0000';b.fillStyle='#00ff00';a.save();b.save();a.fillStyle='#000000';b.fillStyle='#000000';a.restore.call(b);");
    assert(js.eval("a.fillStyle").to_string() == "#000000");
    assert(js.eval("b.fillStyle").to_string() == "#00ff00");
}
