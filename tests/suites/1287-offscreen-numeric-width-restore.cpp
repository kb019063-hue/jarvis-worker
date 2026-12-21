// Phase 1287: accepted primitive numeric widths survive an offscreen restore.
TEST(offscreen_restore_remembers_converted_line_widths) {
    using namespace litebird;
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        function fresh(){return new OffscreenCanvas(16,16).getContext('2d');}
        var x=fresh(); x.lineWidth='3'; x.save(); x.lineWidth=8; x.restore();
    )JS");
    assert(js.eval("x.lineWidth").to_number() == 3);
    assert(js.eval("typeof x.lineWidth").to_string() == "number");
    js.eval("x=fresh();x.lineWidth='0.1';x.save();x.lineWidth=5;x.restore();");
    assert(js.eval("x.lineWidth").to_number() == static_cast<double>(static_cast<float>(0.1)));
    js.eval("x=fresh();x.lineWidth=true;x.save();x.lineWidth=5;x.restore();");
    assert(js.eval("x.lineWidth").to_number() == 1);
    js.eval("x=fresh();x.lineWidth='5e1';x.save();x.lineWidth=5;x.restore();");
    assert(js.eval("x.lineWidth").to_number() == 50);
    js.eval("x=fresh();x.lineWidth='3';x.save();x.lineWidth='7';x.save();x.lineWidth=9;x.restore();");
    assert(js.eval("x.lineWidth").to_number() == 7);
    js.eval("x.restore();"); assert(js.eval("x.lineWidth").to_number() == 3);
    // A malformed string is accepted by the legacy setter but not by Web
    // IDL; restoring its native value would lose this browser-correct answer.
    js.eval("x=fresh();x.lineWidth='3px';x.save();x.lineWidth=1;x.restore();");
    assert(js.eval("x.lineWidth").to_number() == 1);
    js.eval("x=fresh();x.lineWidth='3';x.save();x.lineWidth=8;Object.defineProperty(x,'lineWidth',{value:'author',writable:true,configurable:true});x.restore();");
    assert(js.eval("x.lineWidth").to_string() == "author");
    js.eval("x=fresh();x.lineWidth='3';x.save();x.lineWidth=8;Object.defineProperty(x,'lineWidth',{get:function(){return 'getter'},configurable:true});x.restore();");
    assert(js.eval("x.lineWidth").to_string() == "getter");
    js.eval("var a=fresh(),b=fresh();a.lineWidth='3';b.lineWidth='7';a.save();b.save();a.lineWidth=9;b.lineWidth=11;a.restore.call(b);");
    assert(js.eval("a.lineWidth").to_number() == 9);
    assert(js.eval("b.lineWidth").to_number() == 7);
    js.eval("x=fresh();x.lineWidth='3';x.save();x.lineWidth=9;x.restore();x.beginPath();x.moveTo(8,2);x.lineTo(8,14);");
    assert(js.eval("x.isPointInStroke(9,8)").is_truthy());
    assert(!js.eval("x.isPointInStroke(11,8)").is_truthy());
}
