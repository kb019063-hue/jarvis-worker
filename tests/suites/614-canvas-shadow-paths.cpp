// Canvas shadows use the source alpha, including gradient and global alpha.
TEST(canvas_shadow_paths_honor_source_alpha_and_put_image_data) {
    TestPage page;
    JsInterpreter& js = page.js;
    auto S = [&](const char* code) { return js.eval_ast(code).to_string(); };
    S(R"JS(
      function make(off) {
        var c=off ? new OffscreenCanvas(64,32) : document.createElement('canvas');
        c.width=64; c.height=32; return c.getContext('2d');
      }
      function pixel(ctx,x,y) { var d=ctx.getImageData(x,y,1,1).data; return [d[0],d[1],d[2],d[3]].join(','); }
      function gradient(ctx,a) { var g=ctx.createLinearGradient(0,0,64,0); g.addColorStop(0,'rgba(0,255,0,'+a+')'); g.addColorStop(1,'rgba(0,255,0,'+a+')'); return g; }
      function draw(off,a,ga) { var g=make(off);g.fillStyle=gradient(g,a);g.globalAlpha=ga;
        g.shadowColor='#ff0000';g.shadowOffsetX=20;g.fillRect(1,1,2,2);return g; }
    )JS");
    for (const char* off : {"false", "true"}) {
        S((std::string("var k=draw(")+off+",0,1);").c_str());
        assert(S("pixel(k,21,1)") == "0,0,0,0");
        S((std::string("k=draw(")+off+",0.5,1);").c_str());
        assert(S("pixel(k,1,1)") == "0,255,0,128");
        assert(S("pixel(k,21,1)") == "255,0,0,128");
        S((std::string("k=draw(")+off+",1,0.5);").c_str());
        assert(S("pixel(k,1,1)") == "0,255,0,128");
        assert(S("pixel(k,21,1)") == "255,0,0,128");
        S((std::string("k=draw(")+off+",0.5,0.5);").c_str());
        assert(S("pixel(k,1,1)") == "0,255,0,64");
        assert(S("pixel(k,21,1)") == "255,0,0,64");
        assert(S("String(k.globalAlpha)") == "0.5");
        // With zero blur and zero offsets there is no shadow, even when its
        // colour is opaque. A half-transparent shape must not self-shadow.
        S((std::string("k=make(")+off+");").c_str());
        S("k.shadowColor='red';k.fillStyle=gradient(k,0.5);k.fillRect(1,1,2,2);");
        assert(S("pixel(k,1,1)") == "0,255,0,128");
        // Blurring consumes source alpha too, not an opaque geometry mask.
        S((std::string("k=make(")+off+");").c_str());
        S("k.shadowColor='red';k.shadowOffsetX=20;k.shadowOffsetY=5;k.shadowBlur=2;"
          "k.fillStyle=gradient(k,0.5);k.fillRect(2,2,1,1);");
        assert(S("String(k.getImageData(22,7,1,1).data[3])") == "20");
        // Image alpha and shadow-colour alpha are independent factors.
        S((std::string("k=make(")+off+");").c_str());
        S("var sc=document.createElement('canvas');sc.width=64;sc.height=32;var src=sc.getContext('2d'), image=src.createImageData(1,1);image.data[1]=255;image.data[3]=128;"
          "src.putImageData(image,1,1);k.shadowColor='rgba(255,0,0,0.5)';k.shadowOffsetX=20;"
          "k.drawImage(sc,0,0);");
        assert(S("pixel(k,1,1)") == "0,255,0,128");
        assert(S("pixel(k,21,1)") == "255,0,0,64");
        // Filter capture shares the replay path and must retain paint alpha.
        S((std::string("k=make(")+off+");").c_str());
        S("k.fillStyle=gradient(k,0.5);k.globalAlpha=0.5;k.filter='opacity(100%)';k.fillRect(1,1,2,2);");
        assert(S("pixel(k,1,1)") == "0,255,0,64");
        // putImageData is a pixel replacement, not a drawing operation: it
        // ignores shadows, alpha, transform, clipping and compositing.
        S((std::string("k=make(")+off+");").c_str());
        S("var data=k.createImageData(1,1);data.data[0]=12;data.data[1]=34;data.data[2]=56;data.data[3]=255;"
          "k.shadowColor='red';k.shadowOffsetX=10;k.globalAlpha=0.25;k.globalCompositeOperation='copy';"
          "k.filter='opacity(0%)';k.beginPath();k.rect(20,20,1,1);k.clip();k.translate(5,5);k.putImageData(data,1,1);");
        assert(S("pixel(k,1,1)") == "12,34,56,255");
        assert(S("pixel(k,11,1)") == "0,0,0,0");
        assert(S("pixel(k,6,6)") == "0,0,0,0");
        // Text's gradient alpha, not glyph coverage alone, determines the
        // shadow. A fully transparent gradient must cast no red glyphs.
        S((std::string("k=make(")+off+");").c_str());
        S("k.fillStyle=gradient(k,0);k.shadowColor='red';k.shadowOffsetX=25;k.font='16px sans-serif';k.fillText('I',2,20);");
        assert(S("(function(){var d=k.getImageData(0,0,64,32).data;for(var i=3;i<d.length;i+=4)if(d[i])return false;return true;})()") == "true");
        S((std::string("k=make(")+off+");").c_str());
        S("k.fillStyle=gradient(k,0.5);k.shadowColor='red';k.shadowOffsetX=25;k.font='16px sans-serif';k.fillText('I',2,20);");
        assert(S("(function(){var d=k.getImageData(0,0,64,32).data,n=0;for(var y=0;y<32;y++)for(var x=0;x<24;x++){var a=d[(y*64+x)*4+3],b=d[(y*64+x+25)*4+3];if(a!==b)return false;if(a)n++;}return n>0;})()") == "true");
    }
}
