// Phase 1823: a sloppy generator or async function with simple parameters
// gets the mapped arguments object of §10.4.4.7, as an ordinary function
// does: a write to arguments[i] is a write to the parameter, and a write to
// the parameter is a write to arguments[i]. `make_arguments_object`
// excluded generators and async functions from the mapping outright, so
// `arguments[0] = 32; yield a` yielded the passed 23 where Node (and
// test262) yield 32. The controls stay unmapped, as the standard says:
// strict functions, functions with non-simple parameters, and methods.
//
// test262 (pinned 2e58f87d8350), whole graded set before/after:
// 42,363 -> 42,365 pass, 2 gained, 0 lost —
// language/expressions/yield/formal-parameters-after-reassignment-non-strict
// and language/statements/async-function/evaluation-mapped-arguments.
TEST(mapped_arguments_reach_generators_and_async_functions) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    // ---- a generator's parameters are mapped both ways ---------------------
    {
        js.eval(R"JS(
            var failures = [];
            function check(label, fn) {
                try { if (fn() !== true) failures.push(label); }
                catch (e) { failures.push(label + ': threw ' + (e && e.message)); }
            }
            check('generator arguments write reaches the parameter', () => {
                function* g(a, b, c, d) {
                    arguments[0] = 32; arguments[1] = 54; arguments[2] = 333;
                    yield a; yield b; yield c; yield d;
                }
                var it = g(23, 45, 33);
                var seq = [];
                for (var i = 0; i < 5; i++) { var r = it.next(); seq.push(String(r.value)); }
                return seq.join(',') === '32,54,333,undefined,undefined';
            });
            check('generator parameter write reaches arguments', () => {
                function* g(a) { a = 99; yield arguments[0]; }
                return g(1).next().value === 99;
            });
            check('a duplicate parameter maps its last place only', () => {
                function* g(a, a) { arguments[0] = 1; arguments[1] = 2; yield a; }
                return g(10, 20).next().value === 2;
            });
            failures.length === 0 ? "ok" : failures.join("; ");
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1823 generator failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ---- an async function's parameters are mapped both ways ---------------
    // The body runs up to its first await synchronously, so the recorded
    // pair is complete before the call returns its promise.
    {
        js.eval(R"JS(
            var failures = [];
            var seen = [];
            async function foo(a) {
                arguments[0] = 2; seen.push(a);
                a = 3; seen.push(arguments[0]);
            }
            foo(1);
            if (seen.join(',') !== '2,3') failures.push('async mapped: ' + seen.join(','));
            failures.length === 0 ? "ok" : failures.join("; ");
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1823 async failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ---- the controls stay unmapped -----------------------------------------
    {
        js.eval(R"JS(
            var failures = [];
            function check(label, fn) {
                try { if (fn() !== true) failures.push(label); }
                catch (e) { failures.push(label + ': threw ' + (e && e.message)); }
            }
            check('strict generator is unmapped', () => {
                function* g(a) { 'use strict'; arguments[0] = 9; yield a; }
                return g(1).next().value === 1;
            });
            check('non-simple generator is unmapped', () => {
                function* g(a, b = 2) { arguments[0] = 9; yield a; }
                return g(1).next().value === 1;
            });
            check('method is unmapped', () => {
                var o = { m(a) { arguments[0] = 9; return a; } };
                return o.m(1) === 1;
            });
            check('ordinary function stays mapped', () => {
                function f(a) { arguments[0] = 5; return a; }
                return f(1) === 5;
            });
            failures.length === 0 ? "ok" : failures.join("; ");
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1823 control failures:\n" << failed << "\n";
        assert(failed.empty());
    }
}
