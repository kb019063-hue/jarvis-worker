// Phase 1043, finding 1043: restored native paints and JS style reads agree.
TEST(offscreen_restores_its_paint) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        var o=new OffscreenCanvas(8,8), x=o.getContext('2d');
        var g=x.createLinearGradient(0,0,8,0);
        g.addColorStop(0,'red');g.addColorStop(1,'blue');
        x.fillStyle=g;x.strokeStyle=g;x.save();
        x.fillStyle='white';x.strokeStyle='black';x.restore();
    )JS");
    assert(js.eval("x.fillStyle===g && x.strokeStyle===g").is_truthy());
}
