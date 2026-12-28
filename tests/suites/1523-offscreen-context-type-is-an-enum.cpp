// Phase 1523: OffscreenCanvas's context type is a case-sensitive Web IDL enum.
TEST(offscreen_canvas_context_type_is_an_enum) {
    const uint32_t previous_agent = Heap::current_agent();
    Heap::enter_new_agent();
    {
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        var c1523 = new OffscreenCanvas(3,2);
        function name1523(fn) { try { fn(); return 'no error'; } catch(e) { return e.name; } }
    )JS");
    for (const char* input : {"'2D'", "'2d '", "' 2d'", "'WEBGL'", "'experimental-webgl'",
                              "'unknown'", "''", "null", "undefined", "12", "Symbol('2d')"}) {
        assert(js.eval(std::string("name1523(function(){c1523.getContext(") + input + ")}) === 'TypeError'").is_truthy());
    }
    assert(js.eval("name1523(function(){c1523.getContext()}) === 'TypeError'").is_truthy());
    assert(js.eval("(function(){try{c1523.getContext('wrong')}catch(e){return e.message===\"Failed to execute 'getContext' on 'OffscreenCanvas': The provided value 'wrong' is not a valid enum value of type OffscreenRenderingContextType.\"}return false})()").is_truthy());
    assert(js.eval("c1523.getContext('bitmaprenderer') === null && c1523.getContext('webgpu') === null").is_truthy());
    assert(js.eval("var context1523=c1523.getContext('2d'); context1523 && c1523.getContext('2d')===context1523").is_truthy());
    assert(js.eval("c1523.getContext('webgl')===null && c1523.getContext('webgl2')===null").is_truthy());
    assert(js.eval("name1523(function(){c1523.getContext('invalid')}) === 'TypeError'").is_truthy());
    assert(js.eval("(function(){var n=0; var x={toString:function(){n++;return '2d'}};return c1523.getContext(x)===context1523 && n===1})()").is_truthy());
    assert(js.eval("(function(){var n=0; var x={toString:function(){n++;return 'wrong'}};return name1523(function(){c1523.getContext(x)})==='TypeError' && n===1})()").is_truthy());
    assert(js.eval("(function(){try{c1523.getContext({toString:function(){throw new Error('mine')}})}catch(e){return e.name==='Error'&&e.message==='mine'}return false})()").is_truthy());
    assert(js.eval("(function(){var h=document.createElement('canvas');return h.getContext('wrong')===null && h.getContext('')===null})()").is_truthy());

    // Classic and module workers use the same binding without a Window realm.
    const auto wait_for = [](JsInterpreter& interpreter, const std::string& expression) {
        const auto start = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - start < std::chrono::seconds(5)) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            if (interpreter.eval(expression).is_truthy()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return interpreter.eval(expression).is_truthy();
    };
    std::string source = R"JS(
      var c=new OffscreenCanvas(3,2), rejected=false;
      try { c.getContext('2D'); } catch(e) { rejected=e.name==='TypeError'; }
      var x=c.getContext('2d');
      postMessage(String(rejected && x && c.getContext('2d')===x && c.getContext('webgl')===null));
    )JS";
    for (char& c : source) if (c == '\n' || c == '\r') c = ' ';
    js.eval("var workerSource1523=" + js_quote_for_suite(source) + ";");
    for (const char* opts : {"", ",{type:'module'}"}) {
        js.eval(std::string("var reply1523='',error1523='';var worker1523=new Worker('data:text/javascript,'+encodeURIComponent(workerSource1523)") + opts + ");worker1523.onmessage=function(e){reply1523=e.data};worker1523.onerror=function(e){error1523=e.message};");
        assert(wait_for(js, "reply1523!=='' || error1523!==''"));
        assert(js.eval("reply1523 === 'true' && error1523 === ''").is_truthy());
        js.eval("worker1523.terminate(); worker1523=null;");
        WorkerObject::shutdown_all_workers();
        EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
    }
    }
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
    Heap::default_heap().collect_garbage();
    Heap::join_agent(previous_agent);
}
