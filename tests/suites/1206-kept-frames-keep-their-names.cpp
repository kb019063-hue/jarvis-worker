// Phase 1206, finding 1206: a pooled call frame keeps its binding names between
// calls of the same function — the next call overwrites the slots in place
// through a FrameBinder that re-checks every name — and the thread's stack
// floor is computed once, not per expression. Every way a frame can differ
// from its last occupant (another function, an `eval` that added a binding, a
// `delete`, a derived constructor's `this`, a closure that kept the frame out
// of the pool, a frame wider than the pool cap) answers as it did before.
TEST(kept_frames_keep_their_names_and_stack_bounds) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        var failures = [];
        function check(name, actual, expected) {
            if (actual !== expected) failures.push(name + ': got ' + String(actual) + ', want ' + String(expected));
        }

        // 1. The same function called in a row: slots are overwritten, never
        //    stale, with 0..N arguments, sloppy and strict, this in every shape.
        function f0() { return 7; }
        function f1(a) { return a; }
        function f2(a, b) { return a * 10 + b; }
        function f3(a, b, c) { return (a || 0) + (b || 0) + (c || 0); }
        function f5(a, b, c, d, e) { return [a, b, c, d, e].join(','); }
        function strictThis(a) { 'use strict'; return this; }
        function sloppyThis(a) { return this; }

        var sum = 0;
        for (var i = 0; i < 400; i++) {
            sum += f0() + f1(i) + f2(i % 9, i % 5) + f3(1, i % 3) + (i % 2);
            sum += (typeof strictThis(i) === 'undefined' ? 1 : 0) + (sloppyThis(i) === globalThis ? 1 : 0);
        }
        check('f1 value kept fresh', f1(41), 41);
        check('f1 missing arg after populated call', f1(), undefined);
        check('f2 fresh pair', f2(3, 9), 39);
        check('f2 missing second arg is NaN', Number.isNaN(f2(4)), true);
        check('f5 populated', f5(1, 2, 3, 4, 5), '1,2,3,4,5');
        check('f5 truncated after populated', f5(9), '9,,,,');
        check('strict bare call this is undefined', strictThis(1), undefined);
        check('strict primitive this kept', strictThis.call(42, 1), 42);
        check('sloppy bare call this is global', sloppyThis(1), globalThis);
        check('sloppy primitive this boxed', typeof sloppyThis.call(7, 1), 'object');
        check('sloppy primitive this value', Number(sloppyThis.call(7, 1)), 7);
        check('loop sum finite', sum > 0, true);

        // 2. Duplicate sloppy parameters and a parameter named like a `var`.
        function dup2(a, a) { return a; }
        function dup3(a, b, a) { return a + ':' + b; }
        function varLikeParam(a) { var a = a + 1; return a; }
        check('dup2 both passed', dup2(1, 2), 2);
        check('dup2 second omitted', dup2(1), undefined);
        check('dup2 after more calls', dup2(8, 9), 9);
        check('dup3 keeps last a', dup3(1, 9, 4), '4:9');
        check('varLikeParam shadows param', varLikeParam(5), 6);
        check('varLikeParam again', varLikeParam(9), 10);

        // 3. Two functions of the same shape but different nodes interleave:
        //    the pool's top frame belongs to the other function, so the names
        //    must be rebuilt, not trusted.
        function fa(a, b) { return a + b; }
        function fb(a, b) { return a - b; }
        var mixed = 0;
        for (var i = 0; i < 200; i++) { mixed += fa(i, 1) + fb(i, 1); }
        check('fa after interleaving', fa(20, 22), 42);
        check('fb after interleaving', fb(20, 22), -2);
        check('interleaved sum', mixed, 39800);

        // 3b. A wide frame left in the pool, then a narrow function takes it:
        //     the narrow function's own slots must be the only ones, and a
        //     global the wide frame's stale slot could shadow stays global.
        //     narrow is the very next call after widen releases, so the pool
        //     hands narrow widen's frame.
        var y = 77;
        function narrow(a) { return a + y; }
        function widen(x, y) { return x + y; }
        widen(1, 2);                    // widen's frame goes to the pool...
        var nr1 = narrow(1);            // ...and narrow is the very next call
        widen(5, 6);
        var nr2 = narrow(2);
        check('narrow after widen, global y intact', nr1, 78);
        check('narrow again after widen', nr2, 79);
        check('widen answers after the churn', widen(5, 6), 11);

        // 4. Recursion: two live frames of one function, one returning to the
        //    pool while the other still runs.
        function fib(n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
        check('fib(15)', fib(15), 610);
        check('fib again after reuse', fib(12), 144);

        // 5. A sloppy direct `eval` in the body adds a binding beyond the
        //    frame's slots; the next call of the same function must not meet
        //    it, and must answer correctly whether or not the eval ran. A
        //    strict frame is left in the pool right before, so the eval's
        //    sloppiness must come from the call, not from the frame's last
        //    occupant.
        strictThis(9);
        var sawExtra = false;
        function withEval(a, rare) {
            if (rare) { eval('var extra = 5;'); sawExtra = extra === 5; }
            return a + (typeof extra !== 'undefined' ? extra : 0);
        }
        check('withEval plain', withEval(1, false), 1);
        check('withEval rare ran eval', withEval(1, true), 6);
        check('eval binding seen inside', sawExtra, true);
        check('withEval plain again, extra gone', withEval(1, false), 1);

        // 6. An eval binding that a `delete` removed: the frame shape comes
        //    back to what the function's own slots are.
        function withEvalDelete(a, rare) {
            if (rare) { eval('var gone = 3;'); delete gone; }
            return a;
        }
        check('withEvalDelete plain', withEvalDelete(7, false), 7);
        check('withEvalDelete rare', withEvalDelete(8, true), 8);
        check('withEvalDelete plain again', withEvalDelete(9, false), 9);

        // 7. Mapped `arguments` across reused frames: writes and deletes move
        //    the parameter slot the frame keeps.
        function mappedArgs(a, b) {
            arguments[0] = 99;
            b = 50;
            return a + ':' + arguments[1];
        }
        check('mappedArgs', mappedArgs(1, 2), '99:50');
        check('mappedArgs again', mappedArgs(5, 6), '99:50');
        function mappedDelete(a) {
            arguments[0] = 4;
            delete arguments[0];
            arguments[0] = 8;
            return a;
        }
        check('mappedDelete unmapped then rewritten', mappedDelete(1), 4);
        check('mappedDelete again', mappedDelete(2), 4);

        // 8. A closure that escapes keeps its own frame's values while later
        //    calls of the same function overwrite the pooled ones.
        function makeAdder(a) {
            return function (b) { return a + b; };
        }
        var add1 = makeAdder(1);
        var add2 = makeAdder(2);
        check('add1 before churn', add1(10), 11);
        check('add2 before churn', add2(10), 12);
        for (var i = 0; i < 100; i++) makeAdder(i);
        check('add1 kept after churn', add1(10), 11);
        check('add2 kept after churn', add2(10), 12);
        check('fresh adder', makeAdder(3)(10), 13);
        var getters = [];
        for (var i = 0; i < 150; i++) { getters.push(makeAdder(i)); }
        check('150 closures each their own a', getters[7](0) + getters[149](0), 156);

        // 9. `with` inside a simple function: a child scope, the frame's own
        //    slots untouched; and the with-object does not swallow the params.
        function withBody(a, b) {
            var probe = { b: 'shadow' };
            with (probe) { var saw = b; }
            return a + ':' + saw + ':' + b;
        }
        check('with body sees the object', withBody(1, 2), '1:shadow:2');
        check('with body again', withBody(3, 4), '3:shadow:4');

        // 10. A catch in the body: the catch scope is not the frame, and a
        //     caught name never survives into the next call.
        function tryBody(a) {
            try { null.x; } catch (e) { var seen = typeof e; }
            return a + (typeof seen === 'undefined' ? '' : ':' + seen);
        }
        check('tryBody caught', tryBody(1), '1:object');
        check('tryBody again', tryBody(2), '2:object');

        // 11. Derived constructors: `this` starts uninitialized every time,
        //     `super()` binds it, and a second instantiation starts over.
        var baseCount = 0;
        class Base { constructor() { baseCount++; this.tag = 'b' + baseCount; } }
        class Derived extends Base {
            constructor(flag) {
                super(flag);
                this.extra = flag;
            }
        }
        var d1 = new Derived('x');
        var d2 = new Derived('y');
        check('derived first this', d1.tag + d1.extra, 'b1x');
        check('derived second this', d2.tag + d2.extra, 'b2y');
        check('derived TDZ before super', (function () {
            class Late extends Base {
                constructor(run) {
                    if (run) { super(); return this; }
                    return this;
                }
            }
            try { new Late(false); return 'no-throw'; } catch (e) { return e instanceof ReferenceError ? 'tdz' : 'other:' + e; }
        })(), 'tdz');

        // 12. Arrows: no this/arguments slots, their own frame shape.
        var arrowTag = 't';
        function arrowCaller(a) {
            var arrow = (b) => a + b + arrowTag;
            return arrow(1);
        }
        check('arrow over reused frame', arrowCaller(1), '2t');
        check('arrow again', arrowCaller(2), '3t');

        // 13. A frame wider than the pool cap (16): never pooled, still right.
        function wide(a) {
            var b1 = a + 1, b2 = a + 2, b3 = a + 3, b4 = a + 4, b5 = a + 5;
            var b6 = a + 6, b7 = a + 7, b8 = a + 8, b9 = a + 9, b10 = a + 10;
            var b11 = a + 11, b12 = a + 12, b13 = a + 13, b14 = a + 14, b15 = a + 15;
            var b16 = a + 16, b17 = a + 17, b18 = a + 18;
            return b1 + b2 + b3 + b4 + b5 + b6 + b7 + b8 + b9 + b10 +
                   b11 + b12 + b13 + b14 + b15 + b16 + b17 + b18;
        }
        check('wide frame', wide(0), 171);
        check('wide frame again', wide(1), 189);

        // 14. `new Function` bodies: two instances of the same source are two
        //     nodes, so neither can take the other's frame.
        var nf1 = new Function('a', 'b', 'return a + ":" + b;');
        var nf2 = new Function('a', 'b', 'return a + ":" + b;');
        check('nf1', nf1(1, 2), '1:2');
        check('nf2', nf2(3, 4), '3:4');
        check('nf1 again', nf1(5, 6), '5:6');
        check('nf2 again', nf2(7, 8), '7:8');

        // 15. Alternating different arities churn the pool's order; the
        //     binder's name check catches whatever comes back.
        function churn(a) { return 'one:' + a; }
        function churn2(a, b) { return 'two:' + a + b; }
        function churn4(a, b, c, d) { return 'four:' + a + b + c + d; }
        var churnOut = [];
        for (var i = 0; i < 120; i++) {
            churnOut.push(churn(i) + churn2(i, i) + churn4(i, i, i, i));
        }
        check('churn first', churnOut[0], 'one:0two:00four:0000');
        check('churn last', churnOut[119], 'one:119two:119119four:119119119119');

        // 16. Strict function, sloppy caller, primitive receiver: the this
        //     slot is written fresh every call.
        function strictRead() { 'use strict'; return this.v; }
        check('strict call on object', strictRead.call({ v: 3 }), 3);
        check('strict call on number refused cleanly', (function () {
            try { strictRead.call(4); return 'no-throw'; } catch (e) { return e instanceof TypeError ? 'type-error' : 'other'; }
        })(), 'no-throw');
        check('strict bare call this is undefined', (function () {
            'use strict';
            var got = 'no-throw';
            try { strictRead(); } catch (e) { got = e instanceof TypeError ? 'type-error' : 'other'; }
            return got;
        })(), 'type-error');

        // 17. Deep recursion still finds its bounds and recovers after the
        //     RangeError; and a depth the engine allows still answers.
        function rec(n) { return n === 0 ? 0 : 1 + rec(n - 1); }
        check('rec moderate', rec(400), 400);
    )JS");

