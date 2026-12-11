// Phase 1054, finding 1054: restore synchronizes mirrors, never native paint.
TEST(html_restore_keeps_paint_and_shadows) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        var c=document.createElement('canvas');c.width=8;c.height=8;
        var x=c.getContext('2d');
        x.fillStyle='rgba(255, 0, 0, 0.5)';x.restore();x.fillRect(0,0,8,8);
    )JS");
    assert(js.eval("x.getImageData(2,2,1,1).data[3]").to_number() == 128);
    assert(js.eval("x.fillStyle").to_string() == "rgba(255, 0, 0, 0.5)");
}
