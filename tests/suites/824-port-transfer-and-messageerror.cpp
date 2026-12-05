// Phase 824, finding 824: a MessagePort listed in a message's transfer list
// rides the packet (the writer's port branch, in Node v22.22.3's vocabulary:
// unlisted → "needs transfer" refusal, duplicate → "duplicate MessagePort",
// source → "source port", closed/neutered → "already detached"), and a packet
// that will not materialize on the receiver fires messageerror instead of a
// message (HTML §2.7.13's receive path). No script can build a failing
// packet — every refusal is synchronous on the sender — so the read side is
// exercised white-box: a hand-built clone with a port slot that does not
// exist goes through the real queue, and the real dispatch must answer with
// messageerror (the property handler and the listener), never with a
// message, and must leave the port able to carry the next packet.
TEST(a_listed_port_rides_and_a_failed_read_is_messageerror) {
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
    // 1. The writer's port contract, black box (Node v22.22.3's words)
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
        check('an unlisted port is refused in the message vocabulary', function () {
            var other = new MessageChannel();
            return postError(mc.port1, { p: other.port1 }, []).indexOf(
                'Object that needs transfer was found in message but not listed in transferList') !== -1;
        });
        check('a port twice in the list is a duplicate', function () {
            var other = new MessageChannel();
            return postError(mc.port1, {}, [other.port1, other.port1]).indexOf(
                'duplicate MessagePort') !== -1;
        });
        check('the sending port itself is the source', function () {
            return postError(mc.port1, {}, [mc.port1]).indexOf('source port') !== -1;
        });
        check('a closed port is already detached', function () {
            var other = new MessageChannel();
            other.port1.close();
            return postError(mc.port1, {}, [other.port1]).indexOf(
                'already detached') !== -1;
        });
        check('a failed send leaves the source port live', function () {
            // The source-port refusal above threw before the packet was
            // whole: the port must still send.
            return mc.port1.postMessage === undefined ? false : (mc.port1.postMessage('still here'), true);
        });
    )JS");
    const std::string failures = js.eval("failures.join('\\n')").to_string();
    if (!failures.empty()) std::cerr << "824 suite (writer): " << failures << "\n";
    assert(js.eval("failures.length").to_string() == "0");

    // ------------------------------------------------------------------
    // 2. The reader's messageerror, white box: a hand-built packet whose
    //    port slot does not exist — the only way to reach a read failure,
    //    since every refusal above is synchronous on the sender.
    // ------------------------------------------------------------------
    js.eval(R"JS(
        var gotMessage = 0, gotMessageerror = 0, listenerErrors = 0;
        var ch = new MessageChannel();
        ch.port2.onmessage = function () { gotMessage++; };
        ch.port2.onmessageerror = function () { gotMessageerror++; };
        ch.port2.addEventListener('messageerror', function () { listenerErrors++; });
        ch.port2.start();
    )JS");

    JsValue port2 = js.eval("ch.port2");
    assert(port2.is_object());
    auto state = std::dynamic_pointer_cast<MessagePortState>(port2.object_val->exotic);
    assert(state != nullptr);

    auto bad = std::make_shared<JsStructuredClone>();
    JsStructuredClone::Node node;
    node.kind = JsStructuredClone::Kind::MessagePort;
    node.ref = 0;  // no slot exists — the read fails on the receiver
    bad->root = 0;
    bad->nodes.push_back(node);
    {
        std::lock_guard<std::mutex> lock(state->pending_mutex);
        state->pending.push_back(bad);
    }
    queue_message_port_delivery(state);

    assert(wait_for(js, "gotMessageerror === 1 && listenerErrors === 1"));
    // The failed read never became a message.
    assert(js.eval("gotMessage === 0").is_truthy());

    // One bad packet does not wedge the queue: the next one still carries.
    js.eval("ch.port1.postMessage('after the error');");
    assert(wait_for(js, "gotMessage === 1"));
    assert(js.eval("gotMessageerror === 1").is_truthy());
}

