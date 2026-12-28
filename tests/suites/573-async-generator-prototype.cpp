// Phase 573, finding 573: %AsyncGeneratorPrototype%, %AsyncIteratorPrototype%,
// AsyncGeneratorFunction, per-async-generator .prototype, and the ECMA-262
// async generator FIFO request queue & resumption semantics.
TEST(async_generator_prototype_and_queue) {
    using namespace litebird;

    // ------------------------------------------------------------------
    // 1. Prototype chain, descriptors, brand checks, queue/execution
    //    semantics, yield/yield*/return/finally, and AsyncGeneratorFunction.
    // ------------------------------------------------------------------
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var failures = [];
            var done = false;

            function record(label, ok) {
                if (ok !== true) failures.push(label + ': returned ' + ok);
            }
            function descEq(obj, key, expected) {
                var d = Object.getOwnPropertyDescriptor(obj, key);
                if (!d) return false;
                return d.writable === expected.writable &&
                       d.enumerable === expected.enumerable &&
                       d.configurable === expected.configurable;
            }
            function throwsSync(Ctor, fn) {
                try {
                    fn();
                    return false;
                } catch (e) {
                    return e instanceof Ctor;
                }
            }
            async function rejectsKind(Ctor, promise) {
                try {
                    await promise;
                    return false;
                } catch (e) {
                    return e instanceof Ctor;
                }
            }

            (async function () {
                try {
                    async function* agf(a, b) {
                        var x = yield a;
                        return x + b;
                    }
                    var ag = agf(10, 5);
                    var AGFP = Object.getPrototypeOf(agf);
                    var AGP = AGFP.prototype;
                    var AGF = AGFP.constructor;
                    var AIP = Object.getPrototypeOf(AGP);

                    async function af() {}
                    var AFP = Object.getPrototypeOf(af);
                    var AF = AFP.constructor;

                    // 1a. Prototype chain & %AsyncIteratorPrototype%
                    record('chain: ag -> agf.prototype -> AGP -> AIP -> Object.prototype',
                        Object.getPrototypeOf(ag) === agf.prototype &&
                        Object.getPrototypeOf(agf.prototype) === AGP &&
                        AIP !== null &&
                        Object.getPrototypeOf(AIP) === Object.prototype &&
                        !(ag instanceof Iterator) &&
                        ag.map === undefined &&
                        ag[Symbol.asyncIterator]() === ag &&
                        AIP[Symbol.asyncIterator]() === AIP);

                    record('%AsyncIteratorPrototype%[Symbol.asyncIterator] metadata & generic return this',
                        descEq(AIP, Symbol.asyncIterator, { writable: true, enumerable: false, configurable: true }) &&
                        AIP[Symbol.asyncIterator].length === 0 &&
                        AIP[Symbol.asyncIterator].name === '[Symbol.asyncIterator]' &&
                        throwsSync(TypeError, function () { new AIP[Symbol.asyncIterator](); }) &&
                        AIP[Symbol.asyncIterator].call(42) === 42 &&
                        AIP[Symbol.asyncIterator].call(null) === null);

                    record('instance and agf.prototype own keys are clean',
                        Object.getOwnPropertyNames(ag).length === 0 &&
                        Object.getOwnPropertySymbols(ag).length === 0 &&
                        Object.getOwnPropertyNames(agf.prototype).length === 0 &&
                        Object.getOwnPropertyNames(agf).join(',') === 'length,name,prototype' &&
                        descEq(agf, 'prototype', { writable: true, enumerable: false, configurable: false }));

                    // 1b. Methods and class async* methods
                    var obj = { async *m(a) { yield a; } };
                    class C {
                        async *m(a) { yield a + 1; }
                        static async *sm(a) { yield a + 2; }
                    }
                    var c = new C();
                    record('async* methods inherit AGFP and own .prototype',
                        Object.getPrototypeOf(obj.m) === AGFP &&
                        Object.getPrototypeOf(obj.m.prototype) === AGP &&
                        Object.getPrototypeOf(obj.m()) === obj.m.prototype &&
                        Object.getPrototypeOf(c.m) === AGFP &&
                        Object.getPrototypeOf(c.m.prototype) === AGP &&
                        Object.getPrototypeOf(C.sm) === AGFP &&
                        Object.getPrototypeOf(C.sm.prototype) === AGP &&
                        (await obj.m(4).next()).value === 4 &&
                        (await c.m(4).next()).value === 5 &&
                        (await C.sm(4).next()).value === 6);

                    // 1c. %AsyncGeneratorPrototype% descriptors
                    record('AGP descriptors, constructor, @@toStringTag, and method metadata',
                        AGP.constructor === AGFP &&
                        descEq(AGP, 'constructor', { writable: false, enumerable: false, configurable: true }) &&
                        AGP[Symbol.toStringTag] === 'AsyncGenerator' &&
                        descEq(AGP, Symbol.toStringTag, { writable: false, enumerable: false, configurable: true }) &&
                        Object.prototype.toString.call(ag) === '[object AsyncGenerator]' &&
                        Object.prototype.toString.call(AGP) === '[object AsyncGenerator]' &&
                        descEq(AGP, 'next', { writable: true, enumerable: false, configurable: true }) &&
                        descEq(AGP, 'return', { writable: true, enumerable: false, configurable: true }) &&
                        descEq(AGP, 'throw', { writable: true, enumerable: false, configurable: true }) &&
                        AGP.next.length === 1 && AGP.next.name === 'next' &&
                        AGP.return.length === 1 && AGP.return.name === 'return' &&
                        AGP.throw.length === 1 && AGP.throw.name === 'throw' &&
                        throwsSync(TypeError, function () { new AGP.next(); }) &&
                        throwsSync(TypeError, function () { new AGP.return(); }) &&
                        throwsSync(TypeError, function () { new AGP.throw(); }) &&
                        throwsSync(TypeError, function () { Reflect.construct(AGP.next, [], Function); }));

                    // 1d. %AsyncGeneratorFunction.prototype%, AsyncGeneratorFunction, AsyncFunction
                    record('AGFP, AGF, AFP, AF descriptors and no stray Symbol.toStringTag string',
                        typeof AGFP === 'object' &&
                        Object.getPrototypeOf(AGFP) === Function.prototype &&
                        Object.getPrototypeOf(AGF) === Function &&
                        AGF.length === 1 && AGF.name === 'AsyncGeneratorFunction' &&
                        AGF.prototype === AGFP &&
                        typeof this.AsyncGeneratorFunction === 'undefined' &&
                        descEq(AGF, 'prototype', { writable: false, enumerable: false, configurable: false }) &&
                        descEq(AGFP, 'constructor', { writable: false, enumerable: false, configurable: true }) &&
                        descEq(AGFP, 'prototype', { writable: false, enumerable: false, configurable: true }) &&
                        descEq(AGFP, Symbol.toStringTag, { writable: false, enumerable: false, configurable: true }) &&
                        AGFP[Symbol.toStringTag] === 'AsyncGeneratorFunction' &&
                        Object.getOwnPropertyNames(AGFP).join(',') === 'prototype,constructor' &&
                        !Object.prototype.hasOwnProperty.call(AGFP, 'Symbol.toStringTag') &&
                        !Object.prototype.hasOwnProperty.call(AFP, 'Symbol.toStringTag') &&
                        Object.getPrototypeOf(AF) === Function &&
                        AF.length === 1 && AF.name === 'AsyncFunction' &&
                        AF.prototype === AFP &&
                        descEq(AF, 'prototype', { writable: false, enumerable: false, configurable: false }) &&
                        descEq(AFP, 'constructor', { writable: false, enumerable: false, configurable: true }));

                    // 1e. Brand checks return rejected Promise (never throw synchronously)
                    function* sgf() { yield 1; }
                    var sg = sgf();
                    var detachedNext = ag.next;
                    var badReceivers = [undefined, null, 42, 'str', {}, [], sg];
                    var brandOk = true;
                    for (var i = 0; i < badReceivers.length; i++) {
                        var r = badReceivers[i];
                        if (!(await rejectsKind(TypeError, AGP.next.call(r)))) { brandOk = false; break; }
                        if (!(await rejectsKind(TypeError, AGP.return.call(r, 1)))) { brandOk = false; break; }
                        if (!(await rejectsKind(TypeError, AGP.throw.call(r, new Error('x'))))) { brandOk = false; break; }
                    }
                    if (!(await rejectsKind(TypeError, detachedNext()))) brandOk = false;
                    // Cross-talk: %GeneratorPrototype%.next rejects async generator synchronously
                    var GP = Object.getPrototypeOf(sgf).prototype;
                    if (!throwsSync(TypeError, function () { GP.next.call(ag); })) brandOk = false;
                    record('brand checks on AGP.next/return/throw & cross-talk refusal', brandOk);

                    // 1f. Custom agf.prototype and non-object fallback
                    async function* cgen() { yield 1; }
                    var custom = { tag: 'custom' };
                    cgen.prototype = custom;
                    var protoOk = Object.getPrototypeOf(cgen()) === custom;
                    var nonObjects = [null, undefined, 42, 'abc', true];
                    for (var j = 0; j < nonObjects.length; j++) {
                        cgen.prototype = nonObjects[j];
                        if (Object.getPrototypeOf(cgen()) !== AGP) { protoOk = false; break; }
                    }
                    record('custom agf.prototype and non-object fallback', protoOk);

                    // 1g. Dynamic AsyncGeneratorFunction & subclassing + validation
                    var dyn = AGF('a', 'b', 'yield await Promise.resolve(a); return b + 1;');
                    var dit = dyn(20, 9);
                    var dr1 = await dit.next();
                    var dr2 = await dit.next();
                    class SubAGF extends AGF {}
                    var sub = new SubAGF('x', 'yield x * 2;');
                    var sit = sub(7);
                    var sr1 = await sit.next();
                    var sr2 = await sit.next();
                    class SubAF extends AF {}
                    var subAf = new SubAF('x', 'return await Promise.resolve(x + 3);');
                    var subAfRes = await subAf(5);

                    function CustomProto() {}
                    var refl = Reflect.construct(AGF, ['k', 'yield k;'], CustomProto);
                    var syntaxBad =
                        throwsSync(SyntaxError, function () { AGF('a =', 'yield 1;'); }) &&
                        throwsSync(SyntaxError, function () { AGF('a', 'yield ('); }) &&
                        throwsSync(SyntaxError, function () { AGF('a = await 1', 'yield a;'); }) &&
                        throwsSync(SyntaxError, function () { AGF('a', 'yield 1; } function evil() {'); });

                    record('AsyncGeneratorFunction & subclassing + validation',
                        Object.getPrototypeOf(dyn) === AGFP &&
                        dr1.value === 20 && dr1.done === false &&
                        dr2.value === 10 && dr2.done === true &&
                        sub instanceof SubAGF && sub instanceof AGF &&
                        typeof sub === 'function' &&
                        Object.getPrototypeOf(sub) === SubAGF.prototype &&
                        sr1.value === 14 && sr1.done === false &&
                        sr2.value === undefined && sr2.done === true &&
                        subAf instanceof SubAF && subAf instanceof AF &&
                        subAfRes === 8 &&
                        Object.getPrototypeOf(refl) === CustomProto.prototype &&
                        (await refl(33).next()).value === 33 &&
                        syntaxBad);

                    // 1h. SuspendedStart return/throw & AwaitingReturn brokenPromise
                    var ran1 = false;
                    async function* gStart1() { ran1 = true; yield 1; }
                    var itStart1 = gStart1();
                    var rStart1 = await itStart1.return(Promise.resolve(77));
                    var rStart1After = await itStart1.next();
                    var ran2 = false;
                    async function* gStart2() { ran2 = true; yield 1; }
                    var itStart2 = gStart2();
                    var threwStart2 = false;
                    try { await itStart2.throw(new RangeError('boom')); } catch (e) { threwStart2 = e instanceof RangeError; }
                    var rStart2After = await itStart2.next();
                    var rStart2Ret = await itStart2.return(88);
                    var threwAfter = false;
                    try { await itStart2.throw(new SyntaxError('after')); } catch (e) { threwAfter = e instanceof SyntaxError; }

                    var brokenPromise = Promise.resolve(1);
                    Object.defineProperty(brokenPromise, 'constructor', {
                        get: function () { throw new RangeError('ctor'); }
                    });
                    async function* gEmpty() {}
                    var emptyIt = gEmpty();
                    emptyIt.next();
                    var brokenCaught = false;
                    try { await emptyIt.return(brokenPromise); } catch (e) { brokenCaught = e instanceof RangeError; }

                    record('SuspendedStart/Completed and brokenPromise return',
                        !ran1 && rStart1.value === 77 && rStart1.done === true &&
                        rStart1After.done === true && rStart1After.value === undefined &&
                        !ran2 && threwStart2 &&
                        rStart2After.done === true && rStart2Ret.value === 88 && rStart2Ret.done === true &&
                        threwAfter && brokenCaught);

                    // 1i. Concurrent FIFO request queue & re-entrancy while Executing
                    async function* qGen() {
                        yield await Promise.resolve(1);
                        yield await Promise.resolve(2);
                        return 3;
                    }
                    var qIt = qGen();
                    var p1 = qIt.next();
                    var p2 = qIt.next();
                    var p3 = qIt.next();
                    var p4 = qIt.next();
                    var qRes = await Promise.all([p1, p2, p3, p4]);
                    record('FIFO queued requests settle in order',
                        qRes[0].value === 1 && qRes[0].done === false &&
                        qRes[1].value === 2 && qRes[1].done === false &&
                        qRes[2].value === 3 && qRes[2].done === true &&
                        qRes[3].value === undefined && qRes[3].done === true);

                    var reIt;
                    var reP2;
                    async function* reGen() {
                        reP2 = reIt.next();
                        yield 'first';
                        yield 'second';
                    }
                    reIt = reGen();
                    var reP1 = reIt.next();
                    var reArr = await Promise.all([reP1, reP2]);
                    record('re-entrant next while Executing queues cleanly',
                        reArr[0].value === 'first' && reArr[1].value === 'second');

                    // 1j. yield*, yield rejection, finally override, nullish return,
                    //     and sync helpers + unscopables inside async function*
                    async function* yRej() {
                        try {
                            yield Promise.reject('bad');
                        } catch (e) {
                            yield 'caught:' + e;
                        }
                    }
                    var yr = await yRej().next();

                    async function* finOverride() {
                        try {
                            yield 10;
                        } finally {
                            return await Promise.resolve(99);
                        }
                    }
                    var finIt = finOverride();
                    var f1 = await finIt.next();
                    var f2 = await finIt.return(45);

                    var log = [];
                    async function* nullReturnDelegator() {
                        var inner = {
                            [Symbol.asyncIterator]: function () { return this; },
                            next: function () { return { value: 1, done: false }; }
                        };
                        yield* inner;
                    }
                    var nrd = nullReturnDelegator();
                    var n1 = await nrd.next();
                    var n2 = await nrd.return(Promise.resolve(55));

                    function syncHelper(a) {
                        var arr = [1, 2];
                        with (arr) {
                            if (typeof find !== 'undefined') return 'bad';
                            return typeof slice === 'function' ? 'ok:' + a : 'missing-slice';
                        }
                    }
                    async function* withSyncHelpers() {
                        yield syncHelper(7);
                        return syncHelper(8);
                    }
                    var ws = withSyncHelpers();
                    var ws1 = await ws.next();
                    var ws2 = await ws.next();

                    var collected = [];
                    async function* stream() {
                        yield 10;
                        yield await Promise.resolve(20);
                        yield 30;
                    }
                    for await (var item of stream()) collected.push(item);

                    record('yield rejection, finally override, nullish yield* return, sync helper & for-await',
                        yr.value === 'caught:bad' && yr.done === false &&
                        f1.value === 10 && f1.done === false &&
                        f2.value === 99 && f2.done === true &&
                        n1.value === 1 && n1.done === false &&
                        n2.value === 55 && n2.done === true &&
                        ws1.value === 'ok:7' && ws1.done === false &&
                        ws2.value === 'ok:8' && ws2.done === true &&
                        collected.join(',') === '10,20,30');

                    // Consume initial `ag` generator to completion as well
                    var ag1 = await ag.next();
                    var ag2 = await ag.next(30);
                    record('initial ag completes to 35',
                        ag1.value === 10 && ag1.done === false &&
                        ag2.value === 35 && ag2.done === true);
                } catch (e) {
                    failures.push('top-level exception: ' + (e && e.stack ? e.stack : e));
                }
                done = true;
            })();
        )JS");
        const auto start = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - start < std::chrono::seconds(5)) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            if (js.eval("done").is_truthy()) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        assert(js.eval("done").is_truthy());
        JsValue failures = js.eval("failures");
        JsValue count = failures.get_property("length");
        if (count.to_number() != 0.0) {
            for (int i = 0; i < static_cast<int>(count.to_number()); ++i) {
                std::cerr << "573 failure: " << failures.get_property(std::to_string(i)).to_string() << "\n";
            }
        }
        assert(count.to_number() == 0.0);
    }

    // ------------------------------------------------------------------
    // 2. Deleting %AsyncGeneratorFunction.prototype%.prototype does not
    //    unroot %AsyncGeneratorPrototype% across GC.
    // ------------------------------------------------------------------
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            async function* base() { yield 1; }
            var AGFP = Object.getPrototypeOf(base);
            var AGP = AGFP.prototype;
            var okBefore = Object.getPrototypeOf(base.prototype) === AGP;
            delete AGFP.prototype;
        )JS");
        Heap::default_heap().collect_garbage({});
        js.eval(R"JS(
            async function* after() { yield 2; }
            var okAfter = Object.prototype.toString.call(after()) === '[object AsyncGenerator]' &&
                          typeof after().next === 'function';
        )JS");
        assert(js.eval("okBefore && okAfter").is_truthy());
    }

    // ------------------------------------------------------------------
    // 3. Worker realm builds an independent %AsyncGeneratorPrototype% and
    //    %AsyncIteratorPrototype% and runs async generators cleanly.
    // ------------------------------------------------------------------
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var workerDone = null;
            var src = [
                '(async function () {',
                '  async function* g() { yield 2; yield await Promise.resolve(4); return 6; }',
                '  var iter = g();',
                '  var AGFP = Object.getPrototypeOf(g);',
                '  var AGP = AGFP.prototype;',
                '  var AIP = Object.getPrototypeOf(AGP);',
                '  var vals = [];',
                '  for await (var v of iter) vals.push(v);',
                '  var ok = Object.getPrototypeOf(g.prototype) === AGP &&',
                '           Object.getPrototypeOf(AIP) === Object.prototype &&',
                '           typeof AIP[Symbol.asyncIterator] === "function" &&',
                '           vals.join(",") === "2,4";',
                '  postMessage(ok ? "ok" : "bad");',
                '})();'
            ].join('\n');
            var w = new Worker('data:text/javascript,' + encodeURIComponent(src));
            w.onmessage = function (e) { workerDone = e.data; };
            w.onerror = function (e) { workerDone = 'ERR:' + e.message; };
        )JS");
        const auto start = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - start < std::chrono::seconds(5)) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            if (js.eval("workerDone !== null").is_truthy()) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        assert(js.eval("workerDone").to_string() == "ok");
        js.eval("w.terminate();");
        WorkerObject::shutdown_all_workers();
    }

    // ------------------------------------------------------------------
    // 4. GC reclaims cycles across suspended/advanced/queued async
    //    generators and custom prototypes without leaking cells.
    // ------------------------------------------------------------------
    auto alive_now = []() {
        return Heap::default_heap().collect_garbage({}).alive_cells;
    };
    alive_now();
    const size_t baseline = alive_now();
    {
        JsInterpreter js;
        js.eval(R"JS(
            for (var i = 0; i < 300; i++) {
                async function* ag(x) {
                    var box = { x: x };
                    var y = yield box;
                    return y;
                }
                var custom = { fn: ag };
                ag.prototype = custom;
                var iter = ag(i);
                custom.iter = iter;
                if (i % 3 === 0) iter.next();
                else if (i % 3 === 1) { iter.next(); iter.next(); }
                else iter.return(i);
            }
        )JS");
        EventLoop::default_loop().tick();
        EventLoop::default_loop().run_microtasks();
    }
    const size_t after = alive_now();
    if (after != baseline) {
        std::cerr << "Async generator cycle delta: baseline=" << baseline << " after=" << after << "\n";
    }
    assert(after == baseline);
}
