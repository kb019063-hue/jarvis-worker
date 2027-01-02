// Phase 836, finding 836: recycled call environments, pooled argument buffers,
// `ScriptOrModuleScope` duplicate elision, and direct same-interpreter sync
// call dispatch preserve JavaScript function, scope, realm, async/generator,
// exception, recursion, and GC semantics.
TEST(recycled_call_frames_and_direct_dispatch_preserve_semantics) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        var failures = [];
        function check(name, actual, expected) {
            if (actual !== expected) failures.push(name + ': got ' + String(actual) + ', want ' + String(expected));
        }

        // 1. Sequential recycling across 0..5 args (sloppy and strict) without
        //    stale bindings or stale argument values leaking between calls.
        function f0() { return 7; }
        function f1(a) { return a; }
        function f2(a, b) { return a * 10 + b; }
        function f3(a, b, c) { return (a || 0) + (b || 0) + (c || 0); }
        function f5(a, b, c, d, e) { return [a, b, c, d, e].join(','); }
        function strictThis() { "use strict"; return this; }
        function sloppyThis() { return this; }

        var sum = 0;
        for (var i = 0; i < 300; i++) {
            sum += f0() + f1(i) + f2(i % 7, i % 5) + f3(1, i % 3);
        }
        check('f1 missing arg after populated call', f1(), undefined);
        check('f2 missing second arg is NaN', Number.isNaN(f2(4)), true);
        check('f5 populated', f5(1, 2, 3, 4, 5), '1,2,3,4,5');
        check('f5 truncated after populated', f5(9), '9,,,,');
        check('strict bare call this is undefined', strictThis(), undefined);
        check('strict primitive this kept', strictThis.call(42), 42);
        check('sloppy bare call this is global', sloppyThis(), globalThis);
        check('sloppy primitive this boxed', typeof sloppyThis.call(7), 'object');
        check('sloppy primitive this value', Number(sloppyThis.call(7)), 7);
        check('method receiver preserved', ({ v: 19, get() { return this.v; } }).get(), 19);
        check('loop sum finite', sum > 0, true);

        // 2. Duplicate sloppy parameters (guards p1 != p0 on define_fresh).
        function dup2(a, a) { return a; }
        function dup3(a, b, a) { return a + ':' + b; }
        check('dup2 both passed', dup2(1, 2), 2);
        check('dup2 second omitted', dup2(1), undefined);
        check('dup3 keeps last a', dup3(1, 9, 4), '4:9');

        // 3. Parameter named `arguments` and mapped vs unmapped `arguments`
        //    (guards !node.uses_arguments on define_fresh).
        function paramNamedArguments(arguments) { return arguments; }
        function mappedArgs(a, b) {
            arguments[0] = 99;
            b = 50;
            return a + ':' + arguments[1];
        }
        function strictArgs(a, b) {
            "use strict";
            arguments[0] = 99;
            b = 50;
            return a + ':' + arguments[1];
        }
        check('param named arguments', paramNamedArguments(123), 123);
        check('param named arguments omitted', paramNamedArguments(), undefined);
        check('sloppy mapped arguments', mappedArgs(1, 2), '99:50');
        check('strict unmapped arguments', strictArgs(1, 2), '1:2');

        // 4. Escaping closures must never have their frame recycled while alive.
        function makeCounter(seed) {
            var count = seed;
            return function (step) {
                count += step;
                return count;
            };
        }
        var counters = [];
        for (var i = 0; i < 150; i++) counters.push(makeCounter(i * 10));
        // Heavy non-escaping churn to exercise the 64-entry env and args pools.
        for (var i = 0; i < 400; i++) f2(i, i + 1);
        var closuresOk = true;
        for (var i = 0; i < 150; i++) {
            if (counters[i](3) !== i * 10 + 3) closuresOk = false;
            if (counters[i](4) !== i * 10 + 7) closuresOk = false;
        }
        check('150 escaping closures survive pool churn', closuresOk, true);

        // 5. Parameter expressions, hoisted var/function, and lexical body env recycling.
        function defaultSplit(x = 1, read = () => x) {
            var x = 9;
            return read() + ':' + x;
        }
        function lexicalBody(flag) {
            let x = flag ? 10 : 20;
            const y = 5;
            if (flag) {
                let x = 99;
                return x + y;
            }
            return x + y;
        }
        function lexicalTdz() {
            var threw = false;
            try { return beforeInit; } catch (e) { threw = e instanceof ReferenceError; }
            let beforeInit = 1;
            return threw;
        }
        function hoistedInner(a) {
            var r = inner();
            function inner() { return a + 6; }
            return r;
        }
        for (var i = 0; i < 80; i++) {
            if (defaultSplit() !== '1:9') failures.push('defaultSplit failed at ' + i);
            if (lexicalBody(i % 2 === 0) !== (i % 2 === 0 ? 104 : 25)) failures.push('lexicalBody failed at ' + i);
        }
        check('default parameter with override', defaultSplit(7), '7:9');
        check('lexical TDZ fresh on recycled body env 1', lexicalTdz(), true);
        check('lexical TDZ fresh on recycled body env 2', lexicalTdz(), true);
        check('hoisted inner function', hoistedInner(8), 14);

        // 6. Arrows preserve lexical this and arguments across direct dispatch.
        var host = {
            tag: 'ok',
            run: function (x) {
                var a = (y) => this.tag + ':' + arguments[0] + ':' + y;
                var total = '';
                for (var k = 0; k < 20; k++) total = a(k);
                return total;
            }
        };
        check('arrow lexical this and arguments', host.run(5), 'ok:5:19');

        // 7. Thrown exceptions inside body, arg evaluation, and default expressions
        //    keep both pools consistent.
        function mightThrow(x) {
            var local = x * 2;
            if (x < 0) throw new Error('neg:' + local);
            return local;
        }
        function throwArg() { throw new Error('argboom'); }
        function throwDefault(x = throwArg()) { return x; }

        var caught = 0;
        for (var i = 0; i < 100; i++) {
            try { mightThrow(-i - 1); } catch (e) { caught++; }
            try { f2(1, throwArg()); } catch (e) { caught++; }
            try { throwDefault(); } catch (e) { caught++; }
        }
        check('exceptions caught', caught, 300);
        check('call after throws', mightThrow(11), 22);
        check('args pool clean after throws', f3(3, 4, 5), 12);

        // 8. Classes, constructors, derived super(), bound/native/new Function,
        //    deep closure (> 8 hops), self-clearing global, direct eval, with,
        //    optional chaining, and spread arguments.
        class Base {
            baseField = 10;
            constructor(v) { this.v = v; }
        }
        class Derived extends Base {
            childField = 20;
            constructor(v, overrideObj) {
                super(v);
                if (overrideObj) return overrideObj;
            }
        }
        class BadDerived extends Base {
            constructor() {}
        }
        var classNoNewThrew = false;
        try { Base(1); } catch (e) { classNoNewThrew = e instanceof TypeError; }
        check('direct call of class constructor throws TypeError', classNoNewThrew, true);
        var d1 = new Derived(5, null);
        check('derived constructor fields and super', d1.baseField + d1.childField + d1.v, 35);
        var custom = { custom: true };
        check('derived constructor object override', new Derived(5, custom), custom);
        var badDerivedThrew = false;
        try { new BadDerived(); } catch (e) { badDerivedThrew = e instanceof ReferenceError; }
        check('derived constructor without super throws ReferenceError', badDerivedThrew, true);

        var bound = f2.bind(null, 6);
        check('bound function call', bound(3), 63);
        check('native map invoking script function', [1, 2, 3].map(function (n) { return n * n; }).join(','), '1,4,9');
        var dynFn = new Function('a', 'b', 'return a * b + 1;');
        check('new Function call', dynFn(4, 5), 21);

        // 12 nested closures to exceed the 8-hop owns_env fast-path bound.
        function nest(depth, acc) {
            if (depth === 0) return function (x) { return acc + x; };
            var step = depth;
            return (function () { return nest(depth - 1, acc + step); })();
        }
        var deepClosure = nest(12, 0);
        check('deep closure (>8 hops) fallback', deepClosure(100), 178);

        var selfClear = function (n) {
            if (n === 1) selfClear = null;
            return n + 40;
        };
        check('self-overwriting callee survives active call', selfClear(1), 41);
        check('self-overwriting callee cleared', selfClear, null);

        function withDirectEval(runEval) {
            if (runEval) eval('var evalVar = 77;');
            return typeof evalVar;
        }
        check('direct eval creates var inside call', withDirectEval(true), 'number');
        check('direct eval var does not leak to recycled call', withDirectEval(false), 'undefined');

        function usesWith(obj) {
            if (obj) {
                with (obj) { return secret; }
            }
            return typeof secret;
        }
        check('with scope reads property', usesWith({ secret: 88 }), 88);
        check('with scope does not poison next call', usesWith(null), 'undefined');

        var optSide = 0;
        var optMissing = null;
        check('optional chaining null short-circuits', optMissing?.(++optSide), undefined);
        check('optional chaining no side effect', optSide, 0);
        check('optional chaining method call', ({ m(a, b) { return a + b; } })?.m(4, 6), 10);
        check('spread call', f5(1, ...[2, 3, 4], 5), '1,2,3,4,5');

        // 9. Generators survive interleaved sync pool churn without recycling frames.
        function* counterGen(start) {
            var cur = start;
            yield cur++;
            yield cur++;
            return cur;
        }
        var g = counterGen(10);
        check('generator step 1', g.next().value, 10);
        for (var i = 0; i < 200; i++) f2(i, i);
        check('generator step 2 after churn', g.next().value, 11);
        for (var i = 0; i < 200; i++) f2(i, i);
        var gDone = g.next();
        check('generator step 3 value', gDone.value, 12);
        check('generator step 3 done', gDone.done, true);

        // 10. Large scopes (> 16 bindings) and large argument lists (> 16 args)
        //     are not parked over cap and still produce exact values.
        function bigScope(x) {
            var v0 = x, v1 = 1, v2 = 2, v3 = 3, v4 = 4, v5 = 5, v6 = 6, v7 = 7;
            var v8 = 8, v9 = 9, v10 = 10, v11 = 11, v12 = 12, v13 = 13, v14 = 14, v15 = 15;
            var v16 = 16, v17 = 17, v18 = 18, v19 = 19, v20 = 20;
            return v0 + v1 + v2 + v3 + v4 + v5 + v6 + v7 + v8 + v9 + v10 +
                   v11 + v12 + v13 + v14 + v15 + v16 + v17 + v18 + v19 + v20;
        }
        function sumMany() {
            var s = 0;
            for (var i = 0; i < arguments.length; i++) s += arguments[i];
            return s;
        }
        check('bigScope (>16 bindings)', bigScope(100), 310);
        check('sumMany (>16 args)', sumMany(1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22), 253);
        check('small call after big call', f2(3, 4), 34);

        // 11. Async function returning value and rejecting on throwing default.
        var asyncResults = [];
        async function asyncOk(a, b) { return a + b; }
        async function asyncBadDefault(x = throwArg()) { return x; }
        asyncOk(15, 27).then(function (v) { asyncResults.push('ok:' + v); });
        var syncThrew = false;
        try {
            asyncBadDefault().catch(function (e) { asyncResults.push('rej:' + e.message); });
        } catch (e) {
            syncThrew = true;
        }
        check('async throwing default returns rejected promise instead of throwing sync', syncThrew, false);
    )JS");

    EventLoop::default_loop().run_microtasks();
    js.eval(R"JS(
        check('async microtasks resolved', asyncResults.join('|'), 'ok:42|rej:argboom');
    )JS");
    assert(js.eval("failures.join('; ')").to_string().empty());

    // 12. Deep recursion exceeding the 64-entry pool cap and stack-overflow recovery.
    js.eval("function rec(n) { return n === 0 ? 0 : 1 + rec(n - 1); }");
