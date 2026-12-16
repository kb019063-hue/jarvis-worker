// Phase 1139, finding 1139: getLineDash snapshots use the actual branded receiver.
TEST(both_contexts_return_line_dashes) {
    TestPage page;
    auto& js=page.js;
    js.eval(R"JS(
        function failure(f){try{f();return 'none';}catch(e){return e.name;}}
        var canvas=document.createElement('canvas'),html=canvas.getContext('2d');
        var off=new OffscreenCanvas(8,8).getContext('2d');
    )JS");
    for(const char* kind : {"html","off"}) {
        js.eval(std::string("var x=")+kind+",C="+(std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D")+",p=C.prototype,fn=x.getLineDash;");
        assert(js.eval("!x.hasOwnProperty('getLineDash')&&fn===p.getLineDash").is_truthy());
        assert(js.eval("var descriptor=Object.getOwnPropertyDescriptor(p,'getLineDash');descriptor.writable&&descriptor.enumerable&&descriptor.configurable&&fn.length===0&&fn.name==='getLineDash'&&!fn.hasOwnProperty('prototype')").is_truthy());
        assert(js.eval("failure(function(){new fn();})==='TypeError'").is_truthy());
        for(const char* receiver : {"undefined","null","{}","p","Object.create(x)","C===CanvasRenderingContext2D?off:html","x.canvas","42","'x'"}) {
            assert(js.eval(std::string("var calls=0;failure(function(){fn.call(")+receiver+",{toString:function(){calls++;throw 1;},valueOf:function(){calls++;throw 1;}});})==='TypeError'&&calls===0").is_truthy());
        }
        assert(js.eval("var calls=0;Array.isArray(fn.call(x,{toString:function(){calls++;throw 1;}},Symbol()))&&calls===0").is_truthy());
        assert(js.eval("var other=C===CanvasRenderingContext2D?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(8,8).getContext('2d');x.setLineDash([1,2]);other.setLineDash([3,4,5]);fn===other.getLineDash&&fn.call(other).join(',')==='3,4,5,3,4,5'&&fn.call(x).join(',')==='1,2'").is_truthy());
        assert(js.eval("Object.setPrototypeOf(x,null);var ok=fn.call(x).join(',')==='1,2';Object.setPrototypeOf(x,p);ok").is_truthy());
        assert(js.eval("p.getLineDash=function(){return 123;};var ok=x.getLineDash()===123&&other.getLineDash()===123;Object.defineProperty(p,'getLineDash',descriptor);ok").is_truthy());
        assert(js.eval("delete p.getLineDash;var ok=!('getLineDash' in x)&&!('getLineDash' in other)&&fn.call(x).join(',')==='1,2';Object.defineProperty(p,'getLineDash',descriptor);ok").is_truthy());
        assert(js.eval("x.getLineDash=function(){return 7;};var ok=x.getLineDash()===7;delete x.getLineDash;ok&&x.getLineDash===fn").is_truthy());
        assert(js.eval("var a=fn.call(x),b=fn.call(x);Array.isArray(a)&&Object.getPrototypeOf(a)===Array.prototype&&a!==b&&a.join(',')===b.join(',')&&Object.getOwnPropertyNames(a).join(',')==='0,1,length'").is_truthy());
        assert(js.eval("var d=Object.getOwnPropertyDescriptor(a,'0');d.value===1&&d.writable&&d.enumerable&&d.configurable").is_truthy());
        assert(js.eval("var d=Object.getOwnPropertyDescriptor(a,'length');d.value===2&&d.writable&&!d.enumerable&&!d.configurable").is_truthy());
        assert(js.eval("a[0]=99;a.push(10);a.length=1;b.join(',')==='1,2'&&fn.call(x).join(',')==='1,2'").is_truthy());
        assert(js.eval("var clone=structuredClone(b);clone!==b&&clone.join(',')===b.join(',')").is_truthy());
        assert(js.eval("Object.freeze(b);x.setLineDash([6,7]);b.join(',')==='1,2'&&fn.call(x).join(',')==='6,7'").is_truthy());
        assert(js.eval("var snapshot=fn.call(x);x.canvas.width=10;snapshot.join(',')==='6,7'&&fn.call(x).length===0").is_truthy());
        // Compare every returned number with the existing native state, not
        // a rounded browser expectation or a new double-precision dash store.
        for(const char* input : {"[]","[1]","[1,2]","[1,2,3]","[0,0]","[0,2,0]","[-0,2]","[0.5,1.25]","[0.1,0.2]","[1e-40,2e-40]","[1e30,2e30]","[1e40,2]","[-1,2]","[NaN,2]","[Infinity,2]"}) {
            js.eval(std::string("x.setLineDash([8,9]);x.setLineDash(")+input+");");
            const auto expected=js.eval("x").canvas_context()->get_line_dash();
            const auto actual=js.eval("fn.call(x)").array_elements();
            assert(actual.size()==expected.size());
            for(size_t i=0;i<actual.size();++i) {
                assert(actual[i].to_number()==expected[i]);
                assert(std::signbit(actual[i].to_number())==std::signbit(expected[i]));
            }
        }
        assert(js.eval("x.setLineDash([2,3]);x.lineDashOffset=4;x.save();x.setLineDash([4,5,6]);x.lineDashOffset=7;fn.call(x).join(',')==='4,5,6,4,5,6'&&x.lineDashOffset===7").is_truthy());
        assert(js.eval("x.restore();fn.call(x).join(',')==='2,3'&&x.lineDashOffset===4").is_truthy());
        assert(js.eval("x.canvas.width=9;fn.call(x).length===0&&x.lineDashOffset===0").is_truthy());
    }
    for(const char* expression : {"document.createElement('canvas').getContext('2d')","new OffscreenCanvas(8,8).getContext('2d')"}) {
        const char* interface_name=expression[0]=='d'?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D";
        JsValue foreign,prototype;
        {
            TestPage second;
            foreign=second.js.eval(std::string("var x=")+expression+";x.setLineDash([3,7]);x");
            prototype=second.js.eval("Array.prototype");
            JsValue result=js_call(js.eval(std::string(interface_name)+".prototype.getLineDash"),foreign,{});
            assert(result.prototype_object()==prototype.property_cell());
            assert(result.array_elements().size()==2&&result.array_elements()[0].to_number()==3);
            JsValue local=js.eval(expression);
            JsValue reverse=js_call(second.js.eval(std::string(interface_name)+".prototype.getLineDash"),local,{});
            assert(reverse.prototype_object()==js.eval("Array.prototype").property_cell());
        }
        Heap::default_heap().collect_garbage();
        JsValue result=js_call(js.eval(std::string(interface_name)+".prototype.getLineDash"),foreign,{});
        assert(result.prototype_object()==prototype.property_cell());
        assert(result.array_elements().size()==2&&result.array_elements()[1].to_number()==7);
    }
    std::weak_ptr<CanvasRenderingContext2D> weak=js.eval("html").canvas_context();
    js.eval("html.setLineDash([3,7]);var retained=html.getLineDash,kept=html.getLineDash();html=null;canvas=null;x=null;other=null;");
    Heap::default_heap().collect_garbage();
    assert(weak.expired());
    assert(js.eval("kept.join(',')==='3,7'").is_truthy());
    const auto settled=Heap::default_heap().stats().alive_cells;
    js.eval("for(var i=0;i<200;i++)off.getLineDash();");
    Heap::default_heap().collect_garbage();
    assert(Heap::default_heap().stats().alive_cells<=settled+8);
    {
        JsInterpreter documentless;
        assert(documentless.eval("var x=new OffscreenCanvas(2,2).getContext('2d');x.setLineDash([1,2]);!x.hasOwnProperty('getLineDash')&&x.getLineDash===OffscreenCanvasRenderingContext2D.prototype.getLineDash&&x.getLineDash().join(',')==='1,2'").is_truthy());
    }
    const uint32_t previous_agent=Heap::current_agent();
    Heap::enter_new_agent();
    {
        TestPage worker_page;
        auto& wjs=worker_page.js;
        wjs.eval(R"JS(
            var source="var x=new OffscreenCanvas(2,2).getContext('2d'),p=OffscreenCanvasRenderingContext2D.prototype;x.setLineDash([1,2,3]);var a=x.getLineDash(),ok=!x.hasOwnProperty('getLineDash')&&x.getLineDash===p.getLineDash&&Object.getPrototypeOf(a)===Array.prototype&&a.join(',')==='1,2,3,1,2,3';a[0]=99;ok=ok&&x.getLineDash()[0]===1;try{p.getLineDash.call({});ok=false;}catch(e){ok=ok&&e.name==='TypeError';}postMessage(String(ok));";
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
