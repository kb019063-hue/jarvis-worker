// Phase 1658: a `WebAssembly.Module` crosses a realm.
//
// The JavaScript API marks the interface `[Serializable]` (js-api §5.1), so
// the structured clone algorithm carries a module: `structuredClone(module)`
// answers a module, and `postMessage(module)` delivers one to a frame or a
// worker. Node v22.22.3 and Chromium 158 both do; this engine refused it as
// "A host or exotic object could not be cloned." because every host object
// but a `MessagePort` was refused by the clone walk.
//
// What is shared is the compiled code, not a copy of it: the clone is a second
// script object over the same `wasm::Module`, so it runs the same function
// without re-reading the bytes, `WebAssembly.Module.exports` and `.imports`
// answer the same lists, and a graph that names one module twice still names
// one module afterwards. `Instance`, `Memory`, `Table` and `Global` are not
// serializable and are refused as before, and a module is not transferable.
TEST(a_webassembly_module_can_be_cloned) {
    using namespace litebird;

    // `(func (export "foo") (result i32) i32.const 42)`
    const char* const kBytes =
        "[0,97,115,109,1,0,0,0,1,5,1,96,0,1,127,3,2,1,0,7,7,1,3,102,111,111,0,0,10,6,1,4,0,65,42,11]";

    TestPage page;
    page.load("<!doctype html><html><body></body></html>");
    auto& js = page.js;

    const std::string setup = std::string("var bytes = new Uint8Array(") + kBytes +
                              "); var m = new WebAssembly.Module(bytes);";
    js.eval(setup);
    assert(js.eval("m instanceof WebAssembly.Module").is_truthy());

    // --- the clone itself ---------------------------------------------------
    // Not the same object, the same kind of object, and the same code: the
    // instance built over the clone runs the function the original exports.
    assert(js.eval("(function(){var c=structuredClone(m);"
                   "return c!==m && c instanceof WebAssembly.Module && "
                   "Object.prototype.toString.call(c)==='[object WebAssembly.Module]' && "
                   "new WebAssembly.Instance(c).exports.foo()===42;})()")
               .is_truthy());
    // The lists the interface answers are read from the shared module.
    assert(js.eval("(function(){var c=structuredClone(m);"
                   "return JSON.stringify(WebAssembly.Module.exports(c))==="
                   "JSON.stringify(WebAssembly.Module.exports(m)) && "
                   "JSON.stringify(WebAssembly.Module.imports(c))==="
                   "JSON.stringify(WebAssembly.Module.imports(m)) && "
                   "WebAssembly.Module.exports(c)[0].name==='foo';})()")
               .is_truthy());
    // The graph keeps its shape: one module named twice is one clone, and a
    // cycle that holds it is still a cycle.
    assert(js.eval("(function(){var p=structuredClone([m,m]);"
                   "return p.length===2 && p[0]===p[1] && p[0]!==m;})()")
               .is_truthy());
    assert(js.eval("(function(){var box={mod:m};box.self=box;var c=structuredClone(box);"
                   "return c.self===c && c.mod instanceof WebAssembly.Module && "
                   "new WebAssembly.Instance(c.mod).exports.foo()===42;})()")
               .is_truthy());
    // A module is not transferable, and the rest of the API is still refused.
    assert(js.eval("(function(){try{structuredClone(m,{transfer:[m]});return 'accepted';}"
                   "catch(e){return e.name;}})()")
               .to_string() == "DataCloneError");
    assert(js.eval("(function(){try{structuredClone(new WebAssembly.Instance(m));return 'accepted';}"
                   "catch(e){return e.name;}})()")
               .to_string() == "DataCloneError");
    assert(js.eval("(function(){try{structuredClone(new WebAssembly.Memory({initial:1}));"
                   "return 'accepted';}catch(e){return e.name;}})()")
               .to_string() == "DataCloneError");

    // A frame's realm crosses too, measured by hand on this engine with
    // `--run-script` (the frame answered `true 42`); a `srcdoc` frame's
    // document does not load under `TestPage::load` here, so the packet's
    // crossing is pinned by the worker below rather than by a second realm in
    // the same agent. The two paths differ only in which loop delivers.

    // --- a worker's realm ---------------------------------------------------
    // The other agent's realm is where the roadmap's case lives (a module
    // posted to a worker), and a packet built there crosses threads.
    const uint32_t previous_agent = Heap::current_agent();
    Heap::enter_new_agent();
    {
        TestPage worker_page;
        auto& wjs = worker_page.js;
        wjs.eval(R"JS(
            var source = "onmessage = function (e) { var out;"
                + " try { out = (e.data instanceof WebAssembly.Module) + ' ' +"
                + " new WebAssembly.Instance(e.data).exports.foo(); }"
                + " catch (err) { out = 'threw ' + err.name + ': ' + err.message; }"
                + " postMessage(out); };";
            var reply = '', error = '';
            var w = new Worker('data:text/javascript,' + encodeURIComponent(source));
            w.onmessage = function (e) { reply = e.data; };
            w.onerror = function (e) { error = e.message; };
        )JS");
        wjs.eval(std::string("var bytes = new Uint8Array(") + kBytes +
                 "); var m = new WebAssembly.Module(bytes);");
        // The clone is made in this agent, so this is what travels; the
        // worker's `instanceof` is its own realm's prototype.
        wjs.eval("var clone = structuredClone(m);");
        assert(wjs.eval("clone instanceof WebAssembly.Module").is_truthy());
        wjs.eval("w.postMessage(clone);");
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (std::chrono::steady_clock::now() < deadline &&
               wjs.eval("reply === '' && error === ''").is_truthy()) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        assert(wjs.eval("error").to_string().empty());
        assert(wjs.eval("reply").to_string() == "true 42");
        wjs.eval("w.terminate(); w = null;");
        WorkerObject::shutdown_all_workers();
        EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
    }
    Heap::join_agent(previous_agent);
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));
}
