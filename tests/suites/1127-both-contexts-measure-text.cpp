// Phase 1127, finding 1127: measureText is a shared, branded snapshot producer.
TEST(both_contexts_measure_text) {
    TestPage page;
    auto& js=page.js;
    js.eval(R"JS(
        function failure(f){try{f();return 'none';}catch(e){return e.name;}}
        var canvas=document.createElement('canvas'),html=canvas.getContext('2d');
        var off=new OffscreenCanvas(8,8).getContext('2d');
    )JS");
    for(const char* kind : {"html","off"}) {
        js.eval(std::string("var ctx=")+kind+",C="+(std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D")+",method=ctx.measureText,p=C.prototype;");
        assert(js.eval("!ctx.hasOwnProperty('measureText') && method===p.measureText").is_truthy());
        assert(js.eval("var d=Object.getOwnPropertyDescriptor(p,'measureText');d.writable&&d.enumerable&&d.configurable&&method.name==='measureText'&&method.length===1&&!method.hasOwnProperty('prototype')").is_truthy());
        assert(js.eval("failure(function(){new method('x');})==='TypeError'").is_truthy());
        for(const char* receiver : {"null","undefined","{}","p","Object.create(ctx)","C===CanvasRenderingContext2D?off:html","42","'x'"}) {
            assert(js.eval(std::string("var calls=0;failure(function(){method.call(")+receiver+",{toString:function(){calls++;return 'x';}});})==='TypeError'&&calls===0").is_truthy());
            assert(js.eval(std::string("failure(function(){method.call(")+receiver+");})==='TypeError'").is_truthy());
        }
        assert(js.eval("failure(function(){method.call(ctx);})==='TypeError'&&failure(function(){method.call(ctx,Symbol());})==='TypeError'").is_truthy());
        assert(js.eval("var trace='';var value={toString:function(){trace+='s';return {};},valueOf:function(){trace+='v';return 'AV';}};method.call(ctx,value).width===method.call(ctx,'AV').width&&trace==='sv'").is_truthy());
        assert(js.eval("var trace='';var value={};value[Symbol.toPrimitive]=function(hint){trace+=hint;return 'AV';};method.call(ctx,value).width===ctx.measureText('AV').width&&trace==='string'").is_truthy());
        assert(js.eval("var marker={};(function(){try{method.call(ctx,{toString:function(){throw marker;}});}catch(e){return e===marker;}return false;})()").is_truthy());
        assert(js.eval("ctx.font='10px sans-serif';var m=method.call(ctx,{toString:function(){ctx.font='30px sans-serif';return 'AV';}});m.width===ctx.measureText('AV').width").is_truthy());
        assert(js.eval("method.call(ctx,'AV',{toString:function(){throw 1;}}).width===ctx.measureText('AV').width").is_truthy());
        assert(js.eval("var other=C===CanvasRenderingContext2D?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(8,8).getContext('2d');ctx.font='10px sans-serif';other.font='40px sans-serif';method.call(other,'AV').width===other.measureText('AV').width&&method.call(other,'AV').width!==ctx.measureText('AV').width").is_truthy());
        assert(js.eval("Object.setPrototypeOf(ctx,null);var ok=method.call(ctx,'AV') instanceof TextMetrics;Object.setPrototypeOf(ctx,p);ok").is_truthy());
        assert(js.eval("p.measureText=function(){return 123;};var ok=ctx.measureText()===123&&other.measureText()===123;p.measureText=method;ok").is_truthy());
        assert(js.eval("delete p.measureText;var ok=!('measureText' in ctx)&&!('measureText' in other)&&method.call(ctx,'AV') instanceof TextMetrics;Object.defineProperty(p,'measureText',d);ok").is_truthy());
        for(const char* font : {"10px sans-serif","30px serif"}) {
            js.eval(std::string("ctx.font='")+font+"';");
            for(const char* baseline : {"alphabetic","top","bottom","middle","hanging","ideographic"}) {
                js.eval(std::string("ctx.textBaseline='")+baseline+"';");
                for(const char* text : {"","AV","Hello world","a\\nb","\\u0627\\u0644"}) {
                    JsValue value=js.eval(std::string("var text='")+text+"';var snapshot=method.call(ctx,text);snapshot");
                    auto expected=js.eval("ctx").canvas_context()->measure_text(js.eval("text").to_string());
                    const std::pair<const char*,float> fields[]={
                        {"width",expected.width},{"actualBoundingBoxLeft",expected.actual_bounding_box_left},
                        {"actualBoundingBoxRight",expected.actual_bounding_box_right},{"actualBoundingBoxAscent",expected.actual_bounding_box_ascent},
                        {"actualBoundingBoxDescent",expected.actual_bounding_box_descent},{"fontBoundingBoxAscent",expected.font_bounding_box_ascent},
                        {"fontBoundingBoxDescent",expected.font_bounding_box_descent},{"emHeightAscent",expected.em_height_ascent},
                        {"emHeightDescent",expected.em_height_descent},{"hangingBaseline",expected.hanging_baseline},
                        {"alphabeticBaseline",expected.alphabetic_baseline},{"ideographicBaseline",expected.ideographic_baseline}};
                    for(const auto& [name,number] : fields) assert(value.get_property(name).to_number()==number);
                }
            }
        }
        assert(js.eval("var snapshot=method.call(ctx,'AV'),width=snapshot.width;Object.getPrototypeOf(snapshot)===TextMetrics.prototype&&Object.keys(snapshot).length===0&&failure(function(){structuredClone(snapshot);})==='DataCloneError'").is_truthy());
        assert(js.eval("ctx.font='60px sans-serif';ctx.canvas.width=10;snapshot.width===width").is_truthy());
        assert(js.eval("(function(){'use strict';return failure(function(){snapshot.width=7;})==='TypeError';})()").is_truthy());
        assert(js.eval("Object.setPrototypeOf(snapshot,null);failure(function(){structuredClone(snapshot);})==='DataCloneError'").is_truthy());
    }
    for(const char* expression : {"document.createElement('canvas').getContext('2d')","new OffscreenCanvas(8,8).getContext('2d')"}) {
        const char* interface_name=expression[0]=='d'?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D";
        JsValue foreign,prototype;
        {
            TestPage second;
            foreign=second.js.eval(expression);
            prototype=second.js.eval("TextMetrics.prototype");
            JsValue snapshot=js_call(js.eval(std::string(interface_name)+".prototype.measureText"),foreign,{JsValue::make_string("AV")});
            assert(snapshot.prototype_object()==prototype.property_cell());
        }
        Heap::default_heap().collect_garbage();
        JsValue snapshot=js_call(js.eval(std::string(interface_name)+".prototype.measureText"),foreign,{JsValue::make_string("AV")});
        assert(snapshot.prototype_object()==prototype.property_cell());
    }
    std::weak_ptr<CanvasRenderingContext2D> weak=js.eval("html").canvas_context();
    js.eval("var retained=html.measureText,kept=html.measureText('AV'),keptWidth=kept.width;html=null;canvas=null;ctx=null;other=null;m=null;snapshot=null;");
    Heap::default_heap().collect_garbage();
    assert(weak.expired());
    assert(js.eval("kept.width===keptWidth").is_truthy());
    const auto settled=Heap::default_heap().stats().alive_cells;
    js.eval("for(var i=0;i<200;i++)off.measureText('discarded');");
    Heap::default_heap().collect_garbage();
    assert(Heap::default_heap().stats().alive_cells<=settled+8);
    {
        JsInterpreter documentless;
        assert(documentless.eval("var x=new OffscreenCanvas(2,2).getContext('2d');!x.hasOwnProperty('measureText')&&x.measureText===OffscreenCanvasRenderingContext2D.prototype.measureText&&x.measureText('x') instanceof TextMetrics").is_truthy());
    }
    const uint32_t previous_agent=Heap::current_agent();
    Heap::enter_new_agent();
    {
        TestPage worker_page;
        auto& wjs=worker_page.js;
        wjs.eval(R"JS(
            var source="var x=new OffscreenCanvas(2,2).getContext('2d'),p=OffscreenCanvasRenderingContext2D.prototype,m=x.measureText('x');var ok=!x.hasOwnProperty('measureText')&&x.measureText===p.measureText&&m instanceof TextMetrics&&Object.keys(m).length===0;try{p.measureText.call({},{toString:function(){throw 1;}});ok=false;}catch(e){ok=ok&&e.name==='TypeError';}try{postMessage(m);ok=false;}catch(e){ok=ok&&e.name==='DataCloneError';}postMessage(String(ok));";
        )JS");
        for(const char* options : {"",",{type:'module'}"}) {
            wjs.eval(std::string("var reply='',error='';var worker=new Worker('data:text/javascript,'+encodeURIComponent(source)")+options+");worker.onmessage=function(e){reply=e.data;};worker.onerror=function(e){error=e.message;};");
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
            while(std::chrono::steady_clock::now()<deadline&&wjs.eval("reply===''&&error===''").is_truthy()) {
                EventLoop::default_loop().tick();EventLoop::default_loop().run_microtasks();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            assert(wjs.eval("error").to_string().empty());
            assert(wjs.eval("reply").to_string()=="true");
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
