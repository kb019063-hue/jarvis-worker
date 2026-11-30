// Phase 635: neutral message packets preserve sparse array holes and length.
TEST(message_clone_keeps_array_holes_and_sparse_lengths) {
    TestPage page;
    JsInterpreter& js = page.js;
    auto run = [&](const std::string& code) { return js.eval_ast(code).to_string(); };
    auto wait_for = [&](const char* expr) {
        auto start = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - start < std::chrono::seconds(5)) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            if (js.eval(expr).is_truthy()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return false;
    };
    run(R"JS(
      var c=new MessageChannel(), got=null;
      c.port1.onmessage=function(e){got=e.data};
      var a=new Array(4);a[1]=undefined;a[2]=7;a.self=a;
      c.port2.postMessage(a);
    )JS");
    assert(wait_for("got !== null"));
    assert(run("[got.length,Object.keys(got).join(','),0 in got,1 in got,2 in got,3 in got,got[1]===undefined,got[2],got.self===got].join('|')")
           == "4|1,2,self|false|true|true|false|true|7|true");
    // Sparse logical length is distinct from the dense backing vector; the
    // packet must not allocate a billion empty nodes or collapse its length.
    run("var sparse=new Array(1000000000);sparse[999999999]=9; got=null;c.port2.postMessage(sparse);");
    assert(wait_for("got !== null"));
    assert(run("[got.length,Object.keys(got).join(','),0 in got,got[999999999]].join('|')") == "1000000000|999999999|false|9");
    assert(run("got.slice(999999999)[0]") == "9");
    // Enumerable accessors are read once; a getter deleting a later own key
    // prevents that key from being cloned, without reading the prototype.
    run("var changed=new Array(4), reads=0;Object.defineProperty(changed,'1',{enumerable:true,configurable:true,get:function(){reads++;delete changed[2];return 8}});changed[2]=9;got=null;c.port2.postMessage(changed);");
    assert(wait_for("got !== null"));
    assert(run("[got.length,Object.keys(got).join(','),got[1],2 in got,reads].join('|')") == "4|1|8|false|1");
    // Non-enumerable indices are omitted, but their length still survives.
    run("var hidden=[];Object.defineProperty(hidden,'0',{value:1,enumerable:false,configurable:true});got=null;c.port2.postMessage(hidden);");
    assert(wait_for("got !== null"));
    assert(run("[got.length,Object.keys(got).join(','),0 in got].join('|')") == "1||false");
    // Prototype values at missing indices are not serialized as own values.
    run("var proto=[];proto[0]=44;var inherit=new Array(3);Object.setPrototypeOf(inherit,proto);got=null;c.port2.postMessage(inherit);");
    assert(wait_for("got !== null"));
    assert(run("[got.length,Object.keys(got).join(','),0 in got].join('|')") == "3||false");
    // The window path and both directions of a worker use the same packet.
    run("var wg=null;window.onmessage=function(e){wg=e.data};window.postMessage(a,'*');");
    assert(wait_for("wg !== null"));
    assert(run("[wg.length,0 in wg,1 in wg,wg.self===wg].join('|')") == "4|false|true|true");
    run("var reply=null,workerError='';var source=\"onmessage=function(e){postMessage(e.data)}\";"
        "var worker=new Worker('data:text/javascript,'+encodeURIComponent(source));"
        "worker.onmessage=function(e){reply=e.data};worker.onerror=function(e){workerError=e.message};worker.postMessage(a);");
    assert(wait_for("reply !== null || workerError !== ''"));
    assert(run("workerError") == "");
    assert(run("[reply.length,0 in reply,1 in reply,reply.self===reply].join('|')") == "4|false|true|true");
    run("worker.terminate();");
    WorkerObject::shutdown_all_workers();
    EventLoop::default_loop().tick();
    EventLoop::default_loop().run_microtasks();
}
