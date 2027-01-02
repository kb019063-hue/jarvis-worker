// Phase 1593, finding 1593: the bytecode VM compiles for...in loops,
// lexical and pattern loop heads, per-iteration closures for `for (let ...)`,
// labeled statements and multi-level label jumps across handlers/blocks,
// destructuring assignments, strict-mode named function expression writes,
// and `void`, with GC-rooted strict property/index writes and script
// UpdateEmpty completion preservation.
TEST(vm_loops_labels_destructuring_nfe_void) {
    using namespace litebird;
    auto agree = [](const char* source, const char* expected, JsType expected_type = JsType::String) {
        TestPage walked;
        TestPage compiled;
        JsValue w = walked.js.eval(source);
        JsValue c = compiled.js.eval_bytecode(source);
        assert(w.type == expected_type);
        assert(c.type == expected_type);
        assert(w.to_string() == expected);
        assert(c.to_string() == expected);
    };
    auto refuse = [](const char* source) {
        TestPage page;
        bool threw = false;
        try {
            page.js.eval_bytecode(source);
        } catch (const std::runtime_error&) {
            threw = true;
        }
        assert(threw);
    };

    // 1. for...in: key collection, targets, evaluation order, control flow, and GC.
    agree(R"JS(
        var p = { a: 1, b: 2 };
        var c = Object.create(p);
        Object.defineProperty(c, "a", { value: 9, enumerable: false });
        c.d = 3;
        var s = Symbol("x");
        c[s] = 4;
        var ks = [];
        for (var k in c) ks.push(k);
        ks.join(",")
    )JS", "d,b");
    agree(R"JS(
        var ks = [];
        for (var k in "ab") ks.push(k);
        var a = [];
        a[2] = "z";
        for (var k in a) ks.push(k);
        for (var k in null) ks.push(k);
        for (var k in undefined) ks.push(k);
        for (var k in 42) ks.push(k);
        ks.join(",")
    )JS", "0,1,2");
    agree(R"JS(
        var o = {}, log = "";
        for ((log += "t", o).x in (log += "s", { a: 1, b: 2 })) {
            log += o.x;
        }
        log + ":" + o.x
    )JS", "statb:b");
    agree(R"JS(
        var log = "", obj = {};
        for ((log += "t", obj)[{ toString: function () { log += "K"; return "p"; } }] in (log += "s", { a: 1 })) {
            log += "b";
        }
        log + ":" + obj.p
    )JS", "stKb:a");
    agree(R"JS(
        var log = "";
        outer: for (var k in { a: 1, b: 2 }) {
            for (var v of [{ [Symbol.iterator]: function () {
                return { next: function () { return { value: 1, done: false }; },
                         return: function () { log += "R"; return {}; } };
            } }]) {
                for (var z of v) {
                    gc();
                    break outer;
                }
            }
        }
        log
    )JS", "R");
    agree("1; for (var k in {}) { k }", "undefined", JsType::Undefined);
    agree("for (var k in { a: 1, b: 2 }) { k; if (k === 'b') break }", "undefined", JsType::Undefined);
    agree("for (var k in { a: 1, b: 2 }) { k; break }", "a");

    // 2. Per-iteration closures & lexical / pattern loop heads.
    agree(R"JS(
        var fns = [];
        for (let i = 0; i < 4; i++) {
            fns.push(() => i);
            gc();
        }
        fns.map(f => f()).join(",")
    )JS", "0,1,2,3");
    agree(R"JS(
        var fns = [], get, set;
        for (let i = 0, _ = (get = () => i, set = v => { i = v; }); i < 3; i++) {
            fns.push(() => i);
            if (i === 0) set(99);
        }
        [get(), fns.map(f => f()).join(",")].join("|")
    )JS", "99|0,1,2");
    agree(R"JS(
        var fns = [], t = [], u = [];
        for (let i = 0; (t.push(() => i), i < 3); (u.push(() => i), i++)) {
            fns.push(() => i);
            if (i === 1) continue;
        }
        [t.map(f => f()).join(","), u.map(f => f()).join(","), fns.map(f => f()).join(",")].join("|")
    )JS", "0,1,2,3|1,2,3|0,1,2");
    agree(R"JS(
        var fns = [];
        for (let i = 0; i < 3; i++) {
            fns.push(() => i);
            if (i === 1) {
                i = 10;
                continue;
            }
        }
        fns.map(f => f()).join(",")
    )JS", "0,10");
    agree(R"JS(
        var fns = [], log = "";
        for (let i = 0; i < 3; i++) {
            try {
                fns.push(() => i);
                if (i === 1) continue;
                if (i === 2) break;
            } finally {
                log += i;
            }
        }
        log + "|" + fns.map(f => f()).join(",")
    )JS", "012|0,1,2");
    agree(R"JS(
        var fns = [];
        outer: for (let o = 0; o < 2; o++) {
            for (let i = 0; i < 2; i++) {
                fns.push(() => o + ":" + i);
                if (o === 0 && i === 1) continue outer;
                if (o === 1 && i === 1) break outer;
            }
        }
        fns.map(f => f()).join(",")
    )JS", "0:0,0:1,1:0,1:1");
    agree(R"JS(
        var fns = [];
        for (let [a, b] = [1, 10]; a < 3; a++, b += 10) {
            fns.push(() => a + ":" + b);
        }
        fns.map(f => f()).join(",")
    )JS", "1:10,2:20");
    agree(R"JS(
        var fns = [];
        for (let x of [{ v: 1 }, { v: 2 }, { v: 3 }]) {
            fns.push(() => x.v);
            x = { v: x.v + 10 };
            gc();
        }
        fns.map(f => f()).join(",")
    )JS", "11,12,13");
    agree(R"JS(
        var fns = [];
        for (const x of [1, 2]) {
            try { x = 9; } catch (e) { fns.push(e.name + ":" + x); }
        }
        fns.join(",")
    )JS", "TypeError:1,TypeError:2");
    agree("var x = 10; try { for (let x of [x]) {} } catch (e) { e.name }", "ReferenceError");
    agree(R"JS(
        var fns = [];
        for (let k in { a: 1, b: 2 }) {
            fns.push(() => k);
            k += "!";
            gc();
        }
        fns.map(f => f()).join(",")
    )JS", "a!,b!");
    agree(R"JS(
        var out = [];
        for (const k in { a: 1, b: 2 }) {
            try { k = "z"; } catch (e) { out.push(e.name + ":" + k); }
        }
        out.join(",")
    )JS", "TypeError:a,TypeError:b");
    agree("var x = 10; try { for (let x in { a: x }) {} } catch (e) { e.name }", "ReferenceError");
    agree(R"JS(
        var fns = [];
        for (let [a = 1, b = () => a] of [[10], [20]]) {
            fns.push(() => a + ":" + b());
            a += 100;
        }
        fns.map(f => f()).join(",")
    )JS", "110:110,120:120");
    agree("var a, b, s = ''; for ([a, b] in { xy: 1, zw: 2 }) { s += a + b + ';'; } s", "xy;zw;");
    agree("var o = {}; for (o['k'] of [10, 20]) {} String(o.k)", "20");
    agree("var len, s = ''; for ({ length: len } in { ab: 1, cde: 2 }) { s += len + ','; } s", "2,3,");

    // 3. Labeled statements, multi-level unwinding, and UpdateEmpty completion semantics.
    agree(R"JS(
        var s = "";
        L1: for (var i = 0; i < 3; i++) {
            L2: {
                L3: switch (i) {
                    case 0: s += "0"; break L3;
                    case 1: s += "1"; continue L1;
                    case 2: s += "2"; break L1;
                }
                s += "a";
            }
            s += "b";
        }
        s
    )JS", "0ab12");
    agree(R"JS(
        function f() {
            outer: while (true) {
                try {
                    return 1;
                } finally {
                    try {
                        return 2;
                    } finally {
                        break outer;
                    }
                }
            }
            return 3;
        }
        String(f())
    )JS", "3");
    agree("1; L1: { 2; L2: { 3; if (true) break L1; } }", "2", JsType::Number);
    agree("1; L1: { 2; { 3; if (true) break L1; } }", "2", JsType::Number);
    agree("1; L1: { 2; L2: while (true) { if (true) break L1; } }", "2", JsType::Number);
    agree("1; L1: { 2; L2: { try { 3; if (true) break L1; } finally { 4; } } }", "undefined", JsType::Undefined);
    agree("1; L1: { 2; try { 3; L2: { 4; if (true) break L1; } } finally { 5; } }", "3", JsType::Number);
    agree("1; L1: { 2; L2: { try { 3; } finally { 4; if (true) break L1; } } }", "2", JsType::Number);
    agree("1; outer: for (var i = 0; i < 2; i++) { 2; inner: { try { 3; if (i === 0) continue outer; 9; } finally { 4; } } }", "9", JsType::Number);
    agree("1; outer: for (var i = 0; i < 2; i++) { 2; inner: { try { 3; } finally { if (i === 0) continue outer; } } }", "3", JsType::Number);

    // 4. Destructuring assignment (array & object), evaluation order, IteratorClose, and GC.
    agree(R"JS(
        var a = 0, b = 0, c = 0;
        var r = ([a, , b = 10, ...c] = [1, 99, undefined, 2, 3]);
        [a, b, c.join(":"), r.length].join(",")
    )JS", "1,10,2:3,5");
    agree(R"JS(
        var o = {}, log = "";
        [o[(log += "t", "x")] = log += "d", (log += "u", o).y] = [undefined, 9];
        log + ":" + o.x + ":" + o.y
    )JS", "tdu:td:9");
    agree(R"JS(
        var log = "";
        var it = {
            [Symbol.iterator]: function () {
                return {
                    next: function () { log += "n"; return { value: 1, done: false }; },
                    return: function () { log += "r"; return {}; }
                };
            }
        };
        const c = 1;
        try { [c] = it; } catch (e) { log += ":" + e.name; }
        log
    )JS", "nr:TypeError");
    agree(R"JS(
        var fn;
        ([fn = function () {}] = []);
        var o = {};
        ({ [(o.k = "a")]: o.v = 10, ...o.rest } = { a: undefined, b: 2, c: 3 });
        fn.name + "|" + o.v + "|" + o.rest.b + "," + o.rest.c
    )JS", "fn|10|2,3");
    agree(R"JS(
        var a = 0, b = 0;
        [a, { k: b }] = [1, { k: 2 }];
        ({ m: [a, b] } = { m: [3, 4] });
        a + "," + b
    )JS", "3,4");
    agree(R"JS(
        var s = "";
        try { ({ a: s } = null); } catch (e) { s = e.name; }
        try { [, ] = undefined; } catch (e) { s += "," + e.name; }
        s
    )JS", "TypeError,TypeError");
    agree(R"JS(
        var o = { a: 1 };
        Object.defineProperty(o, "x", { get: function () { gc(); return 2; }, enumerable: true });
        [o.r] = [{ get a() { gc(); return 3; }, b: 4 }];
        ({ a: o.y, ...o.z } = o);
        o.r.a + "," + o.y + "," + o.z.x
    )JS", "3,1,2");

    // 5. Strict NFE writes, strict property/index writes, GC-rooted property sets, and void.
    agree(R"JS(
        (function f() {
            "use strict";
            var errs = [];
            try { f = 1; } catch (e) { errs.push(e.name + ":" + e.message); }
            try { f += 1; } catch (e) { errs.push(e.name); }
            try { f &&= 1; } catch (e) { errs.push(e.name); }
            try { f++; } catch (e) { errs.push(e.name); }
            try { ++f; } catch (e) { errs.push(e.name); }
            try { [f] = [1]; } catch (e) { errs.push(e.name); }
            try { ({ a: f } = { a: 1 }); } catch (e) { errs.push(e.name); }
            try { for (f in { a: 1 }) {} } catch (e) { errs.push(e.name); }
            try { for (f of [1]) {} } catch (e) { errs.push(e.name); }
            var c = (() => {
                var ce = [];
                try { f = 1; } catch (e) { ce.push(e.name); }
                try { [f] = [1]; } catch (e) { ce.push(e.name); }
                return ce.join(",");
            })();
            return errs.join(",") + "|" + c + "|" + ((f ||= 1) === f) + "," + ((f ??= 1) === f);
        })()
    )JS", "TypeError:Cannot assign to read only property 'f' of object '#<Object>',TypeError,TypeError,TypeError,TypeError,TypeError,TypeError,TypeError,TypeError|TypeError,TypeError|true,true");
    agree(R"JS(
        (function f() { "use strict"; var f = 1; f = 2; return f; })() + "," +
        (function g(g) { "use strict"; g = 3; return g; })(1) + "," +
        (function h() { "use strict"; { let h = 4; h = 5; return h; } })()
    )JS", "2,3,5");
    agree("var f = function self() { self = 1; return typeof self; }; f()", "function");
    agree("var x = 0; [void 0, void (x = 5), x, typeof void x].join(',')", ",,5,undefined");
    agree("try { void (() => { throw 'boom'; })(); } catch (e) { e }", "boom");
    agree(R"JS(
        var o = {};
        Object.defineProperty(o, "x", { value: 1, writable: false });
        (function () {
            "use strict";
            var s = "";
            try { o.x = 2; } catch (e) { s += e.name + ":" + e.message; }
            try { ({ a: o["x"] } = { a: 2 }); } catch (e) { s += "|" + e.name + ":" + e.message; }
            return s;
        })()
    )JS", "TypeError:Cannot assign to read only property 'x' of object '#<Object>'|TypeError:Cannot assign to read only property 'x' of object '#<Object>'");
    agree(R"JS(
        var o = { set p(v) { gc(); this._v = v; } };
        o.p = { x: 42 };
        o[{ toString: function () { gc(); return "q"; } }] = { y: 99 };
        o._v.x + "," + o.q.y
    )JS", "42,99");

    // 6. GC churn across loops, closures, labels, and destructuring assignments stays flat.
    {
        auto measure_churn = [](bool bytecode) {
            TestPage page;
            const char* warmup = R"JS(
                function step(n) {
                    var sum = 0;
                    for (var k in { a: 1, b: 2 }) sum += k.length;
                    var fns = [];
                    for (let i = 0; i < 3; i++) fns.push(() => i);
                    for (let x of [10, 20]) sum += (() => x)();
                    var a = 0, b = 0, rest = null;
                    [a, b] = [n, n + 1];
                    ({ a, ...rest } = { a: n, x: 1, y: 2 });
                    L: { if (rest.x) break L; sum += 99; }
                    return sum + fns[2]() + b;
                }
                for (var i = 0; i < 100; i++) step(i);
                gc();
            )JS";
            const char* work = "for (var j = 0; j < 1500; j++) step(j);";
            auto run_src = [&](const char* s) {
                return bytecode ? page.js.eval_bytecode(s) : page.js.eval(s);
            };
            run_src(warmup);
            size_t before = run_src("gc().alive_cells").number_val;
            run_src(work);
            size_t after = run_src("gc().alive_cells").number_val;
            assert(after <= before + 4);
        };
        measure_churn(false);
        measure_churn(true);
    }

    // 7. Disassembly emits dedicated opcodes for for-in, strict NFE throws,
    //    per-iteration upvalue closing, and 3-byte OpSetLiteralSlot.
    {
        TestPage page;
        auto dis = [&](const char* src) {
            auto fn = page.js.compile_to_bytecode(src);
            std::ostringstream out;
            fn->chunk.disassemble(out, "ops");
            for (const auto& sub : fn->sub_functions) {
                sub->chunk.disassemble(out, sub->name);
            }
            return out.str();
        };
        const std::string text = dis(R"JS(
            1;
            void 0;
            for (let i = 0; i < 2; i++) { var g = () => i; }
            var f = function self() { "use strict"; self = 1; };
            L: { for (var k in { a: 1 }) { if (k) break L; } }
        )JS");
        assert(text.find("OP_FOR_IN_INIT") != std::string::npos);
        assert(text.find("OP_FOR_IN_STEP") != std::string::npos);
        assert(text.find("OP_FOR_IN_CLOSE") != std::string::npos);
        assert(text.find("OP_SET_LITERAL_SLOT") != std::string::npos);
        assert(text.find("OP_CLOSE_UPVALUES") != std::string::npos);
        assert(text.find("OP_THROW_TYPE_ERROR") != std::string::npos);
    }

    // 8. Top-level / Window lexical isolation vs var global updates.
    {
        TestPage page;
        assert(page.js.eval_bytecode(
            "var fns = []; for (let i1593 = 0; i1593 < 3; i1593++) fns.push(() => i1593);"
            "for (var k1593 in { z: 1 }) {} fns.map(f => f()).join(',')").to_string() == "0,1,2");
        assert(page.js.eval_bytecode(
            "this.k1593 + ',' + (typeof this.i1593) + ',' + (typeof i1593)")
                   .to_string() == "z,undefined,undefined");
    }

    // Phase 1727 moved private destructuring targets into agreement.
    agree("class A { #x = 1; m() { ({ a: this.#x } = { a: 2 }); return this.#x; } } String(new A().m())", "2");

    // Phase 1771 moved `with` statements into agreement.
    agree("with ({a: 7}) { a }", "7", JsType::Number);

    // 9. Retained refusal boundaries stay explicitly refused.
    refuse("async function f() { for await (var x of [1]) {} }");
    refuse("var o = {}; ({ a: o?.x } = { a: 1 });");
    refuse("function* g() { yield 1; }");
}
