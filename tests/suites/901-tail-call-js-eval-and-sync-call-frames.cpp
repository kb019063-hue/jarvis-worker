// Phase 901, finding 901: a recursive JavaScript call level in the AST walker
// drops from 3,028 B (4,055 B when row 97 opened) to 208 B of native stack via
// `void ..._into(..., JsValue& out)` sibling tail calls, `eval_into`'s
// destructor-free stack probe + tail loop, numeric-left binary evaluation, and
// draining `eval_call`'s callee/args before jumping into
// `enter_pending_sync_call_into`. On the default 8 MiB stack `d(n)` rises from
// 2,421 to 19,997 (capped by `kMaxCallDepth = 20000`, above Node v22.22.3's
// 9,636 cold / 15,656 warmed ceiling on the same host).

TEST(tail_call_js_eval_and_sync_call_frames) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    // ----------------------------------------------------------------
    // 1. Recursion depth and exact computed values across call shapes
    // ----------------------------------------------------------------
    js.eval(R"JS(
        function d(n) { return n === 0 ? 0 : 1 + d(n - 1); }
        function dl(n) { return n === 0 ? 0 : dl(n - 1) + 1; }
        function g(n) { if (n === 0) return 0; return 1 + g(n - 1); }
        function t(n) { return n === 0 ? 0 : t(n - 1); }
        var obj = { m: function (n) { return n === 0 ? 0 : 1 + this.m(n - 1); } };
        function f2(a, b) { return a === 0 ? b : f2(a - 1, b + 1); }
        function logic(n) { return n === 0 ? 0 : (1 && logic(n - 1)); }
        function seq(n) { return n === 0 ? 0 : (1, 2, seq(n - 1)); }
        function str(n) { return n === 0 ? "" : "x" + str(n - 1); }
        function withVar(n) { var x = n === 0 ? 0 : withVar(n - 1); return x + 1; }
        function inLoop(n) { for (var i = 0; i < 1; i++) if (n > 0) return 1 + inLoop(n - 1); return 0; }
    )JS");

#if defined(__SANITIZE_ADDRESS__)
    // AddressSanitizer pads every C++ stack frame substantially; keep ample
    // headroom while still verifying every refactored path and its return value.
    assert(js.eval("d(400)").to_number() == 400);
    assert(js.eval("dl(400)").to_number() == 400);
    assert(js.eval("g(300)").to_number() == 300);
    assert(js.eval("t(400)").to_number() == 0);
    assert(js.eval("obj.m(400)").to_number() == 400);
    assert(js.eval("f2(400, 7)").to_number() == 407);
    assert(js.eval("logic(400)").to_number() == 0);
    assert(js.eval("seq(400)").to_number() == 0);
    assert(js.eval("str(300).length").to_number() == 300);
    assert(js.eval("withVar(300)").to_number() == 301);
    assert(js.eval("inLoop(300)").to_number() == 300);
