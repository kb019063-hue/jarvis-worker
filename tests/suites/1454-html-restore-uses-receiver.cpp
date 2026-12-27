// Phase 1454, finding 1454: HTML drawing state belongs to the actual receiver.
TEST(html_restore_uses_receiver_and_live_properties) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        function fresh(){var c=document.createElement('canvas');c.width=8;c.height=8;return c.getContext('2d');}
        var a=fresh(),b=fresh(),ga=a.createLinearGradient(0,0,8,0),gb=b.createLinearGradient(0,0,8,0);
        ga.addColorStop(0,'red');ga.addColorStop(1,'red');gb.addColorStop(0,'blue');gb.addColorStop(1,'blue');
        a.fillStyle=ga;b.fillStyle=gb;a.save();b.save();a.fillStyle='#000000';b.fillStyle='#ffffff';
    )JS");
    assert(js.eval("a.save===b.save && a.restore===b.restore").is_truthy());
    assert(js.eval("!Object.prototype.hasOwnProperty.call(a,'save') && !Object.prototype.hasOwnProperty.call(a,'restore') && !Object.prototype.hasOwnProperty.call(a,'fillStyle')").is_truthy());
    assert(js.eval("(function(){var p=Object.getPrototypeOf(a);return ['save','restore','fillStyle','strokeStyle','lineWidth','globalCompositeOperation'].every(function(n){var d=Object.getOwnPropertyDescriptor(p,n);return d&&d.configurable&&d.enumerable;});})()").is_truthy());

    js.eval("a.restore.call(b);");
    assert(js.eval("a.fillStyle==='#000000' && b.fillStyle===gb").is_truthy());
    js.eval("a.restore();");
    assert(js.eval("a.fillStyle===ga && b.fillStyle===gb").is_truthy());
    assert(js.eval(R"JS(
        (function(){var ok=true;var receivers=[undefined,null,{},12,a.canvas,new OffscreenCanvas(8,8).getContext('2d')];
        [a.save,a.restore].forEach(function(fn){receivers.forEach(function(r){try{fn.call(r);ok=false;}catch(e){ok=ok&&e.name==='TypeError';}});});
        return ok;})()
    )JS").is_truthy());

    for (const char* name : {"fillStyle", "strokeStyle", "lineWidth", "globalCompositeOperation"}) {
        const std::string initial = std::string(name) == "lineWidth" ? "4" :
            std::string(name) == "globalCompositeOperation" ? "'copy'" : "'rgba(255, 0, 0, 0.5)'";
        const std::string changed = std::string(name) == "lineWidth" ? "2" :
            std::string(name) == "globalCompositeOperation" ? "'source-over'" : "'#0000ff'";
        js.eval(std::string("var x=fresh(),n='") + name + "';x[n]=" + initial + ";x.save();x[n]=" + changed + ";");
        js.eval("Object.defineProperty(x,n,{value:'author',writable:true,configurable:true});x[n]='assignment';");
        assert(js.eval("x[n]==='assignment' && Object.prototype.hasOwnProperty.call(x,n)").is_truthy());
        js.eval("delete x[n];");
        const std::string native = std::string(name) == "lineWidth" ? "2" :
            std::string(name) == "globalCompositeOperation" ? "'source-over'" : "'#0000ff'";
        assert(js.eval("x[n]===" + native).is_truthy());
        js.eval("x.restore();");
        const std::string restored = std::string(name) == "lineWidth" ? "4" :
            std::string(name) == "globalCompositeOperation" ? "'copy'" : "'rgba(255, 0, 0, 0.5)'";
        assert(js.eval("x[n]===" + restored).is_truthy());
        assert(js.eval("!Object.prototype.hasOwnProperty.call(x,n)").is_truthy());

        js.eval("x=fresh();x[n]=" + initial + ";x.save();x[n]=" + changed + ";var calls=0;");
        js.eval("Object.defineProperty(x,n,{get:function(){calls++;return 'author';},set:function(v){calls++;},configurable:true});x.restore();");
        assert(js.eval("calls===0 && x[n]==='author'").is_truthy());
        js.eval("delete x[n];");
        assert(js.eval("x[n]===" + restored).is_truthy());
    }

    // A retained prototype method is not an owner of either construction
    // context. This is the same contract as the shared offscreen methods.
    TestPage lifetime;
    auto& life = lifetime.js;
    life.eval("function fresh(){return document.createElement('canvas').getContext('2d');}var x=fresh(),y=fresh();");
    auto cx = life.eval("x").canvas_context();
    auto cy = life.eval("y").canvas_context();
    std::weak_ptr<CanvasRenderingContext2D> weak_x = cx, weak_y = cy;
    cx.reset();
    cy.reset();
    life.eval("var retained=x.restore;retained.call(x);x=null;y=null;");
    Heap::default_heap().collect_garbage();
    assert(weak_x.expired() && weak_y.expired());
    assert(life.eval("(function(){try{retained();return false;}catch(e){return e.name==='TypeError';}})()").is_truthy());
    life.eval("retained=null;");
    Heap::default_heap().collect_garbage();
    assert(weak_x.expired() && weak_y.expired());
}
