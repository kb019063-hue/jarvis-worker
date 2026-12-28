// Phase 828, finding 828: `structuredClone`'s transfer list takes a
// `MessagePort`, in Node v22.22.3's answers (probed in the sandbox): the
// endpoint moves to the returned clone — the far end follows it, both
// directions carry, the stale original object answers nothing — a port the
// value mentions but the list does not is refused in the message
// vocabulary, the list's own refusals are the message path's sentences
// (duplicate, already detached), a listed port the value never mentions is
// neutered anyway with no clone to take it, and a failed clone leaves both
// the port and the buffer attached. The option-conversion TypeErrors take
// Node's exact sentences: `Options cannot be converted to a dictionary`,
// `transfer in Options can not be converted to sequence.`, and the bare
// `Value is not an object` of an entry that is not an object at all.
TEST(a_structured_clone_transfer_list_takes_a_port) {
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
    // 1. The option-conversion TypeErrors, in Node v22.22.3's words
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
        function err(fn) {
            try { fn(); return ''; } catch (e) { return e.name + ': ' + e.message; }
        }
        var DICT = "TypeError: Failed to execute 'structuredClone': Options cannot be converted to a dictionary";
        var SEQ = "TypeError: Failed to execute 'structuredClone': transfer in Options can not be converted to sequence.";
        var ENTRY = 'TypeError: Value is not an object';
        check('a number options bag is not a dictionary', function () {
            return err(function () { structuredClone({}, 5); }) === DICT;
        });
        check('a boolean options bag is not a dictionary', function () {
            return err(function () { structuredClone({}, true); }) === DICT;
        });
        check('a number transfer is not a sequence', function () {
            return err(function () { structuredClone({}, { transfer: 5 }); }) === SEQ;
        });
        check('an object transfer is not a sequence', function () {
            return err(function () { structuredClone({}, { transfer: {} }); }) === SEQ;
        });
        check('a null transfer is not a sequence', function () {
            return err(function () { structuredClone({}, { transfer: null }); }) === SEQ;
        });
        check('a hole entry is not an object', function () {
            return err(function () { structuredClone({}, { transfer: [undefined] }); }) === ENTRY;
        });
        check('a number entry is not an object', function () {
            return err(function () { structuredClone({}, { transfer: [5] }); }) === ENTRY;
        });
        check('an undefined transfer is no list at all', function () {
            return structuredClone({ a: 1 }, { transfer: undefined }).a === 1;
        });
        check('a null options bag is an empty one', function () {
            return structuredClone({ a: 1 }, null).a === 1;
        });
    )JS");
    const std::string option_failures = js.eval("failures.join('\\n')").to_string();
    if (!option_failures.empty()) std::cerr << "828 suite (options): " << option_failures << "\n";
    assert(js.eval("failures.length").to_string() == "0");

    // ------------------------------------------------------------------
    // 2. The endpoint moves to the clone; the far end follows it
    // ------------------------------------------------------------------
    js.eval(R"JS(
        failures = [];
        var ch = new MessageChannel();
        var farSaw = [], cloneSaw = [];
        ch.port2.onmessage = function (e) { farSaw.push(e.data); };
        var out = structuredClone({ p: ch.port1 }, { transfer: [ch.port1] });
        check('the clone is a fresh endpoint', function () {
            return out.p instanceof MessagePort && out.p !== ch.port1 && out.p !== ch.port2;
        });
        out.p.onmessage = function (e) { cloneSaw.push(e.data); };
        check('the stale original answers nothing', function () {
            try { ch.port1.postMessage('stale'); ch.port1.start(); ch.port1.close(); }
            catch (e) { return false; }
            return true;
        });
        ch.port2.postMessage('to-clone');
        out.p.postMessage('to-peer');
    )JS");
    assert(wait_for(js, "farSaw.length === 1 && cloneSaw.length === 1"));
    assert(js.eval("farSaw[0] === 'to-peer'").is_truthy());
    assert(js.eval("cloneSaw[0] === 'to-clone'").is_truthy());

    // ------------------------------------------------------------------
    // 3. The list's refusals, the ordering rule, and a listed port the
    //    value never mentions — all pinned against the same loop
    // ------------------------------------------------------------------
    js.eval(R"JS(
        failures = [];
        check('an unlisted port in the value is refused in the message words', function () {
            var other = new MessageChannel();
            return err(function () { structuredClone({ q: other.port1 }); }) ===
                'DataCloneError: Object that needs transfer was found in message but not listed in transferList';
        });
        check('the same port twice is a duplicate', function () {
            var other = new MessageChannel();
            return err(function () {
                structuredClone({}, { transfer: [other.port1, other.port1] });
            }) === 'DataCloneError: Transfer list contains duplicate MessagePort';
        });
        check('a closed port is already detached', function () {
            var other = new MessageChannel();
            other.port1.close();
            return err(function () {
                structuredClone({}, { transfer: [other.port1] });
            }) === 'DataCloneError: MessagePort in transfer list is already detached';
        });
        check('a port and a buffer ride together', function () {
            var other = new MessageChannel();
            var ab = new ArrayBuffer(4);
            structuredClone({}, { transfer: [other.port1, ab] });
            return ab.byteLength === 0;
        });
        // A failed clone leaves every source attached: the buffer keeps its
        // bytes and the port keeps carrying (Phase 670's rule, now for the
        // port too).
        var f = new MessageChannel();
        var fSaw = '';
        f.port2.onmessage = function (e) { fSaw = e.data; };
        var fAb = new ArrayBuffer(4);
        check('a failed clone leaves the buffer attached', function () {
            try { structuredClone(Symbol('s'), { transfer: [f.port1, fAb] }); } catch (e) {}
            return fAb.byteLength === 4;
        });
        f.port1.postMessage('still here');
        // A listed port the value never mentions is neutered with no clone
        // to take it: both directions fall silent, while the loop itself
        // keeps carrying through a fresh channel.
        var u = new MessageChannel();
        var uPeer = [];
        u.port2.onmessage = function (e) { uPeer.push(e.data); };
        structuredClone({}, { transfer: [u.port1] });
        try { u.port1.postMessage('from-stale'); } catch (e) {}
        u.port2.postMessage('anyone?');
        var ctl = new MessageChannel();
        var ctlSaw = [];
        ctl.port2.onmessage = function (e) { ctlSaw.push(e.data); };
        ctl.port1.postMessage('control');
    )JS");
    assert(wait_for(js, "ctlSaw.length === 1 && fSaw === 'still here'"));
    assert(js.eval("uPeer.length === 0").is_truthy());
    const std::string ride_failures = js.eval("failures.join('\\n')").to_string();
    if (!ride_failures.empty()) std::cerr << "828 suite (port): " << ride_failures << "\n";
    assert(js.eval("failures.length").to_string() == "0");
}
