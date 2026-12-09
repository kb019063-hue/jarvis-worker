// Phase 1001, finding 1001: the readonly prototype getter returns the
// associated canvas, not a snapshot, an own property, or a new wrapper.
TEST(a_2d_context_answers_for_its_canvas) {
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        var c = document.createElement('canvas');
        c.width = 8; c.height = 6;
        var x = c.getContext('2d');
        var o = new OffscreenCanvas(8, 6), y = o.getContext('2d');
    )JS");
    assert(js.eval("x.canvas === c").is_truthy());
    assert(js.eval("y.canvas === o").is_truthy());
    assert(js.eval("x instanceof CanvasRenderingContext2D").is_truthy());
    assert(js.eval("y instanceof OffscreenCanvasRenderingContext2D").is_truthy());
    assert(js.eval("Object.getPrototypeOf(x) === CanvasRenderingContext2D.prototype").is_truthy());
    assert(js.eval("Object.getPrototypeOf(y) === OffscreenCanvasRenderingContext2D.prototype").is_truthy());
    assert(js.eval("!Object.prototype.hasOwnProperty.call(x, 'canvas')").is_truthy());
    assert(js.eval("!Object.prototype.hasOwnProperty.call(y, 'canvas')").is_truthy());
    js.eval(R"JS(
        function descriptorOK(p) {
            var d = Object.getOwnPropertyDescriptor(p, 'canvas');
            return typeof d.get === 'function' && d.set === undefined &&
                   d.enumerable && d.configurable;
        }
        function rejects(f, v) {
            try { f.call(v); return false; } catch(e) { return e.name === 'TypeError'; }
        }
        var hg = Object.getOwnPropertyDescriptor(CanvasRenderingContext2D.prototype, 'canvas').get;
        var og = Object.getOwnPropertyDescriptor(OffscreenCanvasRenderingContext2D.prototype, 'canvas').get;
    )JS");
    assert(js.eval("descriptorOK(CanvasRenderingContext2D.prototype)").is_truthy());
    assert(js.eval("descriptorOK(OffscreenCanvasRenderingContext2D.prototype)").is_truthy());
    assert(js.eval("hg.call(x) === c && og.call(y) === o").is_truthy());
    for (const char* expr : {"{}", "null", "undefined", "c", "o", "Object.create(x)",
                             "CanvasRenderingContext2D.prototype"}) {
        assert(js.eval(std::string("rejects(hg, ") + expr + ")").is_truthy());
    }
    assert(js.eval("rejects(hg, y) && rejects(og, x)").is_truthy());
    assert(js.eval("(function(){ try { new CanvasRenderingContext2D(); return false; } catch(e) { return e.name === 'TypeError'; } })()").is_truthy());
    js.eval("x.canvas = o; y.canvas = c;");
    assert(js.eval("x.canvas === c && y.canvas === o").is_truthy());
    assert(js.eval("(function(){ 'use strict'; try { x.canvas = o; return false; } catch(e) { return e.name === 'TypeError'; } })()").is_truthy());
    assert(js.eval("(function(){ 'use strict'; try { y.canvas = c; return false; } catch(e) { return e.name === 'TypeError'; } })()").is_truthy());
    js.eval("document.body.appendChild(c); c.remove();");
    assert(js.eval("x.canvas === c && c.getContext('2d') === x").is_truthy());
    assert(js.eval("o.getContext('2d') === y && o.getContext('webgl') === null").is_truthy());
    js.eval("x.fillStyle = '#ff0000'; x.fillRect(0,0,8,6);");
    assert(js.eval("x.canvas.toDataURL().indexOf('data:image/png;base64,') === 0").is_truthy());
    js.eval(R"JS(
        var dest = document.createElement('canvas'), z = dest.getContext('2d');
        z.drawImage(x.canvas, 0, 0);
    )JS");
    assert(js.eval("z.getImageData(2,2,1,1).data[0]").to_number() == 255);
    assert(js.eval("z.getImageData(2,2,1,1).data[3]").to_number() == 255);
    js.eval("x.canvas.width = 13; y.canvas.height = 11;");
    assert(js.eval("c.width === 13 && o.height === 11 && x.canvas === c && y.canvas === o").is_truthy());
    assert(js.eval("c.getContext('2d') === x && o.getContext('2d') === y").is_truthy());
    assert(js.eval("x.getImageData(0,0,1,1).data[3]").to_number() == 0);
    js.eval("x.reset(); c.setAttribute('height', '17');");
    assert(js.eval("x.canvas === c && x.canvas.height === 17").is_truthy());
    // The only JS references to these detached canvases are held by contexts.
    js.eval(R"JS(
        var retainedHTML = (function() { var a = document.createElement('canvas'); a.width = 19; return a.getContext('2d'); })();
        var retainedOffscreen = (function() { return new OffscreenCanvas(23,7).getContext('2d'); })();
        c = null; o = null;
    )JS");
    Heap::default_heap().collect_garbage();
    assert(js.eval("retainedHTML.canvas.width === 19 && retainedHTML.canvas.getContext('2d') === retainedHTML").is_truthy());
    assert(js.eval("retainedOffscreen.canvas.width === 23 && retainedOffscreen.canvas.getContext('2d') === retainedOffscreen").is_truthy());
    // Realm-local prototypes and a getter from another live realm.
    TestPage second;
    JsValue foreign = second.js.eval("document.createElement('canvas').getContext('2d')");
    assert(foreign.prototype_object() != js.eval("x").prototype_object());
    JsValue getter = js.eval("hg");
    assert(js_call(getter, foreign, {}).object_val == foreign.get_property("canvas").object_val);
    {
        JsInterpreter worker;
        assert(worker.eval("var w = new OffscreenCanvas(4,5); var q = w.getContext('2d'); q.canvas === w && q.canvas.getContext('2d') === q").is_truthy());
        assert(worker.eval("q instanceof OffscreenCanvasRenderingContext2D").is_truthy());
    }
    // A context and its owner form a traced, collectible cycle, not a native root.
    Heap::default_heap().collect_garbage();
    const auto settled = Heap::default_heap().stats().alive_cells;
    for (int i = 0; i < 24; ++i) {
        js.eval("(function(){ var a = document.createElement('canvas'); a.getContext('2d'); new OffscreenCanvas(2,2).getContext('2d'); })()");
    }
    Heap::default_heap().collect_garbage();
    assert(Heap::default_heap().stats().alive_cells <= settled + 8);
    // Actual dedicated workers have a separate `self` object. Check both
    // classic and module workers, not only a document-less interpreter.
    const uint32_t previous_agent = Heap::current_agent();
    Heap::enter_new_agent();
    {
        TestPage worker_page;
        auto& wjs = worker_page.js;
        wjs.eval(R"JS(
            var ownerSource = "var c=new OffscreenCanvas(3,4),x=c.getContext('2d');" +
                "postMessage(String(x.canvas===c && x.canvas.getContext('2d')===x && " +
                "x instanceof OffscreenCanvasRenderingContext2D && " +
                "self.OffscreenCanvasRenderingContext2D===OffscreenCanvasRenderingContext2D));";
        )JS");
        for (const char* options : {"", ", {type:'module'}"}) {
            wjs.eval(std::string("var ownerReply='',ownerError=''; var ownerWorker=new Worker('data:text/javascript,'+encodeURIComponent(ownerSource)") + options + ");ownerWorker.onmessage=function(e){ownerReply=e.data;};ownerWorker.onerror=function(e){ownerError=e.message;};");
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
            while (std::chrono::steady_clock::now() < deadline &&
                   wjs.eval("ownerReply === '' && ownerError === ''").is_truthy()) {
                EventLoop::default_loop().tick();
                EventLoop::default_loop().run_microtasks();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            assert(wjs.eval("ownerError").to_string().empty());
            assert(wjs.eval("ownerReply").to_string() == "true");
            wjs.eval("ownerWorker.terminate(); ownerWorker=null;");
            WorkerObject::shutdown_all_workers();
            EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
        }
    }
    ResourceLoader::clear_origin_roots_for_testing();
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
    Heap::default_heap().collect_garbage();
    Heap::join_agent(previous_agent);
}
