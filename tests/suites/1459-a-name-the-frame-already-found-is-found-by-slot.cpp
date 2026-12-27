// Phase 1459, finding 1459: an identifier that already resolved to a call
// frame's own binding answers by slot — the AST node keeps the frame owner
// and the slot index it resolved to, the evaluator honours the hint when the
// running environment still is that frame, and falls back to the chain walk
// (recapturing) on any mismatch. Every way a hint could point at the wrong
// binding answers as the walk answers: the pooled frame taken by another
// function, a sloppy `eval` that appends bindings after the planned region, a
// `delete` of one of them, a closure that outlives its call, a `with` object
// that shadows an outer name but never the frame's own, TDZ and `const` read
// live from the binding, and a chain hit in an enclosing scope is never
// captured as if it were this frame's slot.
TEST(a_name_the_frame_already_found_is_found_by_slot) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        var failures = [];
        function check(name, actual, expected) {
            var ok = actual === expected;
            if (!ok) failures.push(name + ': got ' + String(actual) + ', want ' + String(expected));
        }

        // 1. The hint pays on the second call and stays right: reads, updates,
        //    plain and compound writes, a callee, in every argument shape.
        function loop(n) { var s = 0; for (var i = 0; i < n; i++) s += i; return s; }
        check('loop sums', loop(10), 45);
        check('loop sums again', loop(10), 45);
        check('loop zero', loop(0), 0);
        check('loop long', loop(1000), 499500);
        function assign(a) { var x = 0; x = a; x += 2; x -= 1; x *= 3; return x; }
        check('assign chain', assign(4), 15);
        check('assign chain again', assign(4), 15);
        function callee() { return 41; }
        function caller() { return callee() + 1; }
        check('callee via slot', caller(), 42);
        check('callee via slot again', caller(), 42);
        function paramw(a) { a = a + 1; var b = a; b++; return a + b; }
        check('param written then read', paramw(5), 13);
        check('param written then read again', paramw(5), 13);

        // 2. The pooled frame taken by another function between calls: a hint
        //    captured in f must not answer inside g's frame (its slots are
        //    another shape entirely), and both keep answering their own names.
        function f() { var alpha = 1; alpha++; return alpha; }
        function g(p, q) { var beta = p * 10; beta += q; return beta; }
        var pooled = 0;
        for (var i = 0; i < 50; i++) { pooled += f(); pooled += g(i, 2); }
        check('interleaved frames', pooled, 12450);
        check('f after g', f(), 2);
        check('g after f', g(3, 4), 34);

        // 3. A sloppy `eval` appends bindings after the planned region and a
        //    `delete` takes one away: the planned slots never move, so reads
        //    and writes through the hint stay the name's own, and the appended
        //    names resolve as the walk answers them.
        function ev(x) {
            var a = x;
            eval("var appended = 9;");
            var b = a + appended;
            eval("var deleteMe = 1;");
            delete deleteMe;
            return b + (typeof deleteMe === 'undefined' ? 100 : 0);
        }
        check('eval appends and deletes', ev(1), 110);
        check('eval appends and deletes again', ev(2), 111);
        check('eval third call', ev(3), 112);

        // 4. A closure keeps its frame's binding alive past the call: the
        //    hint's slot must read the closure's own binding, not whatever the
        //    recycled frame now holds in that place.
        function makeCounter() {
            var count = 0;
            return function step() { count += 1; return count; };
        }
        var c1 = makeCounter();
        var c2 = makeCounter();
        var churn = [];
        for (var i = 0; i < 40; i++) churn.push(makeCounter());
        check('closure counter', c1(), 1);
        check('closure counter', c1(), 2);
        check('second closure independent', c2(), 1);
        for (var i = 0; i < 40; i++) churn[i]();
        check('c1 survives churn', c1(), 3);
        check('c2 survives churn', c2(), 2);
        for (var i = 0; i < 300; i++) { f(); g(i % 7, 1); loop(3); }
        check('c1 still alive after heavy pooling', c1(), 4);
        check('c2 still alive after heavy pooling', c2(), 3);

        // 5. TDZ and const are read live from the binding, hint or no hint.
        function tdzRead() { try { hole; } catch (e) { return e instanceof ReferenceError; } let hole = 1; return false; }
        check('tdz read via hint throws', tdzRead(), true);
        check('tdz read via hint throws again', tdzRead(), true);
        function tdzWrite() { try { hole = 1; } catch (e) { return e instanceof ReferenceError; } let hole = 1; return false; }
        check('tdz write via hint throws', tdzWrite(), true);
        function konst() { const k = 1; try { k = 2; } catch (e) { return e instanceof TypeError; } return false; }
        check('const write via hint throws', konst(), true);
        check('const write via hint throws again', konst(), true);
        function letWorks() { let v = 1; v += 1; v++; return v; }
        check('let reads and writes', letWorks(), 3);
        check('let reads and writes again', letWorks(), 3);
        function tdzHint(flag) {
            var r;
            if (flag) { try { hole2; } catch (e) { r = 'threw'; } } else { r = 'ok'; }
            let hole2 = 1;
            if (!flag) r += ':' + hole2;
            return r;
        }
        check('tdz hint captured warm', tdzHint(false), 'ok:1');
        check('tdz hint captured warm again', tdzHint(false), 'ok:1');
        check('tdz window read through a live hint throws', tdzHint(true), 'threw');
        check('tdz window read through a live hint throws again', tdzHint(true), 'threw');
        function updTdz() { try { ctr++; } catch (e) { return 'T'; } let ctr = 1; ctr++; return ctr; }
        check('update in tdz throws', updTdz(), 'T');
        check('update in tdz throws through a live hint', updTdz(), 'T');
        check('update in tdz throws through a live hint again', updTdz(), 'T');

        // 6. A `with` object shadows outer scopes, never the running frame's
        //    own bindings: the hint answers the same name the walk does.
        var shadowed = 'outer';
        function withShadow() {
            var shadowed = 'frame';
            var answer;
            with ({ shadowed: 'object' }) {
                answer = shadowed;
            }
            return answer + ':' + shadowed;
        }
        check('with shadows outer, frame keeps its own', withShadow(), 'object:frame');
        check('with keeps answering', withShadow(), 'object:frame');
        function withOuter() {
            var frameOwn = 'mine';
            var answer;
            with ({ other: 1 }) {
                answer = shadowed + ':' + frameOwn;
            }
            return answer;
        }
        check('with consults outer through the walk', withOuter(), 'outer:mine');

        // 7. A name that resolves in an enclosing scope is never captured as
        //    this frame's slot: an inner function reading an outer `var` keeps
        //    answering the outer binding, whatever the inner frame's shape.
        function outer() {
            var shared = 0;
            var inner = function (delta) { var unrelated = delta * 100; shared += delta; return shared; };
            inner(1); inner(2);
            return shared;
        }
        check('outer var via inner closure', outer(), 3);
        check('outer var via inner closure again', outer(), 3);
        function outerWide() {
            var acc = 0;
            var inner = function (a, b, c, d, e) { acc += a + b + c + d + e; return acc; };
            inner(1, 2, 3, 4, 5); inner(1, 2, 3, 4, 5);
            return acc;
        }
        check('wide inner frame reads outer var', outerWide(), 30);
        check('wide inner frame reads outer var again', outerWide(), 30);

        // 8. `arguments` maps onto the parameters: a write through either
        //    side is seen by the other, slot or no slot.
        function mapped(a, b) {
            arguments[0] = 99;
            var viaSlot = a;
            a = 7;
            var viaArgs = arguments[0];
            return viaSlot + ':' + viaArgs;
        }
        check('mapped arguments both ways', mapped(1, 2), '99:7');
        check('mapped arguments both ways again', mapped(1, 2), '99:7');

        // 9. Recursive and method calls keep their slots: the callee and the
        //    parameters answer through the hint across hundreds of frames.
        function fib(n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
        check('fib(15)', fib(15), 610);
        var obj = { base: 10, mul: function (k) { return this.base * k + obj.base; } };
        var acc = 0;
        for (var i = 0; i < 100; i++) acc += obj.mul(i);
        check('method calls through hints', acc, 50500);
    )JS");

    assert(js.eval("failures.join('; ')").to_string().empty());

    // 10. Strict mode through the hint: a declared slot still writes, an
    //     undeclared name still throws, and a strict frame's TDZ is live.
    js.eval(R"JS(
        'use strict';
        var failures2 = [];
        function check2(name, actual, expected) {
            if (actual !== expected) failures2.push(name + ': got ' + String(actual) + ', want ' + String(expected));
        }
        function strictWrite(a) { var v = 0; v = a; v += 1; return v; }
        check2('strict frame write', strictWrite(5), 6);
        check2('strict frame write again', strictWrite(5), 6);
        var strictThrew = false;
        try { undeclaredInStrict = 1; } catch (e) { strictThrew = e instanceof ReferenceError; }
        check2('strict undeclared write throws', strictThrew, true);
        function strictTdz() { try { h; } catch (e) { return e instanceof ReferenceError; } let h = 1; return false; }
        check2('strict tdz via hint throws', strictTdz(), true);
    )JS");

    assert(js.eval("failures2.join('; ')").to_string().empty());
}
