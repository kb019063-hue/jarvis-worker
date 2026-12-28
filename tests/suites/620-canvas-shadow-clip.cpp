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
        // At a fractional clip edge, the overlapping translucent shadow and
        // source are each clipped during their compositing step (Skia agrees).
        S(std::string("k=ctx(")+off+");");
        S("rectclip(k,3.5,0,10,10);k.shadowColor='red';k.shadowOffsetX=1;"
          "k.fillStyle='rgba(0,0,255,0.5)';k.fillRect(0,0,8,8);");
        assert(S("pixel(k,3,3)") == "109,0,146,112");
        // A filter makes a capture too, even without a shadow property.
        S(std::string("k=ctx(")+off+");");
        S("rectclip(k,12,0,8,12);k.filter='drop-shadow(10px 0px 0px red)';"
          "k.fillStyle='blue';k.fillRect(2,2,4,4);");
        assert(S("pixel(k,13,3)") == "255,0,0,255");
        assert(S("pixel(k,3,3)") == "0,0,0,0");
        // The blur kernel sees the un-clipped impulse and its output, rather
        // than its input, is restricted by the clip.
        S(std::string("k=ctx(")+off+");");
        S("rectclip(k,12,0,8,12);k.shadowColor='red';k.shadowOffsetX=10;"
          "k.shadowBlur=2;k.fillRect(2,2,1,1);");
        assert(S("pixel(k,12,2)") == "255,0,0,41");
        assert(S("pixel(k,13,2)") == "255,0,0,25");
        assert(S("pixel(k,11,2)") == "0,0,0,0");
        // Transforms and save/restore affect geometry and clip independently;
        // the translated source is outside the clip, but its shadow enters.
        S(std::string("k=ctx(")+off+");");
        S("k.save();rectclip(k,12,0,8,12);k.translate(1,0);k.shadowColor='red';"
          "k.shadowOffsetX=10;k.fillStyle='blue';k.fillRect(1,2,4,4);k.restore();");
        assert(S("pixel(k,13,3)") == "255,0,0,255");
        S("k.fillStyle='lime';k.fillRect(2,15,2,2);");
        assert(S("pixel(k,2,15)") == "0,255,0,255");
        // Path fill and drawImage have their own raster paths into the same
        // capture; neither may discard the source based on the destination clip.
        S(std::string("k=ctx(")+off+");");
        S("rectclip(k,12,0,8,12);k.shadowColor='red';k.shadowOffsetX=10;"
          "k.beginPath();k.rect(2,2,4,4);k.fill();");
        assert(S("pixel(k,13,3)") == "255,0,0,255");
        S(std::string("k=ctx(")+off+");");
        S("var source=document.createElement('canvas');source.width=4;source.height=4;"
          "source.getContext('2d').fillRect(0,0,4,4);"
          "rectclip(k,12,0,8,12);k.shadowColor='red';k.shadowOffsetX=10;k.drawImage(source,2,2);");
        assert(S("pixel(k,13,3)") == "255,0,0,255");
        // Text glyph coverage is sampled rather than assuming a font's pixels.
        S(std::string("k=ctx(")+off+");");
        S("rectclip(k,20,0,16,24);k.shadowColor='red';k.shadowOffsetX=20;"
          "k.font='16px sans-serif';k.fillText('I',2,18);");
        assert(S("(function(){var d=k.getImageData(20,0,16,24).data;"
                 "for(var i=3;i<d.length;i+=4)if(d[i])return true;return false;})()") == "true");
        assert(S("(function(){var d=k.getImageData(0,0,20,24).data;"
                 "for(var i=3;i<d.length;i+=4)if(d[i])return false;return true;})()") == "true");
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
