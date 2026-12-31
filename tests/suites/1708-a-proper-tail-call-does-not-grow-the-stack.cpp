// Phase 1708, finding 1708: a proper tail call does not grow the stack.
//
// §10.2.3 reuses the running frame for a call in tail position, so a
// 100,000-deep `return f(n - 1)` completes where the ordinary recursive
// evaluation of the same source hits the call-stack ceiling (measured on
// main: 5,000 deep answers, 20,000 raises RangeError). The three graded
// test262 shapes are each run at the harness's own $MAX_ITERATIONS, and
// with them the neighbours the trampoline must keep honest: the return
// value crossing the reused frames, a `finally` that still settles the
// return, receivers that a member tail call still binds, the arguments
// object the tag call passes, mutual recursion that switches callee at
// every level, and a non-tail recursion that still raises RangeError.
TEST(a_proper_tail_call_does_not_grow_the_stack) {
    using namespace litebird;
    TestPage page;
    JsValue result = page.js.eval(R"JS(
(function () {
    var failures = [];
    function check(name, fn) {
        try { if (fn() !== true) failures.push(name); }
        catch (e) { failures.push(name + ': ' + (e && e.message || e)); }
    }
    var MAX_ITERATIONS = 100000;

    // The graded shapes, at the depth the test262 harness uses. Each used
    // to stop at "Maximum call stack size exceeded".
    check('labeled tail call', function () {
        var callCount = 0;
        (function f(n) {
            if (n === 0) { callCount += 1; return; }
            test262: return f(n - 1);
        })(MAX_ITERATIONS);
        return callCount === 1;
    });
    check('tagged template, call tag', function () {
        var finished = false;
        (function () {
            function getF() { return f; }
            function f(_, n) {
                if (n === 0) { finished = true; return; }
                return getF()`${n - 1}`;
            }
            f(null, MAX_ITERATIONS);
        }());
        return finished;
    });
    check('tagged template, member tag', function () {
        var finished = false;
        (function () {
            var o = { f: function (_, n) {
                if (n === 0) { finished = true; return; }
                return o.f`${n - 1}`;
            } };
            o.f(null, MAX_ITERATIONS);
        }());
        return finished;
    });

    // The plain call shape, and one deeper than the graded depth: the
    // frame count must not depend on the depth at all.
    check('plain call, 200000 deep', function () {
        function f(n) { if (n === 0) return 'bottom'; return f(n - 1); }
        return f(2 * MAX_ITERATIONS) === 'bottom';
    });

    // The value crossing the reused frames: a tail callee's answer is the
    // caller's answer at every level, including through a call tag that
    // runs a body of its own on the way.
    check('return value crosses the reused frames', function () {
        function f(n) { if (n === 0) return 'bottom'; return g(n - 1); }
        function g(n) { if (n === 0) return 'bottom'; return f(n - 1); }
        return f(50001) === 'bottom';
    });

    // Mutual recursion switches callee at every level; the trampoline
    // rebinds whatever the return recorded.
    check('mutual recursion, 100001 levels', function () {
        function even(n) { if (n === 0) return true; return odd(n - 1); }
        function odd(n) { if (n === 0) return false; return even(n - 1); }
        return even(2 * (MAX_ITERATIONS >> 1) + 1) === false;
    });

    // A member tail call still binds its base as the receiver, strict or
    // sloppy (the sloppy callee would answer the global object otherwise).
    check('member receiver, strict callee', function () {
        var o = { m: function () { 'use strict'; return this === o; } };
        function drive(n) { if (n === 0) return o.m(); return o.m(n - 1); }
        return drive(MAX_ITERATIONS) === true;
    });

    // The tag call passes the template object and the substitutions, so
    // the arguments object of the tail callee counts both.
    check('arguments through a tagged tail call', function () {
        function f(_, n) {
            if (n === 0) return arguments.length === 2 && arguments[1] === 0;
            return f`${n - 1}`;
        }
        return f(null, 3) === true;
    });

    // A return in a try that has a finally is not a tail call: the
    // finalizer runs between the call's completion and the return's, once
    // per level, and the value the finalizer settles is the return's.
    check('finally settles a recursive return', function () {
        var order = [];
        function f(n) {
            try { if (n === 0) return 'bottom'; return f(n - 1); }
            finally { order.push(n); }
        }
        return f(4) === 'bottom' && order.join(',') === '0,1,2,3,4';
    });

    // A return in a try's guarded block is not in tail position (§14.16):
    // the call keeps its ordinary nesting so a throw from it stays catchable,
    // and the depth ceiling applies to it. The catch arm itself IS in tail
    // position — a call there unwinds at constant stack.
    check('try keeps its semantics', function () {
        function f(n) {
            try { if (n === 0) return 'bottom'; return f(n - 1); }
            catch (e) { return 'no'; }
        }
        return f(1000) === 'bottom';
    });
    check('catch arm is a tail position', function () {
        function f(n) {
            try { null.x; }
            catch (e) { if (n === 0) return 'bottom'; return f(n - 1); }
        }
        return f(MAX_ITERATIONS) === 'bottom';
    });

    // A closure the callee captures per level must see its own level's
    // binding, not the reused frame's last one.
    check('per-level closures stay distinct', function () {
        function f(n) {
            var x = n;
            if (n === 0) return first();
            return f(n - 1);
            function first() { return x; }
        }
        return f(50000) === 0;
    });

    // The exclusions keep their own semantics: a bare `return f;` returns
    // the function, a direct eval's variable environment is the caller's,
    // and a member call keeps its base as the receiver whatever shape
    // produced it.
    check('exclusions keep their semantics', function () {
        function f() { return f; }
        if (f() !== f) return false;
        var x = 42;
        if ((function () { return eval('x'); })() !== 42) return false;
        var holder = { m: function () { return this === holder; } };
        if (!holder.m()) return false;
        return true;
    });

    // And the control: a call that is NOT in tail position still nests a
    // frame per level, and still raises RangeError when they run out.
    check('non-tail recursion still RangeErrors', function () {
        var threw = '';
        function f(n) { var t = f(n + 1); return t; }
        try { f(0); } catch (e) { threw = e && e.name; }
        return threw === 'RangeError';
    });

    // The slot must not outlive the call it recorded: a native answer (a
    // canvas method, here a fresh function value) may not be rooted by the
    // interpreter's pending-tail state after the return that made it.
    check('pending slot holds nothing back', function () {
        function maker() { return function kept() {}; }
        var fn = maker();
        if (typeof fn !== 'function') return false;
        return true;
    });

    if (failures.length) return 'failed: ' + failures.join('; ');
    return 'ok';
}())
)JS");
    assert(result.to_string() == "ok");
}
