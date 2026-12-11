// Phase 1068, finding 1068: pattern methods belong to a branded prototype.
TEST(canvas_patterns_have_their_interface) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        function fresh(){var c=document.createElement('canvas');c.width=8;c.height=8;return c.getContext('2d');}
        function thrown(f){try{f();return 'none';}catch(e){return e.name;}}
        var ctx=fresh(),source=document.createElement('canvas');source.width=2;source.height=2;
        var sx=source.getContext('2d');sx.fillStyle='#ff0000';sx.fillRect(0,0,1,2);sx.fillStyle='#0000ff';sx.fillRect(1,0,1,2);
        var p=ctx.createPattern(source,'repeat');
    )JS");
    assert(js.eval("typeof CanvasPattern").to_string() == "function");
    assert(js.eval("CanvasPattern.name==='CanvasPattern' && CanvasPattern.length===0").is_truthy());
    assert(js.eval("thrown(function(){CanvasPattern();})==='TypeError' && thrown(function(){new CanvasPattern();})==='TypeError'").is_truthy());
    assert(js.eval("Object.getPrototypeOf(CanvasPattern.prototype)===Object.prototype").is_truthy());
    assert(js.eval("Object.getOwnPropertyNames(CanvasPattern.prototype).sort().join(',')").to_string() == "constructor,setTransform");
    assert(js.eval("Object.prototype.toString.call(p)").to_string() == "[object CanvasPattern]");
    assert(js.eval("p instanceof CanvasPattern && Object.getPrototypeOf(p)===CanvasPattern.prototype && p.constructor===CanvasPattern").is_truthy());
    assert(js.eval("Object.keys(p).length===0 && Object.getOwnPropertyNames(p).length===0 && JSON.stringify(p)==='{}'").is_truthy());
    assert(js.eval("var d=Object.getOwnPropertyDescriptor(CanvasPattern.prototype,'setTransform');d.writable && d.enumerable && d.configurable && d.value.name==='setTransform' && d.value.length===0").is_truthy());
    for (const char* repetition : {"repeat", "repeat-x", "repeat-y", "no-repeat"}) {
        js.eval(std::string("var q=ctx.createPattern(source,'") + repetition + "');");
        assert(js.eval("q instanceof CanvasPattern && q!==p && q.setTransform===p.setTransform && Object.keys(q).length===0").is_truthy());
        assert(js.eval("thrown(function(){structuredClone(q);})==='DataCloneError' && thrown(function(){structuredClone({nested:[q]});})==='DataCloneError'").is_truthy());
        JsStructuredClone packet;
        std::string error;
        assert(!js_write_structured_clone(js.eval("q"), packet, error));
        assert(!error.empty());
    }
    for (const char* receiver : {"undefined", "null", "{}", "12", "ctx", "CanvasPattern.prototype", "Object.create(p)"}) {
        assert(js.eval(std::string("thrown(function(){p.setTransform.call(") + receiver + ",{get a(){throw new RangeError();}});})==='TypeError'").is_truthy());
    }
    auto pattern = js.eval("p").canvas_pattern_value();
    assert(pattern && pattern->width == 2 && pattern->height == 2);
    for (const char* init : {"{a:2,d:3,e:4,f:5}", "{m11:2,m22:3,m41:4,m42:5}", "{a:2,d:3,e:4,f:5,m11:2,m22:3,m41:4,m42:5}"}) {
        js.eval(std::string("p.setTransform(") + init + ");");
        assert(pattern->transform == TransformMatrix2D(2,0,0,3,4,5));
    }
    const TransformMatrix2D kept = pattern->transform;
    for (const char* init : {"{a:NaN}", "{a:NaN,m11:NaN}"}) {
        assert(js.eval(std::string("p.setTransform(") + init + ")===undefined").is_truthy());
        assert(pattern->transform.a == 0);
    }
    js.eval("p.setTransform({a:Infinity});");
    assert(pattern->transform.a == std::numeric_limits<float>::max());
    js.eval("p.setTransform({f:-Infinity});");
    assert(pattern->transform.f == -std::numeric_limits<float>::max());
    js.eval("p.setTransform({a:1e300});");
    assert(pattern->transform.a == std::numeric_limits<float>::max());
    js.eval("var edge=fresh();edge.imageSmoothingEnabled=false;edge.fillStyle=p;p.setTransform({a:-Infinity});edge.fillRect(0,0,8,8);");
    assert(js.eval("Array.prototype.join.call(edge.getImageData(0,0,1,1).data,',')").to_string() == "255,0,0,255");
    js.eval("edge.clearRect(0,0,8,8);p.setTransform({b:Infinity});edge.fillRect(0,0,8,8);");
    assert(js.eval("Array.prototype.join.call(edge.getImageData(7,0,1,1).data,',')").to_string() == "0,0,255,255");
    js.eval("edge.clearRect(0,0,8,8);p.setTransform({a:NaN});edge.fillRect(0,0,8,8);");
    assert(js.eval("edge.getImageData(0,0,1,1).data[3]").to_number() == 0);
    js.eval("p.setTransform({b:NaN,c:NaN,e:NaN,f:NaN});edge.fillRect(0,0,8,8);");
    assert(js.eval("Array.prototype.join.call(edge.getImageData(0,0,1,1).data,',')").to_string() == "255,0,0,255");
    js.eval("edge=null;");
    js.eval("p.setTransform({a:2,d:3,e:4,f:5});");
    for (const char* init : {"2", "'x'", "true", "Symbol()", "{a:1,m11:2}", "{e:2,m41:3}", "{a:Symbol()}"}) {
        assert(js.eval(std::string("thrown(function(){p.setTransform(") + init + ");})==='TypeError'").is_truthy());
        assert(pattern->transform == kept);
    }
    assert(js.eval("thrown(function(){p.setTransform({get a(){throw new RangeError();}});})==='RangeError'").is_truthy());
    assert(pattern->transform == kept);
    for (const char* init : {"", "undefined", "null", "{}", "[]", "function(){}"}) {
        js.eval(std::string("p.setTransform(") + init + ");");
        assert(pattern->transform == TransformMatrix2D::identity());
    }
    js.eval("p.setTransform({a:'2',d:'3',e:null,m41:0});");
    assert(pattern->transform == TransformMatrix2D(2,0,0,3,0,0));
    assert(js.eval(R"JS((function(){
        var log='',o={},names=['a','b','c','d','e','f','m11','m12','m21','m22','m41','m42'];
        names.forEach(function(n){Object.defineProperty(o,n,{get:function(){log+=n+',';return undefined;}});});
        p.setTransform(o);return log===names.join(',')+',';
    })())JS").is_truthy());
    js.eval("q=ctx.createPattern(source,'repeat');p.setTransform.call(q,{e:1});");
    assert(pattern->transform == TransformMatrix2D::identity());
    assert(js.eval("q").canvas_pattern_value()->transform == TransformMatrix2D::translation(1,0));
    js.eval("var method=p.setTransform;Object.setPrototypeOf(p,null);method.call(p,{e:1});");
    assert(pattern->transform == TransformMatrix2D::translation(1,0));
    assert(js.eval("thrown(function(){structuredClone(p);})==='DataCloneError'").is_truthy());
    js.eval("Object.setPrototypeOf(p,CanvasPattern.prototype);p.setTransform='author';method.call(p,{});");
    assert(js.eval("p.setTransform==='author'").is_truthy());
    assert(pattern->transform == TransformMatrix2D::identity());
    js.eval("delete p.setTransform;ctx.imageSmoothingEnabled=false;ctx.fillStyle=p;ctx.fillRect(0,0,8,8);");
    assert(js.eval("Array.prototype.join.call(ctx.getImageData(0,0,2,1).data,',')").to_string() == "255,0,0,255,0,0,255,255");
    js.eval("p.setTransform({e:1});ctx.clearRect(0,0,8,8);ctx.fillRect(0,0,8,8);");
    assert(js.eval("Array.prototype.join.call(ctx.getImageData(0,0,2,1).data,',')").to_string() == "0,0,255,255,255,0,0,255");
    js.eval("ctx.strokeStyle=p;ctx.save();ctx.fillStyle='#000000';ctx.strokeStyle='#000000';ctx.restore();");
    assert(js.eval("ctx.fillStyle===p && ctx.strokeStyle===p && p instanceof CanvasPattern").is_truthy());
    js.eval("var oc=new OffscreenCanvas(8,8).getContext('2d');oc.fillStyle=p;oc.save();oc.fillStyle='#000000';oc.restore();");
    assert(js.eval("oc.fillStyle===p").is_truthy());
    js.eval(R"JS(
        var hits=0;Object.defineProperty(p,'probe',{enumerable:true,configurable:true,get:function(){hits++;throw new RangeError();}});
    )JS");
    assert(js.eval("thrown(function(){structuredClone(p);})==='DataCloneError' && hits===0").is_truthy());
    assert(js.eval("Object.keys(structuredClone(Object.create(p))).length===0").is_truthy());
    assert(js.eval(R"JS((function(){
        var buffer=new ArrayBuffer(4),worker=new Worker('data:text/javascript,');
        try{return thrown(function(){structuredClone({p:p,b:buffer},{transfer:[buffer]});})==='DataCloneError' &&
            thrown(function(){worker.postMessage(p);})==='DataCloneError' && buffer.byteLength===4;}
        finally{worker.terminate();}
    })())JS").is_truthy());
    WorkerObject::shutdown_all_workers();
    auto c = js.eval("ctx").canvas_context();
    std::weak_ptr<CanvasRenderingContext2D> weak_context = c;
    c.reset();
    js.eval("ctx=null;sx=null;source=null;");
    Heap::default_heap().collect_garbage();
    assert(weak_context.expired());
    js.eval("oc.fillStyle='#000000';oc.strokeStyle='#000000';q=null;p=null;");
    std::weak_ptr<CanvasPattern> weak_pattern = pattern;
    pattern.reset();
    Heap::default_heap().collect_garbage();
    assert(weak_pattern.expired()); // a retained shared method owns no pattern
    assert(js.eval("thrown(function(){method();})==='TypeError'").is_truthy());
    {
        JsInterpreter documentless;
        assert(documentless.eval("typeof CanvasPattern==='function' && typeof CanvasPattern.prototype.setTransform==='function'").is_truthy());
    }
    const uint32_t previous_agent = Heap::current_agent();
    Heap::enter_new_agent();
    {
        TestPage worker_page;
        auto& wjs=worker_page.js;
        for (const char* options : {"", ", {type:'module'}"}) {
            wjs.eval(std::string("var answer='',error='';var worker=new Worker('data:text/javascript,'+encodeURIComponent(\"var err='';try{new CanvasPattern();}catch(e){err=e.name;}postMessage(String(self.CanvasPattern===CanvasPattern && typeof CanvasPattern.prototype.setTransform==='function' && err==='TypeError'));\")") + options + ");worker.onmessage=function(e){answer=e.data;};worker.onerror=function(e){error=e.message;};");
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
            while(std::chrono::steady_clock::now()<deadline && wjs.eval("answer===''&&error===''").is_truthy()){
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
