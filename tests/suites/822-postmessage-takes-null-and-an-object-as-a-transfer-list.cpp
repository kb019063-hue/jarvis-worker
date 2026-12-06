// Phase 822, finding 822: a MessagePort's and a Worker's transfer argument is
// read as Node v22.22.3 reads it. undefined and null are no list; a primitive
// is refused in Node's words (Phase 813); an object or a function is iterated
// when its `Symbol.iterator` is a function, and when it is not, its `transfer`
// property is the list, which must be an object with a function there. Before
// this phase null and every object that is not iterable were refused as "…
// is not iterable".
//
// Node measures all of these on a MessagePort (and on a Worker, which forwards
// to one); the window's own postMessage shares only the plain sequence read,
// which this phase leaves as it was.
TEST(a_postmessage_takes_null_and_an_object_as_a_transfer_list) {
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
            var NODE_SENTENCE = 'TypeError: Optional transferList argument must be an iterable';
            var OPTIONS_SENTENCE = 'TypeError: Optional options.transfer argument must be an iterable';
            var INVALID_ENTRY = 'DataCloneError: Found invalid value in transferList.';
            function check(name, fn) {
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + (e && e.name || e)); }
            }
            function messageOf(fn) {
                try { fn(); return 'no throw'; }
                catch (e) { return e.name + ': ' + e.message; }
            }
            function port() { return new MessageChannel().port1; }
            function accepts(list) {
                return messageOf(function () { port().postMessage({}, list); }) === 'no throw';
            }
            function refuses(list, sentence) {
                return messageOf(function () { port().postMessage({}, list); }) === sentence;
            }
            function transfers(list) {
                var ab = new ArrayBuffer(8);
                var out = messageOf(function () { port().postMessage({}, list(ab)); });
                return out === 'no throw' && ab.byteLength === 0;
            }
            function doesNotTransfer(list) {
                var ab = new ArrayBuffer(8);
                var out = messageOf(function () { port().postMessage({}, list(ab)); });
                return out === 'no throw' && ab.byteLength === 8;
            }
            function withIterator(value) {
                var o = {};
                o[Symbol.iterator] = value;
                return o;
            }

            // 1. null is no list, and so is an object that is not iterable:
            //    nothing is read of its contents.
            check('null is no list', function () { return accepts(null); });
            check('{} is no list', function () { return accepts({}); });
            check('{ length: 1, 0: 1 } is no list', function () { return accepts({ length: 1, 0: 1 }); });
            check('{ [Symbol.iterator]: 5 } is no list', function () { return accepts(withIterator(5)); });
            check('{ [Symbol.iterator]: null } is no list', function () { return accepts(withIterator(null)); });
            check('a function is no list', function () { return accepts(function () {}); });
            check('an array-like holding a buffer transfers nothing', function () {
                return doesNotTransfer(function (ab) { return { length: 1, 0: ab }; });
            });

            // 2. What was already right stays right: an iterable is the list,
            //    a primitive is refused in Node's words, no list is no error.
            check('an array still transfers its buffer', function () { return transfers(function (ab) { return [ab]; }); });
            check('a Set still transfers its buffer', function () { return transfers(function (ab) { return new Set([ab]); }); });
            check('an iterable with an invalid entry is still refused', function () {
                return refuses(new Set([1]), INVALID_ENTRY);
            });
            check('a number is still refused in Node\'s words', function () { return refuses(5, NODE_SENTENCE); });
            check('a string is still refused in Node\'s words', function () { return refuses('ab', NODE_SENTENCE); });
            check('no list is no error', function () { return accepts(undefined); });

            // 3. An object that is not iterable and has a `transfer`: that is
            //    the list, and it must itself be iterable.
            check('{ transfer: [ab] } transfers it', function () { return transfers(function (ab) { return { transfer: [ab] }; }); });
            check('{ transfer: new Set([ab]) } transfers it', function () {
                return transfers(function (ab) { return { transfer: new Set([ab]) }; });
            });
            check('{ transfer: undefined } is no list', function () {
                return doesNotTransfer(function () { return { transfer: undefined }; });
            });
            check('{ transfer: null } is refused', function () { return refuses({ transfer: null }, OPTIONS_SENTENCE); });
            check('{ transfer: 5 } is refused', function () { return refuses({ transfer: 5 }, OPTIONS_SENTENCE); });
            check('{ transfer: {} } is refused', function () { return refuses({ transfer: {} }, OPTIONS_SENTENCE); });
            check('{ transfer: "ab" } is refused', function () { return refuses({ transfer: 'ab' }, OPTIONS_SENTENCE); });
            check('{ transfer: [1] } is refused for its entry', function () {
                return refuses({ transfer: [1] }, INVALID_ENTRY);
            });
            check('an ArrayBuffer is refused, its transfer being a function', function () {
                return refuses(new ArrayBuffer(8), OPTIONS_SENTENCE);
            });

            // 4. What is read, and in which order: `Symbol.iterator` first, and
            //    what its getter throws is thrown; `transfer` is not read when
            //    the object is iterable.
            check('a throwing Symbol.iterator getter is thrown', function () {
                var o = {};
                Object.defineProperty(o, Symbol.iterator, {
                    get: function () { throw new Error('boom-get'); }, configurable: true
                });
                return refuses(o, 'Error: boom-get');
            });
            check('transfer is not read when the object is iterable', function () {
                var ab = new ArrayBuffer(8);
                var o = {};
                Object.defineProperty(o, 'transfer', {
                    get: function () { throw new Error('boom-transfer'); }, configurable: true
                });
                o[Symbol.iterator] = function* () { yield ab; };
                var out = messageOf(function () { port().postMessage({}, o); });
                return out === 'no throw' && ab.byteLength === 0;
            });
            check('an iterable with a transfer property is its own list', function () {
                var ab = new ArrayBuffer(8), other = new ArrayBuffer(8);
                var o = { transfer: [other] };
                o[Symbol.iterator] = function* () { yield ab; };
                port().postMessage({}, o);
                return ab.byteLength === 0 && other.byteLength === 8;
            });

            // 5. A Worker reads the argument the same way.
            var w = new Worker('data:text/javascript,0');
            check('Worker takes null', function () {
                return messageOf(function () { w.postMessage({}, null); }) === 'no throw';
            });
            check('Worker takes {}', function () {
                return messageOf(function () { w.postMessage({}, {}); }) === 'no throw';
            });
            check('Worker takes { transfer: [ab] }', function () {
                var ab = new ArrayBuffer(8);
                var out = messageOf(function () { w.postMessage({}, { transfer: [ab] }); });
                return out === 'no throw' && ab.byteLength === 0;
            });
            check('Worker refuses { transfer: 5 }', function () {
                return messageOf(function () { w.postMessage({}, { transfer: 5 }); }) === OPTIONS_SENTENCE;
            });
            check('Worker still refuses a number', function () {
                return messageOf(function () { w.postMessage({}, 5); }) === NODE_SENTENCE;
            });
            w.terminate();

            return failures.join('\n');
        })();
    )JS").to_string();

    if (!failures.empty()) std::cerr << failures << "\n";
    assert(failures.empty());

    // 6. A worker's own postMessage reads the argument the same way: the
    //    reply carries what it saw.
    js.eval("var workerSeen = '';");
    js.eval(R"JS(
        var workerSource = [
            'var seen = [];',
            'function messageOf(fn) { try { fn(); return "no throw"; } catch (e) { return e.name + ": " + e.message; } }',
            'seen.push(messageOf(function () { postMessage({}, null); }));',
            'seen.push(messageOf(function () { postMessage({}, {}); }));',
            'var ab = new ArrayBuffer(8);',
            'seen.push(messageOf(function () { postMessage({}, { transfer: [ab] }); }) + " transferred=" + (ab.byteLength === 0));',
            'seen.push(messageOf(function () { postMessage({}, { transfer: 5 }); }));',
            'seen.push(messageOf(function () { postMessage({}, 5); }));',
            'postMessage(seen);'
        ].join('\n');
    )JS");
    js.eval("var inner = new Worker('data:text/javascript,' + encodeURIComponent(workerSource));"
            "inner.onmessage = function (e) { workerSeen = e.data; };");
    // The wait is for the reply itself, the array. The three calls above
    // that do not throw each send a message of their own (`{}`) before it,
    // and the handler keeps the last one it was given. Until 6 December 2026
    // the wait was for `workerSeen !== ''`, which the first of those three
    // answers: when the page's loop turned between it and the reply,
    // `workerSeen[0]` was read off a `{}`. On 5 December that failed `main`'s
    // own run at f107184 in the sanitizer build (run 47552239347, the first
    // assertion below), on a tree that had passed the same job forty minutes
    // before.
    const bool replied = wait_for(js, "Array.isArray(workerSeen)");
    if (!replied) std::cerr << "worker seen: " << js.eval("JSON.stringify(workerSeen)").to_string() << "\n";
    assert(replied);
    assert(js.eval("workerSeen.length").to_number() == 5);
    assert(js.eval("workerSeen[0]").to_string() == "no throw");
    assert(js.eval("workerSeen[1]").to_string() == "no throw");
    assert(js.eval("workerSeen[2]").to_string() == "no throw transferred=true");
    assert(js.eval("workerSeen[3]").to_string() ==
           "TypeError: Optional options.transfer argument must be an iterable");
    assert(js.eval("workerSeen[4]").to_string() ==
           "TypeError: Optional transferList argument must be an iterable");
    js.eval("inner.terminate();");
    WorkerObject::shutdown_all_workers();
    EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(100));
}
