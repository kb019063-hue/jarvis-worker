// Phase 1054, finding 1054: ordinary restore never rewrites native paint.
TEST(html_restore_keeps_paint_and_shadows) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        function fresh(){var c=document.createElement('canvas');c.width=8;c.height=8;return c.getContext('2d');}
        var x=fresh();
        x.fillStyle='rgba(255, 0, 0, 0.5)';x.restore();x.fillRect(0,0,8,8);
    )JS");
    assert(js.eval("x.getImageData(2,2,1,1).data[3]").to_number() == 128);
    assert(js.eval("x.fillStyle").to_string() == "rgba(255, 0, 0, 0.5)");
    for (const char* name : {"fillStyle", "strokeStyle"}) {
        js.eval(std::string("var name='") + name + "';");
        for (const char* alpha : {"0", "0.25", "0.5", "0.75"}) {
            js.eval(std::string("x=fresh();var original='rgba(255, 0, 0, ") + alpha +
                    ")';x[name]=original;x.save();x[name]='#000000';x.restore();");
            assert(js.eval("x[name]===original").is_truthy());
            auto c = js.eval("x").canvas_context();
            const auto paint = std::string(name) == "fillStyle" ? c->fill_style : c->stroke_style;
            assert(paint.a == static_cast<int>(std::lround(std::stod(alpha) * 255)));
        }
        for (const char* factory : {"x.createLinearGradient(0,0,8,0)",
                                    "x.createRadialGradient(4,4,0,4,4,4)", "x.createConicGradient(0,4,4)"}) {
            js.eval(std::string("x=fresh();var g=") + factory + ";g.addColorStop(0,'red');g.addColorStop(1,'red');x[name]=g;x.save();x[name]='#000000';x.restore();");
            assert(js.eval("x[name]===g").is_truthy());
            assert(js.eval("!Object.prototype.hasOwnProperty.call(x,name)").is_truthy());
            js.eval("x.clearRect(0,0,8,8);if(name==='fillStyle')x.fillRect(0,0,8,8);else{x.lineWidth=4;x.strokeRect(2,2,4,4);}");
            assert(js.eval("Array.prototype.join.call(x.getImageData(2,2,1,1).data,',')").to_string() == "255,0,0,255");
        }
        for (const char* descriptor : {
                 "{value:'author',writable:true,configurable:true,enumerable:false}",
                 "{value:'author',writable:false,configurable:false}",
                 "{get:function(){calls++;return 'author';},configurable:true}",
                 "{set:function(){calls++;},configurable:true}"}) {
            js.eval(std::string("x=fresh();x[name]=g;x.save();x[name]='#000000';var calls=0;Object.defineProperty(x,name,") + descriptor + ");x.restore();");
            assert(js.eval("calls===0").is_truthy());
            assert(js.eval("Object.prototype.hasOwnProperty.call(x,name)").is_truthy());
            assert(js.eval("x[name]==='author' || x[name]===undefined").is_truthy());
        }
        js.eval("x=fresh();x[name]=g;x.save();delete x[name];x.restore();");
        assert(js.eval("x[name]===g && !Object.prototype.hasOwnProperty.call(x,name)").is_truthy());
        js.eval("x=fresh();x[name]=g;x.save();Object.defineProperty(x,name,{value:'author',configurable:true});delete x[name];x[name]='#000000';x.restore();");
        assert(js.eval("x[name]===g").is_truthy());
    }
    js.eval(R"JS(
        x=fresh();var source=fresh();source.fillStyle='#ff0000';source.fillRect(0,0,8,8);
        var pattern=x.createPattern(source.canvas,'repeat');
        x.fillStyle=pattern;x.strokeStyle=pattern;x.save();x.fillStyle='#ffffff';x.strokeStyle='#000000';x.restore();
    )JS");
    assert(js.eval("x.fillStyle===pattern && x.strokeStyle===pattern").is_truthy());
    js.eval("x.fillRect(0,0,8,8);");
    assert(js.eval("x.getImageData(2,2,1,1).data[0]===255 && x.getImageData(2,2,1,1).data[3]===255").is_truthy());
    js.eval("x=fresh();x.fillStyle=g;x.save();x.fillStyle=pattern;x.save();x.fillStyle='#000000';x.restore();");
    assert(js.eval("x.fillStyle===pattern").is_truthy());
    js.eval("x.restore();x.restore();");
    assert(js.eval("x.fillStyle===g").is_truthy());
    js.eval("x=fresh();x.fillStyle=g;for(var i=0;i<256;i++)x.save();x.fillStyle='#000000';x.save();x.restore();");
    assert(js.eval("x.fillStyle===g").is_truthy());
    js.eval("for(var i=0;i<256;i++)x.restore();x.save();x.canvas.width=8;x.restore();");
    assert(js.eval("x.fillStyle==='#000000' && x.strokeStyle==='#000000' && x.getImageData(0,0,1,1).data[3]===0").is_truthy());
    js.eval("x.fillStyle=g;x.save();x.reset();x.restore();");
    assert(js.eval("x.fillStyle==='#000000'").is_truthy());
    js.eval(R"JS(
        x=fresh();(function(){var paint=x.createLinearGradient(0,0,8,0);paint.marker=83;
            paint.addColorStop(0,'red');x.fillStyle=paint;x.strokeStyle=paint;x.save();
            x.fillStyle='#000000';x.strokeStyle='#000000';})();
    )JS");
    Heap::default_heap().collect_garbage();
    js.eval("x.restore();");
    assert(js.eval("x.fillStyle===x.strokeStyle && x.fillStyle.marker===83 && x.fillStyle instanceof CanvasGradient").is_truthy());
    for (const char* name : {"lineWidth", "globalCompositeOperation"}) {
        js.eval(std::string("var name='") + name + "';x=fresh();x.lineWidth=4;x.globalCompositeOperation='copy';x.save();x.lineWidth=2;x.globalCompositeOperation='source-over';Object.defineProperty(x,name,{value:'author',configurable:true});x.restore();");
        assert(js.eval("x[name]==='author'").is_truthy());
        js.eval("x=fresh();x.lineWidth=4;x.globalCompositeOperation='copy';x.save();x.lineWidth=2;x.globalCompositeOperation='source-over';var calls=0;Object.defineProperty(x,name,{set:function(){calls++;},configurable:true});x.restore();");
        assert(js.eval("calls===0").is_truthy());
    }
    auto c = js.eval("x").canvas_context();
    std::weak_ptr<CanvasRenderingContext2D> weak = c;
    c.reset();
    js.eval("var retained=x.restore;retained.call(x);x=null;");
    Heap::default_heap().collect_garbage();
    // A shared prototype method is not an opaque owner of its construction
    // context. This is the same lifetime contract as the other shared canvas
    // methods and the offscreen restore binding.
    assert(weak.expired());
    assert(js.eval("(function(){try{retained();return false;}catch(e){return e.name==='TypeError';}})()").is_truthy());
    js.eval("retained=null;");
    Heap::default_heap().collect_garbage();
    assert(weak.expired());
}
