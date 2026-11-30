// Phase 620: the clip belongs to the final pixels, not the shadow's source.
TEST(canvas_shadow_and_filter_capture_clip_only_at_output) {
    TestPage page;
    JsInterpreter& js = page.js;
    auto S = [&](const std::string& code) { return js.eval_ast(code).to_string(); };
    S(R"JS(
      function ctx(off) {var c=off?new OffscreenCanvas(40,24):document.createElement('canvas');
        c.width=40;c.height=24;return c.getContext('2d');}
      function pixel(g,x,y){var d=g.getImageData(x,y,1,1).data;return [d[0],d[1],d[2],d[3]].join(',');}
      function rectclip(g,x,y,w,h){g.beginPath();g.rect(x,y,w,h);g.clip();}
    )JS");
    for (const char* off : {"false", "true"}) {
        S(std::string("var k=ctx(")+off+");");
        S("rectclip(k,12,0,8,12);k.shadowColor='red';k.shadowOffsetX=10;"
          "k.fillStyle='blue';k.fillRect(2,2,4,4);");
        assert(S("pixel(k,13,3)") == "255,0,0,255"); // outside source, inside shadow
        assert(S("pixel(k,3,3)") == "0,0,0,0");     // source remains clipped
        assert(S("pixel(k,20,3)") == "0,0,0,0");   // shadow remains clipped
        S(std::string("k=ctx(")+off+");");
        S("rectclip(k,0,0,10,12);k.shadowColor='red';k.shadowOffsetX=-10;"
          "k.fillStyle='blue';k.fillRect(12,2,4,4);");
        assert(S("pixel(k,3,3)") == "255,0,0,255");
        // A fractional clip at x=3.5 covers pixel 3 by half; enabling a
        // capture without a visible shadow must not square that coverage.
        S(std::string("var a=ctx(")+off+"),b=ctx("+off+");");
        S("rectclip(a,3.5,0,10,10);rectclip(b,3.5,0,10,10);"
          "a.fillStyle='blue';b.fillStyle='blue';b.shadowColor='red';"
          "a.fillRect(0,0,10,10);b.fillRect(0,0,10,10);");
        assert(S("pixel(a,3,3)") == "0,0,255,128");
        assert(S("pixel(b,3,3)") == S("pixel(a,3,3)"));
        // A filter makes a capture too, even without a shadow property.
        S(std::string("k=ctx(")+off+");");
        S("rectclip(k,12,0,8,12);k.filter='drop-shadow(10px 0px 0px red)';"
          "k.fillStyle='blue';k.fillRect(2,2,4,4);");
        assert(S("pixel(k,13,3)") == "255,0,0,255");
        assert(S("pixel(k,3,3)") == "0,0,0,0");
        // Transparent sources and an empty clip must not leave a shadow.
        S(std::string("k=ctx(")+off+");");
        S("rectclip(k,12,0,8,12);k.shadowColor='red';k.shadowOffsetX=10;"
          "k.fillStyle='rgba(0,0,255,0)';k.fillRect(2,2,4,4);");
        assert(S("pixel(k,13,3)") == "0,0,0,0");
        S(std::string("k=ctx(")+off+");");
        S("k.beginPath();k.clip();k.shadowColor='red';k.shadowOffsetX=10;k.fillRect(2,2,4,4);");
        assert(S("pixel(k,13,3)") == "0,0,0,0");
    }
}
