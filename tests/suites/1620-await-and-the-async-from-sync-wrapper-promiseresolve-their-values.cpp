// Phase 1620, finding 1620: Await and AsyncFromSyncIteratorContinuation
// PromiseResolve their values.
//
// Both adopted promises through the engine-internal to_promise, which
// returns a native promise's own state without reading its
// `constructor`. §27.2.1.4 PromiseResolve reads it: in the wrapper's
// continuation an abrupt read (a poisoned getter) closes the sync
// iterator and rejects with the original reason; in Await it throws at
// the await point, catchable by the async function's own try. And
// for await over a sync iterable skipped CreateAsyncFromSyncIterator
// altogether, awaiting each value once where the spec awaits twice
// (wrapper continuation, then the loop's Await) — the tick log in
// pinned test262 counts the difference. The first two cases are also
// probed synchronously against Chromium 158: the getter and the sync
// iterator's `return` fire inside the wrapper's next() call there.
TEST(await_and_the_async_from_sync_wrapper_promiseresolve_their_values) {
    using namespace litebird;
    TestPage page;
    JsValue early = page.js.eval(R"JS(
var settled = {};
(function () {
    var failures = [];
    function check(name, fn) {
        try { if (fn() !== true) failures.push(name); }
        catch (e) { failures.push(name + ': ' + (e && e.message || e)); }
    }
    function poisoned(tag) {
        var err = { tag: tag };
        var p = Promise.resolve('FAIL');
        Object.defineProperty(p, 'constructor', { get() { throw err; } });
        return { err: err, promise: p };
    }

    // (1) Continuation abrupt: rejects with the getter's error (same
    // object) and closes the sync iterator exactly once.
    var a = poisoned('continuation');
    var aRet = 0;
    var aSync = {
        next() { return { value: a.promise, done: false }; },
        return() { aRet++; return { done: true }; }
    };
    async function* agA() { yield* { [Symbol.iterator]() { return aSync; } }; }
    var aState = 'pending';
    agA().next().then(function () { aState = 'fulfilled'; },
                      function (e) { aState = e; });

    // (2) A well-behaved promise's constructor is read exactly once by
    // the continuation, and its value arrives unwrapped.
    var bCalls = 0;
    var bPromise = Promise.resolve(7);
    Object.defineProperty(bPromise, 'constructor', {
        get() { bCalls++; return Promise; }
    });
    var bSync = {
        next() { return { value: bPromise, done: false }; }
    };
    async function* agB() { yield* { [Symbol.iterator]() { return bSync; } }; }
    var bValue = null;
    agB().next().then(function (r) { bValue = r.value; });

    // (3) Await abrupt: throws at the await, into the function's catch,
    // with the getter's error itself.
    var c = poisoned('await');
    var cCaught = null;
    async function fC() {
        try { await c.promise; } catch (e) { cCaught = e; }
    }
    fC();

    // (4) Await of a well-behaved promise reads its constructor once.
    var dCalls = 0;
    var dPromise = Promise.resolve(9);
    Object.defineProperty(dPromise, 'constructor', {
        get() { dCalls++; return Promise; }
    });
    var dValue = null;
    async function fD() { dValue = await dPromise; }
    fD();

    // (5) Wrapper throw with no sync `throw`: the close is an
    // IteratorClose whose abrupt (a throwing `return` getter) rejects
    // with that error, not with the missing-throw TypeError.
    var eErr = { tag: 'close' };
    var eGets = 0;
    var eSync = { next() { return { value: 1, done: false }; } };
    Object.defineProperty(eSync, 'return', { get() { eGets++; throw eErr; } });
    async function* agE() { yield* { [Symbol.iterator]() { return eSync; } }; }
    var gE = agE();
    var eRejected = null;
    gE.next().then(function () { return gE.throw(new Error('given')); })
            .then(function () {}, function (e) { eRejected = e; });

    settled.record = function () {
        return {
            a: aState === a.err ? 'same-error' : String(aState),
            aRet: aRet,
            bCalls: bCalls,
            bValue: bValue,
            c: cCaught === c.err ? 'same-error' : String(cCaught),
            dCalls: dCalls,
            dValue: dValue,
            e: eRejected === eErr ? 'same-error' : String(eRejected),
            eGets: eGets,
            failures: failures.join(',')
        };
    };
    return failures.join('\n');
})();
)JS");
    const std::string earlyText = early.to_string();
    if (!earlyText.empty()) std::cerr << earlyText << "\n";
    assert(earlyText.empty());

    EventLoop::default_loop().tick();
    JsValue after = page.js.eval(R"JS(
(function () {
    var r = settled.record();
    return [r.a, r.aRet, r.bCalls, r.bValue, r.c, r.dCalls, r.dValue, r.e, r.eGets, r.failures].join('|');
})();
)JS");
    const std::string got = after.to_string();
    const std::string want = "same-error|1|1|7|same-error|1|9|same-error|1|";
    if (got != want) std::cerr << "1620 settlements: got <" << got << ">\n";
    assert(got == want);

    // (6) The tick log, exactly as pinned test262 counts it for a sync
    // iterable: wrapper continuation PromiseResolve, loop Await
    // PromiseResolve, then the two suspensions per item.
    JsValue ticks = page.js.eval(R"JS(
var tickLog = [];
(function () {
    async function f() {
        var p = Promise.resolve(0);
        tickLog.push('pre');
        for await (var x of [p]) { tickLog.push('loop'); }
        tickLog.push('post');
    }
    Promise.resolve(0)
        .then(() => tickLog.push('tick 1'))
        .then(() => tickLog.push('tick 2'))
        .then(() => tickLog.push('tick 3'))
        .then(() => tickLog.push('tick 4'));
    Object.defineProperty(Promise.prototype, 'constructor', {
        get() { tickLog.push('constructor'); return Promise; },
        configurable: true,
    });
    f();
    return '';
})();
)JS");
    const std::string ticksText = ticks.to_string();
    if (!ticksText.empty()) std::cerr << ticksText << "\n";
    assert(ticksText.empty());
    EventLoop::default_loop().tick();
    JsValue tickAfter = page.js.eval("tickLog.join('|')");
    const std::string tickGot = tickAfter.to_string();
    const std::string tickWant =
        "pre|constructor|constructor|tick 1|tick 2|loop|constructor|tick 3|tick 4|post";
    if (tickGot != tickWant) std::cerr << "1620 tick log: got <" << tickGot << ">\n";
    assert(tickGot == tickWant);
}
