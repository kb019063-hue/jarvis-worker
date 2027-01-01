// Phase 1519, finding 1519: the bytecode VM compiles delete/in/instanceof,
// optional chaining (?. / ?.[k] / ?.()), spread call and construct arguments,
// rich object literals (computed keys, methods, getters/setters, __proto__),
// and aligns global descriptors and top-level strictness with the tree-walker.
TEST(vm_delete_optional_spread_and_objects) {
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

    // delete, in, instanceof, and strict global property parity.
    agree(R"JS(
        var o = { a: 1, b: 2 };
        var arr = [10, 20, 30];
        var v = 1;
        function f() { return 2; }
        u = 3;
        globalThis.g = 4;
        [
            delete o.a,
            "a" in o,
            delete arr[1],
            1 in arr,
            arr.length,
            delete v,
            delete f,
            delete u,
            typeof u,
            delete globalThis.g,
            typeof g,
            delete undefined,
            delete NaN,
            delete Infinity,
            delete Math,
            typeof Math,
            delete this
        ].join(",")
    )JS", "true,false,true,false,3,false,false,true,undefined,true,undefined,false,false,false,true,undefined,true");
    agree(R"JS(
        "use strict";
        var o = {};
        Object.defineProperty(o, "x", { value: 1, configurable: false });
        var p = new Proxy({}, { deleteProperty: function () { return false; } });
        var errs = [];
        try { delete o.x; } catch (e) { errs.push(e.name); }
        try { delete "hi"[0]; } catch (e) { errs.push(e.name); }
        try { delete p.x; } catch (e) { errs.push(e.name); }
        try { und1519 = 1; } catch (e) { errs.push(e.name); }
        try { undefined = 1; } catch (e) { errs.push(e.name); }
        errs.push(String(delete this));
        errs.join(",")
    )JS", "TypeError,TypeError,TypeError,ReferenceError,TypeError,true");
    agree(R"JS(
        var log = "";
        function F() {}
        var f = new F();
        var B = F.bind({});
        var H = { [Symbol.hasInstance]: function (v) { return v === 9; } };
        var p = new Proxy({}, { has: function (t, k) { return k === "hit"; } });
        var r1 = ({ toString: function () { log += "k"; return "a"; } } in (log += "r", { a: 1 }));
        var r2 = "";
        try { ({ toString: function () { log += "bad"; return "a"; } }) in 42; } catch (e) { r2 = e.name; }
        [
            r1,
            log,
            r2,
            0 in [,],
            1 in [, 2],
            "hit" in p,
            "miss" in p,
            f instanceof F,
            new B() instanceof F,
            new F() instanceof B,
            9 instanceof H,
            8 instanceof H
        ].join(",")
    )JS", "true,rk,TypeError,false,true,true,false,true,true,true,true,false");

    // Optional chaining across members, computed indices, calls, and delete.
    agree(R"JS(
        var log = "";
        var a = null;
        var o = {
            x: 40,
            b: { c: 7 },
            m: function (k) { "use strict"; return this ? this.x + k : "undef"; },
            get nil() { log += "g"; return null; },
            bad: 123
        };
        var e1 = "", e2 = "", e3 = "";
        try { o.bad?.((log += "a", 1)); } catch (e) { e1 = e.name; }
        try { delete (a?.b).c; } catch (e) { e2 = e.name; }
        try { ({ b: null })?.b.c; } catch (e) { e3 = e.name; }
        [
            String(a?.b),
            String(a?.[(() => { throw "boom"; })()]),
            String(a?.(1, (() => { throw "boom"; })())),
            String(a?.b.c()),
            o?.m(2),
            o.m?.(3),
            o["m"]?.(4),
            o?.["m"](5),
            String((a?.b)?.c),
            String((o?.b)?.c),
            String(o.nil?.((log += "skip", 1))),
            delete a?.b.c,
            delete (o?.b).c,
            "c" in o.b,
            e1,
            e2,
            e3,
            log
        ].join(",")
    )JS", "undefined,undefined,undefined,undefined,42,43,44,45,undefined,7,undefined,true,true,false,TypeError,TypeError,TypeError,ag");

    // Spread calls and spread constructors.
    agree(R"JS(
        var big = [];
        for (var i = 0; i < 300; i++) big.push(i);
        function sum(a, b, c, d) { return a + b + c + d; }
        function Box(a, b, c) { this.total = a + b + c; }
        var o = {
            base: 100,
            m: function (a, b, c) { return this.base + a + b + (c || 0); },
            C: Box
        };
        var it = {
            [Symbol.iterator]: function () {
                var i = 0;
                return {
                    next: function () { return i < 2 ? { value: 10 + i++, done: false } : { done: true }; }
                };
            }
        };
        var err = "";
        try { (function () {})(...42); } catch (e) { err = e.name; }
        [
            sum(1, ...[2, 3], 4),
            (function (a, b) { return a + ":" + b; })(...big),
            o.m(...[1, 2]),
            o["m"](...[3, 4, 5]),
            o.m?.(...[6, 7]),
            new Box(1, ...[20, 300]).total,
            new o.C(...[4, 5, 6]).total,
            sum(1, ...it, 2),
            ((a, b, c) => String(a) + ":" + String(b) + ":" + String(c))(...[1, , 3]),
            err
        ].join("|")
    )JS", "10|0:1|103|112|113|321|15|24|1:undefined:3|TypeError");

    // Rich object literals: computed keys, methods, accessors, __proto__, SetFunctionName, and GC.
    agree(R"JS(
        function rec(n) { return n ? rec(n - 1) + 1 : 0; }
        var log = "";
        var base = { inherited: 77 };
        var s1 = Symbol("foo"), s2 = Symbol(), s3 = Symbol("");
        var o = {
            __proto__: base,
            _v: 5,
            [{ toString: function () { log += "k"; return "comp"; } }]: (log += "v", 11),
            m(a) { return this._v + a; },
            ["cm"](b) { return this._v * b; },
            get v() { gc(); return this._v + rec(4); },
            set v(x) { this._v = x + rec(1); },
            get ["cv"]() { return 88; },
            set ["cv"](x) { this._cv = x; },
            [s1]: function () {},
            get [s2]() {},
            set [s3](v) {},
            ["kept"]: function named() {},
            ...{ spreaded: 9 }
        };
        o.v = 10;
        o.cv = 99;
        var nullProto = { __proto__: null };
        var dataProto = { ["__proto__"]: 42 };
        var methodErr = "";
        try { new o.m(); } catch (e) { methodErr = e.name; }
        [
            log,
            o.inherited,
            o.comp,
            o.m(2),
            o.cm(3),
            o.v,
            o.cv,
            o._cv,
            o.spreaded,
            o.m.name,
            o.cm.name,
            o.m.hasOwnProperty("prototype"),
            methodErr,
            o[s1].name,
            Object.getOwnPropertyDescriptor(o, s2).get.name === "get ",
            Object.getOwnPropertyDescriptor(o, s3).set.name,
            o.kept.name,
            Object.getPrototypeOf(nullProto) === null,
            "toString" in nullProto,
            Object.getPrototypeOf(dataProto) === Object.prototype,
            dataProto.__proto__
        ].join("|")
    )JS", "kv|77|11|13|33|15|88|99|9|m|cm|false|TypeError|[foo]|true|set []|named|true|false|true|42");

    // Cross-eval global descriptors, implicit globals, const immutability, and delete persistence.
    {
        TestPage page;
        assert(page.js.eval_bytecode("var v1519 = 10; u1519 = 20; let l1519 = 30; const c1519 = 40; 0;").to_string() == "0");
        assert(page.js.eval_bytecode(
            "Object.getOwnPropertyDescriptor(this, 'v1519').configurable + ',' + "
            "Object.getOwnPropertyDescriptor(this, 'u1519').configurable + ',' + "
            "delete v1519 + ',' + delete u1519 + ',' + typeof u1519 + ',' + delete l1519")
                   .to_string() == "false,true,false,true,undefined,false");
        assert(page.js.eval_bytecode("try { c1519 = 41; } catch(e) { e.name + ':' + c1519 }")
                   .to_string() == "TypeError:40");
    }

    // GC churn with rich object literals, optional chains, spread new, and delete stays flat.
    {
        auto measure_churn = [](bool bytecode) {
            TestPage page;
            const char* warmup = R"JS(
                function Box(a, b) { this.sum = a + b; }
                function step(i) {
                    var o = {
                        get v() { return this.x; },
                        ...{ x: i },
                        ["k" + (i & 3)](d) { return this.v + d; }
                    };
                    var b = new Box(...[o?.v || 0, o?.["k" + (i & 3)]?.(1) || 0]);
                    delete o.x;
                    return b?.sum;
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

    // GC triggered mid-spread getter or mid-delete key conversion must keep operands rooted.
    {
        TestPage page;
        assert(page.js.eval_bytecode(
            "var r = { ...({ get a() { gc(); return 1; }, b: 2 }) };"
            "var o = { a: 10, b: 20 };"
            "delete o[{ toString() { gc(); return 'b'; } }];"
            "function sum(x, y) { return x + y; }"
            "sum(...[r.a, r.b]) + ',' + o.a + ',' + ('b' in o)")
                   .to_string() == "3,10,false");
    }

    // Disassembly emits dedicated opcodes for delete, in, instanceof, spread calls/new, and accessors.
    {
        TestPage page;
        auto dis = [&](const char* src) {
            auto fn = page.js.compile_to_bytecode(src);
            std::ostringstream out;
            fn->chunk.disassemble(out, "ops");
            return out.str();
        };
        const std::string text = dis(R"JS(
            var o = { get x(){ return 1; }, ["y"](){}, __proto__: null };
            "x" in o;
            o instanceof Object;
            delete o.x;
            delete o["y"];
            delete g1519;
            f(...[1]);
            o.y(...[2]);
            new F(...[3]);
        )JS");
        assert(text.find("OP_IN") != std::string::npos);
        assert(text.find("OP_INSTANCE_OF") != std::string::npos);
        assert(text.find("OP_DELETE_PROPERTY") != std::string::npos);
        assert(text.find("OP_DELETE_INDEX") != std::string::npos);
        assert(text.find("OP_DELETE_GLOBAL") != std::string::npos);
        assert(text.find("OP_CALL_SPREAD") != std::string::npos);
        assert(text.find("OP_CALL_METHOD_SPREAD") != std::string::npos);
        assert(text.find("OP_CONSTRUCT_SPREAD") != std::string::npos);
        assert(text.find("OP_OBJECT_DEFINE_ACCESSOR") != std::string::npos);
        assert(text.find("OP_OBJECT_DEFINE_NAMED") != std::string::npos);
        assert(text.find("OP_OBJECT_SET_PROTO") != std::string::npos);
    }

    // Phase 1727 moved object-literal `delete super.x` methods/getters into agreement.
    agree(R"JS(
        function run(fn) { try { fn(); return "ok"; } catch (e) { return e.name; } }
        run(() => ({ m() { delete super.x; } }).m()) + ":" +
        run(() => ({ get x() { delete super.x; } }).x)
    )JS", "ReferenceError:ReferenceError");

    // Phase 1771 enabled `with` statements.
    agree("with ({x:1}) { delete x + ',' + ('x' in {}) }", "true,false");

    // Retained boundary refusals stay explicitly refused.
    refuse("function* g() { yield 1; }");
}
