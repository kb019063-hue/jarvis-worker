// Phase 997, finding 997: a realm with no window exposes the event family —
// Event, EventTarget and the event classes a DedicatedWorkerGlobalScope
// exposes — so a worker can name EventTarget for `instanceof` and construct
// `new Event('ping')`, where before it had neither.
TEST(a_worker_realm_exposes_the_event_family) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    auto wait_for = [](JsInterpreter& interpreter, const std::string& expr) {
        const auto start = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - start < std::chrono::seconds(5)) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            if (interpreter.eval(expr).is_truthy()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return interpreter.eval(expr).is_truthy();
    };

    // The probe the page and the worker must answer alike. Every segment
    // avoids '|' and ',' so the joined string is one token per question.
    const std::string shared_probe =
        "["
        "[typeof Event, typeof EventTarget, typeof MessageEvent, typeof CustomEvent, typeof ErrorEvent,"
        " typeof CloseEvent, typeof PromiseRejectionEvent].join(','),"
        "(function(){ var e = new Event('ping'); return [e.type, String(e.bubbles), String(e.cancelable),"
        " String(e.defaultPrevented), String(e.isTrusted), typeof e.preventDefault, typeof e.stopPropagation].join(','); })(),"
        "(function(){ var e = new Event('x', { bubbles: true, cancelable: true }); e.preventDefault();"
        " return [String(e.bubbles), String(e.cancelable), String(e.defaultPrevented)].join(','); })(),"
        "(function(){ var c = new CustomEvent('x', { detail: { tag: 'd' } });"
        " return [c.type, String(c.detail && c.detail.tag === 'd')].join(','); })(),"
        "(function(){ var m = new MessageEvent('m', { data: 'payload', origin: 'http://x.test', lastEventId: '7' });"
        " return [m.type, m.data, m.origin, m.lastEventId].join(','); })(),"
        "(function(){ var er = new ErrorEvent('e', { message: 'boom', lineno: 42 });"
        " return [er.message, String(er.lineno === 42)].join(','); })(),"
        "(function(){ var cl = new CloseEvent('c', { wasClean: true, code: 1000, reason: 'ok' });"
        " return [String(cl.wasClean), String(cl.code === 1000), cl.reason].join(','); })(),"
        "(function(){ var pr = new PromiseRejectionEvent('p', { promise: Promise.resolve(1), reason: 'why' });"
        " return [String(pr.promise instanceof Promise), pr.reason].join(','); })(),"
        "(function(){ var t = new EventTarget(); var ran = '';"
        " t.addEventListener('tick', function(ev) { ran = ev.type + ':' + (ev.target === t) + ':' + (ev.currentTarget === t); });"
        " t.dispatchEvent(new Event('tick')); return ran || 'EMPTY'; })(),"
        "(function(){ try { return String(Object.getPrototypeOf(WebSocket.prototype) === EventTarget.prototype); }"
        " catch (err) { return 'ERR:' + err.message; } })(),"
        "(function(){ try { var ws = new WebSocket('ws://127.0.0.1:1/');"
        " var answer = String(ws instanceof EventTarget); ws.onerror = function () {}; ws.close(); return answer; }"
        " catch (err) { return 'ERR:' + err.message; } })()"
        "].join(' | ')";

    // The page is the control: the event family and its answers there are what
    // the worker realm must now match.
    assert(js.eval("[typeof Event, typeof EventTarget, typeof MessageEvent, typeof CustomEvent].join(',')")
               .to_string() == "function,function,function,function");
    js.eval("var pageProbe = (" + shared_probe + ");");
    assert(js.eval("pageProbe.split(' | ')").get_property("length").to_number() == 11);
    assert(js.eval("pageProbe.split(' | ')[0]").to_string() ==
           "function,function,function,function,function,function,function");
    assert(js.eval("pageProbe.split(' | ')[8]").to_string() == "tick:true:true");
    assert(js.eval("pageProbe.split(' | ')[9]").to_string() == "true");
    assert(js.eval("pageProbe.split(' | ')[10]").to_string() == "true");

    // The worker runs the same probe in its own realm and answers through
    // postMessage, with the `self` mirrors the page has no counterpart for.
    const std::string worker_source =
        "var probe = (" + shared_probe + ");"
        "postMessage({"
        "shared: probe,"
        "selfEvent: String(typeof self.Event),"
        "selfEquals: String(self.Event === Event),"
        "selfTarget: String(typeof self.EventTarget),"
        "selfMessageEquals: String(self.MessageEvent === MessageEvent)"
        "});";
    js.eval("var workerProbeSource = " + js_quote_for_suite(worker_source) + ";");
    js.eval(
        "var eventReply = null, eventError = '';"
        "var eventWorker = new Worker('data:text/javascript,' + encodeURIComponent(workerProbeSource));"
        "eventWorker.onmessage = function(e) { eventReply = e.data; };"
        "eventWorker.onerror = function(e) { eventError = e.message; };"
    );

    const bool replied = wait_for(js, "eventReply !== null || eventError !== ''");
    if (!replied) std::cerr << "worker event probe error: " << js.eval("eventError").to_string() << "\n";
    assert(replied);
    assert(js.eval("eventError").to_string().empty());
    // The worker's realm answers the shared probe exactly as the page's does.
    assert(js.eval("eventReply.shared").to_string() == js.eval("pageProbe").to_string());
    // The `self` mirrors: the same objects the bare names name.
    assert(js.eval("eventReply.selfEvent").to_string() == "function");
    assert(js.eval("eventReply.selfEquals").to_string() == "true");
    assert(js.eval("eventReply.selfTarget").to_string() == "function");
    assert(js.eval("eventReply.selfMessageEquals").to_string() == "true");

    js.eval("eventWorker.terminate();");
    WorkerObject::shutdown_all_workers();
}