#else
    // Pre-Phase-901 ceilings on an 8 MiB stack were d:2420, dl:2555, g:2772,
    // t:2950, obj.m:2419, f2:2950, logic:2420, str:2419, withVar:2419,
    // inLoop:2321. Post-Phase-901 measured ceilings are 19997 / 19997 / 14305 /
    // 19997 / 19996 / 19996 / 19997 / 12716 / 8974 / 8974; hold wide margins
    // while still failing solidly on the reverted tree.
    assert(js.eval("d(10000)").to_number() == 10000);
    assert(js.eval("dl(10000)").to_number() == 10000);
    assert(js.eval("g(8000)").to_number() == 8000);
    assert(js.eval("t(10000)").to_number() == 0);
    assert(js.eval("obj.m(10000)").to_number() == 10000);
    assert(js.eval("f2(10000, 7)").to_number() == 10007);
    assert(js.eval("logic(10000)").to_number() == 0);
    assert(js.eval("seq(10000)").to_number() == 0);
    assert(js.eval("str(6000).length").to_number() == 6000);
    assert(js.eval("withVar(5000)").to_number() == 5001);
    assert(js.eval("inLoop(5000)").to_number() == 5000);

    const int ceiling = static_cast<int>(js.eval(R"JS(
        (function () {
            var lo = 1, hi = 1;
            while (hi < 200000) {
                try { d(hi); lo = hi; hi = hi * 2; }
                catch (e) { break; }
            }
            while (lo + 1 < hi) {
                var m = Math.floor((lo + hi) / 2);
                try { d(m); lo = m; } catch (e) { hi = m; }
            }
            return lo;
        })()
    )JS").to_number());
    if (ceiling < 10000) std::cerr << "Phase 901 recursion ceiling: " << ceiling << "\n";
    assert(ceiling >= 10000);
#endif

    // ----------------------------------------------------------------
    // 2. Stack-overflow recovery & pending_sync_call() drain safety
    // ----------------------------------------------------------------
    const std::string recovery = js.eval(R"JS(
        (function () {
            var out = [];
            for (var k = 0; k < 3; k++) {
                try { d(50000); out.push("no-throw"); }
                catch (e) { out.push(e.name); }
            }
            out.push(d(200));

            function defRec(x = defRec()) { return x; }
            try { defRec(); out.push("no-throw"); }
            catch (e) { out.push(e.name); }
            out.push(d(15));

            function defThrow(x = (function () { throw new TypeError("def"); })()) { return x; }
            try { defThrow(); out.push("no-throw"); }
            catch (e) { out.push(e.name + ":" + e.message); }
            out.push(d(12));
            return out.join("|");
        })()
    )JS").to_string();
    assert(recovery == "RangeError|RangeError|RangeError|200|RangeError|15|TypeError:def|12");

    // ----------------------------------------------------------------
    // 3. GC lifetime when the callee drops its own external binding
    // ----------------------------------------------------------------
    js.eval(R"JS(
        var selfDrop = function self(n) {
            if (n === 20) selfDrop = null;
            if (n === 10) { gc(); gc(); }
            return n === 0 ? 0 : 1 + self(n - 1);
        };
    )JS");
    assert(js.eval("selfDrop(30)").to_number() == 30);
    js.eval("gc(); gc();");

    // ----------------------------------------------------------------
    // 4. ECMA-262 callee/argument evaluation order, eval masking, and
    //    try/finally return-slot preservation
    // ----------------------------------------------------------------
    const std::string semantics = js.eval(R"JS(
        var gSecret = "global";
        (function () {
            var out = [];

            // Callee resolved before argument evaluation (§13.3.6.1).
            function first(x) { return "first:" + x; }
            function second(x) { return "second:" + x; }
            var cur = first;
            out.push(cur((cur = second, 9)));
            out.push(cur(9));

            // Member receiver and callee resolved before argument evaluation.
            var box = { tag: "A", f: function (x) { return this.tag + ":" + x; } };
            var other = { tag: "B", f: function (x) { return "OTHER:" + x; } };
            var ref = box;
            out.push(ref.f((ref = other, box.f = other.f, 7)));

            // Direct eval inside recursion and indirect eval masking inside direct eval.
            function recEval(n) {
                var secret = n * 2;
                return n === 0 ? eval("secret + 1") : recEval(n - 1);
            }
            out.push(recEval(40));
            function maskEval() {
                var gSecret = "local";
                function inner() { return (0, eval)("gSecret"); }
                return eval("inner()");
            }
            out.push(maskEval());
            out.push(eval("d(50)"));

            // try/finally return-slot safety when inner return expression throws.
            function tf1() {
                try { return 11; }
                finally {
                    try { return (function () { throw new Error("inner"); })(); }
                    catch (e) {}
                }
            }
            function tf2() {
                try { return 11; }
                finally { return 22; }
            }
            out.push(tf1(), tf2());

            // with() passes WithBaseObject as receiver.
            var wobj = { v: 123, getV: function () { return this.v; } };
            with (wobj) { out.push(getV()); }

            // Optional chaining short-circuits without evaluating arguments.
            var nobj = null;
            var ran = false;
            out.push(nobj?.a.b((ran = true)) === undefined, ran);
            var half = { m: null };
            out.push(half.m?.((ran = true)) === undefined, ran);

            return out.join("|");
        })()
    )JS").to_string();
    assert(semantics == "first:9|second:9|A:7|1|global|50|11|22|123|true|false|true|false");

    // ----------------------------------------------------------------
    // 5. Numeric binary fast paths, non-numeric fallback, short-circuit
    //    tail loop, classes, sloppy arguments, spread, and completions
    // ----------------------------------------------------------------
    const std::string ops = js.eval(R"JS(
        (function () {
            var out = [];
            var log = [];
            function side(k, v) { log.push(k); return v; }
            out.push(
                side("L", { valueOf: function () { log.push("vL"); return 10; } }) +
                side("R", { valueOf: function () { log.push("vR"); return 5; } })
            );
            out.push(1 + "abc", "abc" + 1);
            out.push(NaN === NaN, NaN !== NaN, -0 === 0, NaN < 1, NaN <= 1);
            out.push(10 % 3, 255 & 15, 5 | 2, 5 ^ 3, 2 ** 10);
            out.push(log.join("."));

            var slog = [];
            function st(k, v) { slog.push(k); return v; }
            out.push(st("a", 0) || st("b", "") || st("c", 42) || st("d", 99));
            out.push(st("e", 1) && st("f", 2) && st("g", 0) && st("h", 3));
            out.push(st("i", null) ?? st("j", undefined) ?? st("k", 0) ?? st("l", 5));
            out.push((st("m", 1), st("n", 2), st("o", 3)));
            out.push(slog.join("."));

            class Base {
                constructor(x) { this.x = x; }
                m(n) { return n === 0 ? this.x : 1 + this.m(n - 1); }
            }
            class Sub extends Base {
                constructor(x) { super(x + 1); }
                m(n) { return super.m(n); }
            }
            out.push(new Sub(5).m(40));
            try { Base(); out.push("no"); } catch (e) { out.push(e.name); }
            class BadRet extends Base { constructor() { super(1); return 42; } }
            try { new BadRet(); out.push("no"); } catch (e) { out.push(e.name); }
            class NoSuper extends Base { constructor() {} }
            try { new NoSuper(); out.push("no"); } catch (e) { out.push(e.name); }

            function sloppy(a) {
                a = 77;
                return arguments[0] + ":" + (arguments.callee === sloppy) + ":" + (typeof this);
            }
            out.push(sloppy.call(5, 1));
            function strictThis() { "use strict"; return typeof this + ":" + this; }
            out.push(strictThis(), strictThis.call(5));

            function ack(m, n) {
                return m === 0 ? n + 1 : n === 0 ? ack(m - 1, 1) : ack(m - 1, ack(m, n - 1));
            }
            out.push(ack(3, 5));
            function sum3(a, b, c) { return a + b + c; }
            out.push(sum3(...[10, 20], 30));

            out.push(
                eval("1; { }"),
                eval("1; if (true) { }") === undefined,
                eval("1; if (true) 2"),
                eval("1; var z = 3;"),
                eval("lab: { 4; break lab; }")
            );
            return out.join("|");
        })()
    )JS").to_string();
    assert(ops ==
           "15|1abc|abc1|false|true|true|false|false|1|15|7|6|1024|L.R.vL.vR|"
           "42|0|0|3|a.b.c.e.f.g.i.j.k.m.n.o|"
           "46|TypeError|TypeError|ReferenceError|"
           "77:true:object|undefined:undefined|number:5|"
           "253|60|1|true|2|1|4");
}
