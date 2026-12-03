// A sharp shadow can enter the canvas even when its source is wholly outside.
TEST(canvas_sharp_rectangle_shadow_can_enter_from_outside) {
    TestPage page; auto S=[&](const std::string& s){return page.js.eval_ast(s).to_string();};
    S(R"JS(function ctx(off){var c=off?new OffscreenCanvas(20,16):document.createElement('canvas');c.width=20;c.height=16;return c.getContext('2d')}
    function pixel(g,x,y){var d=g.getImageData(x,y,1,1).data;return [d[0],d[1],d[2],d[3]].join(',')})JS");
    for(const char* off : {"false","true"}) {
      S(std::string("var g=ctx(")+off+");");
      S("g.shadowColor='red';g.shadowOffsetX=10;g.fillStyle='blue';g.fillRect(-8,3,4,4)");
      assert(S("pixel(g,3,4)")=="255,0,0,255");
      assert(S("pixel(g,1,4)")=="0,0,0,0");
      S(std::string("g=ctx(")+off+");");
      S("g.shadowColor='red';g.shadowOffsetX=-10;g.fillRect(22,3,4,4)");
      assert(S("pixel(g,13,4)")=="255,0,0,255");
      S(std::string("g=ctx(")+off+");");
      S("g.shadowColor='red';g.shadowOffsetY=10;g.globalAlpha=0.5;g.fillStyle='rgba(0,0,255,0.5)';g.fillRect(3,-8,4,4)");
      assert(S("pixel(g,4,3)")=="255,0,0,64");
      S(std::string("g=ctx(")+off+");");
      S("g.beginPath();g.rect(4,0,2,16);g.clip();g.shadowColor='red';g.shadowOffsetX=10;g.fillRect(-8,3,4,4)");
      assert(S("pixel(g,4,4)")=="255,0,0,255");
      assert(S("pixel(g,3,4)")=="0,0,0,0");
      // One rectangle crosses the boundary; both outside and inside portions
      // contribute to the same shadow, and the source is still drawn on top.
      S(std::string("g=ctx(")+off+");");
      S("g.shadowColor='red';g.shadowOffsetX=5;g.fillStyle='blue';g.fillRect(-3,3,7,4)");
      assert(S("pixel(g,2,4)")=="0,0,255,255");
      assert(S("pixel(g,4,4)")=="255,0,0,255");
      assert(S("pixel(g,8,4)")=="255,0,0,255");
      assert(S("pixel(g,9,4)")=="0,0,0,0");
      S(std::string("g=ctx(")+off+");");
      S("g.shadowColor='red';g.shadowOffsetX=-99990;g.fillRect(100000,3,4,4)");
      assert(S("pixel(g,11,4)")=="255,0,0,255");
      // The buffer is reset between captures, including transparent draws.
      S("g.clearRect(0,0,20,16);g.globalAlpha=0;g.fillRect(100000,3,4,4);g.globalAlpha=1;g.shadowColor='transparent';g.fillRect(0,0,1,1)");
      assert(S("pixel(g,11,4)")=="0,0,0,0");
      S(std::string("g=ctx(")+off+");");
      S("g.shadowColor='red';g.shadowOffsetX=10;g.fillRect(-4,3,-4,4)");
      assert(S("pixel(g,3,4)")=="255,0,0,255");
      // Accepted large finite JS values can overflow the internal float;
      // conversion to integer must never be attempted when the shadow misses.
      S(std::string("g=ctx(")+off+");");
      S("g.shadowColor='red';g.shadowOffsetX=1e300;g.fillStyle='blue';g.fillRect(2,3,4,4)");
      assert(S("pixel(g,3,4)")=="0,0,255,255");
      assert(S("pixel(g,15,4)")=="0,0,0,0");
    }
}
