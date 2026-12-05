// Phase 691, finding 691: the serializer's own refusals leave `postMessage`
// bare, as Node v22.22.3 hands them through, while the DOM's refusals — a bad
// target origin, a closed port — keep their "Failed to execute …" wrap.
//
// The wrap came off `throw_message_data_clone` (DomWindowBindings.cpp) and
// `throw_data_clone_error` (Worker.cpp); they are now the plain
// `throw_dom(…, "DataCloneError", reason)` their sibling `structuredClone`
// already used. The transfer-list wording itself is Phase 670's and stays.
TEST(postmessage_clone_refusals_are_plain) {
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

    // Each probe makes its own port: the cases throw, and no case may hide
    // behind the state another left.
    const std::string failures = js.eval(R"JS(
        (function () {
            var failures = [];
            function check(name, fn) {
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + (e && e.name || e)); }
            }
            function port() { return new MessageChannel().port1; }
            function catchIt(fn) { try { fn(); return null; } catch (e) { return e; } }
            function messageOf(value, transfer) {
                var e = catchIt(function () { port().postMessage(value, transfer); });
                return e === null ? 'no throw' : e.name + ': ' + e.message;
            }
            var wrap = "Failed to execute 'postMessage' on ";
            var suffix = ' could not be cloned.';

            // ------------------------------------------------------------
            // 1. The transfer list: the serializer's words, and no wrap
            // ------------------------------------------------------------
            check('a non-transferable entry is the serializer\'s own sentence', function () {
                return messageOf({}, [{}]) === 'DataCloneError: Found invalid value in transferList.';
            });
            check('a duplicate buffer is the serializer\'s own sentence', function () {
                var ab = new ArrayBuffer(2);
                return messageOf({}, [ab, ab]) === 'DataCloneError: Transfer list contains duplicate ArrayBuffer';
            });
            check('a detached buffer is the serializer\'s own sentence', function () {
                var dead = new ArrayBuffer(2);
                dead.transfer();
                return messageOf({}, [dead]) === 'DataCloneError: Cannot transfer object of unsupported type.';
            });
            check('a symbol entry is refused as a non-transferable one', function () {
                return messageOf({}, [Symbol('s')]) === 'DataCloneError: Found invalid value in transferList.';
            });
            check('a typed-array entry is refused as a non-transferable one', function () {
                var b = new ArrayBuffer(4);
                return messageOf({}, [new Uint8Array(b)]) === 'DataCloneError: Found invalid value in transferList.';
            });
            check('a MessagePort left out of the list is refused in the message vocabulary', function () {
                // Phase 824: a LISTED port transfers (suite 640 pins the ride);
                // the port refusal left standing is the unlisted one, in
                // Node v22.22.3's "needs transfer" sentence.
                return messageOf({ p: new MessageChannel().port1 }, []) ===
                       'DataCloneError: Object that needs transfer was found in message but not listed in transferList';
            });

            // ------------------------------------------------------------
            // 2. The value: the serializer's sentence, carrying no wrap
            // ------------------------------------------------------------
            check('a function in the graph is refused bare', function () {
                var m = messageOf(new Map([['k', function () {}]]));
                return m.indexOf(wrap) === -1 && m.indexOf('DataCloneError: ') === 0 &&
                       m.slice(-suffix.length) === suffix;
            });
            check('a symbol at the top is refused bare', function () {
                var m = messageOf(Symbol('s'));
                return m.indexOf(wrap) === -1 && m.indexOf('DataCloneError: ') === 0 &&
                       m.slice(-suffix.length) === suffix;
            });
            check('a WeakMap is refused bare', function () {
                var m = messageOf(new WeakMap());
                return m.indexOf(wrap) === -1 && m.indexOf('DataCloneError: ') === 0 &&
                       m.slice(-suffix.length) === suffix;
            });

            // ------------------------------------------------------------
            // 3. The wrap the DOM keeps: Window's bad target origin
            // ------------------------------------------------------------
            check('a bad target origin keeps the Window wrap', function () {
                var e = catchIt(function () { postMessage({}, 'not a url'); });
                return e !== null && e.name === 'SyntaxError' &&
                       e.message === wrap + "'Window': Invalid target origin 'not a url'.";
            });
            check('a closed port takes no message at all', function () {
                var p = port();
                p.close();
                return catchIt(function () { p.postMessage(function () {}); }) === null;
            });

            // ------------------------------------------------------------
            // 4. The window's own path goes through the same writer
            // ------------------------------------------------------------
            check('the window refuses a function bare, as the port does', function () {
                var e = catchIt(function () { postMessage(function () {}); });
                return e !== null && e.name === 'DataCloneError' && e.message.indexOf(wrap) === -1 &&
                       e.message.slice(-suffix.length) === suffix;
            });
            check('the window refuses a bad transfer entry bare', function () {
                var e = catchIt(function () { postMessage({}, { transfer: [{}] }); });
                return e !== null && e.name === 'DataCloneError' &&
                       e.message === 'Found invalid value in transferList.';
            });

            // `structuredClone` was already bare: the two sinks name the same
            // exception class for the same refusal now.
            check('structuredClone and postMessage agree on the class', function () {
                var sc = catchIt(function () { structuredClone(function () {}); });
                var pm = catchIt(function () { port().postMessage(function () {}); });
                return sc !== null && pm !== null && sc.name === pm.name;
            });

            return JSON.stringify(failures);
        })()
    )JS").to_string();
    if (failures != "[]") std::cerr << "postMessage refusals: " << failures << "\n";
    assert(failures == "[]");

    // ------------------------------------------------------------------
    // 5. The worker's path: its own sink answers bare too
    // ------------------------------------------------------------------
    // A worker's `postMessage` used `throw_data_clone_error`, which carried
    // the same wrap as the port's. The refusal reaches the page through
    // `onerror` only if it escapes the worker's script, so the two sentences
    // the serializer owns are caught inside the worker and posted back.
    js.eval("var workerRefusal = '';");
    js.eval(R"JS(
        var workerSource = [
            'var seen = [];',
            'try { postMessage(function () {}); } catch (e) { seen.push(e.name + ": " + e.message); }',
            'try { postMessage({}, [{}]); } catch (e) { seen.push(e.name + ": " + e.message); }',
            'postMessage(seen);'
        ].join('\n');
    )JS");
    js.eval("var worker = new Worker('data:text/javascript,' + encodeURIComponent(workerSource));"
            "worker.onmessage = function (e) { workerRefusal = e.data; };"
            "worker.onerror = function (e) { workerRefusal = 'ERROR ' + e.message; };");
    const bool replied = wait_for(js, "workerRefusal !== ''");
    if (!replied) std::cerr << "worker refusal: " << js.eval("workerRefusal").to_string() << "\n";
    assert(replied);
    const std::string seen = js.eval("JSON.stringify(workerRefusal)").to_string();
    if (seen.find("Failed to execute") != std::string::npos || seen.find("Found invalid value") == std::string::npos) {
        std::cerr << "worker refusal: " << seen << "\n";
    }
    assert(seen.find("Failed to execute") == std::string::npos);
    assert(seen.find("DataCloneError: Found invalid value in transferList.") != std::string::npos);
    assert(js.eval("workerRefusal[0].slice(-' could not be cloned.'.length)").to_string() == " could not be cloned.");
    js.eval("worker.terminate();");
    WorkerObject::shutdown_all_workers();
    // The teardown posted its last owner-side task after the reply this
    // suite waited for; draining the loop keeps nothing it held pinned for
    // the suites that measure what is still alive after this one.
    EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(100));
}
