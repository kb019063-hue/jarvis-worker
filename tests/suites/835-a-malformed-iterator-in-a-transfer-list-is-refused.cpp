// Phase 835, finding 835: a transfer list whose iterator is malformed is read
// as Node v22.22.3 reads it. Node walks the iterator with a native loop that
// stops — and then reads the value's `transfer`, as it does for one that is
// not iterable — where ECMA-262 7.4.3's IteratorStep would throw a TypeError:
// the `Symbol.iterator` method's result is not an object, `next` is not
// callable, or a step is not an object. Inside a `transfer`, where there is
// nothing to fall back to, Node answers `Optional options.transfer argument
// must be an iterable`. Before this phase the engine's one loop over an
// iterator threw its own TypeError in each of those.
//
// The language's loops (`for…of`, spread, `Array.from`) keep 7.4.3's
// TypeErrors: this is the transfer list's read alone. The window's own
// postMessage shares neither, and is left as it was (Phase 822).
//
// Every answer below was measured on Node v22.22.3, on a MessagePort (a
// Worker forwards to one).
TEST(a_malformed_iterator_in_a_transfer_list_is_refused) {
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
            var OPTIONS_SENTENCE = 'TypeError: Optional options.transfer argument must be an iterable';
            var INVALID_ENTRY = 'DataCloneError: Found invalid value in transferList.';
            var DUPLICATE = 'DataCloneError: Transfer list contains duplicate ArrayBuffer';
            var NO_LIST = 'no throw transferred=false';
            var TRANSFERRED = 'no throw transferred=true';

            function check(name, fn) {
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + (e && e.name || e)); }
            }
            function messageOf(fn) {
                try { fn(); return 'no throw'; }
                catch (e) { return e.name + ': ' + e.message; }
            }
            function port() { return new MessageChannel().port1; }
            function outcomeOn(p, list) {
                var ab = new ArrayBuffer(8);
                var out = messageOf(function () { p.postMessage({}, list(ab)); });
                return out + ' transferred=' + (ab.byteLength === 0);
            }
            function outcome(list) { return outcomeOn(port(), list); }
            function noList(list) { return outcome(list) === NO_LIST; }
            function transfers(list) { return outcome(list) === TRANSFERRED; }
            function refuses(list, sentence) { return outcome(list) === sentence + ' transferred=false'; }

            var DONE = { done: true };
            function step(value) { return { done: false, value: value }; }
            function steps(results) {
                var i = 0;
                return function () {
                    var r = results[i++];
                    if (r && r.__throw) throw r.error;
                    return r;
                };
            }
            function boom(message) { return { __throw: true, error: new Error(message) }; }
            function withIterator(fn) { var o = {}; o[Symbol.iterator] = fn; return o; }
            function iterator(next) {
                var it = {};
                it.next = next;
                it.return = function () { return { done: true }; };
                return it;
            }
            function iterableOf(next) { return withIterator(function () { return iterator(next); }); }
            function throwsOn(key, message) {
                var o = {};
                Object.defineProperty(o, key, { get: function () { throw new Error(message); }, configurable: true });
                return o;
            }
            function withTransfer(makeArg, makeTransfer) {
                return function (ab) {
                    var o = makeArg(ab);
                    o.transfer = makeTransfer(ab);
                    return o;
                };
            }

            // 1. The method's result is not an object: no list, and nothing
            //    is read of the value beyond it.
            [['5', 5], ['undefined', undefined], ['null', null], ['a string', 'r'], ['true', true]].forEach(function (pair) {
                check('a method that answers ' + pair[0] + ' is no list', function () {
                    return noList(function () { return withIterator(function () { return pair[1]; }); });
                });
            });
            check('a method that answers a function without next is no list', function () {
                return noList(function () { return withIterator(function () { return function () {}; }); });
            });
            check('a method that answers an array without next is no list', function () {
                return noList(function () { return withIterator(function () { return []; }); });
            });
            check('a method that answers a function whose next is 5 is no list', function () {
                return noList(function () { return withIterator(function () { var f = function () {}; f.next = 5; return f; }); });
            });
            check('a method that answers a function whose next reads a list transfers', function () {
                return transfers(function (ab) {
                    return withIterator(function () { var f = function () {}; f.next = steps([step(ab), DONE]); return f; });
                });
            });
            check('an array is still its own list', function () { return transfers(function (ab) { return [ab]; }); });
            check('a Set is still its own list', function () { return transfers(function (ab) { return new Set([ab]); }); });
            check('a well-formed iterator is still its own list', function () {
                return transfers(function (ab) { return iterableOf(steps([step(ab), DONE])); });
            });

            // 2. `next` is not callable: no list.
            check('an iterator without next is no list', function () {
                return noList(function () { return withIterator(function () { return { return: function () { return { done: true }; } }; }); });
            });
            [['5', 5], ['null', null], ['undefined', undefined], ['a string', 'n'], ['an object', {}], ['true', true]].forEach(function (pair) {
                check('an iterator whose next is ' + pair[0] + ' is no list', function () {
                    return noList(function () { return iterableOf(pair[1]); });
                });
            });
            check('next on the iterator\'s prototype is read', function () {
                return transfers(function (ab) {
                    var proto = { next: steps([step(ab), DONE]) };
                    return withIterator(function () { return Object.create(proto); });
                });
            });

            // 3. A step that is not an object: no list, and an entry read
            //    before it stays where it is.
            [['5', 5], ['undefined', undefined], ['null', null], ['a string', 'r'], ['true', true], ['a symbol', Symbol('s')]].forEach(function (pair) {
                check('a step that is ' + pair[0] + ' is no list', function () {
                    return noList(function () { return iterableOf(steps([pair[1], DONE])); });
                });
                check('a step that is ' + pair[0] + ' after an entry is no list, and the entry stays', function () {
                    return noList(function (ab) { return iterableOf(steps([step(ab), pair[1], DONE])); });
                });
            });

            // 4. What was read of a malformed iterator is dropped, and never
            //    validated; a list that ends is validated as before.
            check('an invalid entry before a malformed step is dropped, not refused', function () {
                return noList(function () { return iterableOf(steps([step(5), 5, DONE])); });
            });
            check('a duplicate before a malformed step is dropped, not refused', function () {
                return noList(function (ab) { return iterableOf(steps([step(ab), step(ab), 5, DONE])); });
            });
            check('an invalid entry in a list that ends is still refused', function () {
                return refuses(function () { return iterableOf(steps([step(5), DONE])); }, INVALID_ENTRY);
            });
            check('a duplicate in a list that ends is still refused', function () {
                return refuses(function (ab) { return iterableOf(steps([step(ab), step(ab), DONE])); }, DUPLICATE);
            });

            // 5. What is an object is still a step.
            check('a step that is a function is an object: its undefined value is an invalid entry', function () {
                return refuses(function () { return iterableOf(steps([function () {}, DONE])); }, INVALID_ENTRY);
            });
            check('a step that is an array is an object: its undefined value is an invalid entry', function () {
                return refuses(function () { return iterableOf(steps([[], DONE])); }, INVALID_ENTRY);
            });
            check('a step without a value is an invalid entry', function () {
                return refuses(function () { return iterableOf(steps([{ done: false }, DONE])); }, INVALID_ENTRY);
            });
            check('done and value on the step\'s prototype are read', function () {
                return transfers(function (ab) {
                    var proto = { done: false, value: ab }, n = 0;
                    return iterableOf(function () { n++; return n === 1 ? Object.create(proto) : DONE; });
                });
            });

            // 6. `done` is read for its truth, as before.
            check('done: 1 is done', function () { return noList(function (ab) { return iterableOf(steps([{ done: 1, value: ab }, DONE])); }); });
            check('done: "yes" is done', function () { return noList(function (ab) { return iterableOf(steps([{ done: 'yes', value: ab }, DONE])); }); });
            check('done: {} is done', function () { return noList(function (ab) { return iterableOf(steps([{ done: {}, value: ab }, DONE])); }); });
            check('done: 0 is not done', function () { return transfers(function (ab) { return iterableOf(steps([{ done: 0, value: ab }, DONE])); }); });
            check('done: null is not done', function () { return transfers(function (ab) { return iterableOf(steps([{ done: null, value: ab }, DONE])); }); });

            // 7. What throws is thrown, whatever it is: a TypeError from the
            //    method is not a malformed iterator.
            check('next() that throws is thrown', function () {
                return refuses(function () { return iterableOf(steps([boom('boom')])); }, 'Error: boom');
            });
            check('next() that throws after an entry is thrown, and the entry stays', function () {
                return refuses(function (ab) { return iterableOf(steps([step(ab), boom('boom')])); }, 'Error: boom');
            });
            check('next() that throws a TypeError is thrown', function () {
                return refuses(function () { return iterableOf(steps([{ __throw: true, error: new TypeError('next-type') }])); }, 'TypeError: next-type');
            });
            check('a next getter that throws is thrown', function () {
                return refuses(function () { return withIterator(function () { return throwsOn('next', 'next-get'); }); }, 'Error: next-get');
            });
            check('a done getter that throws is thrown', function () {
                return refuses(function () { return iterableOf(steps([throwsOn('done', 'done-get'), DONE])); }, 'Error: done-get');
            });
            check('a value getter that throws is thrown', function () {
                return refuses(function () { return iterableOf(steps([throwsOn('value', 'value-get'), DONE])); }, 'Error: value-get');
            });
            check('a Symbol.iterator getter that throws is thrown', function () {
                return refuses(function () { return throwsOn(Symbol.iterator, 'si-get'); }, 'Error: si-get');
            });
            check('a Symbol.iterator method that throws is thrown', function () {
                return refuses(function () { return withIterator(function () { throw new Error('si-call'); }); }, 'Error: si-call');
            });
            check('a Symbol.iterator method that throws a TypeError is thrown', function () {
                return refuses(function () { return withIterator(function () { throw new TypeError('si-type'); }); }, 'TypeError: si-type');
            });
            check('a transfer getter that throws is thrown', function () {
                return refuses(function () { return throwsOn('transfer', 'tr-get'); }, 'Error: tr-get');
            });

            // 8. A malformed iterator in the argument itself: Node then reads
            //    its `transfer`, as it does for a value that is not iterable.
            var kinds = [
                ['the method answers 5', function () { return withIterator(function () { return 5; }); }],
                ['the method answers a function without next', function () { return withIterator(function () { return function () {}; }); }],
                ['next is 5', function () { return iterableOf(5); }],
                ['a step is 5', function () { return iterableOf(steps([5, DONE])); }],
                ['a step after an entry is 5', function (ab) { return iterableOf(steps([step(ab), 5, DONE])); }]
            ];
            kinds.forEach(function (kind) {
                check('when ' + kind[0] + ', transfer: [ab] is the list', function () {
                    return transfers(withTransfer(kind[1], function (ab) { return [ab]; }));
                });
                check('when ' + kind[0] + ', transfer: 5 is refused', function () {
                    return refuses(withTransfer(kind[1], function () { return 5; }), OPTIONS_SENTENCE);
                });
                check('when ' + kind[0] + ', a malformed transfer is refused', function () {
                    return refuses(withTransfer(kind[1], function () { return iterableOf(steps([5, DONE])); }), OPTIONS_SENTENCE);
                });
            });
            check('when the method answers 5, transfer: null is refused', function () {
                return refuses(withTransfer(kinds[0][1], function () { return null; }), OPTIONS_SENTENCE);
            });
            check('when the method answers 5, transfer: {} is refused', function () {
                return refuses(withTransfer(kinds[0][1], function () { return {}; }), OPTIONS_SENTENCE);
            });
            check('when the method answers 5, transfer: undefined is no list', function () {
                return noList(withTransfer(kinds[0][1], function () { return undefined; }));
            });
            check('when the method answers 5, a transfer with no iterator is refused', function () {
                return refuses(withTransfer(kinds[0][1], function () { return { length: 1, 0: new ArrayBuffer(8) }; }), OPTIONS_SENTENCE);
            });
            check('when the method answers 5, a well-formed transfer is the list', function () {
                return transfers(withTransfer(kinds[0][1], function (ab) { return iterableOf(steps([step(ab), DONE])); }));
            });
            check('when the method answers 5, transfer: new Set([ab]) is the list', function () {
                return transfers(withTransfer(kinds[0][1], function (ab) { return new Set([ab]); }));
            });
            check('a function argument with a malformed iterator is read for its transfer', function () {
                return transfers(function (ab) {
                    var f = function () {};
                    f[Symbol.iterator] = function () { return 5; };
                    f.transfer = [ab];
                    return f;
                });
            });
            check('the entries of a malformed iterator are dropped when transfer is the list', function () {
                return transfers(function (ab) {
                    var o = iterableOf(steps([step(5), step(ab), step(ab), 5, DONE]));
                    o.transfer = [ab];
                    return o;
                });
            });

            // 9. Inside a `transfer` there is nothing to fall back to: the
            //    other sentence, and the inner value's own transfer is not read.
            check('a method that answers 5 inside transfer is the options sentence', function () {
                return refuses(function () { return { transfer: withIterator(function () { return 5; }) }; }, OPTIONS_SENTENCE);
            });
            check('a function without next inside transfer is the options sentence', function () {
                return refuses(function () { return { transfer: withIterator(function () { return function () {}; }) }; }, OPTIONS_SENTENCE);
            });
            check('next 5 inside transfer is the options sentence', function () {
                return refuses(function () { return { transfer: iterableOf(5) }; }, OPTIONS_SENTENCE);
            });
            check('a step 5 inside transfer is the options sentence', function () {
                return refuses(function () { return { transfer: iterableOf(steps([5, DONE])) }; }, OPTIONS_SENTENCE);
            });
            check('a step 5 after an entry inside transfer is the options sentence, and the entry stays', function () {
                return refuses(function (ab) { return { transfer: iterableOf(steps([step(ab), 5, DONE])) }; }, OPTIONS_SENTENCE);
            });
            check('a function as transfer is an object: its iterator is the list', function () {
                return transfers(function (ab) {
                    var f = function () {};
                    f[Symbol.iterator] = function () { return iterator(steps([step(ab), DONE])); };
                    return { transfer: f };
                });
            });
            check('a function without an iterator as transfer is the options sentence', function () {
                return refuses(function () { return { transfer: function () {} }; }, OPTIONS_SENTENCE);
            });
            check('the inner value\'s own transfer is not read', function () {
                var read = false, ab = new ArrayBuffer(8);
                var inner = withIterator(function () { return 5; });
                Object.defineProperty(inner, 'transfer', { get: function () { read = true; return [ab]; }, configurable: true });
                var out = messageOf(function () { port().postMessage({}, { transfer: inner }); });
                return out === OPTIONS_SENTENCE && read === false && ab.byteLength === 8;
            });
            check('an argument whose own iterator is malformed is read for its transfer', function () {
                return transfers(function (ab) {
                    var o = withIterator(function () { return 5; });
                    o.transfer = [ab];
                    return o;
                });
            });
            check('a well-formed iterator is not asked for its transfer', function () {
                var read = false, ab = new ArrayBuffer(8);
                var o = iterableOf(steps([step(ab), DONE]));
                Object.defineProperty(o, 'transfer', { get: function () { read = true; return []; }, configurable: true });
                var out = messageOf(function () { port().postMessage({}, o); });
                return out === 'no throw' && read === false && ab.byteLength === 0;
            });

            // 10. What is read, how often, and with what as `this`.
            function logged(makeArg) {
                var log = [];
                var ab = new ArrayBuffer(8);
                var out = messageOf(function () { port().postMessage({}, makeArg(ab, log)); });
                return out + ' transferred=' + (ab.byteLength === 0) + ' ' + log.join(' ');
            }
            function loggingIterator(log, next) {
                var it = {};
                Object.defineProperty(it, 'next', { get: function () { log.push('next'); return next; }, configurable: true });
                Object.defineProperty(it, 'return', { get: function () { log.push('return'); return function () { log.push('return-call'); return { done: true }; }; }, configurable: true });
                return it;
            }
            function loggingStep(log, s) {
                var o = {};
                Object.defineProperty(o, 'done', { get: function () { log.push('done'); return s.done; }, configurable: true });
                Object.defineProperty(o, 'value', { get: function () { log.push('value'); return s.value; }, configurable: true });
                return o;
            }
            function loggingIterable(log, makeIterator) {
                var o = {};
                Object.defineProperty(o, Symbol.iterator, { get: function () { log.push('si'); return function () { log.push('si-call'); return makeIterator(); }; }, configurable: true });
                return o;
            }
            check('Symbol.iterator once, next once, done before value, return never', function () {
                return logged(function (ab, log) {
                    var n = 0, ab2 = new ArrayBuffer(8);
                    return loggingIterable(log, function () {
                        return loggingIterator(log, function () {
                            log.push('next-call');
                            n++;
                            return loggingStep(log, n === 1 ? step(ab) : n === 2 ? step(ab2) : DONE);
                        });
                    });
                }) === 'no throw transferred=true si si-call next next-call done value next-call done value next-call done';
            });
            check('value is not read when done is truthy', function () {
                return logged(function (ab, log) {
                    return loggingIterable(log, function () {
                        return loggingIterator(log, function () { log.push('next-call'); return loggingStep(log, { done: true, value: ab }); });
                    });
                }) === 'no throw transferred=false si si-call next next-call done';
            });
            check('a malformed step ends the walk: no further next, no return', function () {
                return logged(function (ab, log) {
                    var n = 0;
                    return loggingIterable(log, function () {
                        return loggingIterator(log, function () { log.push('next-call'); n++; return n === 1 ? loggingStep(log, step(ab)) : 5; });
                    });
                }) === 'no throw transferred=false si si-call next next-call done value next-call';
            });
            check('a malformed step is followed by transfer, and nothing of the iterator is read again', function () {
                var log = [];
                var ab = new ArrayBuffer(8);
                var o = loggingIterable(log, function () {
                    return loggingIterator(log, function () { log.push('next-call'); return 5; });
                });
                Object.defineProperty(o, 'transfer', { get: function () { log.push('tr'); return [ab]; }, configurable: true });
                var out = messageOf(function () { port().postMessage({}, o); });
                return out === 'no throw' && ab.byteLength === 0 && log.join(' ') === 'si si-call next next-call tr';
            });
            check('Symbol.iterator is read once: a getter that would answer 5 the second time is not asked again', function () {
                var reads = 0, ab = new ArrayBuffer(8);
                var o = {};
                Object.defineProperty(o, Symbol.iterator, { get: function () {
                    reads++;
                    return reads === 1 ? function () { return iterator(steps([step(ab), DONE])); } : 5;
                }, configurable: true });
                var out = messageOf(function () { port().postMessage({}, o); });
                return out === 'no throw' && reads === 1 && ab.byteLength === 0;
            });
            check('Symbol.iterator is called with the argument as this', function () {
                var ab = new ArrayBuffer(8), o = {}, ok = false;
                o[Symbol.iterator] = function () { ok = (this === o); return iterator(steps([step(ab), DONE])); };
                port().postMessage({}, o);
                return ok && ab.byteLength === 0;
            });
            check('next is called with the iterator as this', function () {
                var ab = new ArrayBuffer(8), it = {}, ok = true, n = 0;
                it.next = function () { ok = ok && this === it; n++; return n === 1 ? step(ab) : DONE; };
                it.return = function () { return { done: true }; };
                port().postMessage({}, withIterator(function () { return it; }));
                return ok && n === 2 && ab.byteLength === 0;
            });

            // 11. A Worker answers as a port does.
            var w = new Worker('data:text/javascript,0');
            function onWorker(list) { return outcomeOn(w, list); }
            check('a Worker takes a method that answers 5 as no list', function () {
                return onWorker(kinds[0][1]) === NO_LIST;
            });
            check('a Worker takes next 5 as no list', function () {
                return onWorker(kinds[2][1]) === NO_LIST;
            });
            check('a Worker takes a step 5 as no list', function () {
                return onWorker(kinds[3][1]) === NO_LIST;
            });
            check('a Worker takes a step 5 after an entry as no list, and the entry stays', function () {
                return onWorker(kinds[4][1]) === NO_LIST;
            });
            check('a Worker reads transfer when its iterator is malformed', function () {
                return onWorker(withTransfer(kinds[0][1], function (ab) { return [ab]; })) === TRANSFERRED;
            });
            check('a Worker refuses a malformed iterator inside transfer', function () {
                return onWorker(function () { return { transfer: iterableOf(steps([5, DONE])) }; }) === OPTIONS_SENTENCE + ' transferred=false';
            });
            w.terminate();

            return failures.join('\n');
        })();
    )JS").to_string();

    if (!failures.empty()) std::cerr << failures << "\n";
    assert(failures.empty());

    // 12. The message is still posted when there is no list; what was read of
    //     the malformed iterator is not transferred; a throw posts nothing.
    js.eval("var delivered = 0, kept = new ArrayBuffer(8);"
            "var ch = new MessageChannel();"
            "ch.port2.onmessage = function (e) { if (e.data && e.data.x === 1) delivered++; };"
            "var arg1 = {}; arg1[Symbol.iterator] = function () { return 5; };"
            "ch.port1.postMessage({ x: 1 }, arg1);");
    const bool first = wait_for(js, "delivered === 1");
    if (!first) std::cerr << "delivered: " << js.eval("delivered").to_number() << "\n";
    assert(first);

    js.eval("var calls = 0;"
            "var arg2 = {}; arg2[Symbol.iterator] = function () {"
            "    return { next: function () { calls++; return calls === 1 ? { done: false, value: kept } : 5; } };"
            "};"
            "ch.port1.postMessage({ x: 1 }, arg2);");
    const bool second = wait_for(js, "delivered === 2");
    if (!second) std::cerr << "delivered: " << js.eval("delivered").to_number() << "\n";
    assert(second);
    assert(js.eval("kept.byteLength").to_number() == 8);

    js.eval("var arg3 = {}; arg3[Symbol.iterator] = function () {"
            "    return { next: function () { throw new Error('boom'); } };"
            "};"
            "try { ch.port1.postMessage({ x: 1 }, arg3); } catch (e) {}");
    EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
    assert(js.eval("delivered").to_number() == 2);

    js.eval("var moved = new ArrayBuffer(8);"
            "var arg4 = {}; arg4[Symbol.iterator] = function () { return 5; }; arg4.transfer = [moved];"
            "ch.port1.postMessage({ x: 1 }, arg4);");
    const bool third = wait_for(js, "delivered === 3");
    if (!third) std::cerr << "delivered: " << js.eval("delivered").to_number() << "\n";
    assert(third);
    assert(js.eval("moved.byteLength").to_number() == 0);

    // 13. A worker's own postMessage reads the argument the same way: the
    //     reply carries what it saw. The calls that do not throw each send a
    //     message of their own before the reply, so the wait is for the
    //     reply itself, the array.
    js.eval("var workerSeen = '';");
    js.eval(R"JS(
        var workerSource = [
            'var seen = [];',
            'function messageOf(fn) { try { fn(); return "no throw"; } catch (e) { return e.name + ": " + e.message; } }',
            'function step(v) { return { done: false, value: v }; }',
            'function iterableOf(next) { var o = {}; o[Symbol.iterator] = function () { return { next: next }; }; return o; }',
            'function outcome(make) {',
            '    var ab = new ArrayBuffer(8);',
            '    var out = messageOf(function () { postMessage({}, make(ab)); });',
            '    return out + " transferred=" + (ab.byteLength === 0);',
            '}',
            'seen.push(outcome(function (ab) { var o = {}; o[Symbol.iterator] = function () { return 5; }; return o; }));',
            'seen.push(outcome(function (ab) { return iterableOf(5); }));',
            'seen.push(outcome(function (ab) { return iterableOf(function () { return 5; }); }));',
            'seen.push(outcome(function (ab) { var n = 0; return iterableOf(function () { n++; return n === 1 ? step(ab) : 5; }); }));',
            'seen.push(outcome(function (ab) { var o = {}; o[Symbol.iterator] = function () { return 5; }; o.transfer = [ab]; return o; }));',
            'seen.push(outcome(function (ab) { return { transfer: iterableOf(function () { return 5; }) }; }));',
            'seen.push(outcome(function (ab) { return [ab]; }));',
            'postMessage(seen);'
        ].join('\n');
    )JS");
    js.eval("var inner = new Worker('data:text/javascript,' + encodeURIComponent(workerSource));"
            "inner.onmessage = function (e) { workerSeen = e.data; };");
    const bool replied = wait_for(js, "Array.isArray(workerSeen)");
    if (!replied) std::cerr << "worker seen: " << js.eval("JSON.stringify(workerSeen)").to_string() << "\n";
    assert(replied);
    assert(js.eval("workerSeen.length").to_number() == 7);
    assert(js.eval("workerSeen[0]").to_string() == "no throw transferred=false");
    assert(js.eval("workerSeen[1]").to_string() == "no throw transferred=false");
    assert(js.eval("workerSeen[2]").to_string() == "no throw transferred=false");
    assert(js.eval("workerSeen[3]").to_string() == "no throw transferred=false");
    assert(js.eval("workerSeen[4]").to_string() == "no throw transferred=true");
    assert(js.eval("workerSeen[5]").to_string() ==
           "TypeError: Optional options.transfer argument must be an iterable transferred=false");
    assert(js.eval("workerSeen[6]").to_string() == "no throw transferred=true");
    js.eval("inner.terminate();");
    WorkerObject::shutdown_all_workers();
    EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(100));
}
