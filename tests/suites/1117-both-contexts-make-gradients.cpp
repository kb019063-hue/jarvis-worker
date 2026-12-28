// Phase 1117, finding 1117: gradient factories are shared branded operations.
TEST(both_contexts_make_gradients) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        function failure(f){try{f();return 'none';}catch(e){return e.name;}}
        var c=document.createElement('canvas');c.width=8;c.height=8;
        var html=c.getContext('2d'),off=new OffscreenCanvas(8,8).getContext('2d');
    )JS");
    for (const char* kind : {"html", "off"}) {
        js.eval(std::string("var ctx=") + kind + ",C=" +
            (std::string(kind)=="html" ? "CanvasRenderingContext2D" : "OffscreenCanvasRenderingContext2D") + ";");
        for (const char* name : {"createLinearGradient", "createRadialGradient", "createConicGradient"}) {
            const std::string method = name;
            const int length = method=="createLinearGradient" ? 4 : method=="createRadialGradient" ? 6 : 3;
            js.eval("var name='"+method+"',args="+(length==4 ? "[0,0,8,8]" : length==6 ? "[4,4,0,4,4,8]" : "[0,4,4]")+";");
            assert(js.eval("!ctx.hasOwnProperty(name) && ctx[name]===C.prototype[name]").is_truthy());
            assert(js.eval("var d=Object.getOwnPropertyDescriptor(C.prototype,name);d.writable && d.enumerable && d.configurable && d.value.name===name && !d.value.hasOwnProperty('prototype')").is_truthy());
            assert(js.eval("ctx[name].length").to_number()==length);
            assert(js.eval("failure(function(){new (ctx[name])();})==='TypeError'").is_truthy());
            assert(js.eval("var calls=0;var number={valueOf:function(){calls++;return 0;}};failure(function(){ctx[name](number);})==='TypeError' && calls===0").is_truthy());
            for (const char* bad : {"NaN", "Infinity", "-Infinity", "undefined", "'bad'", "Symbol()"}) {
                for (int position=0;position<length;++position) {
                    js.eval("var ar=args.slice();ar["+std::to_string(position)+"]="+bad+";");
                    assert(js.eval("failure(function(){ctx[name].apply(ctx,ar);})==='TypeError'").is_truthy());
                }
            }
            for (const char* receiver : {"undefined", "null", "{}", "C.prototype", "Object.create(ctx)", "C===CanvasRenderingContext2D?off:html"}) {
                assert(js.eval(std::string("calls=0;var ar=args.map(function(){return number;});failure(function(){ctx[name].apply(")+receiver+",ar);})==='TypeError' && calls===0").is_truthy());
            }
            assert(js.eval("var trace='';var ar=args.map(function(v,i){return {valueOf:function(){trace+=i;return i===1?Infinity:v;}};});failure(function(){ctx[name].apply(ctx,ar);})==='TypeError' && trace==='01'").is_truthy());
            assert(js.eval("var trace='';var ar=args.map(function(v,i){return {valueOf:function(){trace+=i;if(i===1)throw new URIError();return v;}};});failure(function(){ctx[name].apply(ctx,ar);})==='URIError' && trace==='01'").is_truthy());
            assert(js.eval("var trace='';var ar=args.map(function(v,i){return {valueOf:function(){trace+='v'+i;return {};},toString:function(){trace+='s'+i;return String(v);}};});ctx[name].apply(ctx,ar) instanceof CanvasGradient && trace.length===args.length*4").is_truthy());
            assert(js.eval("var ar=args.slice();ar.push({valueOf:function(){throw new RangeError();}});ctx[name].apply(ctx,ar) instanceof CanvasGradient").is_truthy());
            assert(js.eval("var g=ctx[name].apply(ctx,args),h=ctx[name].apply(ctx,args);g!==h && Object.getPrototypeOf(g)===CanvasGradient.prototype && Object.getOwnPropertyNames(g).length===0 && g.addColorStop===h.addColorStop").is_truthy());
            assert(js.eval("failure(function(){structuredClone(g);})==='DataCloneError' && failure(function(){structuredClone({g:g});})==='DataCloneError'").is_truthy());
            assert(js.eval("Object.setPrototypeOf(g,null);failure(function(){structuredClone(g);})==='DataCloneError'").is_truthy());
            assert(js.eval("var g=ctx[name].apply(ctx,args);g.addColorStop(0,'red');g.addColorStop(1,'red');ctx.fillStyle=g;ctx.fillRect(0,0,4,4);ctx.getImageData(1,1,1,1).data.join(',')==='255,0,0,255'").is_truthy());
            assert(js.eval("ctx.save();ctx.fillStyle='blue';ctx.restore();ctx.fillStyle===g").is_truthy());
            assert(js.eval("var method=ctx[name],proto=Object.getPrototypeOf(ctx);Object.setPrototypeOf(ctx,{});var g=method.apply(ctx,args);Object.setPrototypeOf(ctx,proto);g instanceof CanvasGradient").is_truthy());
            assert(js.eval("var ar=args.slice();ar[0]=1e300;ctx[name].apply(ctx,ar) instanceof CanvasGradient").is_truthy());
        }
        assert(js.eval("failure(function(){ctx.createRadialGradient(0,0,-1,0,0,2);})==='IndexSizeError'").is_truthy());
        assert(js.eval("failure(function(){ctx.createRadialGradient(0,0,-1e-300,0,0,2);})==='IndexSizeError'").is_truthy());
        assert(js.eval("failure(function(){ctx.createRadialGradient(0,0,0,0,0,-1);})==='IndexSizeError'").is_truthy());
        assert(js.eval("failure(function(){ctx.createRadialGradient(0,0,-1,0,0,{valueOf:function(){throw new URIError();}});})==='URIError'").is_truthy());
        assert(js.eval("ctx.createRadialGradient(0,0,-0,0,0,0) instanceof CanvasGradient").is_truthy());
        assert(js.eval("var g=ctx.createConicGradient(1e300,2,2);g.addColorStop(0,'red');g.addColorStop(1,'red');ctx.fillStyle=g;ctx.fillRect(0,0,4,4);ctx.getImageData(1,1,1,1).data.join(',')==='255,0,0,255'").is_truthy());
        assert(js.eval("var g=ctx.createConicGradient(1e10,2,2);g.addColorStop(0,'red');g.addColorStop(1,'red');ctx.fillStyle=g;ctx.fillRect(0,0,4,4);ctx.getImageData(1,1,1,1).data[0]===255").is_truthy());
    }
    {
        TestPage foreign_page;
        JsValue foreign=foreign_page.js.eval("document.createElement('canvas').getContext('2d')");
        JsValue gradient=js_call(js.eval("CanvasRenderingContext2D.prototype.createLinearGradient"),foreign,
            {JsValue::make_number(0),JsValue::make_number(0),JsValue::make_number(8),JsValue::make_number(8)});
        assert(gradient.canvas_gradient_value());
        assert(gradient.prototype_object()==foreign_page.js.eval("CanvasGradient.prototype").property_cell());
    }
    {
        JsValue foreign, prototype;
        {
            TestPage ended_page;
            foreign=ended_page.js.eval("document.createElement('canvas').getContext('2d')");
            prototype=ended_page.js.eval("CanvasGradient.prototype");
        }
        Heap::default_heap().collect_garbage();
        JsValue gradient=js_call(js.eval("CanvasRenderingContext2D.prototype.createLinearGradient"),foreign,
            {JsValue::make_number(0),JsValue::make_number(0),JsValue::make_number(8),JsValue::make_number(8)});
        assert(gradient.prototype_object()==prototype.property_cell());
    }
    // A retained shared operation or gradient is not a retained owner.
    auto context=js.eval("html").canvas_context();
    std::weak_ptr<CanvasRenderingContext2D> weak=context;
    context.reset();
    js.eval("var retained=html.createLinearGradient,paint=html.createLinearGradient(0,0,8,8);html=null;c=null;ctx=null;ar=null;g=null;");
    Heap::default_heap().collect_garbage();
    assert(weak.expired());
    assert(js.eval("paint.addColorStop(0,'red')===undefined").is_truthy());
    {
        JsInterpreter documentless;
        assert(documentless.eval("var c=new OffscreenCanvas(2,2),x=c.getContext('2d');x.createRadialGradient(0,0,0,0,0,2) instanceof CanvasGradient && !x.hasOwnProperty('createConicGradient')").is_truthy());
    }
    const uint32_t previous_agent=Heap::current_agent();
    Heap::enter_new_agent();
    {
        TestPage worker_page;
        auto& wjs=worker_page.js;
        for (const char* options : {"",",{type:'module'}"}) {
            wjs.eval(std::string("var answer='',error='';var worker=new Worker('data:text/javascript,'+encodeURIComponent(\"var x=new OffscreenCanvas(4,4).getContext('2d'),p=OffscreenCanvasRenderingContext2D.prototype;var gs=[x.createLinearGradient(0,0,4,4),x.createRadialGradient(2,2,0,2,2,2),x.createConicGradient(0,2,2)];var ok=!x.hasOwnProperty('createLinearGradient')&&x.createLinearGradient===p.createLinearGradient;gs.forEach(function(g){ok=ok&&g instanceof CanvasGradient;g.addColorStop(0,'red');g.addColorStop(1,'red');x.fillStyle=g;x.fillRect(0,0,4,4);ok=ok&&x.getImageData(1,1,1,1).data[0]===255;try{structuredClone(g);ok=false;}catch(e){ok=ok&&e.name==='DataCloneError';}});postMessage(String(ok));\")")+options+");worker.onmessage=function(e){answer=e.data;};worker.onerror=function(e){error=e.message;};");
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
            while(std::chrono::steady_clock::now()<deadline&&wjs.eval("answer===''&&error===''").is_truthy()) {
                EventLoop::default_loop().tick();EventLoop::default_loop().run_microtasks();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            assert(wjs.eval("error").to_string().empty());
            assert(wjs.eval("answer").to_string()=="true");
            wjs.eval("worker.terminate();worker=null;");WorkerObject::shutdown_all_workers();
            EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
        }
    }
    Heap::default_heap().collect_garbage();
    Heap::join_agent(previous_agent);
}