#if defined(__SANITIZE_ADDRESS__)
    assert(js.eval("rec(300)").to_number() == 300);
#else
    assert(js.eval("rec(2000)").to_number() == 2000);
    js.eval(R"JS(
        var overflowCaught = false;
        // Not in tail position on purpose (Phase 1708 made a proper tail
        // call run to completion by design): the overflow recovery this
        // suite pins belongs to the ordinary recursive evaluation.
        function inf(n) { var t = inf(n + 1); return t; }
        try { inf(0); } catch (e) { overflowCaught = e instanceof RangeError; }
        check('overflow caught as RangeError', overflowCaught, true);
        check('post-overflow call works', f2(8, 9), 89);
    )JS");
    assert(js.eval("failures.join('; ')").to_string().empty());
#endif

    // 13. Cross-realm safety: direct dispatch must not hijack a function owned
    //     by another JsInterpreter instance.
    TestPage other_page;
    other_page.js.eval("globalThis.realmTag = 'other';");
    js.eval("globalThis.realmTag = 'main';");
    JsValue foreign_fn = other_page.js.eval("(function () { return this.realmTag + ':' + realmTag; })");
    js.global_env()->define("foreignFn", foreign_fn);
    assert(js.eval("foreignFn()").to_string() == "other:other");

    // 14. ScriptOrModuleScope elision and mismatch (including unwind on throw).
    {
        using Rec = JsInterpreter::ScriptOrModuleRecord;
        assert(!js.active_script_or_module().has_script);
        {
            // Empty on empty stack is elided.
            Rec empty{};
            JsInterpreter::ScriptOrModuleScope s0(js, empty);
            assert(!js.active_script_or_module().has_script);
        }
        Rec a{true, "https://example.test/a.js", false, false};
        Rec a_dup{true, "https://example.test/a.js", false, false};
        Rec a_cred{true, "https://example.test/a.js", true, false};
        Rec b{true, "https://example.test/b.js", false, false};
        {
            JsInterpreter::ScriptOrModuleScope sa(js, a);
            assert(js.active_script_or_module().base_url == "https://example.test/a.js");
            assert(!js.active_script_or_module().include_credentials);
            {
                // Exact duplicate is elided; popping must keep `a`.
                JsInterpreter::ScriptOrModuleScope sa2(js, a_dup);
                assert(js.active_script_or_module().base_url == "https://example.test/a.js");
            }
            assert(js.active_script_or_module().base_url == "https://example.test/a.js");
            {
                // Different flag is NOT elided.
                JsInterpreter::ScriptOrModuleScope sac(js, a_cred);
                assert(js.active_script_or_module().include_credentials);
            }
            assert(!js.active_script_or_module().include_credentials);
            bool threw = false;
            try {
                JsInterpreter::ScriptOrModuleScope sb(js, b);
                assert(js.active_script_or_module().base_url == "https://example.test/b.js");
                throw 1;
            } catch (int) {
                threw = true;
            }
            assert(threw);
            assert(js.active_script_or_module().base_url == "https://example.test/a.js");
        }
        assert(!js.active_script_or_module().has_script);
    }

    // 15. GC churn: pooled environments retain zero GC cells across rounds.
    js.eval(R"JS(
        function makeGarbageCycle(n) {
            var a = { n: n };
            var b = { ref: a };
            a.ref = b;
            var c = function () { return a.n + b.ref.n; };
            return c();
        }
    )JS");
    for (int i = 0; i < 100; ++i) js.eval("makeGarbageCycle(1);");
    const double baseline_alive = js.eval("gc(); gc().alive_cells").to_number();
    for (int round = 0; round < 4; ++round) {
        js.eval("for (var k = 0; k < 200; k++) makeGarbageCycle(k);");
        const double alive = js.eval("gc(); gc().alive_cells").to_number();
        assert(alive == baseline_alive);
    }
}
