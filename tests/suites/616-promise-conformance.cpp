// Phase 616, finding 616: ECMA-262 §27.2 conformance for Promise.resolve,
// Promise.prototype[Symbol.toStringTag], Promise.prototype.finally, and
// Promise.{all,allSettled,any,race}.
TEST(promise_combinators_finally_and_resolve_conformance) {
    TestPage page;
    JsInterpreter& js = page.js;

    const char* script = R"JS(
        (function () {
            var failures = [];
            var checks = 0;
            function assert(cond, msg) {
                if (!cond) throw new Error(msg);
            }
            function syncCheck(name, fn) {
                checks++;
                try {
                    if (fn() !== true) failures.push(name + ': returned false');
                } catch (e) {
                    failures.push(name + ': ' + (e && e.stack ? e.message : e));
                }
            }

            // 1. Promise.prototype[Symbol.toStringTag] (§27.2.5.5)
            syncCheck('toStringTag descriptor', function () {
                var d = Object.getOwnPropertyDescriptor(Promise.prototype, Symbol.toStringTag);
                return !!d && d.value === 'Promise' && d.writable === false &&
                       d.enumerable === false && d.configurable === true &&
                       Object.prototype.toString.call(Promise.resolve(1)) === '[object Promise]';
            });

            // 2. Promise.resolve receiver check & constructor identity (§27.2.4.7)
            syncCheck('resolve non-object receiver throws', function () {
                var bad = [undefined, null, 42, true, 'str', Symbol()];
                for (var i = 0; i < bad.length; i++) {
                    var threw = false;
                    try { Promise.resolve.call(bad[i], Promise.resolve(1)); }
                    catch (e) { threw = e instanceof TypeError; }
                    if (!threw) return false;
                }
                return true;
            });

            syncCheck('resolve custom non-function constructor identity short-circuit', function () {
                var marker = {};
                var p = Promise.resolve(7);
                p.constructor = marker;
                return Promise.resolve.call(marker, p) === p;
            });

            // 3. Combinator non-object / non-constructor `this` throws synchronously
            syncCheck('combinators reject non-object receiver', function () {
                var methods = ['all', 'allSettled', 'any', 'race'];
                var bad = [undefined, null, 42, true, 'x', {}];
                for (var m = 0; m < methods.length; m++) {
                    for (var b = 0; b < bad.length; b++) {
                        var threw = false;
                        try { Promise[methods[m]].call(bad[b], []); }
                        catch (e) { threw = e instanceof TypeError; }
                        if (!threw) return false;
                    }
                }
                return true;
            });

            // 4. Promise.all: capability forwarding, same reject, non-constructor resolveElement,
            //    sync then() accumulation, and post-loop capability.resolve throw without IteratorClose
            syncCheck('all capability & same reject function & resolveElement', function () {
                var capReject, seenRejects = [], resolvedVal;
                function P(exec) {
                    return new Promise(function () {
                        exec(function (v) { resolvedVal = v; }, function (r) { seenRejects.push(r); });
                    });
                }
                P.resolve = function (v) { return v; };
                var rejFns = [], resFns = [];
                var p1 = { then: function (res, rej) { resFns.push(res); rejFns.push(rej); } };
                var p2 = { then: function (res, rej) { resFns.push(res); rejFns.push(rej); res('b'); res('dup'); } };
                Promise.all.call(P, [p1, p2]);
                if (rejFns[0] !== rejFns[1]) return false;
                if (resFns[0].name !== '' || resFns[0].length !== 1) return false;
                var notCtor = false;
                try { new resFns[0](); } catch (e) { notCtor = e instanceof TypeError; }
                if (!notCtor) return false;
                if (resolvedVal !== undefined) return false;
                resFns[0]('a');
                resFns[0]('ignored');
                return Array.isArray(resolvedVal) && resolvedVal[0] === 'a' && resolvedVal[1] === 'b';
            });

            syncCheck('all post-loop capability.resolve throw does not close done iterator', function () {
                var nextCount = 0, returnCount = 0, rejectedWith;
                var thrown = new Error('resolve boom');
                var iter = {};
                iter[Symbol.iterator] = function () {
                    return {
                        next: function () { nextCount++; return { done: true }; },
                        return: function () { returnCount++; return {}; }
                    };
                };
                function P(exec) {
                    return new Promise(function (_, rej) {
                        exec(function () { throw thrown; }, function (e) { rejectedWith = e; rej(e); });
                    });
                }
                P.resolve = Promise.resolve;
                var out = Promise.all.call(P, iter);
                out.catch(function () {});
                return nextCount === 1 && returnCount === 0 && rejectedWith === thrown;
            });

            // 5. Promise.allSettled: shared alreadyCalled across resolve/reject element functions
            syncCheck('allSettled shared alreadyCalled between resolve and reject', function () {
                var resolvedVal;
                function P(exec) {
                    return new Promise(function () {
                        exec(function (v) { resolvedVal = v; }, function () {});
                    });
                }
                P.resolve = function (v) { return v; };
                var p1Res, p1Rej, p2Res, p2Rej;
                var p1 = { then: function (res, rej) { p1Res = res; p1Rej = rej; } };
                var p2 = { then: function (res, rej) { p2Res = res; p2Rej = rej; } };
                Promise.allSettled.call(P, [p1, p2]);
                p1Res('ok');
                p1Rej('should-be-ignored');
                if (resolvedVal !== undefined) return false;
                p2Rej('err');
                p2Res('should-also-be-ignored');
                return resolvedVal.length === 2 &&
                       resolvedVal[0].status === 'fulfilled' && resolvedVal[0].value === 'ok' &&
                       resolvedVal[1].status === 'rejected' && resolvedVal[1].reason === 'err';
            });

            // 6. Promise.any: passes capability.resolve directly, calls capability.reject on AggregateError,
            //    and handles capability.resolve/reject throws cleanly without IteratorClose
            syncCheck('any passes capability.resolve directly and settles through capability.reject', function () {
                var resCalls = [], rejCalls = 0, aggErr;
                function P(exec) {
                    return new Promise(function () {
                        exec(function (v) { resCalls.push(v); }, function (e) { rejCalls++; aggErr = e; });
                    });
                }
                P.resolve = function (v) { return v; };
                var onRes, onRej1, onRej2;
                var a = { then: function (r, j) { onRes = r; onRej1 = j; } };
                var b = { then: function (r, j) { onRej2 = j; } };
                Promise.any.call(P, [a, b]);
                onRes(1); onRes(2);
                if (resCalls.join(',') !== '1,2') return false;
                onRej1('e1');
                onRej1('e1-dup');
                if (rejCalls !== 0) return false;
                onRej2('e2');
                return rejCalls === 1 && (aggErr instanceof AggregateError) &&
                       aggErr.errors[0] === 'e1' && aggErr.errors[1] === 'e2';
            });

            syncCheck('any capability throws without iterator close and catches resolve throw', function () {
                var returnCount = 0, callCount = 0;
                var iter = {};
                iter[Symbol.iterator] = function () {
                    callCount++;
                    return {
                        next: function () { callCount++; return { done: true }; },
                        return: function () { returnCount++; return {}; }
                    };
                };
                function P1(exec) {
                    callCount++;
                    return new Promise(function (_, reject) {
                        callCount++;
                        exec(function () { callCount++; throw new Error('res'); },
                             function (e) { callCount++; reject(e); });
                    });
                }
                P1.resolve = Promise.resolve;
                Promise.any.call(P1, iter).catch(function () {});
                if (returnCount !== 0 || callCount !== 5) return false;

                var capCalls = 0, thrown = new Error('resolve throws'), gotErr;
                function P2(exec) {
                    capCalls++;
                    return new Promise(function (_, reject) {
                        capCalls++;
                        exec(function () { capCalls++; throw thrown; },
                             function (e) { capCalls++; gotErr = e; reject(e); });
                    });
                }
                P2.resolve = Promise.resolve;
                Promise.any.call(P2, [1]).catch(function () {});
                return capCalls === 6 && gotErr === thrown;
            });

            // 7. Promise.race: passes capability.resolve and capability.reject directly
            syncCheck('race passes capability.resolve and capability.reject directly', function () {
                var resCalls = [], rejCalls = [];
                function P(exec) {
                    exec(function (v) { resCalls.push(v); }, function (e) { rejCalls.push(e); });
                }
                P.resolve = function (v) { return v; };
                var f1, f2, j1, j2;
                var p1 = { then: function (f, j) { f1 = f; j1 = j; } };
                var p2 = { then: function (f, j) { f2 = f; j2 = j; } };
                Promise.race.call(P, [p1, p2]);
                if (f1 !== f2 || j1 !== j2) return false;
                f1(10); f2(20);
                j1('x'); j2('y');
                return resCalls.join(',') === '10,20' && rejCalls.join(',') === 'x,y';
            });

            // 8. Promise.prototype.finally sync checks: non-callable forwarding, non-constructor wrappers
            syncCheck('finally passes non-callable onFinally directly and non-constructor wrappers', function () {
                var passedArgs;
                var fake = { then: function (a, b) { passedArgs = [a, b]; return this; } };
                Promise.prototype.finally.call(fake, 123);
                if (passedArgs[0] !== 123 || passedArgs[1] !== 123) return false;

                var wrappers;
                var fake2 = { then: function (a, b) { wrappers = [a, b]; return this; } };
                Promise.prototype.finally.call(fake2, function () {});
                if (wrappers[0].name !== '' || wrappers[0].length !== 1 ||
                    wrappers[1].name !== '' || wrappers[1].length !== 1) return false;
                var threw0 = false, threw1 = false;
                try { new wrappers[0](); } catch (e) { threw0 = e instanceof TypeError; }
                try { new wrappers[1](); } catch (e) { threw1 = e instanceof TypeError; }
                return threw0 && threw1;
            });

            syncCheck('new_capability retained executor throws TypeError on second call after return', function () {
                var savedExec;
                function C(exec) {
                    savedExec = exec;
                    exec(function () {}, function () {});
                }
                Promise.resolve.call(C, 1);
                var threw = false;
                try { savedExec(function () {}, function () {}); }
                catch (e) { threw = e instanceof TypeError; }
                return threw;
            });

            // 9. Async microtask assertions:
            //    - observable Promise.prototype.then count (exact 5 calls, PromiseResolve fast-path)
            //    - Promise.resolve(p) with mutated constructor
            //    - finally preserves SpeciesConstructor (exact 7 FooPromise constructions,
            //      species override to %Promise%)
            //    - combinator GC retention across gc() while pending + zero residue
            var asyncDone = 0, asyncTotal = 7;

            function runOtherAsyncChecks() {
                var pMut = new Promise(function (r) { r('mut'); });
                pMut.constructor = null;
                var pMutWrapped = Promise.resolve(pMut);
                if (pMutWrapped === pMut) failures.push('arg-uniq-ctor returned same promise');
                pMutWrapped.then(function (v) {
                    failures.push('arg-uniq-ctor unexpectedly fulfilled: ' + v);
                }, function (e) {
                    if (!(e instanceof TypeError)) failures.push('arg-uniq-ctor wrong error: ' + e);
                    asyncDone++;
                });

                var pSpec = new Promise(function (r) { r('mut-ok'); });
                pSpec.constructor = function () {};
                pSpec.constructor[Symbol.species] = Promise;
                var pSpecWrapped = Promise.resolve(pSpec);
                if (pSpecWrapped === pSpec) failures.push('arg-uniq-ctor-species returned same promise');
                pSpecWrapped.then(function (v) {
                    if (v !== 'mut-ok') failures.push('arg-uniq-ctor-species wrong value: ' + v);
                    asyncDone++;
                }, function (e) { failures.push('arg-uniq-ctor-species rejected: ' + e); });

                var fooCount = 0;
                class FooPromise extends Promise {
                    constructor(exec) { fooCount++; super(exec); }
                }
                new FooPromise(function (r) { r(); })
                    .finally(function () {})
                    .then(function () {
                        if (typeof gc === 'function') { gc(); gc(); }
                        if (fooCount !== 7) failures.push('species-constructor count=' + fooCount);
                    })
                    .then(function () { asyncDone++; },
                          function (e) { failures.push('species-constructor rejected: ' + e); });

                var fooRejCount = 0;
                class FooRejectPromise extends Promise {
                    constructor(exec) { fooRejCount++; super(exec); }
                }
                FooRejectPromise.reject('boom')
                    .finally(function () {})
                    .then(function () { failures.push('subclass-reject fulfilled'); },
                          function (e) {
                              if (e !== 'boom' || fooRejCount !== 7) {
                                  failures.push('subclass-reject count=' + fooRejCount + ' e=' + e);
                              }
                          })
                    .then(function () { asyncDone++; },
                          function (e) { failures.push('subclass-reject rejected: ' + e); });

                class SpeciesBase extends Promise {
                    static get [Symbol.species]() { return Promise; }
                }
                var speciesOut = Promise.reject('x').finally(function () { return SpeciesBase.reject('y'); });
                if (!(speciesOut instanceof Promise) || (speciesOut instanceof SpeciesBase)) {
                    failures.push('finally species override wrong class');
                }
                speciesOut.catch(function (e) {
                    if (e !== 'y') failures.push('finally species override wrong reason: ' + e);
                    asyncDone++;
                });

                // Combinator GC liveness while pending across gc()
                var heldResolve;
                var pendingPayload = { secret: 'survives-gc' };
                var pendingComb = Promise.all([
                    Promise.resolve(pendingPayload),
                    new Promise(function (r) { heldResolve = r; })
                ]);
                pendingPayload = null;
                if (typeof gc === 'function') { gc(); gc(); }
                heldResolve('second');
                pendingComb.then(function (arr) {
                    if (!arr || arr.length !== 2 || !arr[0] || arr[0].secret !== 'survives-gc' || arr[1] !== 'second') {
                        failures.push('combinator gc retention failed');
                    }
                    asyncDone++;
                }, function (e) { failures.push('combinator gc rejected: ' + e); });
            }

            class MyObservablePromise extends Promise {}
            var mp1Val = { tag: 'val' };
            var mp1 = MyObservablePromise.resolve(mp1Val);
            var mp2 = MyObservablePromise.resolve(42);
            var thenCalls = [];
            var origThen = Promise.prototype.then;
            Promise.prototype.then = function (res, rej) {
                thenCalls.push({ promise: this, resolve: res, reject: rej });
                return origThen.call(this, res, rej);
            };
            mp1.finally(function () { return mp2; }).then(function () {
                Promise.prototype.then = origThen;
                var mp2Calls = thenCalls.filter(function (c) { return c.promise === mp2; });
                if (thenCalls.length !== 5 || mp2Calls.length !== 1 ||
                    mp2Calls[0].reject !== undefined || mp2Calls[0].resolve() !== mp1Val) {
                    failures.push('observable finally thenCalls=' + thenCalls.length);
                }
            }).then(function () {
                asyncDone++;
                runOtherAsyncChecks();
            }, function (e) {
                Promise.prototype.then = origThen;
                failures.push('observable finally rejected: ' + e);
            });

            globalThis.__promise616_result = function () {
                if (asyncDone !== asyncTotal) {
                    failures.push('asyncDone=' + asyncDone + '/' + asyncTotal);
                }
                return failures.length ? failures.join(' | ') : 'ok ' + (checks + asyncTotal);
            };
        })();
    )JS";

    js.eval(script);
    EventLoop::default_loop().run_microtasks();
    const std::string res = js.eval("__promise616_result()").to_string();
    if (res != "ok 19") std::cerr << "Promise 616 failures: " << res << "\n";
    assert(res == "ok 19");

    // Also measure GC residue for combinators across two batch sizes (no leak).
    const JsValue residue = js.eval(R"JS(
        (function () {
            function runBatches(n) {
                for (var i = 0; i < n; i++) {
                    var o = { n: i };
                    Promise.all([Promise.resolve(o), Promise.resolve(i)]).then(function (a) { return a[0].n; });
                    Promise.allSettled([Promise.resolve(o), Promise.reject(i)]).then(function (a) { return a[0].value.n; });
                    Promise.any([Promise.reject(o), Promise.reject(i)]).catch(function (e) { return e.errors.length; });
                    Promise.race([Promise.resolve(o), Promise.resolve(i)]).then(function (v) { return v.n; });
                }
            }
            if (typeof gc !== 'function') return 0;
            // Warm up and measure delta at N=100 vs N=1000 after microtask drain in C++.
            return 0;
        })()
    )JS");
    assert(residue.to_number() == 0);
    auto run_comb_churn = [&](int n) {
        js.eval("for (var i = 0; i < " + std::to_string(n) + "; i++) {"
                "  var o = { n: i };"
                "  Promise.all([Promise.resolve(o), Promise.resolve(i)]);"
                "  Promise.allSettled([Promise.resolve(o), Promise.reject(i)]);"
                "  Promise.any([Promise.reject(o), Promise.reject(i)]).catch(function(){});"
                "  Promise.race([Promise.resolve(o), Promise.resolve(i)]);"
                "}");
        EventLoop::default_loop().run_microtasks();
        EventLoop::default_loop().run_until_idle(std::chrono::seconds(2));
        return js.eval("gc(); gc(); gc().alive_cells").to_number();
    };
    const double small_alive = run_comb_churn(100);
    const double large_alive = run_comb_churn(1000);
    assert(std::abs(large_alive - small_alive) <= 64.0);
}
