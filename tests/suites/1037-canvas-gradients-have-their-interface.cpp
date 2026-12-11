// Phase 1037, finding 1037: a gradient is a branded WebIDL object, with
// one shared addColorStop rather than a closure on each instance.
TEST(canvas_gradients_have_their_interface) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        var canvas=document.createElement('canvas'), ctx=canvas.getContext('2d');
        var off=new OffscreenCanvas(8,8), oc=off.getContext('2d');
        var g=ctx.createLinearGradient(0,0,8,0);
        function thrown(f) {try {f();return 'none';}catch(e){return e.name;}}
    )JS");
    assert(js.eval("typeof CanvasGradient").to_string() == "function");
    assert(js.eval("CanvasGradient.name==='CanvasGradient' && CanvasGradient.length===0").is_truthy());
    assert(js.eval("thrown(function(){CanvasGradient();})==='TypeError' && thrown(function(){new CanvasGradient();})==='TypeError'").is_truthy());
    assert(js.eval("Object.getPrototypeOf(CanvasGradient.prototype)===Object.prototype").is_truthy());
    assert(js.eval("Object.getOwnPropertyNames(CanvasGradient.prototype).sort().join(',')").to_string() == "addColorStop,constructor");
    assert(js.eval("Object.prototype.toString.call(g)").to_string() == "[object CanvasGradient]");
    assert(js.eval("g instanceof CanvasGradient && Object.getPrototypeOf(g)===CanvasGradient.prototype && g.constructor===CanvasGradient").is_truthy());
    assert(js.eval("Object.keys(g).length===0 && Object.getOwnPropertyNames(g).length===0 && JSON.stringify(g)==='{}'").is_truthy());
    assert(js.eval("var d=Object.getOwnPropertyDescriptor(CanvasGradient.prototype,'addColorStop');d.writable && d.enumerable && d.configurable && d.value.name==='addColorStop' && d.value.length===2").is_truthy());
    assert(js.eval("g.addColorStop===CanvasGradient.prototype.addColorStop").is_truthy());
    const char* factories[] = {"createLinearGradient(0,0,8,0)", "createRadialGradient(4,4,0,4,4,4)", "createConicGradient(0,4,4)"};
    for (const char* context : {"ctx", "oc"}) {
        for (const char* factory : factories) {
            js.eval(std::string("var other=") + context + "." + factory + ";");
            assert(js.eval("other instanceof CanvasGradient && Object.getPrototypeOf(other)===CanvasGradient.prototype && other.addColorStop===g.addColorStop && other!==g").is_truthy());
            assert(js.eval("other.addColorStop(0,'red')===undefined && other.addColorStop(1,'blue')===undefined").is_truthy());
            assert(js.eval("Object.keys(other).length===0").is_truthy());
            // Platform serializability is intrinsic, not an own function or
            // a prototype-name heuristic. All factories must refuse both walks.
            assert(js.eval("thrown(function(){structuredClone(other);})==='DataCloneError'").is_truthy());
            assert(js.eval("thrown(function(){structuredClone({nested:[other]});})==='DataCloneError'").is_truthy());
            JsStructuredClone packet;
            std::string clone_error;
            assert(!js_write_structured_clone(js.eval("other"), packet, clone_error));
            assert(!clone_error.empty());
            assert(js.eval(R"JS((function(){
                var w=new Worker('data:text/javascript,');
                try{return thrown(function(){w.postMessage(other);})==='DataCloneError';}
                finally{w.terminate();}
            })())JS").is_truthy());
            assert(js.eval(R"JS((function(){
                var probe=0;
                Object.defineProperty(other,'probe',{enumerable:true,configurable:true,get:function(){probe++;throw new RangeError();}});
                var result=thrown(function(){structuredClone(other);});delete other.probe;
                return result==='DataCloneError' && probe===0;
            })())JS").is_truthy());
            assert(js.eval("Object.keys(structuredClone(Object.create(other))).length===0").is_truthy());
            assert(js.eval(R"JS((function(){
                var original=Object.getPrototypeOf(other), result;
                Object.setPrototypeOf(other,null);
                try{result=thrown(function(){structuredClone(other);});}
                finally{Object.setPrototypeOf(other,original);}
                return result==='DataCloneError';
            })())JS").is_truthy());
        }
    }
    for (const char* receiver : {"null", "undefined", "{}", "ctx", "CanvasGradient.prototype", "Object.create(g)"}) {
        assert(js.eval(std::string("thrown(function(){g.addColorStop.call(") + receiver + ",0,'red');})==='TypeError'").is_truthy());
    }
    js.eval("g.addColorStop(0,'red');g.addColorStop(1,'blue');");
    const auto gradient = js.eval("g").canvas_gradient_value();
    assert(gradient && gradient->stops.size() == 2);
    const char* type_errors[] = {"", "0", "NaN,'red'", "Infinity,'red'", "-Infinity,'red'", "Symbol(),'red'", "0,Symbol()"};
    for (const char* args : type_errors)
        assert(js.eval(std::string("thrown(function(){g.addColorStop(") + args + ");})==='TypeError'").is_truthy());
    for (const char* args : {"-0.01,'red'", "1.01,'blue'", "1e300,'red'", "-1e-300,'red'"})
        assert(js.eval(std::string("thrown(function(){g.addColorStop(") + args + ");})==='IndexSizeError'").is_truthy());
    for (const char* color : {"''", "'not-a-color'", "undefined", "null", "'rgb(broken)'"})
        assert(js.eval(std::string("thrown(function(){g.addColorStop(0,") + color + ");})==='SyntaxError'").is_truthy());
    assert(gradient->stops.size() == 2); // rejected calls never mutate the ramp
    assert(js.eval(R"JS((function(){
        var order='';g.addColorStop({valueOf:function(){order+='n';return .5;}},
            {toString:function(){order+='s';return '#00ff00';}});return order==='ns';
    })())JS").is_truthy());
    assert(js.eval("thrown(function(){g.addColorStop(-1,{toString:function(){throw new RangeError('color conversion');}});})==='RangeError'").is_truthy());
    assert(js.eval("thrown(function(){g.addColorStop(NaN,{toString:function(){throw new RangeError('not reached');}});})==='TypeError'").is_truthy());
    assert(gradient->stops.size() == 3);
    assert(js.eval("g.addColorStop(.6,'currentColor')===undefined").is_truthy());
    assert(gradient->stops.size() == 4);
    assert(gradient->stops[2].color == Color::black());
    js.eval(R"JS(
        ctx.fillStyle=g;ctx.strokeStyle=g;ctx.save();ctx.fillStyle='black';ctx.strokeStyle='white';ctx.restore();
    )JS");
    assert(js.eval("ctx.fillStyle===g && ctx.strokeStyle===g && ctx.fillStyle instanceof CanvasGradient").is_truthy());
    assert(js.eval("var second=ctx.createLinearGradient(0,0,8,0);g.addColorStop.call(second,0,'white');second.addColorStop(1,'black');ctx.fillStyle=second;ctx.fillRect(0,0,8,8);true").is_truthy());
    auto c = js.eval("ctx").canvas_context();
    assert(c->fill_gradient == js.eval("second").canvas_gradient_value());
    assert(c->fill_gradient->stops.size() == 2);
    assert(c->get_image_data_rgba(0,0,1,1)[3] == 255);
    // Branding follows the native payload, not the object's mutable prototype.
    js.eval("var method=CanvasGradient.prototype.addColorStop;Object.setPrototypeOf(second,{});method.call(second,.5,'red');");
    assert(c->fill_gradient->stops.size() == 3);
    {
        TestPage foreign_page;
        JsValue foreign = foreign_page.js.eval("document.createElement('canvas').getContext('2d').createLinearGradient(0,0,2,0)");
        assert(foreign.prototype_object() != js.eval("g").prototype_object());
        js_call(js.eval("method"), foreign, {JsValue::make_number(0), JsValue::make_string("red")});
        assert(foreign.canvas_gradient_value()->stops.size() == 1);
    }
    assert(js.eval("Object.keys(structuredClone(Object.create(CanvasGradient.prototype))).length===0").is_truthy());
    assert(js.eval(R"JS((function(){
        var fake={};fake[Symbol.toStringTag]='CanvasGradient';return Object.keys(structuredClone(fake)).length===0;
    })())JS").is_truthy());
    assert(js.eval(R"JS((function(){
        var b=new ArrayBuffer(4), w=new Worker('data:text/javascript,');
        try{
            var local=thrown(function(){structuredClone({b:b,g:g},{transfer:[b]});});
            var sent=thrown(function(){w.postMessage({b:b,g:g},[b]);});
            return local==='DataCloneError' && sent==='DataCloneError' && b.byteLength===4;
        }finally{w.terminate();}
    })())JS").is_truthy());
    WorkerObject::shutdown_all_workers();
    // A gradient is paint, not a hidden strong owner of the context/canvas.
    std::weak_ptr<CanvasRenderingContext2D> weak_context = c;
    c.reset();
    js.eval("canvas=null;ctx=null;");
    Heap::default_heap().collect_garbage();
    assert(weak_context.expired());
    assert(js.eval("g.addColorStop(.75,'white')===undefined").is_truthy());
    const auto settled = Heap::default_heap().stats().alive_cells;
    js.eval("other=null;for(var i=0;i<200;i++) oc.createLinearGradient(0,0,8,0);");
    Heap::default_heap().collect_garbage();
    assert(Heap::default_heap().stats().alive_cells <= settled + 10);
    {
        JsInterpreter worker;
        assert(worker.eval("var c=new OffscreenCanvas(2,2).getContext('2d');c.createLinearGradient(0,0,2,0) instanceof CanvasGradient").is_truthy());
    }
    const uint32_t previous_agent = Heap::current_agent();
    Heap::enter_new_agent();
    {
        TestPage worker_page;
        auto& wjs = worker_page.js;
        wjs.eval(R"JS(
            var source="var g=new OffscreenCanvas(2,2).getContext('2d').createLinearGradient(0,0,2,0);"+
                "g.addColorStop(0,'red');var local='',sent='';"+
                "try{structuredClone(g);}catch(e){local=e.name;}"+
                "try{postMessage(g);}catch(e){sent=e.name;}"+
                "postMessage(String(g instanceof CanvasGradient && "+
                "self.CanvasGradient===CanvasGradient && g.addColorStop===CanvasGradient.prototype.addColorStop && "+
                "local==='DataCloneError' && sent==='DataCloneError'));";
        )JS");
        for (const char* options : {"", ", {type:'module'}"}) {
            wjs.eval(std::string("var reply='',error='';var worker=new Worker('data:text/javascript,'+encodeURIComponent(source)") + options + ");worker.onmessage=function(e){reply=e.data;};worker.onerror=function(e){error=e.message;};");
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
        }
    }
    ResourceLoader::clear_origin_roots_for_testing();
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
    Heap::default_heap().collect_garbage();
    Heap::join_agent(previous_agent);
}
