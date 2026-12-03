// The in-canvas source continues to cast a sharp shadow; off-canvas source
// limitations are measured by the independent oracle, not asserted as right.
TEST(canvas_sharp_rectangle_shadow_clips_only_at_output) {
    TestPage page; auto S=[&](const std::string& s){return page.js.eval_ast(s).to_string();};
    S(R"JS(function ctx(off){var c=off?new OffscreenCanvas(20,16):document.createElement('canvas');c.width=20;c.height=16;return c.getContext('2d')}
    function pixel(g,x,y){var d=g.getImageData(x,y,1,1).data;return [d[0],d[1],d[2],d[3]].join(',')})JS");
    for(const char* off : {"false","true"}) {
      S(std::string("var g=ctx(")+off+");");
      S("g.shadowColor='red';g.shadowOffsetX=10;g.fillStyle='blue';g.fillRect(2,3,4,4)");
      assert(S("pixel(g,3,4)")=="0,0,255,255");
      assert(S("pixel(g,13,4)")=="255,0,0,255");
      assert(S("pixel(g,11,4)")=="0,0,0,0");
      S(std::string("g=ctx(")+off+");");
      S("g.shadowColor='red';g.shadowOffsetX=-10;g.fillRect(12,3,4,4)");
      assert(S("pixel(g,3,4)")=="255,0,0,255");
      S(std::string("g=ctx(")+off+");");
      S("g.shadowColor='red';g.shadowOffsetY=8;g.globalAlpha=0.5;g.fillStyle='rgba(0,0,255,0.5)';g.fillRect(3,1,4,4)");
      assert(S("pixel(g,4,10)")=="255,0,0,64");
      S(std::string("g=ctx(")+off+");");
      S("g.beginPath();g.rect(14,0,2,16);g.clip();g.shadowColor='red';g.shadowOffsetX=10;g.fillRect(2,3,4,4)");
      assert(S("pixel(g,14,4)")=="255,0,0,255");
      assert(S("pixel(g,13,4)")=="0,0,0,0");
      assert(S("pixel(g,3,4)")=="0,0,0,0");
      S(std::string("g=ctx(")+off+");");
      S("g.shadowColor='red';g.shadowOffsetX=5;g.fillStyle='blue';g.fillRect(2,3,7,4)");
      assert(S("pixel(g,7,4)")=="0,0,255,255");
      assert(S("pixel(g,10,4)")=="255,0,0,255");
      assert(S("pixel(g,14,4)")=="0,0,0,0");
      S("g.clearRect(0,0,20,16);g.globalAlpha=0;g.fillRect(2,3,4,4);g.globalAlpha=1;g.shadowColor='transparent';g.fillRect(0,0,1,1)");
      assert(S("pixel(g,10,4)")=="0,0,0,0");
    }
}
