// Phase 1043, finding 1043: restored native paints and JS style reads agree.
TEST(offscreen_restores_its_paint) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        var o=new OffscreenCanvas(8,8), x=o.getContext('2d');
        var g=x.createLinearGradient(0,0,8,0);
        g.addColorStop(0,'red');g.addColorStop(1,'red');
        x.fillStyle=g;x.strokeStyle=g;x.save();
        x.fillStyle='white';x.strokeStyle='black';x.restore();
    )JS");
    assert(js.eval("x.fillStyle===g && x.strokeStyle===g").is_truthy());
    js.eval(R"JS(
        function fresh(off) {
            var c=off?new OffscreenCanvas(8,8):document.createElement('canvas');
            c.width=8;c.height=8;return c.getContext('2d');
        }
        var source=fresh(false);source.fillStyle='#ff0000';source.fillRect(0,0,8,8);
        var pattern=source.createPattern(source.canvas,'repeat');
    )JS");
    for (bool offscreen : {false, true}) {
        for (const char* factory : {"x.createLinearGradient(0,0,8,0)",
                                    "x.createRadialGradient(4,4,0,4,4,4)",
                                    "x.createConicGradient(0,4,4)", "pattern"}) {
            js.eval(std::string("x=fresh(") + (offscreen ? "true" : "false") + ");g=" + factory +
                    ";if(g!==pattern){g.addColorStop(0,'red');g.addColorStop(1,'red');}");
            js.eval("x.fillStyle=g;x.strokeStyle=g;x.save();x.fillStyle='#000000';x.strokeStyle='#ffffff';x.restore();");
            assert(js.eval("x.fillStyle===g && x.strokeStyle===g").is_truthy());
            js.eval("x.fillRect(0,0,8,8);");
            assert(js.eval("Array.prototype.join.call(x.getImageData(2,2,1,1).data,',')").to_string() == "255,0,0,255");
            js.eval("x.clearRect(0,0,8,8);x.lineWidth=4;x.strokeRect(2,2,4,4);");
            assert(js.eval("Array.prototype.join.call(x.getImageData(2,2,1,1).data,',')").to_string() == "255,0,0,255");
            js.eval("x.save();x.fillStyle='#0000ff';x.save();x.fillStyle='#00ff00';x.restore();");
            js.eval("x.restore();x.restore();");
            assert(js.eval("x.fillStyle===g && x.strokeStyle===g").is_truthy());
            // Resizing clears both stacks, including a same-value assignment.
            js.eval("x.save();x.fillStyle='#000000';x.canvas.width=8;x.restore();");
            assert(js.eval("x.fillStyle==='#000000' && x.strokeStyle==='#000000'").is_truthy());
            assert(js.eval("x.getImageData(2,2,1,1).data[3]===0").is_truthy());
        }
    }
    // Reusing the HTML synchronizer made these native colours opaque. A
    // mirror write must not go back through the canvas style setter.
    for (const char* save : {"", "x.save();"}) {
        js.eval(std::string("x=fresh(true);x.fillStyle='rgba(255, 0, 0, 0.5)';") +
                "x.strokeStyle='rgba(255, 0, 0, 0.5)';" + save + "x.restore();x.fillRect(0,0,8,8);");
        assert(js.eval("x.fillStyle").to_string() == "rgba(255, 0, 0, 0.5)");
        assert(js.eval("x.strokeStyle").to_string() == "rgba(255, 0, 0, 0.5)");
        assert(js.eval("x.getImageData(2,2,1,1).data[3]").to_number() == 128);
    }
    js.eval("x=fresh(true);x.fillStyle='red';x.save();x.fillStyle='#ff0000';x.restore();");
    assert(js.eval("x.fillStyle==='#ff0000'").is_truthy());
    js.eval("x=fresh(true);x.fillStyle='red';x.fillStyle='not-a-colour';x.save();x.fillStyle='#ff0000';x.restore();");
    assert(js.eval("x.fillStyle==='#ff0000'").is_truthy());
    js.eval("x.lineWidth=0;x.save();x.lineWidth=1;x.restore();");
    assert(js.eval("x.lineWidth===1").is_truthy());
    js.eval("x.globalCompositeOperation='invalid';x.save();x.globalCompositeOperation='source-over';x.restore();");
    assert(js.eval("x.globalCompositeOperation==='source-over'").is_truthy());
    for (const char* definition : {
             "{value:'author',writable:true,configurable:true}",
             "{get:function(){return 'author';},set:function(){calls++;},configurable:true}",
             "{value:'author',writable:false,configurable:false}"}) {
        js.eval(std::string("x=fresh(true);x.fillStyle=g;x.strokeStyle=g;x.save();var calls=0;Object.defineProperty(x,'fillStyle',") + definition +
                ");Object.defineProperty(x,'strokeStyle'," + definition + ");x.restore();");
        assert(js.eval("x.fillStyle==='author' && x.strokeStyle==='author' && calls===0").is_truthy());
    }
    js.eval("x=fresh(true);x.fillStyle=g;x.save();Object.defineProperty(x,'fillStyle',{value:'author',configurable:true});delete x.fillStyle;x.restore();");
    assert(js.eval("x.fillStyle===g && !Object.prototype.hasOwnProperty.call(x,'fillStyle')").is_truthy());
    // The native stack's bounded push and empty-pop rules govern the mirrors.
    js.eval("x=fresh(true);x.fillStyle=g;for(var i=0;i<256;i++)x.save();x.fillStyle='#0000ff';x.save();x.fillStyle='#00ff00';x.restore();");
    assert(js.eval("x.fillStyle===g").is_truthy());
    js.eval("for(var i=0;i<256;i++)x.restore();");
    assert(js.eval("x.fillStyle===g").is_truthy());
    // Only the saved state retains this branded object across collection.
    js.eval(R"JS(
        x=fresh(true);
        (function(){var paint=x.createLinearGradient(0,0,8,0);paint.marker=73;
            paint.addColorStop(0,'red');paint.addColorStop(1,'red');
            x.fillStyle=paint;x.strokeStyle=paint;x.save();
            x.fillStyle='#000000';x.strokeStyle='#000000';})();
    )JS");
    Heap::default_heap().collect_garbage();
    js.eval("x.restore();");
    assert(js.eval("x.fillStyle===x.strokeStyle && x.fillStyle.marker===73 && x.fillStyle instanceof CanvasGradient").is_truthy());
    assert(js.eval("(function(){try{structuredClone(x.fillStyle);return false;}catch(e){return e.name==='DataCloneError';}})()").is_truthy());
    // Borrowed save/restore operate on the receiver, not their source object.
    js.eval(R"JS(
        var a=fresh(true),b=fresh(true),ga=a.createLinearGradient(0,0,8,0),gb=b.createLinearGradient(0,0,8,0);
        ga.addColorStop(0,'red');gb.addColorStop(0,'blue');
        a.fillStyle=ga;b.fillStyle=gb;a.save();b.save();a.fillStyle='#000000';b.fillStyle='#000000';
        a.restore.call(b);
    )JS");
    assert(js.eval("a.fillStyle!==ga && b.fillStyle===gb").is_truthy());
    for (const char* method : {"save", "restore"}) {
        for (const char* receiver : {"undefined", "null", "{}", "12", "fresh(false)", "Object.create(a)"}) {
            assert(js.eval(std::string("(function(){try{a.") + method + ".call(" + receiver +
                           ");return false;}catch(e){return e.name==='TypeError';}})()").is_truthy());
            assert(js.eval("a.fillStyle!==ga").is_truthy());
        }
    }
    js.eval("a.restore();a.save.call(b);b.fillStyle='#000000';b.restore();");
    assert(js.eval("a.fillStyle===ga && b.fillStyle===gb").is_truthy());
    auto native = js.eval("x").canvas_context();
    std::weak_ptr<CanvasRenderingContext2D> weak = native;
    native.reset();
    js.eval("var retainedRestore=x.restore;retainedRestore.call(x);x=null;");
    Heap::default_heap().collect_garbage();
    // A retained method is not an opaque owner of its construction context.
    assert(weak.expired());
    assert(js.eval("(function(){try{retainedRestore();return false;}catch(e){return e.name==='TypeError';}})()").is_truthy());
    js.eval("retainedRestore=null;");
    {
        JsInterpreter worker;
        assert(worker.eval(R"JS(
            var x=new OffscreenCanvas(8,8).getContext('2d'),g=x.createLinearGradient(0,0,8,0);
            g.addColorStop(0,'red');g.addColorStop(1,'red');x.fillStyle=g;x.save();
            x.fillStyle='black';x.restore();x.fillStyle===g;
        )JS").is_truthy());
    }
    const uint32_t previous_agent = Heap::current_agent();
    Heap::enter_new_agent();
    {
        TestPage worker_page;
        auto& wjs = worker_page.js;
        wjs.eval(R"JS(
            var paintSource="var x=new OffscreenCanvas(8,8).getContext('2d'),g=x.createLinearGradient(0,0,8,0);"+
                "g.addColorStop(0,'red');g.addColorStop(1,'red');x.fillStyle=g;x.strokeStyle=g;x.save();"+
                "x.fillStyle='black';x.strokeStyle='black';x.restore();x.fillRect(0,0,8,8);"+
                "postMessage(String(x.fillStyle===g && x.strokeStyle===g && x.getImageData(2,2,1,1).data[0]===255));";
        )JS");
        for (const char* options : {"", ", {type:'module'}"}) {
            wjs.eval(std::string("var reply='',error='';var worker=new Worker('data:text/javascript,'+encodeURIComponent(paintSource)") + options +
                     ");worker.onmessage=function(e){reply=e.data;};worker.onerror=function(e){error=e.message;};");
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
            while (std::chrono::steady_clock::now() < deadline && wjs.eval("reply===''&&error===''").is_truthy()) {
                EventLoop::default_loop().tick();
                EventLoop::default_loop().run_microtasks();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            assert(wjs.eval("error").to_string().empty());
            assert(wjs.eval("reply").to_string() == "true");
            wjs.eval("worker.terminate();worker=null;");
            WorkerObject::shutdown_all_workers();
            EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
            Heap::default_heap().collect_garbage();
        }
    }
    Heap::default_heap().collect_garbage();
    Heap::join_agent(previous_agent);

}
