// Phase 1154, finding 1154: path boundaries operate on the actual branded context.
TEST(both_contexts_bound_paths) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        function failure(f){try{f();return 'none';}catch(e){return e.name;}}
        function triangle(x){x.beginPath();x.moveTo(2,2);x.lineTo(14,2);x.lineTo(14,14);}
        var html=document.createElement('canvas').getContext('2d');
        var off=new OffscreenCanvas(20,20).getContext('2d');
    )JS");
    for (const char* kind : {"html", "off"}) {
        js.eval(std::string("var x=")+kind+",C="+(std::string(kind)=="html"?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D")+",p=C.prototype;var other=C===CanvasRenderingContext2D?document.createElement('canvas').getContext('2d'):new OffscreenCanvas(20,20).getContext('2d');");
        for (const char* method : {"beginPath", "closePath"}) {
            js.eval(std::string("var name='")+method+"',fn=x[name],descriptor=Object.getOwnPropertyDescriptor(p,name);");
            assert(js.eval("!x.hasOwnProperty(name)&&fn===p[name]&&fn===other[name]").is_truthy());
            assert(js.eval("descriptor.writable&&descriptor.enumerable&&descriptor.configurable&&fn.length===0&&fn.name===name&&!fn.hasOwnProperty('prototype')").is_truthy());
            assert(js.eval("failure(function(){new fn();})==='TypeError'").is_truthy());
            for (const char* receiver : {"undefined","null","{}","p","Object.create(x)","C===CanvasRenderingContext2D?off:html","x.canvas","42","'x'","new Path2D()"}) {
                assert(js.eval(std::string("failure(function(){fn.call(")+receiver+");})==='TypeError'").is_truthy());
            }
            assert(js.eval("var calls=0;fn.call(x,{toString:function(){calls++;throw 1;},valueOf:function(){calls++;throw 1;}},Symbol())===undefined&&calls===0").is_truthy());
            assert(js.eval("Object.setPrototypeOf(x,null);var ok=fn.call(x)===undefined;Object.setPrototypeOf(x,p);ok").is_truthy());
            assert(js.eval("p[name]=function(){return 123;};var ok=x[name]()===123&&other[name]()===123;Object.defineProperty(p,name,descriptor);ok").is_truthy());
            assert(js.eval("delete p[name];var ok=!(name in x)&&!(name in other)&&fn.call(x)===undefined;Object.defineProperty(p,name,descriptor);ok").is_truthy());
            assert(js.eval("x[name]=function(){return 7;};var ok=x[name]()===7;delete x[name];ok&&x[name]===fn").is_truthy());
        }
        assert(js.eval("triangle(x);triangle(other);p.beginPath.call(other);x.isPointInPath(12,4)&&!other.isPointInPath(12,4)").is_truthy());
        assert(js.eval("triangle(x);triangle(other);p.closePath.call(other);!x.isPointInStroke(8,8)&&other.isPointInStroke(8,8)").is_truthy());
        assert(js.eval("p.closePath.call(other);other.isPointInStroke(8,8)").is_truthy());
        assert(js.eval("x.beginPath();x.closePath();!x.isPointInPath(1,1)&&!x.isPointInStroke(1,1)").is_truthy());
        assert(js.eval("x.lineWidth=3;x.setLineDash([3,7]);x.lineDashOffset=2;x.fillStyle='#ff0000';x.save();triangle(x);x.closePath();x.restore();x.isPointInPath(12,4)&&x.lineWidth===3&&x.getLineDash().join(',')==='3,7'&&x.lineDashOffset===2&&x.fillStyle==='#ff0000'").is_truthy());
        assert(js.eval("x.beginPath();x.restore();!x.isPointInPath(12,4)&&x.lineWidth===3&&x.getLineDash().join(',')==='3,7'").is_truthy());
        // Path construction and raster primitives remain the native implementation.
        assert(js.eval("x.canvas.width=20;x.canvas.height=20;x.rect(2,2,12,12);x.fillStyle='#00ff00';x.fill();x.beginPath();x.fillStyle='#ff0000';x.fill();x.getImageData(6,6,1,1).data[1]===255").is_truthy());
        assert(js.eval("x.beginPath();x.moveTo(2,2);x.lineTo(14,2);x.lineTo(14,14);x.closePath();x.strokeStyle='#0000ff';x.lineWidth=2;x.stroke();x.getImageData(8,8,1,1).data[2]===255").is_truthy());
        // Neither boundary clears pixels or clips, and neither modifies Path2D.
        assert(js.eval("var path=new Path2D();path.rect(1,1,5,5);x.beginPath();x.closePath();x.isPointInPath(path,2,2)&&x.getImageData(8,8,1,1).data[2]===255").is_truthy());
    }
    for (const char* expression : {"document.createElement('canvas').getContext('2d')","new OffscreenCanvas(20,20).getContext('2d')"}) {
        const char* interface_name=expression[0]=='d'?"CanvasRenderingContext2D":"OffscreenCanvasRenderingContext2D";
        JsValue foreign;
        {
            TestPage second;
            foreign=second.js.eval(std::string("var x=")+expression+";x.rect(1,1,10,10);x");
            js_call(js.eval(std::string(interface_name)+".prototype.beginPath"),foreign,{});
            assert(!foreign.canvas_context()->is_point_in_path(3,3));
            JsValue local=js.eval(expression);
            local.canvas_context()->move_to(2,2);
            local.canvas_context()->line_to(14,2);
            local.canvas_context()->line_to(14,14);
            js_call(second.js.eval(std::string(interface_name)+".prototype.closePath"),local,{});
            assert(local.canvas_context()->is_point_in_stroke(8,8));
        }
        Heap::default_heap().collect_garbage();
        foreign.canvas_context()->rect(1,1,10,10);
        js_call(js.eval(std::string(interface_name)+".prototype.beginPath"),foreign,{});
        assert(!foreign.canvas_context()->is_point_in_path(3,3));
    }
    std::weak_ptr<CanvasRenderingContext2D> weak=js.eval("html").canvas_context();
    js.eval("var retainedBegin=html.beginPath,retainedClose=html.closePath;html=null;x=null;other=null;");
    Heap::default_heap().collect_garbage();
    assert(weak.expired());
    const auto settled=Heap::default_heap().stats().alive_cells;
    js.eval("for(var i=0;i<200;i++){off.beginPath();off.closePath();}");
    Heap::default_heap().collect_garbage();
    assert(Heap::default_heap().stats().alive_cells<=settled+8);
    {
        JsInterpreter documentless;
        assert(documentless.eval("var x=new OffscreenCanvas(20,20).getContext('2d');x.rect(1,1,10,10);var f=OffscreenCanvasRenderingContext2D.prototype.beginPath;f.call(x);!x.hasOwnProperty('beginPath')&&!x.isPointInPath(3,3)").is_truthy());
    }
    const uint32_t previous_agent=Heap::current_agent();
    Heap::enter_new_agent();
    {
        TestPage worker_page;
        auto& wjs=worker_page.js;
        wjs.eval(R"JS(
            var source="var x=new OffscreenCanvas(20,20).getContext('2d'),p=OffscreenCanvasRenderingContext2D.prototype;x.moveTo(2,2);x.lineTo(14,2);x.lineTo(14,14);p.closePath.call(x);var ok=x.isPointInStroke(8,8)&&!x.hasOwnProperty('closePath')&&x.closePath===p.closePath;p.beginPath.call(x);ok=ok&&!x.isPointInStroke(8,8)&&!x.hasOwnProperty('beginPath');try{p.beginPath.call({});ok=false;}catch(e){ok=ok&&e.name==='TypeError';}postMessage(String(ok));";
        )JS");
        for (const char* options : {"",",{type:'module'}"}) {
            wjs.eval(std::string("var reply='',error='';var worker=new Worker('data:text/javascript,'+encodeURIComponent(source)")+options+");worker.onmessage=function(e){reply=e.data;};worker.onerror=function(e){error=e.message;};");
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
            while (std::chrono::steady_clock::now()<deadline&&wjs.eval("reply===''&&error===''").is_truthy()) {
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
