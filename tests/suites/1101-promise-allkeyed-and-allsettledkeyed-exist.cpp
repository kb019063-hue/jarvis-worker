// Phase 1101, finding 1101: `Promise.allKeyed` and `Promise.allSettledKeyed`
// exist and answer as the await-dictionary proposal (Stage 3) says. No engine
// has either yet — Node v22.22.3 answers `undefined` for both — so the oracle
// is the proposal's spec text, transcribed as the JavaScript models at the end
// of this file and compared with the engine, effect for effect.
TEST(promise_allkeyed_and_allsettledkeyed_exist) {
    TestPage page;
    JsInterpreter& js = page.js;
    auto text = [&js](const char* source) { return js.eval(source).to_string(); };

    // ---- The two methods are there, and shaped like the others -------------
    assert(text("typeof Promise.allKeyed + ' ' + typeof Promise.allSettledKeyed") == "function function");
    assert(text("Promise.allKeyed.length + ' ' + Promise.allKeyed.name + ' ' + "
                "Promise.allSettledKeyed.length + ' ' + Promise.allSettledKeyed.name") == "1 allKeyed 1 allSettledKeyed");
    assert(text(R"JS(
        ['allKeyed', 'allSettledKeyed'].map(function (name) {
            var d = Object.getOwnPropertyDescriptor(Promise, name);
            var constructible;
            try { new Promise[name]({}); constructible = 'yes'; }
            catch (e) { constructible = e instanceof TypeError ? 'TypeError' : 'other'; }
            return d.writable + ',' + d.enumerable + ',' + d.configurable + ',' + constructible;
        }).join('|');
    )JS") == "true,false,true,TypeError|true,false,true,TypeError");

    // ---- The answer: a null-prototype object, one property per key --------
    js.eval(R"JS(
        var out = [];
        Promise.allKeyed({ a: 1, b: Promise.resolve(2), c: 3 }).then(function (value) {
            out.push('keys ' + Reflect.ownKeys(value).join(','));
            out.push('values ' + value.a + ',' + value.b + ',' + value.c);
            out.push('proto ' + Object.getPrototypeOf(value));
            out.push('descriptors ' + JSON.stringify(Object.getOwnPropertyDescriptor(value, 'b')));
        });
    )JS");
    EventLoop::default_loop().run_microtasks();
    assert(text("out.join('|')") ==
           "keys a,b,c|values 1,2,3|proto null|"
           "descriptors {\"value\":2,\"writable\":true,\"enumerable\":true,\"configurable\":true}");

    // Every enumerable own key counts, in [[OwnPropertyKeys]] order: the
    // indices ascending, then the strings as they were made, then the
    // symbols. An inherited key and a non-enumerable key are not keys of the
    // answer.
    js.eval(R"JS(
        var s1 = Symbol('s1'), s2 = Symbol('s2');
        var source = Object.create({ inherited: 9 });
        source.b = 1; source[2] = 2; source.a = 3; source[1] = 4; source[s1] = 5; source[s2] = 6;
        Object.defineProperty(source, 'hidden', { value: 7, enumerable: false });
        var ordered = null;
        Promise.allKeyed(source).then(function (value) {
            ordered = Reflect.ownKeys(value).map(String).join(',') + '|' +
                ('inherited' in value) + ',' + ('hidden' in value) + '|' +
                value[1] + ',' + value[2] + ',' + value.b + ',' + value.a + ',' +
                value[s1] + ',' + value[s2];
        });
    )JS");
    EventLoop::default_loop().run_microtasks();
    assert(text("ordered") == "1,2,b,a,Symbol(s1),Symbol(s2)|false,false|4,2,1,3,5,6");

    // A key called `__proto__` is an ordinary property of the answer, as it
    // is of every object with no Object.prototype to carry the accessor; a
    // key called `then` is one too, and a callable one makes the answer a
    // thenable the promise the method returned adopts.
    js.eval(R"JS(
        var odd = [];
        Promise.allKeyed({ ['__proto__']: 1, x: 2 }).then(function (value) {
            odd.push('proto ' + Object.getPrototypeOf(value) + ' ' +
                Object.getOwnPropertyDescriptor(value, '__proto__').value + ' ' + value.x);
        });
        Promise.allKeyed({ then: 1 }).then(function (value) {
            odd.push('then key ' + value.then + ' ' + Object.prototype.hasOwnProperty.call(value, 'then'));
        });
        Promise.allKeyed({ then: function (resolve) { resolve(42); } }).then(function (value) {
            odd.push('thenable ' + value);
        });
    )JS");
    EventLoop::default_loop().run_microtasks();
    assert(text("odd.join('|')") == "proto null 1 2|then key 1 true|thenable 42");

    // Other kinds of object answer by their own enumerable keys: an array
    // (not its `length`), a String wrapper (not its `length`), an arguments
    // object, a function, a typed array; and `Promise` itself, whose own
    // keys are all non-enumerable, answers with nothing.
    js.eval(R"JS(
        var kinds = [];
        var showKeys = function (v) { return Reflect.ownKeys(v).join(',') + '='; };
        Promise.allKeyed([1, 2, 3]).then(function (v) { kinds.push(showKeys(v) + v[0] + v[1] + v[2]); });
        Promise.allKeyed(Object('ab')).then(function (v) { kinds.push(showKeys(v) + v[0] + v[1]); });
        (function () { return Promise.allKeyed(arguments); })(7, 8)
            .then(function (v) { kinds.push(showKeys(v) + v[0] + v[1]); });
        (function () { var f = function () {}; f.x = 1; f.y = 2; return Promise.allKeyed(f); })()
            .then(function (v) { kinds.push(showKeys(v) + v.x + v.y); });
        Promise.allKeyed(new Uint8Array([4, 5])).then(function (v) { kinds.push(showKeys(v) + v[0] + v[1]); });
        Promise.allKeyed(Promise).then(function (v) {
            kinds.push(Reflect.ownKeys(v).length + ',' + Object.getPrototypeOf(v));
        });
    )JS");
    EventLoop::default_loop().run_microtasks();
    assert(text("kinds.join('|')") == "0,null|0,1,2=123|0,1=ab|0,1=78|x,y=12|0,1=45");

    // ---- allKeyed rejects with the first reason ----------------------------
    // Every entry is resolved and subscribed to before the first reaction
    // runs: the walk does not stop at the rejected one.
    js.eval(R"JS(
        var reason = new Error('boom');
        var seen = [];
        var pending = Promise.allKeyed({
            a: new Promise(function (resolve) { seen.push('a'); resolve(1); }),
            b: Promise.reject(reason),
            c: Promise.resolve(3)
        });
        pending.then(function () { seen.push('fulfilled'); }, function (error) { seen.push('rejected ' + (error === reason)); });
    )JS");
    EventLoop::default_loop().run_microtasks();
    assert(text("seen.join('|')") == "a|rejected true");

    // ---- allSettledKeyed: one { status, value } / { status, reason } ------
    js.eval(R"JS(
        var why = new Error('why');
        var settled = null;
        Promise.allSettledKeyed({ a: 1, b: Promise.reject(why), c: Promise.resolve(3) }).then(function (value) {
            settled = Object.getPrototypeOf(value) + '|' +
                Object.keys(value).join(',') + '|' +
                (Object.getPrototypeOf(value.a) === Object.prototype) + '|' +
                Object.keys(value.a).join(',') + ' ' + value.a.status + ' ' + value.a.value + '|' +
                Object.keys(value.b).join(',') + ' ' + value.b.status + ' ' + (value.b.reason === why) + '|' +
                Object.keys(value.c).join(',') + ' ' + value.c.status + ' ' + value.c.value + '|' +
                Object.getOwnPropertyDescriptor(value.a, 'status').enumerable + ',' +
                Object.getOwnPropertyDescriptor(value.a, 'value').writable + ',' +
                Object.getOwnPropertyDescriptor(value.a, 'value').configurable;
        });
    )JS");
    EventLoop::default_loop().run_microtasks();
    assert(text("settled") ==
           "null|a,b,c|true|status,value fulfilled 1|status,reason rejected true|status,value fulfilled 3|true,true,true");

    // ---- What is refused, and how -----------------------------------------
    // A `promises` that is not an object rejects with a new TypeError; it is
    // not thrown. `this` that is not a constructor is thrown, before
    // anything else is read.
    js.eval(R"JS(
        var refused = [];
        [42, 'str', true, undefined, null, Symbol('x')].forEach(function (value, i) {
            var thrown = 'no';
            var promise;
            try { promise = Promise.allKeyed(value); } catch (e) { thrown = 'thrown'; }
            if (thrown === 'no') {
                promise.then(function () { refused.push(i + ':fulfilled'); }, function (error) {
                    refused.push(i + ':' + (error instanceof TypeError) + ':' + error.message);
                });
            } else refused.push(i + ':' + thrown);
        });
        var names = ['allKeyed', 'allSettledKeyed'];
        [undefined, null, 42, {}, 'x'].forEach(function (receiver) {
            names.forEach(function (name) {
                try { Promise[name].call(receiver, {}); refused.push(name + ':no'); }
                catch (e) { refused.push(name + ':' + (e instanceof TypeError)); }
            });
        });
    )JS");
    EventLoop::default_loop().run_microtasks();
    // The ten throws are recorded at once; the six rejections arrive with
    // the microtasks, after them.
    assert(text("refused.join('|')") ==
           "allKeyed:true|allSettledKeyed:true|allKeyed:true|allSettledKeyed:true|"
           "allKeyed:true|allSettledKeyed:true|allKeyed:true|allSettledKeyed:true|"
           "allKeyed:true|allSettledKeyed:true|"
           "0:true:Promise.allKeyed: promises must be an object|"
           "1:true:Promise.allKeyed: promises must be an object|"
           "2:true:Promise.allKeyed: promises must be an object|"
           "3:true:Promise.allKeyed: promises must be an object|"
           "4:true:Promise.allKeyed: promises must be an object|"
           "5:true:Promise.allKeyed: promises must be an object");

    // The capability is made, then `resolve` is read once, then `promises`
    // is looked at. A `resolve` that is not callable, or a getter for it
    // that throws, rejects — before `promises` is touched at all.
    js.eval(R"JS(
        var steps = [];
        function Recorder(executor) {
            steps.push('construct');
            var promise = new Promise(executor);
            steps.push('executor');
            return promise;
        }
        Object.defineProperty(Recorder, 'resolve', {
            get: function () {
                steps.push('get resolve');
                return function (value) {
                    steps.push('resolve ' + value);
                    return { then: function (onFulfilled) { onFulfilled(value); } };
                };
            }
        });
        var p1 = Promise.allKeyed.call(Recorder, { a: 1, b: 2 });
        p1.then(function (value) { steps.push('answer ' + JSON.stringify(value)); });
        function Bad(executor) { return new Promise(executor); }
        Bad.resolve = 1;
        Promise.allKeyed.call(Bad, { get a() { steps.push('read a'); return 1; } })
            .then(null, function (error) { steps.push('bad resolve ' + (error instanceof TypeError)); });
        function Throwing(executor) { return new Promise(executor); }
        Object.defineProperty(Throwing, 'resolve', { get: function () { throw new RangeError('resolve getter'); } });
        Promise.allSettledKeyed.call(Throwing, 42)
            .then(null, function (error) { steps.push('throwing resolve ' + error.message); });
    )JS");
    EventLoop::default_loop().run_microtasks();
    assert(text("steps.join('|')") ==
           "construct|executor|get resolve|resolve 1|resolve 2|answer {\"a\":1,\"b\":2}|"
           "bad resolve true|throwing resolve resolve getter");

    // ---- The walk: one key at a time, descriptor then value then resolve ---
    // A getter runs when its key is reached, after the keys before it have
    // been resolved and subscribed to, and before the keys after it are
    // looked at. What it does to the later keys is seen: a deleted one and
    // one made non-enumerable are left out, and one added is not visited.
    js.eval(R"JS(
        var walked = [];
        var walk = Promise.allKeyed({
            a: 1,
            get b() {
                walked.push('get b');
                delete this.c;
                Object.defineProperty(this, 'd', { value: 4, enumerable: false });
                this.e = 5;
                return 2;
            },
            c: 3,
            d: 4
        });
        walk.then(function (value) { walked.push('answer ' + Reflect.ownKeys(value).join(',') + '=' + value.a + value.b); });
    )JS");
    EventLoop::default_loop().run_microtasks();
    assert(text("walked.join('|')") == "get b|answer a,b=12");

    // A getter that throws rejects with what it threw; the keys before it
    // were subscribed to all the same, so their reactions still run.
    js.eval(R"JS(
        var abrupt = [];
        var first = new Promise(function (resolve) { abrupt.push('first made'); resolve(1); });
        Promise.allKeyed({
            a: first,
            get b() { throw new RangeError('getter'); },
            c: 3
        }).then(function () { abrupt.push('fulfilled'); }, function (error) {
            abrupt.push('rejected ' + error.message);
        });
        first.then(function (value) { abrupt.push('first ' + value); });
    )JS");
    EventLoop::default_loop().run_microtasks();
    assert(text("abrupt.join('|')") == "first made|rejected getter|first 1");

    // ---- Thenables, well-behaved and not ----------------------------------
    // `then` is looked up on what `resolve` answered, and called with the two
    // functions of the entry. A thenable that answers at once, answers the
    // other function too, and answers twice, is answered once:
    // `[[AlreadyCalled]]` is shared by the two functions of an entry, and
    // the capability's own reject is what `allKeyed` hands a rejected entry.
    // A `then` that is not callable rejects.
    js.eval(R"JS(
        var thenable = [];
        function Immediate(executor) {
            thenable.push('made');
            var capability = {
                resolve: function (value) { thenable.push('answer ' + JSON.stringify(value)); },
                reject: function (error) { thenable.push('reject ' + error.message); }
            };
            executor(capability.resolve, capability.reject);
            return capability;
        }
        Immediate.resolve = function (value) {
            thenable.push('resolve ' + value);
            return { then: function (onFulfilled, onRejected) {
                thenable.push('then ' + value);
                onFulfilled(value);
                onRejected(new Error('late'));
                onFulfilled('again');
            } };
        };
        Promise.allKeyed.call(Immediate, { a: 1, b: 2 });
        function Settled(executor) {
            thenable.push('made 3');
            var capability = {
                resolve: function (value) { thenable.push('answer 3 ' + JSON.stringify(value)); },
                reject: function (error) { thenable.push('reject 3 ' + error.message); }
            };
            executor(capability.resolve, capability.reject);
            return capability;
        }
        Settled.resolve = function (value) {
            thenable.push('resolve 3 ' + value);
            return { then: function (onFulfilled, onRejected) {
                thenable.push('then 3 ' + value);
                onFulfilled(value);
                onRejected(new Error('late 3'));
                onFulfilled('again 3');
            } };
        };
        Promise.allSettledKeyed.call(Settled, { a: 1 });
        function NoThen(executor) { return new Promise(executor); }
        NoThen.resolve = function (value) { return { notThen: value }; };
        Promise.allSettledKeyed.call(NoThen, { a: 1 }).then(function () { thenable.push('fulfilled 2'); },
            function (error) { thenable.push('rejected 2 ' + (error instanceof TypeError)); });
    )JS");
    EventLoop::default_loop().run_microtasks();
    assert(text("thenable.join('|')") ==
           "made|resolve 1|then 1|reject late|resolve 2|then 2|reject late|answer {\"a\":1,\"b\":2}|"
           "made 3|resolve 3 1|then 3 1|answer 3 {\"a\":{\"status\":\"fulfilled\",\"value\":1}}|"
           "rejected 2 true");

    // ---- A subclass: the promise is the subclass's, the answer is not ------
    js.eval(R"JS(
        var sub = [];
        class Keyed extends Promise {}
        var promise = Keyed.allKeyed({ a: 1 });
        sub.push('instance ' + (promise instanceof Keyed) + ' ' + (promise instanceof Promise));
        promise.then(function (value) { sub.push('answer ' + (value instanceof Keyed) + ' ' + Object.getPrototypeOf(value)); });
        var settled = Keyed.allSettledKeyed({ a: Promise.reject(1) });
        sub.push('settled instance ' + (settled instanceof Keyed));
        settled.then(function (value) { sub.push('settled ' + value.a.status); });
    )JS");
    EventLoop::default_loop().run_microtasks();
    assert(text("sub.join('|')") == "instance true true|settled instance true|answer false null|settled rejected");

    // ---- The state survives a collection while the promises are pending ---
    // After the call nothing but the engine's own state holds the entries:
    // the promise the method answered is dropped and the heap is collected
    // twice, then the three sources settle and the heap is collected again
    // with the reactions queued.
    js.eval(R"JS(
        var gc_answers = [];
        var gate = [];
        var first = { tag: 'a' }, second = { tag: 'b' }, third = { tag: 'c' };
        (function () {
            var p = Promise.allKeyed({
                a: new Promise(function (resolve) { gate.push(resolve); }),
                b: new Promise(function (resolve) { gate.push(resolve); }),
                c: new Promise(function (resolve) { gate.push(resolve); })
            });
            p.then(function (value) {
                gc_answers.push(value.a === first, value.b === second, value.c === third, Object.keys(value).join(','));
            });
            p = null;
        })();
        gc(); gc();
        gate[0](first); gate[1](second); gate[2](third);
        gate = null;
        gc();
    )JS");
    EventLoop::default_loop().run_microtasks();
    assert(text("gc_answers.join(',')") == "true,true,true,a,b,c");

    // ---- The model: the spec text, in JavaScript, against the engine -------
    // The same inputs go through the engine and through a transcription of
    // PerformPromiseAllKeyed, with a constructor that records every
    // observable step and settles at once. The two logs must be identical.
    assert(text(R"JS(
        (function () {
            var ERR = Symbol('error'), DOUBLE = Symbol('double');
            var THROW_RESOLVE = Symbol('throw-resolve'), THROW_THEN = Symbol('throw-then');
            var log = [];

            function show(value) {
                if (typeof value === 'symbol') return 'Symbol(' + (value.description || '') + ')';
                if (value && typeof value === 'object') {
                    if (value[ERR]) return 'error ' + value.message;
                    var keys = Reflect.ownKeys(value);
                    if (Object.getPrototypeOf(value) === null) {
                        return 'result ' + keys.map(String).join(',') + '=' +
                            keys.map(function (k) { return show(value[k]); }).join(',');
                    }
                    return 'object(' + Object.keys(value).map(function (k) { return k + ':' + show(value[k]); }).join(',') + ')';
                }
                return String(value);
            }
            function makeError(message) { var e = new Error(message); e[ERR] = true; return e; }
            function tagged(tag, message) { var e = makeError(message); e[tag] = true; return e; }

            function resultObject(entries) {
                var object = Object.create(null);
                entries.forEach(function (entry) { object[entry.key] = entry.value; });
                return object;
            }

            // PerformPromiseAllKeyed, step for step.
            function model(variant, promises, ctor, capability, promiseResolve) {
                try {
                    var allKeys = Reflect.ownKeys(promises);
                    var entries = [];
                    var remaining = 1;
                    var index = 0;
                    allKeys.forEach(function (key) {
                        var descriptor = Reflect.getOwnPropertyDescriptor(promises, key);
                        if (descriptor !== undefined && descriptor.enumerable === true) {
                            var propertyValue = promises[key];
                            entries.push({ key: key, value: undefined });
                            var nextPromise = promiseResolve.call(ctor, propertyValue);
                            var alreadyCalled = false;
                            var thisIndex = index;
                            var onFulfilled = function (value) {
                                if (alreadyCalled) return undefined;
                                alreadyCalled = true;
                                if (variant === 'all') {
                                    entries[thisIndex].value = value;
                                } else {
                                    var object = {};
                                    Object.defineProperty(object, 'status', { value: 'fulfilled', writable: true, enumerable: true, configurable: true });
                                    Object.defineProperty(object, 'value', { value: value, writable: true, enumerable: true, configurable: true });
                                    entries[thisIndex].value = object;
                                }
                                remaining = remaining - 1;
                                if (remaining === 0) return capability.resolve(resultObject(entries));
                                return undefined;
                            };
                            var onRejected;
                            if (variant === 'all') {
                                onRejected = capability.reject;
                            } else {
                                onRejected = function (error) {
                                    if (alreadyCalled) return undefined;
                                    alreadyCalled = true;
                                    var object = {};
                                    Object.defineProperty(object, 'status', { value: 'rejected', writable: true, enumerable: true, configurable: true });
                                    Object.defineProperty(object, 'reason', { value: error, writable: true, enumerable: true, configurable: true });
                                    entries[thisIndex].value = object;
                                    remaining = remaining - 1;
                                    if (remaining === 0) return capability.resolve(resultObject(entries));
                                    return undefined;
                                };
                            }
                            remaining = remaining + 1;
                            nextPromise.then(onFulfilled, onRejected);
                            index = index + 1;
                        }
                    });
                    remaining = remaining - 1;
                    if (remaining === 0) capability.resolve(resultObject(entries));
                } catch (error) {
                    capability.reject(error);
                }
            }

            // A capability that records what it is called with, and a
            // constructor that hands it to the executor and answers with it.
            function makeCapability() {
                return {
                    resolve: function (value) { log.push('resolve ' + show(value)); },
                    reject: function (error) { log.push('reject ' + show(error)); }
                };
            }

            // One case: the engine's method and the model, on the same source.
            function run(variant, makeSource) {
                var outcome = [];
                ['engine', 'model'].forEach(function (which) {
                    log = [];
                    var source = makeSource();
                    var capability = makeCapability();
                    var ctor = function (executor) {
                        executor(capability.resolve, capability.reject);
                        return capability;
                    };
                    ctor.resolve = function (value) {
                        log.push('resolve ' + show(value));
                        if (value && value[THROW_RESOLVE]) throw makeError('resolve threw');
                        return { then: function (onFulfilled, onRejected) {
                            log.push('then ' + show(value));
                            if (value && value[THROW_THEN]) throw makeError('then threw');
                            if (value && value[ERR]) onRejected(value); else onFulfilled(value);
                            // A thenable that answers the other function too,
                            // and answers twice: the guards must hold.
                            if (value && value[DOUBLE]) { onRejected(makeError('second')); onFulfilled('third'); }
                        } };
                    };
                    if (which === 'engine') {
                        if (variant === 'all') Promise.allKeyed.call(ctor, source);
                        else Promise.allSettledKeyed.call(ctor, source);
                    } else model(variant, source, ctor, capability, ctor.resolve);
                    outcome.push(log.join(';'));
                });
                return outcome[0] === outcome[1] ? null : outcome[0] + ' <> ' + outcome[1];
            }

            function getterValue(name) {
                return { get: function () { log.push('get ' + name); return name; }, enumerable: true, configurable: true };
            }

            var cases = [];
            cases.push(['plain', function () { return { a: 1, b: 'two', c: true, d: null, e: undefined }; }]);
            cases.push(['indices', function () { return { b: 1, 2: 2, a: 3, 10: 4, 1: 5 }; }]);
            cases.push(['symbols', function () {
                var s = Symbol('s');
                var o = { a: 1 }; o[s] = 2; o[Symbol.iterator] = 3; return o;
            }]);
            cases.push(['non-enumerable and inherited', function () {
                var o = Object.create({ inherited: 1 });
                o.a = 1;
                Object.defineProperty(o, 'hidden', { value: 2, enumerable: false });
                Object.defineProperty(o, 'shown', { value: 3, enumerable: true });
                return o;
            }]);
            cases.push(['accessors', function () {
                var o = {};
                Object.defineProperty(o, 'a', getterValue('a'));
                Object.defineProperty(o, 'b', { get: function () { return 'b'; }, enumerable: true });
                Object.defineProperty(o, 'c', { get: function () { return 'c'; }, enumerable: false });
                return o;
            }]);
            cases.push(['getter deletes a later key', function () {
                var o = { a: 1, c: 3 };
                Object.defineProperty(o, 'b', { enumerable: true, configurable: true, get: function () { delete o.c; return 2; } });
                return o;
            }]);
            cases.push(['getter hides a later key', function () {
                var o = { a: 1, c: 3 };
                Object.defineProperty(o, 'b', { enumerable: true, configurable: true, get: function () {
                    Object.defineProperty(o, 'c', { enumerable: false }); return 2; } });
                return o;
            }]);
            cases.push(['getter adds a key', function () {
                var o = { a: 1, c: 3 };
                Object.defineProperty(o, 'b', { enumerable: true, configurable: true, get: function () { o.d = 4; return 2; } });
                return o;
            }]);
            cases.push(['getter deletes itself', function () {
                var o = { a: 1, c: 3 };
                Object.defineProperty(o, 'b', { enumerable: true, configurable: true, get: function () { delete o.b; return 2; } });
                return o;
            }]);
            cases.push(['getter that throws', function () {
                var o = { a: 1, c: 3 };
                Object.defineProperty(o, 'b', { enumerable: true, configurable: true, get: function () {
                    log.push('get b'); throw makeError('getter threw'); } });
                return o;
            }]);
            cases.push(['a rejected value', function () { return { a: 1, b: makeError('no'), c: 3 }; }]);
            cases.push(['only a rejected value', function () { return { b: makeError('only') }; }]);
            cases.push(['a thenable that answers twice', function () {
                return { a: 1, b: tagged(DOUBLE, 'twice'), c: 3 };
            }]);
            cases.push(['resolve that throws', function () {
                return { a: 1, b: tagged(THROW_RESOLVE, 'resolve'), c: 3 };
            }]);
            cases.push(['then that throws', function () {
                return { a: 1, b: tagged(THROW_THEN, 'then'), c: 3 };
            }]);
            cases.push(['empty', function () { return {}; }]);
            cases.push(['null prototype', function () { var o = Object.create(null); o.a = 1; o.b = 2; return o; }]);
            cases.push(['__proto__ and then', function () {
                var o = {};
                Object.defineProperty(o, '__proto__', { value: 1, enumerable: true, writable: true, configurable: true });
                o.then = 2; o.z = 3;
                return o;
            }]);
            cases.push(['array', function () { var a = [1, 2]; a.x = 3; return a; }]);
            cases.push(['string wrapper', function () { var s = Object('abc'); s.x = 1; return s; }]);
            cases.push(['function', function () { var f = function () {}; f.a = 1; f.b = 2; return f; }]);
            cases.push(['frozen', function () { return Object.freeze({ a: 1, b: 2 }); }]);
            cases.push(['a number of keys', function () {
                var o = {};
                for (var i = 0; i < 40; i++) o['k' + i] = i;
                return o;
            }]);

            var mismatches = [];
            cases.forEach(function (entry) {
                ['all', 'all-settled'].forEach(function (variant) {
                    var difference = run(variant, entry[1]);
                    if (difference !== null) mismatches.push(entry[0] + ' / ' + variant + ': ' + difference);
                });
            });
            return mismatches.length === 0 ? 'model agrees on ' + (cases.length * 2) + ' cases' : mismatches.join('\n');
        })();
    )JS") == "model agrees on 46 cases");

    // ---- The same model on generated sources -------------------------------
    // 1,500 sources made by a fixed-seed generator: keys of every kind,
    // getters that add, delete or hide what comes after them, values that
    // are fulfilled, rejected or answered twice. The engine and the model
    // must agree on every one, for both methods.
    assert(text(R"JS(
        (function () {
            var seed = 1101;
            function random(n) { seed = (seed * 1103515245 + 12345) & 0x7fffffff; return seed % n; }

            var ERR = Symbol('error'), DOUBLE = Symbol('double');
            var log = [];
            function show(value) {
                if (typeof value === 'symbol') return 'Symbol(' + (value.description || '') + ')';
                if (value && typeof value === 'object') {
                    if (value[ERR]) return 'error ' + value.message;
                    var keys = Reflect.ownKeys(value);
                    if (Object.getPrototypeOf(value) === null) {
                        return 'result ' + keys.map(String).join(',') + '=' +
                            keys.map(function (k) { return show(value[k]); }).join(',');
                    }
                    return 'object(' + Object.keys(value).map(function (k) { return k + ':' + show(value[k]); }).join(',') + ')';
                }
                return String(value);
            }
            function makeError(message) { var e = new Error(message); e[ERR] = true; return e; }
            function resultObject(entries) {
                var object = Object.create(null);
                entries.forEach(function (entry) { object[entry.key] = entry.value; });
                return object;
            }
            function model(variant, promises, capability, promiseResolve) {
                try {
                    var entries = [], remaining = 1, index = 0;
                    Reflect.ownKeys(promises).forEach(function (key) {
                        var descriptor = Reflect.getOwnPropertyDescriptor(promises, key);
                        if (descriptor !== undefined && descriptor.enumerable === true) {
                            var propertyValue = promises[key];
                            entries.push({ key: key, value: undefined });
                            var nextPromise = promiseResolve(propertyValue);
                            var already = false;
                            var thisIndex = index;
                            var onFulfilled = function (value) {
                                if (already) return;
                                already = true;
                                if (variant === 'all') entries[thisIndex].value = value;
                                else entries[thisIndex].value = { status: 'fulfilled', value: value };
                                if (--remaining === 0) capability.resolve(resultObject(entries));
                            };
                            var onRejected = variant === 'all' ? capability.reject : function (error) {
                                if (already) return;
                                already = true;
                                entries[thisIndex].value = { status: 'rejected', reason: error };
                                if (--remaining === 0) capability.resolve(resultObject(entries));
                            };
                            remaining++;
                            nextPromise.then(onFulfilled, onRejected);
                            index++;
                        }
                    });
                    if (--remaining === 0) capability.resolve(resultObject(entries));
                } catch (error) {
                    capability.reject(error);
                }
            }

            // What a source is made of, decided once and built twice.
            function makePlan() {
                var names = ['a', 'b', 'c', 'd', 'e', '0', '1', '2', '10', 'then', '__proto__', 'constructor'];
                var plan = [];
                var count = random(7);
                for (var i = 0; i < count; i++) {
                    plan.push({
                        name: names[random(names.length)],
                        kind: random(10),     // what the value is
                        shape: random(6),     // 0: a getter, 1: non-enumerable, else plain
                        action: random(4),    // what the getter does to the later keys
                        index: i
                    });
                }
                plan.nullPrototype = random(4) === 0;
                plan.symbol = random(3) === 0 ? random(3) : -1;
                return plan;
            }
            function build(plan) {
                var source = plan.nullPrototype ? Object.create(null) : {};
                plan.forEach(function (step) {
                    var value;
                    if (step.kind === 0) value = makeError('e' + step.index);
                    else if (step.kind === 1) { value = makeError('d' + step.index); value[DOUBLE] = true; }
                    else if (step.kind === 2) value = { nested: step.index };
                    else value = step.index;
                    if (step.shape === 0) {
                        Object.defineProperty(source, step.name, { enumerable: true, configurable: true, get: function () {
                            log.push('get ' + step.name);
                            if (step.action === 0) delete source.c;
                            else if (step.action === 1) Object.defineProperty(source, 'd', { enumerable: false, configurable: true });
                            else if (step.action === 2) source.e = 'added';
                            return value;
                        } });
                    } else if (step.shape === 1) {
                        Object.defineProperty(source, step.name, { value: value, enumerable: false, configurable: true });
                    } else {
                        source[step.name] = value;
                    }
                });
                if (plan.symbol >= 0) source[Symbol('k' + plan.symbol)] = 'sym';
                return source;
            }

            function makeCapability() {
                return {
                    resolve: function (value) { log.push('resolve ' + show(value)); },
                    reject: function (error) { log.push('reject ' + show(error)); }
                };
            }
            function run(variant, plan) {
                var outcome = [];
                ['engine', 'model'].forEach(function (which) {
                    log = [];
                    var source = build(plan);
                    var capability = makeCapability();
                    var ctor = function (executor) {
                        executor(capability.resolve, capability.reject);
                        return capability;
                    };
                    ctor.resolve = function (value) {
                        log.push('resolve ' + show(value));
                        return { then: function (onFulfilled, onRejected) {
                            log.push('then ' + show(value));
                            if (value && value[ERR]) onRejected(value); else onFulfilled(value);
                            if (value && value[DOUBLE]) { onFulfilled('again'); onRejected(makeError('second')); }
                        } };
                    };
                    if (which === 'engine') {
                        if (variant === 'all') Promise.allKeyed.call(ctor, source);
                        else Promise.allSettledKeyed.call(ctor, source);
                    } else model(variant, source, capability, ctor.resolve);
                    outcome.push(log.join(';'));
                });
                return outcome[0] === outcome[1] ? null : outcome[0] + ' <> ' + outcome[1];
            }

            var mismatches = [];
            var total = 0;
            for (var n = 0; n < 1500; n++) {
                var plan = makePlan();
                ['all', 'all-settled'].forEach(function (variant) {
                    total++;
                    var difference = run(variant, plan);
                    if (difference !== null && mismatches.length < 5) mismatches.push(n + ' / ' + variant + ': ' + difference);
                });
            }
            return mismatches.length === 0 ? 'generated ' + total + ', mismatches 0' : mismatches.join('\n');
        })();
    )JS") == "generated 3000, mismatches 0");
}
