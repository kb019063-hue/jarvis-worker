// Phase 1169, finding 1169: coordinate operations use the receiver and ordered IDL numbers.
TEST(both_contexts_move_and_line) {
    TestPage page;
    auto& js=page.js;
    js.eval(R"JS(
        function failure(f){try{f();return 'none';}catch(e){return e.name;}}
        function make(off){return off?new OffscreenCanvas(32,32).getContext('2d'):document.createElement('canvas').getContext('2d');}
        var html=make(false),off=make(true);
    )JS");
    for(const char* kind : {"html","off"}) {
        js.eval(std::string("var x=")+kind+",isOff="+(std::string(kind)=="html"?"false":"true")+",C=isOff?OffscreenCanvasRenderingContext2D:CanvasRenderingContext2D,p=C.prototype,other=make(isOff);");
        for(const char* name : {"moveTo","lineTo"}) {
            js.eval(std::string("var name='")+name+"',fn=x[name],desc=Object.getOwnPropertyDescriptor(p,name);");
            assert(js.eval("!x.hasOwnProperty(name)&&fn===p[name]&&fn===other[name]").is_truthy());
            assert(js.eval("desc.writable&&desc.enumerable&&desc.configurable&&fn.length===2&&fn.name===name&&!fn.hasOwnProperty('prototype')").is_truthy());
            assert(js.eval("failure(function(){new fn(1,2);})==='TypeError'").is_truthy());
            for(const char* receiver : {"undefined","null","{}","p","Object.create(x)","isOff?html:off","x.canvas","2","'s'","new Path2D()"}) {
                assert(js.eval(std::string("var calls=0;failure(function(){fn.call(")+receiver+",{valueOf:function(){calls++;return 1;}},2);})==='TypeError'&&calls===0").is_truthy());
            }
            assert(js.eval("failure(function(){fn.call(x);})==='TypeError'&&failure(function(){fn.call(x,1);})==='TypeError'").is_truthy());
            assert(js.eval("var calls=0;failure(function(){fn.call(x,{valueOf:function(){calls++;return 1;}});})==='TypeError'&&calls===0").is_truthy());
            assert(js.eval("fn.call(x,undefined,undefined)===undefined&&fn.call(x,NaN,Infinity)===undefined").is_truthy());
            assert(js.eval("var seen='';fn.call(x,{valueOf:function(){seen+='x';return 2;}},{valueOf:function(){seen+='y';return 3;}});seen==='xy'").is_truthy());
            assert(js.eval("var seen='';fn.call(x,{valueOf:function(){seen+='x';return NaN;}},{valueOf:function(){seen+='y';return 3;}});seen==='xy'").is_truthy());
            assert(js.eval("var seen='';var marker={};try{fn.call(x,{valueOf:function(){seen+='x';throw marker;}},{valueOf:function(){seen+='y';return 3;}});}catch(e){seen+=(e===marker?'!':'?');}seen==='x!'").is_truthy());
            assert(js.eval("var seen='';var marker={};try{fn.call(x,{valueOf:function(){seen+='x';return 2;}},{valueOf:function(){seen+='y';throw marker;}});}catch(e){seen+=(e===marker?'!':'?');}seen==='xy!'").is_truthy());
            assert(js.eval("failure(function(){fn.call(x,Symbol(),2);})==='TypeError'&&failure(function(){fn.call(x,2,Symbol());})==='TypeError'").is_truthy());
            assert(js.eval("var seen='';var a={};a[Symbol.toPrimitive]=function(h){seen+=h;return '2';};fn.call(x,a,3);seen==='number'").is_truthy());
            assert(js.eval("var seen='';var a={valueOf:function(){seen+='v';return {};},toString:function(){seen+='s';return '2';}};fn.call(x,a,3);seen==='vs'").is_truthy());
            assert(js.eval("var calls=0;fn.call(x,2,3,{valueOf:function(){calls++;throw 1;}},Symbol())===undefined&&calls===0").is_truthy());
            assert(js.eval("Object.setPrototypeOf(x,null);var ok=fn.call(x,2,3)===undefined;Object.setPrototypeOf(x,p);ok").is_truthy());
            assert(js.eval("p[name]=function(){return 7;};var ok=x[name]()===7&&other[name]()===7;Object.defineProperty(p,name,desc);ok").is_truthy());
            assert(js.eval("delete p[name];var ok=!(name in x)&&!(name in other)&&fn.call(x,2,3)===undefined;Object.defineProperty(p,name,desc);ok").is_truthy());
            assert(js.eval("x[name]=function(){return 9;};var ok=x[name]()===9;delete x[name];ok&&x[name]===fn").is_truthy());
        }
        assert(js.eval("x.beginPath();other.beginPath();p.moveTo.call(other,2,2);p.lineTo.call(other,14,14);!x.isPointInStroke(8,8)&&other.isPointInStroke(8,8)").is_truthy());
        assert(js.eval("x.beginPath();other.beginPath();x.moveTo(2,2);other.moveTo(2,2);x.lineTo.call(other,14,14);!x.isPointInStroke(8,8)&&other.isPointInStroke(8,8)").is_truthy());
        assert(js.eval("x.beginPath();x.moveTo(2,2);x.lineTo(14,2);x.moveTo(2,14);x.lineTo(14,14);x.isPointInStroke(8,2)&&x.isPointInStroke(8,14)&&!x.isPointInStroke(8,8)").is_truthy());
        assert(js.eval("x.beginPath();x.lineTo(2,2);x.lineTo(14,14);x.isPointInStroke(8,8)").is_truthy());
        assert(js.eval("x.beginPath();x.moveTo(2,2);var seen='';x.lineTo({valueOf:function(){seen+='x';x.beginPath();x.moveTo(14,2);return 14;}},{valueOf:function(){seen+='y';return 14;}});seen==='xy'&&x.isPointInStroke(14,8)&&!x.isPointInStroke(8,8)").is_truthy());
        assert(js.eval("x.beginPath();x.moveTo(2,2);x.lineTo(NaN,14);x.lineTo(14,2);x.isPointInStroke(8,2)&&!x.isPointInStroke(8,8)").is_truthy());
        assert(js.eval("x.beginPath();x.moveTo(2,2);x.lineTo({valueOf:function(){return 14;}},'14');x.strokeStyle='#0000ff';x.lineWidth=2;x.stroke();x.getImageData(8,8,1,1).data[2]===255").is_truthy());
        assert(js.eval("x.canvas.width=32;x.translate(3,0);x.beginPath();x.moveTo(2,2);x.lineTo(14,2);x.isPointInStroke(10,2)&&!x.isPointInStroke(2,2)").is_truthy());
    }
    for(const char* expression : {"document.createElement('canvas').getContext('2d')","new OffscreenCanvas(32,32).getContext('2d')"}) {
        const char* interface_name=expression[0]=='d'?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D";
        JsValue foreign;
        {
            TestPage second;
            foreign=second.js.eval(expression);
            js_call(js.eval(std::string(interface_name)+".prototype.moveTo"),foreign,{JsValue::make_number(2),JsValue::make_number(2)});
            js_call(second.js.eval(std::string(interface_name)+".prototype.lineTo"),foreign,{JsValue::make_number(14),JsValue::make_number(14)});
            assert(foreign.canvas_context()->is_point_in_stroke(8,8));
        }
        Heap::default_heap().collect_garbage();
        foreign.canvas_context()->begin_path();
        js_call(js.eval(std::string(interface_name)+".prototype.moveTo"),foreign,{JsValue::make_number(2),JsValue::make_number(2)});
        js_call(js.eval(std::string(interface_name)+".prototype.lineTo"),foreign,{JsValue::make_number(14),JsValue::make_number(14)});
        assert(foreign.canvas_context()->is_point_in_stroke(8,8));
    }
    std::weak_ptr<CanvasRenderingContext2D> weak=js.eval("html").canvas_context();
    js.eval("var keptMove=html.moveTo,keptLine=html.lineTo;html=null;x=null;other=null;");
    Heap::default_heap().collect_garbage();
    assert(weak.expired());
    {
        JsInterpreter documentless;
        assert(documentless.eval("var x=new OffscreenCanvas(32,32).getContext('2d'),p=OffscreenCanvasRenderingContext2D.prototype;p.moveTo.call(x,2,2);p.lineTo.call(x,14,14);x.isPointInStroke(8,8)&&!x.hasOwnProperty('moveTo')&&!x.hasOwnProperty('lineTo')").is_truthy());
    }
    const uint32_t previous_agent=Heap::current_agent();
    Heap::enter_new_agent();
    {
        TestPage worker_page;
        auto& wjs=worker_page.js;
        wjs.eval(R"JS(
            var source="var x=new OffscreenCanvas(32,32).getContext('2d'),p=OffscreenCanvasRenderingContext2D.prototype;var seen='';p.moveTo.call(x,2,2);p.lineTo.call(x,{valueOf:function(){seen+='x';return 14;}},{valueOf:function(){seen+='y';return 14;}});var ok=seen==='xy'&&x.isPointInStroke(8,8)&&!x.hasOwnProperty('moveTo')&&!x.hasOwnProperty('lineTo');try{p.moveTo.call({});ok=false;}catch(e){ok=ok&&e.name==='TypeError';}postMessage(String(ok));";
        )JS");
        for(const char* options : {"",",{type:'module'}"}) {
            wjs.eval(std::string("var reply='',error='';var worker=new Worker('data:text/javascript,'+encodeURIComponent(source)")+options+");worker.onmessage=function(e){reply=e.data;};worker.onerror=function(e){error=e.message;};");
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
            while(std::chrono::steady_clock::now()<deadline&&wjs.eval("reply===''&&error===''").is_truthy()) {
                EventLoop::default_loop().tick();EventLoop::default_loop().run_microtasks();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            assert(wjs.eval("error").to_string().empty());assert(wjs.eval("reply").to_string()=="true");
            wjs.eval("worker.terminate();worker=null;");WorkerObject::shutdown_all_workers();
            EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
        }
    }
    ResourceLoader::clear_origin_roots_for_testing();
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
    Heap::default_heap().collect_garbage();Heap::join_agent(previous_agent);
}
