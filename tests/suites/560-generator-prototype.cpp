// Phase 560, finding 560: %GeneratorPrototype% inherits from %IteratorPrototype%,
// hosts shared next/return/throw/@@toStringTag/constructor, sync generator
// functions own .prototype inheriting %GeneratorPrototype%, and
// GeneratorFunction compiles dynamic generators with spec descriptors.
TEST(generator_prototype_and_generator_function) {
    using namespace litebird;

    // ------------------------------------------------------------------
    // 1. Prototype chain, descriptors, brand checks, methods, and
    //    GeneratorFunction dynamic construction & subclassing.
    // ------------------------------------------------------------------
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var failures = [];
            function check(label, fn) {
                try {
                    if (fn() !== true) failures.push(label + ': returned non-true');
                } catch (e) {
                    failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
                }
            }
            function throwsKind(Ctor, fn) {
                try {
                    fn();
                    return false;
                } catch (e) {
                    return e instanceof Ctor;
                }
            }
            function descEq(obj, key, expected) {
                var d = Object.getOwnPropertyDescriptor(obj, key);
                if (!d) return false;
                return d.writable === expected.writable &&
                       d.enumerable === expected.enumerable &&
                       d.configurable === expected.configurable;
            }

            function* gf(a, b) {
                var x = yield a;
                return x + b;
            }
            var g = gf(10, 5);
            var GFP = Object.getPrototypeOf(gf);
            var GP = GFP.prototype;
            var GF = GFP.constructor;

            check('chain: g -> gf.prototype -> GP -> Iterator.prototype', function () {
                return Object.getPrototypeOf(g) === gf.prototype &&
                       Object.getPrototypeOf(gf.prototype) === GP &&
                       Object.getPrototypeOf(GP) === Iterator.prototype &&
                       g instanceof Iterator &&
                       g[Symbol.iterator]() === g;
            });

            check('instance has no own keys or symbols', function () {
                return Object.getOwnPropertyNames(g).length === 0 &&
                       Object.getOwnPropertySymbols(g).length === 0 &&
                       Object.getOwnPropertyNames(gf.prototype).length === 0;
            });

            check('generator function own keys and prototype descriptor', function () {
                return Object.getOwnPropertyNames(gf).join(',') === 'length,name,prototype' &&
                       descEq(gf, 'prototype', { writable: true, enumerable: false, configurable: false });
            });

            check('generator methods also inherit GFP and own .prototype', function () {
                var obj = { *m(a) { yield a; } };
                class C {
                    *m(a) { yield a + 1; }
                    static *sm(a) { yield a + 2; }
                }
                var c = new C();
                return Object.getPrototypeOf(obj.m) === GFP &&
                       Object.getPrototypeOf(obj.m.prototype) === GP &&
                       Object.getPrototypeOf(obj.m()) === obj.m.prototype &&
                       Object.getPrototypeOf(c.m) === GFP &&
                       Object.getPrototypeOf(c.m.prototype) === GP &&
                       Object.getPrototypeOf(C.sm) === GFP &&
                       Object.getPrototypeOf(C.sm.prototype) === GP &&
                       obj.m(4).next().value === 4 &&
                       c.m(4).next().value === 5 &&
                       C.sm(4).next().value === 6;
            });

            check('GP descriptors, constructor, @@toStringTag, and method metadata', function () {
                return GP.constructor === GFP &&
                       descEq(GP, 'constructor', { writable: false, enumerable: false, configurable: true }) &&
                       GP[Symbol.toStringTag] === 'Generator' &&
                       descEq(GP, Symbol.toStringTag, { writable: false, enumerable: false, configurable: true }) &&
                       Object.prototype.toString.call(g) === '[object Generator]' &&
                       Object.prototype.toString.call(GP) === '[object Generator]' &&
                       descEq(GP, 'next', { writable: true, enumerable: false, configurable: true }) &&
                       descEq(GP, 'return', { writable: true, enumerable: false, configurable: true }) &&
                       descEq(GP, 'throw', { writable: true, enumerable: false, configurable: true }) &&
                       GP.next.length === 1 && GP.next.name === 'next' &&
                       GP.return.length === 1 && GP.return.name === 'return' &&
                       GP.throw.length === 1 && GP.throw.name === 'throw' &&
                       throwsKind(TypeError, function () { new GP.next(); }) &&
                       throwsKind(TypeError, function () { new GP.return(); }) &&
                       throwsKind(TypeError, function () { new GP.throw(); }) &&
                       throwsKind(TypeError, function () { Reflect.construct(GP.next, [], Function); });
            });

            check('GFP and GF descriptors and inheritance', function () {
                return Object.getPrototypeOf(GF) === Function &&
                       GF.length === 1 && GF.name === 'GeneratorFunction' &&
                       GF.prototype === GFP &&
                       descEq(GF, 'prototype', { writable: false, enumerable: false, configurable: false }) &&
                       descEq(GFP, 'constructor', { writable: false, enumerable: false, configurable: true }) &&
                       descEq(GFP, 'prototype', { writable: false, enumerable: false, configurable: true }) &&
                       Object.getOwnPropertyNames(GFP).join(',') === 'prototype,constructor';
            });

            check('brand checks on GP.next/return/throw including extracted & async generator', function () {
                async function* agf() { yield 1; }
                var ag = agf();
                var detachedNext = g.next;
                var badReceivers = [undefined, null, 42, 'str', {}, [], ag];
                for (var i = 0; i < badReceivers.length; i++) {
                    var r = badReceivers[i];
                    if (!throwsKind(TypeError, function () { GP.next.call(r); })) return false;
                    if (!throwsKind(TypeError, function () { GP.return.call(r, 1); })) return false;
                    if (!throwsKind(TypeError, function () { GP.throw.call(r, new Error('x')); })) return false;
                }
                return throwsKind(TypeError, function () { detachedNext(); });
            });

            check('running generator refuses re-entrant next/return/throw', function () {
                var gen;
                function* reenter(kind) {
                    if (kind === 'next') gen.next();
                    if (kind === 'return') gen.return(1);
                    if (kind === 'throw') gen.throw(new Error('x'));
                }
                var kinds = ['next', 'return', 'throw'];
                for (var i = 0; i < kinds.length; i++) {
                    gen = reenter(kinds[i]);
                    if (!throwsKind(TypeError, function () { gen.next(); })) return false;
                }
                return true;
            });

            check('suspendedStart and completed next/return/throw', function () {
                var ran1 = false;
                function* g1() { ran1 = true; yield 1; }
                var it1 = g1();
                var r1 = it1.return(77);
                if (ran1 || r1.value !== 77 || r1.done !== true) return false;
                if (it1.next().done !== true || it1.next().value !== undefined) return false;

                var ran2 = false;
                function* g2() { ran2 = true; yield 1; }
                var it2 = g2();
                if (!throwsKind(RangeError, function () { it2.throw(new RangeError('boom')); }) || ran2) {
                    return false;
                }
                if (it2.next().done !== true || it2.return(88).value !== 88) return false;
                return throwsKind(SyntaxError, function () { it2.throw(new SyntaxError('after')); });
            });

            check('try-finally return override inside suspended generator', function () {
                var obj = { foo: 'unchanged' };
                function* g1() {
                    try {
                        obj.foo = yield;
                    } finally {
                        return 1;
                    }
                }
                var it1 = g1();
                it1.next();
                var r1 = it1.return(45);
                if (obj.foo !== 'unchanged' || r1.value !== 1 || r1.done !== true) return false;

                function* g2() {
                    while (true) {
                        try {
                            yield 10;
                        } finally {
                            break;
                        }
                    }
                    return 99;
                }
                var it2 = g2();
                it2.next();
                var r2 = it2.return(45);
                return r2.value === 99 && r2.done === true;
            });

            check('custom gf.prototype and non-object fallback', function () {
                function* cgen() { yield 1; }
                var custom = { tag: 'custom' };
                cgen.prototype = custom;
                if (Object.getPrototypeOf(cgen()) !== custom) return false;
                var nonObjects = [null, undefined, 42, 'abc', true];
                for (var i = 0; i < nonObjects.length; i++) {
                    cgen.prototype = nonObjects[i];
                    if (Object.getPrototypeOf(cgen()) !== GP) return false;
                }
                return true;
            });

            check('Object.prototype.value setter does not interfere with step result', function () {
                Object.defineProperty(Object.prototype, 'value', {
                    configurable: true,
                    set: function () { throw new Error('value setter invoked'); }
                });
                try {
                    function* gVal() { yield 42; return 99; }
                    var it = gVal();
                    var a = it.next();
                    var b = it.next();
                    var c = it.return(7);
                    return a.value === 42 && a.done === false &&
                           b.value === 99 && b.done === true &&
                           c.value === 7 && c.done === true;
                } finally {
                    delete Object.prototype.value;
                }
            });

            check('ES2025 Iterator.prototype helpers on generators', function () {
                var closed = 0;
                function* seq() {
                    try {
                        for (var i = 1; i <= 10; i++) yield i;
                    } finally {
                        closed++;
                    }
                }
                var arr = seq().filter(function (x) { return x % 2 === 0; })
                               .map(function (x) { return x * 10; })
                               .take(2)
                               .toArray();
                return arr.join(',') === '20,40' && closed === 1;
            });

            check('GeneratorFunction dynamic construction, validation, and subclassing', function () {
                if (typeof GeneratorFunction !== 'undefined') return false;
                var f0 = GF();
                var f1 = GF('yield 11');
                var f2 = new GF('a', 'b', 'yield a + b; return a * b;');
                if (!(f0 instanceof GF) || !(f1 instanceof GF) || !(f2 instanceof GF)) return false;
                if (f0.name !== 'anonymous' || f0.length !== 0 || f2.length !== 2) return false;
                if (f0.hasOwnProperty('caller') || f0.hasOwnProperty('arguments')) return false;
                if (!throwsKind(TypeError, function () { return f0.caller; })) return false;
                if (!throwsKind(TypeError, function () { return f0.arguments; })) return false;
                if (!throwsKind(TypeError, function () { new f0(); })) return false;

                var it2 = f2(3, 4);
                if (it2.next().value !== 7 || it2.next().value !== 12) return false;
                if (Object.getPrototypeOf(f2.prototype) !== GP) return false;

                if (!throwsKind(SyntaxError, function () { GF('x = yield', ''); })) return false;
                if (GF('x = yield')().next().value !== undefined) return false;
                if (!throwsKind(SyntaxError, function () { GF('a) { } (function* () {', 'yield 1'); })) return false;
                if (!throwsKind(SyntaxError, function () { GF('a', '}) + (function* () {'); })) return false;

                class SubGF extends GF {}
                var sg = new SubGF('x', 'yield x + 1');
                return Object.getPrototypeOf(sg) === SubGF.prototype &&
                       sg instanceof SubGF &&
                       sg instanceof GF &&
                       Object.getPrototypeOf(sg.prototype) === GP &&
                       sg(41).next().value === 42;
            });

            check('deleting GFP.prototype and GC keeps GP alive', function () {
                if (delete GFP.prototype !== true || GFP.prototype !== undefined) return false;
                gc();
                gc();
                function* afterDelete() { yield 123; }
                return Object.getPrototypeOf(afterDelete.prototype) === GP &&
                       afterDelete().next().value === 123 &&
                       afterDelete().filter(function (x) { return x > 0; }).toArray().join(',') === '123';
            });
        )JS");
        const JsValue failures = js.eval("failures");
        const JsValue count = failures.get_property("length");
        if (count.to_number() != 0.0) {
            for (size_t i = 0; i < static_cast<size_t>(count.to_number()); ++i) {
                std::cerr << "560 failure: " << failures.get_property(std::to_string(i)).to_string() << "\n";
            }
        }
        assert(count.to_number() == 0.0);
    }

    // ------------------------------------------------------------------
    // 2. Worker realm builds an independent %GeneratorPrototype%, and GC
    //    reclaims cycles through generator objects and custom prototypes.
    // ------------------------------------------------------------------
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var workerDone = null;
            var src = [
                'function* g() { yield 2; yield 4; yield 6; }',
                'var iter = g();',
                'var GFP = Object.getPrototypeOf(g);',
                'var GP = GFP.prototype;',
                'var ok = Object.getPrototypeOf(iter) === g.prototype &&',
                '         Object.getPrototypeOf(g.prototype) === GP &&',
                '         Object.getPrototypeOf(GP) === Iterator.prototype &&',
                '         iter.map(function (x) { return x + 1; }).toArray().join(",") === "3,5,7";',
                'postMessage(ok ? "ok" : "bad");'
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

    auto alive_now = []() {
        return Heap::default_heap().collect_garbage({}).alive_cells;
    };
    alive_now();
    const size_t baseline = alive_now();
    {
        JsInterpreter js;
        js.eval(R"JS(
            for (var i = 0; i < 400; i++) {
                function* g(x) {
                    var box = { x: x, self: null };
                    var y = yield box;
                    return y;
                }
                var custom = { fn: g };
                g.prototype = custom;
                var iter = g(i);
                custom.iter = iter;
                if (i % 2 === 0) iter.next();
            }
        )JS");
    }
    const size_t after = alive_now();
    if (after != baseline) {
        std::cerr << "Generator cycle delta: baseline=" << baseline << " after=" << after << "\n";
    }
    assert(after == baseline);
}