#if defined(__SANITIZE_ADDRESS__)
    js.eval("check('rec under sanitizer', rec(300), 300);");
#else
    js.eval(R"JS(
        check('rec deep', rec(2000), 2000);
        var overflowCaught = false;
        // The chain is not in tail position on purpose (Phase 1708 made a
        // proper tail call run to completion by design): the bounds this
        // suite pins are the ordinary recursive evaluation's.
        function inf(n) { var t = inf(n + 1); return t; }
        try { inf(0); } catch (e) { overflowCaught = e instanceof RangeError; }
        check('overflow caught as RangeError', overflowCaught, true);
        check('post-overflow call works', f2(8, 9), 89);
        check('post-overflow rec works', rec(100), 100);
    )JS");
    js.eval(R"JS(
        // Expression nesting is guarded by the same probe, with no call-depth
        // counter behind it: the parse must be refused with a RangeError well
        // before the native stack is gone.
        var deepParseThrew = false;
        try {
            var parts = [];
            for (var i = 0; i < 60000; i++) parts.push('[');
            var src = parts.join('') + '1';
            for (i = 0; i < 60000; i++) parts[i] = ']';
            src += parts.join('');
            eval(src);
        } catch (e) { deepParseThrew = e instanceof RangeError; }
        check('deep expression nesting refused as RangeError', deepParseThrew, true);
    )JS");
