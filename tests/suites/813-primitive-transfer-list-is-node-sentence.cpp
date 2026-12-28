// Phase 813, finding 813: a MessagePort's, a Worker's and a worker's own
// transfer argument that is a primitive is refused with Node v22.22.3's
// sentence, "Optional transferList argument must be an iterable", and not with
// the iterator's "5 is not iterable". Node measures the sentence for a number,
// a boolean, a string, a symbol and a BigInt; this suite pins the five of them
// the engine can write without a BigInt literal.
//
// The check runs before the list is read (message_port_transfer_list in
// DomWindowBindings.cpp, worker_transfer_list in Worker.cpp). undefined is no
// list, and a list that is an array is transferred as before.
TEST(a_primitive_transfer_list_is_node_sentence) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    auto wait_for = [](JsInterpreter& js, const std::string& expression) {
        const auto start = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - start < std::chrono::seconds(4)) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            if (js.eval(expression).is_truthy()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return js.eval(expression).is_truthy();
    };

    const std::string failures = js.eval(R"JS(
        (function () {
            var failures = [];
            var SENTENCE = 'TypeError: Optional transferList argument must be an iterable';
            function check(name, fn) {
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + (e && e.name || e)); }
            }
            function messageOf(fn) {
                try { fn(); return 'no throw'; }
                catch (e) { return e.name + ': ' + e.message; }
            }
            function port() { return new MessageChannel().port1; }

            // 1. A MessagePort refuses each primitive in Node's words.
            [5, true, 'ab', '', Symbol('s')].forEach(function (v, i) {
                check('MessagePort refuses primitive ' + i, function () {
                    return messageOf(function () { port().postMessage({}, v); }) === SENTENCE;
                });
            });

            // 2. Nothing is refused where Node accepts it: no list, and a list
            //    that transfers its buffer, which detaches the source as before.
            check('no list is no error', function () {
                return messageOf(function () { port().postMessage({}); }) === 'no throw';
            });
            check('an array of one buffer still transfers it', function () {
                var ab = new ArrayBuffer(4);
                var p = port();
                p.postMessage({}, [ab]);
                return ab.byteLength === 0;
            });

            // 3. A Worker refuses a primitive in the same words.
            var w = new Worker('data:text/javascript,0');
            check('Worker refuses a number', function () {
                return messageOf(function () { w.postMessage({}, 5); }) === SENTENCE;
            });
            check('Worker refuses a string', function () {
                return messageOf(function () { w.postMessage({}, 'ab'); }) === SENTENCE;
            });
            w.terminate();

            return failures.join('\n');
        })();
    )JS").to_string();

    if (!failures.empty()) std::cerr << failures << "\n";
    assert(failures.empty());

    // 4. A worker's own postMessage refuses the same way: the reply carries
    //    what it saw.
    js.eval("var workerSeen = '';");
    js.eval(R"JS(
        var workerSource = [
            'var seen = [];',
            'try { postMessage({}, 5); } catch (e) { seen.push(e.name + ": " + e.message); }',
            'postMessage(seen);'
        ].join('\n');
    )JS");
    js.eval("var inner = new Worker('data:text/javascript,' + encodeURIComponent(workerSource));"
            "inner.onmessage = function (e) { workerSeen = e.data; };");
    const bool replied = wait_for(js, "workerSeen !== ''");
    if (!replied) std::cerr << "worker seen: " << js.eval("workerSeen").to_string() << "\n";
    assert(replied);
    assert(js.eval("workerSeen[0]").to_string() ==
           "TypeError: Optional transferList argument must be an iterable");
    js.eval("inner.terminate();");
    WorkerObject::shutdown_all_workers();
    EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(100));
}
