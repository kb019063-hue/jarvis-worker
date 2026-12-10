// Phase 1019, finding 1019: TextMetrics is a branded, readonly snapshot,
// not a bag of writable own properties. The renderer's numbers do not change.
TEST(a_measured_text_has_the_textmetrics_interface) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        var canvas = document.createElement('canvas'), context = canvas.getContext('2d');
        context.font = '20px sans-serif';
        var metrics = context.measureText('Hello AV');
        var offscreen = new OffscreenCanvas(8,8), offContext = offscreen.getContext('2d');
        var offMetrics = offContext.measureText('Hello');
    )JS");
    assert(js.eval("typeof TextMetrics").to_string() == "function");
    assert(js.eval("metrics instanceof TextMetrics && offMetrics instanceof TextMetrics").is_truthy());
    assert(js.eval("Object.getPrototypeOf(metrics) === TextMetrics.prototype").is_truthy());
    assert(js.eval("Object.getPrototypeOf(offMetrics) === TextMetrics.prototype").is_truthy());
    assert(js.eval("Object.prototype.toString.call(metrics)").to_string() == "[object TextMetrics]");
    assert(js.eval("metrics.constructor === TextMetrics && TextMetrics.name === 'TextMetrics' && TextMetrics.length === 0").is_truthy());
    assert(js.eval("Object.getPrototypeOf(TextMetrics.prototype) === Object.prototype").is_truthy());
    assert(js.eval("Object.keys(metrics).length === 0 && Object.getOwnPropertyNames(metrics).length === 0").is_truthy());
    assert(js.eval("JSON.stringify(metrics)").to_string() == "{}");
    assert(js.eval("(function(){try{new TextMetrics();return false;}catch(e){return e.name==='TypeError';}})()").is_truthy());
    assert(js.eval("(function(){try{TextMetrics();return false;}catch(e){return e.name==='TypeError';}})()").is_truthy());
    JsValue context_value = js.eval("context");
    const auto expected = context_value.canvas_context()->measure_text("Hello AV");
    const std::pair<const char*, double> fields[] = {
        {"width", expected.width},
        {"actualBoundingBoxLeft", expected.actual_bounding_box_left},
        {"actualBoundingBoxRight", expected.actual_bounding_box_right},
        {"actualBoundingBoxAscent", expected.actual_bounding_box_ascent},
        {"actualBoundingBoxDescent", expected.actual_bounding_box_descent},
        {"fontBoundingBoxAscent", expected.font_bounding_box_ascent},
        {"fontBoundingBoxDescent", expected.font_bounding_box_descent},
        {"emHeightAscent", expected.em_height_ascent},
        {"emHeightDescent", expected.em_height_descent},
        {"hangingBaseline", expected.hanging_baseline},
        {"alphabeticBaseline", 0},
        {"ideographicBaseline", expected.ideographic_baseline}
    };
    js.eval(R"JS(
        function rejects(getter, value) {
            try { getter.call(value); return false; } catch(e) { return e.name === 'TypeError'; }
        }
    )JS");
    for (const auto& [name, number] : fields) {
        const std::string key(name);
        assert(js.eval("metrics." + key).to_number() == number);
        js.eval("var descriptor = Object.getOwnPropertyDescriptor(TextMetrics.prototype,'" + key + "'); var getter = descriptor.get;");
        assert(js.eval("typeof getter === 'function' && descriptor.set === undefined && descriptor.enumerable && descriptor.configurable").is_truthy());
        assert(js.eval("getter.name === 'get " + key + "' && getter.length === 0").is_truthy());
        assert(js.eval("getter.call(metrics)").to_number() == number);
        assert(js.eval("!Object.prototype.hasOwnProperty.call(metrics,'" + key + "')").is_truthy());
        js.eval("metrics." + key + " = 123456;");
        assert(js.eval("metrics." + key).to_number() == number);
        assert(js.eval("(function(){'use strict';try{metrics." + key + "=1;return false;}catch(e){return e.name==='TypeError';}})()").is_truthy());
        for (const char* receiver : {"{}", "null", "undefined", "context", "TextMetrics.prototype", "Object.create(metrics)"}) {
            assert(js.eval(std::string("rejects(getter,") + receiver + ")").is_truthy());
        }
    }
    assert(js.eval("context.measureText('Hello AV') !== metrics").is_truthy());
    js.eval("context.font='60px sans-serif'; context.textAlign='right'; context.textBaseline='top'; canvas.width=23;");
    for (const auto& [name, number] : fields) assert(js.eval(std::string("metrics.") + name).to_number() == number);
    // Ordinary own-property definition can shadow a configurable readonly
    // prototype attribute without modifying the snapshot behind its getter.
    js.eval("var originalWidth = metrics.width; Object.defineProperty(metrics,'width',{value:99, configurable:true});");
    assert(js.eval("metrics.width").to_number() == 99);
    assert(js.eval("Object.getOwnPropertyDescriptor(TextMetrics.prototype,'width').get.call(metrics) === originalWidth").is_truthy());
    js.eval("delete metrics.width;");
    assert(js.eval("metrics.width === originalWidth").is_truthy());
    {
        TestPage second;
        JsValue foreign = second.js.eval("document.createElement('canvas').getContext('2d').measureText('Hello')");
        JsValue width_getter = js.eval("Object.getOwnPropertyDescriptor(TextMetrics.prototype,'width').get");
        assert(foreign.prototype_object() != js.eval("metrics").prototype_object());
        assert(js_call(width_getter, foreign, {}).to_number() == foreign.get_property("width").to_number());
    }
    // A TextMetrics snapshot owns neither the context nor its canvas.
    std::weak_ptr<CanvasRenderingContext2D> weak_context = context_value.canvas_context();
    context_value = JsValue::make_undefined();
    js.eval("context=null;canvas=null;");
    Heap::default_heap().collect_garbage();
    assert(weak_context.expired());
    assert(js.eval("metrics.width === originalWidth").is_truthy());
    Heap::default_heap().collect_garbage();
    const auto settled = Heap::default_heap().stats().alive_cells;
    js.eval("for(var i=0;i<200;i++) offContext.measureText('discarded');");
    Heap::default_heap().collect_garbage();
    assert(Heap::default_heap().stats().alive_cells <= settled + 8);
    {
        JsInterpreter worker;
        assert(worker.eval("var c=new OffscreenCanvas(2,2);var m=c.getContext('2d').measureText('a');m instanceof TextMetrics && Object.keys(m).length===0").is_truthy());
    }
    const uint32_t previous_agent = Heap::current_agent();
    Heap::enter_new_agent();
    {
        TestPage worker_page;
        auto& wjs = worker_page.js;
        wjs.eval(R"JS(
            var metricsSource = "var x=new OffscreenCanvas(2,2).getContext('2d');"+
                "var m=x.measureText('a');postMessage(String(m instanceof TextMetrics && " +
                "self.TextMetrics===TextMetrics && Object.getPrototypeOf(m)===TextMetrics.prototype && " +
                "typeof m.width==='number' && Object.keys(m).length===0));";
        )JS");
        for (const char* options : {"", ", {type:'module'}"}) {
            wjs.eval(std::string("var reply='',error='';var worker=new Worker('data:text/javascript,'+encodeURIComponent(metricsSource)") + options + ");worker.onmessage=function(e){reply=e.data;};worker.onerror=function(e){error=e.message;};");
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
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
        }
    }
    ResourceLoader::clear_origin_roots_for_testing();
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
    Heap::default_heap().collect_garbage();
    Heap::join_agent(previous_agent);
}
