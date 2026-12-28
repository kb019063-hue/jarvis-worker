// Phase 670, finding 670: a failed structuredClone validates its transfer
// list before any getter runs and leaves every source attached; the refusals
// answer in Node v22.22.3's own words.
TEST(a_failed_structured_clone_keeps_its_transfer_sources_attached) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const std::string result = js.eval(R"JS(
        (function () {
            var checks = 0, failures = [];
            function check(name, fn) {
                checks++;
                try {
                    if (fn() !== true) failures.push(name + ': wrong result');
                } catch (e) {
                    failures.push(name + ': unexpected ' + (e && e.name || e));
                }
            }
            function catchIt(fn) {
                try { fn(); return null; }
                catch (e) { return e; }
            }

            check('a non-transferable entry is refused before any getter runs', function () {
                var ran = false;
                var e = catchIt(function () {
                    structuredClone({ get x() { ran = true; return 1; } }, { transfer: [{}] });
                });
                return e && e.name === 'DataCloneError' &&
                    e.message === 'Found invalid value in transferList.' && ran === false;
            });

            check('a detached entry is refused before any getter runs and leaves the others attached', function () {
                var alive = new ArrayBuffer(4);
                var dead = new ArrayBuffer(4);
                structuredClone(dead, { transfer: [dead] });
                var ran = false;
                var e = catchIt(function () {
                    structuredClone({ get x() { ran = true; return 1; } }, { transfer: [alive, dead] });
                });
                return e && e.name === 'DataCloneError' &&
                    e.message === 'Cannot transfer object of unsupported type.' &&
                    ran === false && alive.byteLength === 4 && dead.byteLength === 0;
            });

            check('a duplicate entry is refused and leaves the source attached', function () {
                var ab = new ArrayBuffer(4);
                var e = catchIt(function () { structuredClone({}, { transfer: [ab, ab] }); });
                return e && e.name === 'DataCloneError' &&
                    e.message === 'Transfer list contains duplicate ArrayBuffer' &&
                    ab.byteLength === 4;
            });

            check('a dead duplicate answers the liveness refusal first', function () {
                var dead = new ArrayBuffer(4);
                structuredClone(dead, { transfer: [dead] });
                var e = catchIt(function () { structuredClone({}, { transfer: [dead, dead] }); });
                return e && e.name === 'DataCloneError' &&
                    e.message === 'Cannot transfer object of unsupported type.' &&
                    dead.byteLength === 0;
            });

            check('an invalid list beats an unsupported value in the graph', function () {
                var ran = false;
                var e = catchIt(function () {
                    structuredClone({ get x() { ran = true; return function () {}; } },
                                    { transfer: [{}] });
                });
                return e && e.name === 'DataCloneError' &&
                    e.message === 'Found invalid value in transferList.' && ran === false;
            });

            check('an unsupported value in the graph is refused and leaves the source attached', function () {
                var ab = new ArrayBuffer(4);
                var e = catchIt(function () {
                    structuredClone(function () {}, { transfer: [ab] });
                });
                return e && e.name === 'DataCloneError' &&
                    e.message.endsWith(' could not be cloned.') && ab.byteLength === 4;
            });

            check('a Symbol in the graph names the Symbol', function () {
                var e = catchIt(function () { structuredClone(Symbol()); });
                return e && e.name === 'DataCloneError' &&
                    e.message === 'Symbol() could not be cloned.';
            });

            check('a whole clone detaches its sources and moves the bytes', function () {
                var ab = new ArrayBuffer(4);
                new Uint8Array(ab)[0] = 7;
                var copy = structuredClone(ab, { transfer: [ab] });
                return ab.byteLength === 0 && copy.byteLength === 4 &&
                    new Uint8Array(copy)[0] === 7;
            });

            check('a getter that detaches its own transfer source mid-clone is a no-op', function () {
                var ab = new ArrayBuffer(4);
                var copy = structuredClone(
                    { get x() { structuredClone(ab, { transfer: [ab] }); return 1; } },
                    { transfer: [ab] });
                return copy.x === 1 && ab.byteLength === 0;
            });

            check('MessagePort answers a non-transferable entry with the list refusal', function () {
                var ch = new MessageChannel();
                var e = catchIt(function () { ch.port1.postMessage({}, [{}]); });
                return e && e.name === 'DataCloneError' &&
                    e.message.indexOf('Found invalid value in transferList.') !== -1;
            });

            check('MessagePort answers a detached entry with the liveness refusal and leaves the others attached', function () {
                var ch = new MessageChannel();
                var alive = new ArrayBuffer(4);
                var dead = new ArrayBuffer(4);
                structuredClone(dead, { transfer: [dead] });
                var e = catchIt(function () { ch.port1.postMessage({}, [alive, dead]); });
                return e && e.name === 'DataCloneError' &&
                    e.message.indexOf('Cannot transfer object of unsupported type.') !== -1 &&
                    alive.byteLength === 4;
            });

            return failures.length === 0 ? checks + ' ok' : 'FAILED: ' + failures.join(' | ');
        })()
    )JS").to_string();
    assert(result == "11 ok");
}