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
    assert(run("(function(){var d=Object.getOwnPropertyDescriptor(got,'1');return [d.value===undefined,d.writable,d.enumerable,d.configurable].join('|')})()") == "true|true|true|true");
    assert(run("[...got].length") == "4");
    // Cycles and sharing inside nested arrays survive packet reconstruction.
    run("var shared={v:42}, outer=new Array(3), inner=new Array(3);outer[1]=inner;outer[2]=shared;inner[0]=outer;inner[2]=shared;got=null;c.port2.postMessage(outer);");
    assert(wait_for("got !== null"));
    assert(run("[got.length,0 in got,got[1].length,1 in got[1],got[1][0]===got,got[1][2]===got[2]].join('|')") == "3|false|3|false|true|true");
    // Sparse logical length is distinct from the dense backing vector; the
    // packet must not allocate a billion empty nodes or collapse its length.
    run("var sparse=new Array(1000000000);sparse[999999999]=9; got=null;c.port2.postMessage(sparse);");
    assert(wait_for("got !== null"));
    assert(run("[got.length,Object.keys(got).join(','),0 in got,got[999999999]].join('|')") == "1000000000|999999999|false|9");
    assert(run("got.slice(999999999)[0]") == "9");
    // Maximum legal length and the non-index immediately above its last
    // valid index remain distinct, without materializing billions of holes.
    run("var max=new Array(4294967295);max[4294967294]=17;max['4294967295']=23;got=null;c.port2.postMessage(max);");
    assert(wait_for("got !== null"));
    assert(run("[got.length,Object.keys(got).join(','),got[4294967294],got['4294967295'],0 in got].join('|')") == "4294967295|4294967294,4294967295|17|23|false");
    // Serialize captures length before invoking a getter that shrinks source.
    run("var shrink=new Array(5);Object.defineProperty(shrink,'1',{enumerable:true,configurable:true,get:function(){shrink.length=2;return 8}});shrink[4]=2;got=null;c.port2.postMessage(shrink);");
    assert(wait_for("got !== null"));
    assert(run("[got.length,Object.keys(got).join(','),got[1],4 in got].join('|')") == "5|1|8|false");
    // Enumerable accessors are read once; a getter deleting a later own key
    // prevents that key from being cloned, without reading the prototype.
    run("var changed=new Array(4), reads=0;Object.defineProperty(changed,'1',{enumerable:true,configurable:true,get:function(){reads++;delete changed[2];return 8}});changed[2]=9;got=null;c.port2.postMessage(changed);");
    assert(wait_for("got !== null"));
    assert(run("[got.length,Object.keys(got).join(','),got[1],2 in got,reads].join('|')") == "4|1|8|false|1");
    // The enumerable key list is captured before getters run. A later key
    // that becomes non-enumerable still has its value serialized, and one
    // that becomes enumerable after the snapshot remains absent (Node).
    run("var attrs=[];Object.defineProperty(attrs,'0',{enumerable:true,get:function(){"
        "Object.defineProperty(attrs,'later',{enumerable:false});Object.defineProperty(attrs,'hidden',{enumerable:true});return 7}});"
        "Object.defineProperty(attrs,'later',{configurable:true,enumerable:true,value:9});"
        "Object.defineProperty(attrs,'hidden',{configurable:true,enumerable:false,value:11});got=null;c.port2.postMessage(attrs);");
    assert(wait_for("got !== null"));
    assert(run("[Object.keys(got).join(','),got[0],got.later,'hidden' in got].join('|')") == "0,later|7|9|false");
    // Defining indices in the receiver must not call an inherited setter.
    run("var setterSource=new Array(8);setterSource[7]='own';var setterCalls=0;"
        "Object.defineProperty(Array.prototype,'7',{configurable:true,set:function(v){setterCalls++}});"
        "got=null;c.port2.postMessage(setterSource);");
    assert(wait_for("got !== null"));
    run("delete Array.prototype[7];");
    assert(run("[got.length,got[7],Object.keys(got).join(','),setterCalls].join('|')") == "8|own|7|0");
    // Non-enumerable indices are omitted, but their length still survives.
    run("var hidden=[];Object.defineProperty(hidden,'0',{value:1,enumerable:false,configurable:true});got=null;c.port2.postMessage(hidden);");
    assert(wait_for("got !== null"));
    assert(run("[got.length,Object.keys(got).join(','),0 in got].join('|')") == "1||false");
    // Prototype values at missing indices are not serialized as own values.
    run("var proto=[];proto[0]=44;var inherit=new Array(3);Object.setPrototypeOf(inherit,proto);got=null;c.port2.postMessage(inherit);");
    assert(wait_for("got !== null"));
    assert(run("[got.length,Object.keys(got).join(','),0 in got].join('|')") == "3||false");
    // An enumerable getter's exception is propagated, not replaced by a
    // DataCloneError or a partially delivered message.
    assert(run("(function(){var z=[];Object.defineProperty(z,'0',{enumerable:true,get:function(){throw new RangeError('boom')}});"
               "try{c.port2.postMessage(z);return 'none'}catch(e){return e.name+':'+e.message}})()") == "RangeError:boom");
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