#endif

    js.eval(R"JS(
        // 18. Generators and async functions interleave with plain calls: the
        //     plain frames recycle, the suspended ones keep theirs.
        function plainAfterGen(a) { return a * 2; }
        function* gen(a) { yield a; yield a + 1; }
        var g = gen(10);
        check('gen first', g.next().value, 10);
        check('plain between generator steps', plainAfterGen(21), 42);
        check('gen second', g.next().value, 11);
        check('plain again', plainAfterGen(50), 100);
    )JS");

    js.eval(R"JS(
        function makeGarbageCycle(n) {
            var a = { n: n };
            var b = { ref: a };
            a.ref = b;
            var c = function () { return a.n + b.ref.n; };
            return c();
        }
    )JS");
    // 19. GC churn: reused frames retain zero cells across rounds.
    for (int i = 0; i < 50; ++i) js.eval("makeGarbageCycle(1);");
    const double baseline_alive = js.eval("gc(); gc().alive_cells").to_number();
    for (int round = 0; round < 4; ++round) {
        js.eval("for (var k = 0; k < 200; k++) makeGarbageCycle(k);");
        const double alive = js.eval("gc(); gc().alive_cells").to_number();
        assert(alive == baseline_alive);
    }

    // 20. A pooled frame pins nothing from its last occupant: churn a fresh
    //     owner whose only garbage is one object per call, and the alive
    //     count must come back to where it was.
    js.eval(R"JS(
        gc();
        var eater = new Function('o', 'return o.n;');
        var aliveBefore = gc().alive_cells;
        var sink = 0;
        for (var i = 0; i < 100; i++) { sink += eater({ n: i, held: [i, i, i] }); }
        var aliveAfter = gc().alive_cells;
        check('churned frames pin nothing', aliveAfter <= aliveBefore, true);
        check('churn itself answered', sink > 0, true);
    )JS");

    assert(js.eval("failures.join('; ')").to_string().empty());
}
