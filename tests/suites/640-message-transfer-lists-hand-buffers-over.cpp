// Phase 640, finding 640: the message path's transfer list hands ArrayBuffers
// over. `Worker`, `MessagePort` and window `postMessage` refused every
// non-empty transfer list ("transfer lists are not supported."); they take one
// now, as HTML §2.7.5 orders it: the list is validated before the value is
// read (Node v22.22.3 answers `postMessage(Symbol(), [{}])` with the
// transfer-list error, not the Symbol error), every entry must be a live
// ArrayBuffer (a port is not carried — transferred ports are the row's own
// separate item), no buffer twice, and the sources detach only once the
// packet is whole — a failed `postMessage` leaves the source attached, which
// is what Node answers (`ab.byteLength` still 4 after the throw). The received
// buffer is live with its contents, and a view over a transferred buffer
// arrives over the one moved buffer. A MessagePort listed in the transfer
// list rides the packet too (phase 824): the copy arrives as a fresh
// endpoint, the stale sender object goes inert without a throw, and the
// channel at the far end keeps carrying.
//
// Every expected value is Node v22.22.3's, probed on the same expressions
// through a worker_threads MessageChannel; the refusals' wording is the
// engine's structuredClone vocabulary (the message-wording clause is its own
// open item).
TEST(a_message_transfer_list_hands_its_buffers_over) {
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

    // ------------------------------------------------------------------
    // 1. The same-agent port: post the transfer, then the refusals
    // ------------------------------------------------------------------
    js.eval(R"JS(
        var failures = [];
        function check(label, fn) {
            try {
                if (fn() !== true) failures.push(label + ': wrong result');
            } catch (e) {
                failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
            }
        }
        function postError(port, value, transfer) {
            try { port.postMessage(value, transfer); return ''; }
            catch (e) { return e.name + ': ' + e.message; }
        }
        var mc = new MessageChannel();
        var received = null, plainReceived = null;
        mc.port2.onmessage = function (e) { received = e.data; plainReceived = e.data; };
        var buffer = new ArrayBuffer(8);
        new Uint8Array(buffer)[0] = 42;
        new Uint8Array(buffer)[7] = 9;
        var view = new Uint8Array(buffer);
        check('transfer: postMessage answers normally', function () {
            return mc.port1.postMessage({ b: buffer, v: view }, [buffer]) === undefined;
        });
        check('transfer: the source detached', function () { return buffer.byteLength === 0; });
        check('transfer: a view of the source refuses', function () {
            try { new Uint8Array(buffer); return false; } catch (e) { return e instanceof TypeError; }
        });
    )JS");

    // The transferred packet is delivered from a queued task: one pump, then
    // the checks that read what arrived.
    EventLoop::default_loop().tick();
    EventLoop::default_loop().run_microtasks();

    js.eval(R"JS(
        check('transfer: the received buffer is live with its contents', function () {
            return received !== null && received.b instanceof ArrayBuffer &&
                received.b.byteLength === 8 && new Uint8Array(received.b)[0] === 42 &&
                new Uint8Array(received.b)[7] === 9;
        });
        check('transfer: the received view rides the one moved buffer', function () {
            return received.v instanceof Uint8Array && received.v.buffer === received.b &&
                received.v[0] === 42 && received.v[7] === 9;
        });
        // The refusals, each in Node v22.22.3's own words (finding 670).
        check('duplicate entry is a DataCloneError', function () {
            var d = new ArrayBuffer(2);
            return postError(mc.port1, d, [d, d]).indexOf('duplicate ArrayBuffer') !== -1;
        });
        check('a non-ArrayBuffer entry is a DataCloneError', function () {
            return postError(mc.port1, {}, [{}]).indexOf('Found invalid value in transferList.') !== -1;
        });
        check('a typed array is not an ArrayBuffer', function () {
            var b = new ArrayBuffer(4);
            return postError(mc.port1, {}, [new Uint8Array(b)]).indexOf('Found invalid value in transferList.') !== -1;
        });
        check('a detached buffer says so', function () {
            var x = new ArrayBuffer(2);
            x.transfer();
            return postError(mc.port1, {}, [x]).indexOf('Cannot transfer object of unsupported type.') !== -1;
        });
        check('a non-iterable list is a TypeError', function () {
            return postError(mc.port1, {}, 5).indexOf('TypeError') === 0;
        });
        // §2.7.5's order: the list is validated before the value is read.
        check('the transfer error precedes the value error', function () {
            return postError(mc.port1, Symbol('s'), [{}]).indexOf('Found invalid value in transferList.') !== -1;
        });
        // A failed postMessage leaves the source attached: nothing detaches
        // until the packet is whole.
        check('a failed postMessage does not detach', function () {
            var ab = new ArrayBuffer(8);
            new Uint8Array(ab)[0] = 3;
            postError(mc.port1, Symbol('s'), [ab]);
            return ab.byteLength === 8 && new Uint8Array(ab)[0] === 3;
        });
        // An empty list stays the no-op it was, and its packet delivers.
        mc.port1.postMessage('plain', []);

        // Phase 824: a listed port rides the packet (Node v22.22.3) —
        // through an isolated relay so `received` keeps the buffer checks.
        var relay = new MessageChannel();
        var relayGot = null;
        relay.port2.onmessage = function (e) { relayGot = e.data; };
        var other = new MessageChannel();
        var farGot = null;
        other.port2.onmessage = function (e) { farGot = e.data; };
        relay.port1.postMessage({ port: other.port1 }, [other.port1]);
    )JS");

    const std::string failures = js.eval("failures.join('\\n')").to_string();
    if (!failures.empty()) std::cerr << "640 suite: " << failures << "\n";
    assert(js.eval("failures.length").to_string() == "0");
    assert(wait_for(js, "plainReceived === 'plain'"));
    // The port packet rode the relay: a fresh endpoint arrived, the stale
    // sender object answers nothing, and the channel keeps carrying.
    assert(wait_for(js, "relayGot !== null"));
    assert(js.eval("relayGot.port instanceof MessagePort && relayGot.port !== other.port1 && "
                   "relayGot.port !== other.port2")
               .is_truthy());
    assert(js.eval("(function(){ try { other.port1.postMessage('lost'); other.port1.start(); "
                   "return true; } catch (e) { return false; } })()")
               .is_truthy());
    // The copy carries: a message from the moved endpoint still reaches the
    // far end of its own channel — the channel survived the move.
    js.eval("relayGot.port.postMessage('alive');");
    assert(wait_for(js, "farGot === 'alive'"));

    // ------------------------------------------------------------------
    // 2. The worker's path: the same list crosses the thread boundary
    // ------------------------------------------------------------------
    js.eval("var workerReply = null, workerError = '';");
    // The worker receives { buf, view } with [buf] and answers with what it
    // sees; the owner's own buffer detached at postMessage.
    js.eval("var workerSource = \"onmessage = function (e) { \" +\n"
            "            \"var ok = e.data.buf instanceof ArrayBuffer && e.data.buf.byteLength === 6 && \" +\n"
            "            \"new Uint8Array(e.data.buf)[5] === 77 && e.data.view instanceof Uint8Array && \" +\n"
            "            \"e.data.view.buffer === e.data.buf && e.data.view[4] === 77; \" +\n"
            "            \"var back = new ArrayBuffer(2); postMessage({ ok: ok, back: back }, [back]); };\";");
    js.eval("var worker = new Worker('data:text/javascript,' + encodeURIComponent(workerSource));"
            "worker.onmessage = function (e) { workerReply = e.data; };"
            "worker.onerror = function (e) { workerError = e.message; };");
    js.eval("var outBuf = new ArrayBuffer(6); new Uint8Array(outBuf)[5] = 77; "
            "worker.postMessage({ buf: outBuf, view: new Uint8Array(outBuf, 1, 5) }, [outBuf]);");
    const bool worker_replied = wait_for(js, "workerReply !== null || workerError !== ''");
    if (!worker_replied) std::cerr << "worker reply error: " << js.eval("workerError").to_string() << "\n";
    assert(worker_replied);
    assert(js.eval("workerError").to_string().empty());
    // The worker saw a live buffer with its contents, its view riding it.
    assert(js.eval("workerReply.ok === true").is_truthy());
    // The buffer the worker sent back arrived live here.
    assert(js.eval("workerReply.back instanceof ArrayBuffer && workerReply.back.byteLength === 2").is_truthy());
    // The owner's own buffer detached when the postMessage succeeded.
    assert(js.eval("outBuf.byteLength === 0").is_truthy());
    // The worker-path refusal is the owner's own postMessage throwing: a
    // page's try/catch sees it, worker.onerror does not.
    assert(js.eval("(function(){"
                   "var badList = new ArrayBuffer(2);"
                   "try { worker.postMessage(badList, [badList, badList]); return 'no throw'; }"
                   "catch (e) { return e.name + ': ' + e.message; }"
                   "})()").to_string().find("duplicate ArrayBuffer") != std::string::npos);

    // ------------------------------------------------------------------
    // 3. self.postMessage inside a worker hands its buffer to the owner
    // ------------------------------------------------------------------
    js.eval("var selfPackets = [], selfError = '';");
    js.eval("var selfSource = \"var sb = new ArrayBuffer(3); new Uint8Array(sb)[2] = 5; \" +\n"
            "        \"postMessage({ sb: sb }, [sb]); postMessage({ len: sb.byteLength });\";");
    js.eval("var selfWorker = new Worker('data:text/javascript,' + encodeURIComponent(selfSource));"
            "selfWorker.onmessage = function (e) { selfPackets.push(e.data); };"
            "selfWorker.onerror = function (e) { selfError = e.message; };");
    const bool self_replied = wait_for(js, "selfPackets.length >= 2 || selfError !== ''");
    if (!self_replied) std::cerr << "self reply error: " << js.eval("selfError").to_string() << "\n";
    assert(self_replied);
    assert(js.eval("selfError").to_string().empty());
    // The worker's buffer arrived live here; the worker saw its own source
    // detach before it measured it in the next packet.
    assert(js.eval("selfPackets[0].sb instanceof ArrayBuffer && new Uint8Array(selfPackets[0].sb)[2] === 5").is_truthy());
    assert(js.eval("selfPackets[1].len === 0").is_truthy());

    js.eval("worker.terminate(); selfWorker.terminate();");
    WorkerObject::shutdown_all_workers();
    // The workers' own teardown posted its last owner-side task — the one
    // that releases the wrappers' JS references — after the replies this
    // suite waited for: the wait_for above left it queued. Draining the loop
    // lets it run, so nothing these workers held stays pinned for the suites
    // that measure what is still alive after this one.
    EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(100));
}
