// Phase 1108, finding 1108: a shared factory in both canvas interfaces.
TEST(both_contexts_make_patterns) {
    TestPage page;
    auto& js = page.js;
    js.eval(R"JS(
        function failure(f){try{f();return 'none';}catch(e){return e.name;}}
        function fresh(){var c=document.createElement('canvas');c.width=8;c.height=8;return c.getContext('2d');}
        var html=fresh(),off=new OffscreenCanvas(8,8).getContext('2d');
        var tile=document.createElement('canvas');tile.width=2;tile.height=2;
        var t=tile.getContext('2d');t.fillStyle='#ff0000';t.fillRect(0,0,2,2);
        var ot=new OffscreenCanvas(2,2);ot.getContext('2d').fillStyle='#00ff00';ot.getContext('2d').fillRect(0,0,2,2);
        var zero=document.createElement('canvas');zero.width=0;
        var ozero=new OffscreenCanvas(0,2),unloaded=document.createElement('img');
        var bmcanvas=new OffscreenCanvas(2,2);bmcanvas.getContext('2d');
        var closed=bmcanvas.transferToImageBitmap();closed.close();
    )JS");
    for (const char* kind : {"html", "off"}) {
        js.eval(std::string("var ctx=") + kind + ",C=" +
            (std::string(kind) == "html" ? "CanvasRenderingContext2D" : "OffscreenCanvasRenderingContext2D") + ";");
        assert(js.eval("typeof C.prototype.createPattern==='function'").is_truthy());
        assert(js.eval("!ctx.hasOwnProperty('createPattern') && ctx.createPattern===C.prototype.createPattern").is_truthy());
        assert(js.eval("var d=Object.getOwnPropertyDescriptor(C.prototype,'createPattern');d.writable && d.enumerable && d.configurable && d.value.name==='createPattern' && d.value.length===2").is_truthy());
        // Second landing return: decoded bytes do not make an image in a
        // document without a browsing context usable. Validate repetition first.
        js.eval("var inert=document.implementation.createHTMLDocument('');var inertImage=inert.createElement('img');inertImage.src='data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAFklEQVR4nAXBAQEAAACAEP9PFyIJhQZA0Qb6h/GnRgAAAABJRU5ErkJggg==';");
        for (const char* repetition : {"null", "''", "'repeat'", "'repeat-x'", "'repeat-y'", "'no-repeat'"}) {
            assert(js.eval(std::string("ctx.createPattern(inertImage,") + repetition + ")===null").is_truthy());
        }
        assert(js.eval("var reads=0;ctx.createPattern(inertImage,{toString:function(){reads++;return 'repeat';}})===null && reads===1").is_truthy());
        assert(js.eval("failure(function(){ctx.createPattern(inertImage,'bogus');})==='SyntaxError'").is_truthy());
        assert(js.eval("failure(function(){ctx.createPattern(inertImage,undefined);})==='SyntaxError'").is_truthy());
        assert(js.eval("failure(function(){ctx.createPattern(inertImage,{toString:function(){throw new RangeError();}});})==='RangeError'").is_truthy());
        assert(js.eval("failure(function(){ctx.createPattern(inertImage,Symbol());})==='TypeError'").is_truthy());
        // A document without a browsing context can still have a canvas bitmap.
        assert(js.eval("var inertCanvas=inert.createElement('canvas');inertCanvas.width=2;inertCanvas.height=2;ctx.createPattern(inertCanvas,'repeat') instanceof CanvasPattern").is_truthy());
        // Landing return: identity is namespace plus local name, not spelling.
        js.eval("var svgImage=document.createElementNS('http://www.w3.org/2000/svg','image');");
        for (const char* repetition : {"null", "''", "'repeat'", "'repeat-x'", "'repeat-y'", "'no-repeat'", "['repeat']", "{toString:function(){return 'repeat-x';}}"}) {
            assert(js.eval(std::string("ctx.createPattern(svgImage,") + repetition + ")===null").is_truthy());
        }
        for (const char* repetition : {"undefined", "'bogus'", "'REPEAT'", "0"}) {
            assert(js.eval(std::string("failure(function(){ctx.createPattern(svgImage,") + repetition + ");})==='SyntaxError'").is_truthy());
        }
        assert(js.eval("var reads=0;ctx.createPattern(svgImage,{toString:function(){reads++;return 'repeat';}})===null && reads===1").is_truthy());
        assert(js.eval("failure(function(){ctx.createPattern(svgImage,{toString:function(){throw new RangeError();}});})==='RangeError'").is_truthy());
        assert(js.eval("failure(function(){ctx.createPattern(svgImage,Symbol());})==='TypeError'").is_truthy());
        for (const char* ns : {"'http://www.w3.org/2000/svg'", "'http://www.w3.org/1998/Math/MathML'", "null", "'urn:pattern-test'"}) {
            for (const char* tag : {"img", "canvas"}) {
                js.eval(std::string("var wrongSource=document.createElementNS(") + ns + ",'" + tag + "');");
                assert(js.eval("var reads=0;failure(function(){ctx.createPattern(wrongSource,{toString:function(){reads++;return 'repeat';}});})==='TypeError' && reads===0").is_truthy());
                assert(js.eval("failure(function(){ctx.createPattern(wrongSource,'bogus');})==='TypeError'").is_truthy());
            }
        }
        for (const char* repetition : {"null", "''", "'repeat'", "'repeat-x'", "'repeat-y'", "'no-repeat'"}) {
            assert(js.eval(std::string("ctx.createPattern(tile,") + repetition + ") instanceof CanvasPattern").is_truthy());
        }
        for (const char* repetition : {"undefined", "'bogus'", "'Repeat'", "0", "false"}) {
            assert(js.eval(std::string("failure(function(){ctx.createPattern(tile,") + repetition + ");})==='SyntaxError'").is_truthy());
        }
        assert(js.eval("failure(function(){ctx.createPattern(tile,Symbol());})==='TypeError'").is_truthy());
        for (const char* arguments : {"", "tile", "{},'repeat'", "null,'repeat'", "Object.create(tile),'repeat'", "1,'repeat'"}) {
            assert(js.eval(std::string("failure(function(){ctx.createPattern(") + arguments + ");})==='TypeError'").is_truthy());
        }
        for (const char* source : {"zero", "ozero", "closed"}) {
            for (const char* repetition : {"'repeat'", "'bogus'"}) {
                assert(js.eval(std::string("failure(function(){ctx.createPattern(") + source + "," + repetition + ");})==='InvalidStateError'").is_truthy());
            }
        }
        assert(js.eval("failure(function(){var c=document.createElement('canvas');ctx.createPattern(c,{toString:function(){c.width=0;return 'repeat';}});})==='InvalidStateError'").is_truthy());
        assert(js.eval("failure(function(){var c=new OffscreenCanvas(2,2);ctx.createPattern(c,{toString:function(){c.width=0;return 'repeat';}});})==='InvalidStateError'").is_truthy());
        assert(js.eval("failure(function(){var c=new OffscreenCanvas(2,2);c.getContext('2d');var b=c.transferToImageBitmap();ctx.createPattern(b,{toString:function(){b.close();return 'repeat';}});})==='InvalidStateError'").is_truthy());
        assert(js.eval("var blank=new OffscreenCanvas(2,2);ctx.createPattern(blank,'repeat') instanceof CanvasPattern && blank.getContext('webgl')!==null").is_truthy());
        assert(js.eval("ctx.createPattern(unloaded,'repeat')===null").is_truthy());
        assert(js.eval("failure(function(){ctx.createPattern(unloaded,'bogus');})==='SyntaxError'").is_truthy());
        assert(js.eval("var calls=0;var repetition={toString:function(){calls++;return 'repeat';}};failure(function(){ctx.createPattern({},repetition);})==='TypeError' && calls===0").is_truthy());
        assert(js.eval("ctx.createPattern(tile,repetition) instanceof CanvasPattern && calls===1").is_truthy());
        assert(js.eval("var throwing={toString:function(){throw new RangeError();}};failure(function(){ctx.createPattern(zero,throwing);})==='RangeError'").is_truthy());
        for (const char* receiver : {"undefined", "null", "{}", "12", "C.prototype", "Object.create(ctx)", "C===CanvasRenderingContext2D?off:html"}) {
            assert(js.eval(std::string("failure(function(){C.prototype.createPattern.call(") + receiver + ",tile,throwing);})==='TypeError'").is_truthy());
        }
        assert(js.eval("var p=ctx.createPattern(tile,'repeat'),q=ctx.createPattern(tile,'repeat');p!==q && Object.getPrototypeOf(p)===CanvasPattern.prototype && p.setTransform===q.setTransform").is_truthy());
        assert(js.eval("failure(function(){structuredClone(p);})==='DataCloneError'").is_truthy());
        // Snapshots own their pixels, not the source or the destination.
        js.eval("ctx.fillStyle=p;ctx.fillRect(0,0,2,2);");
        assert(js.eval("Array.prototype.join.call(ctx.getImageData(0,0,1,1).data,',')").to_string() == "255,0,0,255");
        js.eval("t.fillStyle='#0000ff';t.fillRect(0,0,2,2);ctx.fillRect(0,0,2,2);");
        assert(js.eval("Array.prototype.join.call(ctx.getImageData(0,0,1,1).data,',')").to_string() == "255,0,0,255");
        js.eval("t.fillStyle='#ff0000';t.fillRect(0,0,2,2);ctx.fillStyle=ctx.createPattern(ot,'repeat');ctx.fillRect(0,0,2,2);");
        assert(js.eval("Array.prototype.join.call(ctx.getImageData(0,0,1,1).data,',')").to_string() == "0,255,0,255");
        js.eval("var saved=ctx.createPattern;Object.setPrototypeOf(ctx,null);var borrowed=saved.call(ctx,tile,'repeat');");
        assert(js.eval("borrowed instanceof CanvasPattern").is_truthy());
        js.eval("Object.setPrototypeOf(ctx,C.prototype);ctx.createPattern='author';");
        assert(js.eval("saved.call(ctx,tile,'repeat') instanceof CanvasPattern && ctx.createPattern==='author'").is_truthy());
        js.eval("delete ctx.createPattern;");
    }
    js.eval("var retained=html.createPattern;var kept=html.createPattern(tile,'repeat');");
    std::weak_ptr<CanvasRenderingContext2D> weak = js.eval("html").canvas_context();
    js.eval("html=null;ctx=null;tile=null;t=null;off=null;ot=null;p=null;q=null;borrowed=null;");
    Heap::default_heap().collect_garbage();
    assert(weak.expired());
    assert(js.eval("kept instanceof CanvasPattern && failure(function(){retained();})==='TypeError'").is_truthy());
    {
        JsInterpreter documentless;
        assert(documentless.eval("var c=new OffscreenCanvas(2,2);var x=c.getContext('2d');x.createPattern(c,'repeat') instanceof CanvasPattern").is_truthy());
    }
    const uint32_t previous_agent = Heap::current_agent();
    Heap::enter_new_agent();
    {
        TestPage worker_page;
        auto& wjs = worker_page.js;
        for (const char* options : {"", ", {type:'module'}"}) {
            wjs.eval(std::string("var answer='',error='';var worker=new Worker('data:text/javascript,'+encodeURIComponent(\"var c=new OffscreenCanvas(2,2),x=c.getContext('2d');x.fillStyle='#ff0000';x.fillRect(0,0,2,2);var p=x.createPattern(c,null);x.fillStyle=p;x.fillRect(0,0,2,2);postMessage(String(self.CanvasPattern===CanvasPattern && p instanceof CanvasPattern && x.createPattern===OffscreenCanvasRenderingContext2D.prototype.createPattern && x.getImageData(0,0,1,1).data[0]===255));\")") + options + ");worker.onmessage=function(e){answer=e.data;};worker.onerror=function(e){error=e.message;};");
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
            while (std::chrono::steady_clock::now() < deadline && wjs.eval("answer===''&&error===''").is_truthy()) {
                EventLoop::default_loop().tick(); EventLoop::default_loop().run_microtasks();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            assert(wjs.eval("error").to_string().empty());
            assert(wjs.eval("answer").to_string() == "true");
            wjs.eval("worker.terminate();worker=null;"); WorkerObject::shutdown_all_workers();
            EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
        }
    }
    Heap::default_heap().collect_garbage();
    Heap::join_agent(previous_agent);
}
