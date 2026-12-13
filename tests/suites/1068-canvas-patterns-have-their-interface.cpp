// Phase 1068, finding 1068: pattern methods belong to a branded prototype.
TEST(canvas_patterns_have_their_interface) {
    // Cost repair: the bounded integer route must keep the exact continuous
    // wrapping result, including rounding at negative seams. This reference
    // computes only the old scalar rule, independently of the optimized route.
    {
        CanvasPattern tile;
        tile.height = 1;
        auto expected = [](float coordinate, int extent) {
            if (!std::isfinite(coordinate)) return 0;
            float wrapped = std::fmod(coordinate, static_cast<float>(extent));
            if (wrapped < 0) wrapped += static_cast<float>(extent);
            return static_cast<int>(std::floor(wrapped)) % extent;
        };
        std::mt19937 bits(1068);
        for (int extent : {1, 2, 3, 4, 7, 64, 255}) {
            tile.width = extent;
            tile.pixels.resize(extent);
            for (int i = 0; i < extent; ++i) tile.pixels[i] = Color(i, 0, 0, 255).to_argb();
            for (int i = 0; i < 4096; ++i) {
                const uint32_t word = bits();
                float coordinate;
                std::memcpy(&coordinate, &word, sizeof(coordinate));
                // Use translation, not map_point(NaN, ...): an overflowing
                // mapped axis must not turn its other finite axis into NaN.
                TransformMatrix2D placement(1, 0, 0, 1, coordinate, 0);
                const float mapped = 0.5f + coordinate;
                const Color actual = tile.sample_at_device(0.5f, 0.5f, placement, false);
                if (std::isnan(coordinate)) assert(actual.a == 0);
                else assert(actual.r == expected(mapped, extent));
            }
            for (int exponent : {-149, -126, -25, -24, -23, -2, -1, 0, 20, 30, 31}) {
                const float seam = -std::ldexp(1.0f, exponent);
                for (float coordinate : {seam, std::nextafter(seam, -INFINITY),
                                          std::nextafter(seam, INFINITY)}) {
                    // Direct coordinates avoid translation rounding hiding
                    // a tiny negative half-ulp boundary.
                    const Color actual = tile.sample_at_device(coordinate, 0.5f,
                                                               TransformMatrix2D::identity(), false);
                    assert(actual.r == expected(coordinate, extent));
                }
            }
        }
    }
    // Draw-local admission and fallback boundaries: a per-draw fast sample
    // must agree with the guarded scalar route at every pixel. Opaque tiles
    // make this also an exact paint/readback check, with and without capture.
    for (int width : {3, 64, 16384, 16385}) {
        auto tile = std::make_shared<CanvasPattern>();
        tile->width = width; tile->height = 2;
        tile->pixels.resize(width * 2);
        for (int y = 0; y < 2; ++y) for (int x = 0; x < width; ++x)
            tile->pixels[y * width + x] = Color(x % 256, x / 256, y * 127, 255).to_argb();
        for (const char* repeat : {"repeat", "repeat-x", "repeat-y", "no-repeat"}) {
            tile->repetition = repeat;
            for (const TransformMatrix2D& placement : {
                    TransformMatrix2D(), TransformMatrix2D(-1, 0, 0, 1, 0, 0),
                    TransformMatrix2D(1, 0, 1, 1, 0, 0), TransformMatrix2D(3, 0, 0, 3, 0.5f, 0),
                    TransformMatrix2D(1, 0, 0, 1, std::nextafter(0.5f, 1.0f), 0),
                    TransformMatrix2D(1, 0, 0, 1, std::nextafter(0.5f, 0.0f), 0),
                    TransformMatrix2D(1, 0, 0, 1, 1.0f / 256, -1.0f / 256),
                    TransformMatrix2D(1, 0, 0, 1, 1048575.0f, -1048576.0f),
                    TransformMatrix2D(1, 0, 0, 1, 1e30f, -1e30f)}) {
                tile->transform = placement;
                for (const TransformMatrix2D& ctm : {TransformMatrix2D(),
                        TransformMatrix2D(3, 0, 0, 3, 0.5f, 0), TransformMatrix2D(1, 0, 1, 1, 0, 0)}) {
                    const auto inverse = placement.inverse().multiply(ctm.inverse());
                    for (bool capture : {false, true}) {
                        CanvasRenderingContext2D target(8, 8);
                        target.image_smoothing_enabled = false;
                        target.fill_pattern = tile;
                        if (capture) target.shadow_color = Color(0, 0, 0, 1);
                        target.set_transform(ctm);
                        target.fill_rect(-100, -100, 200, 200);
                        const auto pixels = target.get_image_data_rgba(0, 0, 8, 8);
                        for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x) {
                            const auto expected = tile->sample_at_device(x + 0.5f, y + 0.5f, inverse, false);
                            const int i = (y * 8 + x) * 4;
                            assert(pixels[i] == expected.r && pixels[i + 1] == expected.g &&
                                   pixels[i + 2] == expected.b && pixels[i + 3] == expected.a);
                        }
                    }
                }
            }
        }
    }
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
