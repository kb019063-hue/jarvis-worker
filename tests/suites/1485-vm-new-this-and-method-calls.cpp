// Phase 1485, finding 1485: the bytecode VM constructs objects via `new`,
// binds `this` and `new.target` lexically and per receiver, preserves
// receivers across method and tagged-template calls, gives each closure its
// own function metadata and prototype, and resolves Window/globalThis bindings.
TEST(vm_new_this_and_method_calls) {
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

    // Constructors, `new`, return overrides, prototypes, and `new.target`.
    agree(R"JS(
        function Box(v) { this.v = v; }
        let b = new Box(42);
        [
            b.v,
            b.constructor === Box,
            Object.getPrototypeOf(b) === Box.prototype,
            Box.prototype.constructor === Box,
            Box.hasOwnProperty("prototype")
        ].join(",")
    )JS", "42,true,true,true,true");
    agree(R"JS(
        function P() { this.a = 1; }
        function O() { this.a = 1; return { b: 2 }; }
        function N() { this.a = 1; return null; }
        function A() { this.a = 1; return function () { return 9; }; }
        function C() { this.a = { b: 7 }; }
        function Empty() { 42; }
        let p = new P(), o = new O(), n = new N(), a = new A();
        [p.a, o.a === undefined, o.b, n.a, typeof a, a(), new C().a.b, Empty() === undefined].join(",")
    )JS", "1,true,2,1,function,9,7,true");
    agree(R"JS(
        function F() { this.x = 5; }
        F.prototype = 123;
        let x = new F();
        function G(a, b) { this.sum = a + b; }
        let B = G.bind({ sum: 99 }, 10);
        let b = new B(7);
        let H = function (v) { this.nt = new.target; this.v = v; };
        function T() {}
        let r = Reflect.construct(H, [3], T);
        let P = new Proxy(function (k) { this.k = k; }, {
            construct: function (t, args) { return { wrapped: args[0] + 1 }; }
        });
        [
            Object.getPrototypeOf(x) === Object.prototype,
            x.x,
            Object.getPrototypeOf(b) === G.prototype,
            b.sum,
            r.nt === T,
            Object.getPrototypeOf(r) === T.prototype,
            r.v,
            new P(4).wrapped
        ].join(",")
    )JS", "true,5,true,17,true,true,3,5");
    agree(R"JS(
        function Factory(x) {
            if (!new.target) return new Factory(x);
            this.x = x;
            this.nested = () => () => new.target === Factory;
        }
        let f1 = Factory(1);
        let f2 = new Factory(2);
        function check() { return () => () => new.target === undefined; }
        [f1.x, f1.nested()(), f2.x, f2.nested()(), check().call({})()].join(",")
    )JS", "1,true,2,true,true");

    // Non-constructor errors and argument evaluation order.
    agree(R"JS(
        let log = "";
        let arrow = (x, y) => x + y;
        let boundArrow = arrow.bind({});
        let o = { m: arrow };
        let errs = [];
        try { new arrow((log += "a,", 1)); } catch (e) { errs.push(e.name + ":" + arrow.name); }
        try { new boundArrow((log += "b,", 1)); } catch (e) { errs.push(e.name); }
        try { new o.m((log += "c,", 1)); } catch (e) { errs.push(e.name); }
        try { new Math.sin((log += "d", 1)); } catch (e) { errs.push(e.name); }
        [log, errs.join("|"), arrow.length, arrow.hasOwnProperty("prototype")].join(";")
    )JS", "a,b,c,d;TypeError:arrow|TypeError|TypeError|TypeError;2;false");

    // Receiver-preserving calls, primitive boxing, arrows, and tagged templates.
    agree(R"JS(
        let o = {
            x: 10,
            m: function (a, b) { return [this.x, a, b].join(":"); },
            s: function () { "use strict"; return this === undefined; },
            t: function (strings, v) { return this.x + ":" + strings[0] + v; }
        };
        let detached = o.m;
        let dStrict = o.s;
        [
            o.m(1),
            o["m"](2, 3, 4),
            ((o.m))(),
            typeof detached(),
            (0, o.m)(1),
            o.s(),
            dStrict(),
            (0, o.s)(),
            o.t`hi${5}`,
            o["t"]`yo${6}`,
            (function (fn) { return fn`z`; })(function (s) { return this === globalThis; })
        ].join("|")
    )JS", "10:1:|10:2:3|10::|string|:1:|false|true|true|10:hi5|10:yo6|true");
    agree(R"JS(
        String.prototype.sloppyBox1485 = function () {
            return typeof this + ":" + (Object.getPrototypeOf(this) === String.prototype) + ":" + this.valueOf();
        };
        String.prototype.strictRaw1485 = function () {
            "use strict";
            return typeof this + ":" + this;
        };
        Number.prototype.strictNum1485 = function () {
            "use strict";
            return typeof this + ":" + this;
        };
        Boolean.prototype.strictBool1485 = function () {
            "use strict";
            return typeof this + ":" + this;
        };
        let o = { x: 42, f: function () { return () => () => this.x; } };
        let fn = o.f()();
        let o2 = { x: 99, fn: fn };
        [
            "hi".sloppyBox1485(),
            "hi".strictRaw1485(),
            (42).strictNum1485(),
            true.strictBool1485(),
            fn(),
            o2.fn(),
            fn.call({ x: 77 }),
            ((x) => this === globalThis)(),
            (function (a, b) { return this.x + a + b; }).apply({ x: 30 }, [4, 5])
        ].join("|")
    )JS", "object:true:hi|string:hi|number:42|boolean:true|42|42|42|true|39");

    // Global-object / Window / globalThis integration and shadowing.
    agree(R"JS(
        var gvar1485 = 10;
        let glet1485 = 20;
        const gconst1485 = 30;
        function closed() { return 99; }
        let closedLex = 7;
        globalThis.gprop1485 = 5;
        gprop1485 = 6;
        gvar1485 += 5;
        this.gvar1485 = this.gvar1485 + 1;
        this.glet1485 = 200;
        [
            this === window,
            window === self,
            self === globalThis,
            this.document === document,
            gvar1485,
            this.gvar1485,
            glet1485,
            this.glet1485,
            this.gconst1485 === undefined,
            gprop1485,
            globalThis.gprop1485,
            closed(),
            closedLex,
            typeof noSuchGlobal1485
        ].join(",")
    )JS", "true,true,true,true,16,16,20,200,true,6,6,99,7,undefined");
    agree(R"JS(
        var { length } = "hello";
        let closed = 0;
        let it = {};
        it[Symbol.iterator] = function () {
            let i = 0;
            return {
                next: function () { return i < 2 ? { value: i++, done: false } : { done: true }; },
                return: function () { closed++; return { done: true }; }
            };
        };
        function helper(n) { return n > 0 ? helper(n - 1) + 1 : 0; }
        Object.defineProperty(globalThis, "dynGetter1485", {
            get: function () { return 40 + helper(2); },
            configurable: true
        });
        [length, [...it].join(":"), closed, dynGetter1485].join("|")
    )JS", "5|0:1|0|42");

    // Distinct closure identity, function properties, strict descriptors, and toString.
    agree(R"JS(
        function make() { return function () {}; }
        function Sloppy(a, b) { return a + b; }
        function Strict(a) { "use strict"; return a; }
        let strictErrs = "";
        try { Strict.arguments; } catch (e) { strictErrs += e.name; }
        try { Strict.caller; } catch (e) { strictErrs += "," + e.name; }
        [
            make() === make(),
            Sloppy.length,
            Sloppy.name,
            Sloppy.arguments === null,
            Sloppy.caller === null,
            Strict.length,
            Strict.name,
            Strict.hasOwnProperty("prototype"),
            strictErrs,
            String(Sloppy) === Sloppy.toString(),
            Sloppy.toString().indexOf("return a + b") >= 0
        ].join("|")
    )JS", "false|2|Sloppy|true|true|1|Strict|true|TypeError,TypeError|true|true");

    // GC rooting during constructors/arrows/global getters and zero cell residue across churn.
    agree(R"JS(
        function Kept(v) {
            this.box = { v: v };
            gc();
            this.read = () => {
                gc();
                return [this.box.v, new.target === Kept];
            };
        }
        let k = new Kept(77);
        gc();
        k.read().join(",")
    )JS", "77,true");
    {
        auto measure_churn = [](bool bytecode) {
            TestPage page;
            const char* warmup =
                "function C(v){ this.v = v; this.f = () => this.v; }"
                "for (var i = 0; i < 100; i++) { var c = new C(i); c.f(); } gc();";
            const char* work =
                "for (var j = 0; j < 1500; j++) { var c = new C(j); c.f(); }";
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

    // Disassembly checks for OP_CALL_METHOD, OP_CONSTRUCT, and OP_CALL distinction.
    {
        TestPage page;
        auto dis = [&](const char* src) {
            auto fn = page.js.compile_to_bytecode(src);
            std::ostringstream out;
            fn->chunk.disassemble(out, "m");
            return out.str();
        };
        const std::string method_asm = dis("o.m(); o['m'](); (o.m)(); o.t`x`;");
        assert(method_asm.find("OP_CALL_METHOD") != std::string::npos);
        assert(method_asm.find("OP_CALL ") == std::string::npos);

        const std::string plain_asm = dis("(0, o.m)(); f();");
        assert(plain_asm.find("OP_CALL ") != std::string::npos);
        assert(plain_asm.find("OP_CALL_METHOD") == std::string::npos);

        const std::string ctor_asm = dis("new F(1, 2);");
        assert(ctor_asm.find("OP_CONSTRUCT") != std::string::npos);
        assert(ctor_asm.find("args=2") != std::string::npos);
    }

    // Cross-engine sequential state between eval_bytecode calls preserves lexical vs var globals.
    {
        TestPage page;
        assert(page.js.eval_bytecode("var v1485 = 11; let l1485 = 22; 0;").to_string() == "0");
        assert(page.js.eval_bytecode("this.v1485 + ',' + (this.l1485 === undefined) + ',' + l1485")
                   .to_string() == "11,true,22");
    }

    // Phase 1771 enabled `with` statements.
    agree("with ({ m() { return this; } }) { m() !== globalThis }", "true", JsType::Boolean);

    // Retained parser / compiler refusal boundaries.
    refuse("function* g() { yield 1; }");
    {
        std::string many_args = "function F(){}; new F(";
        for (int i = 0; i < 256; ++i) {
            if (i) many_args += ",";
            many_args += "1";
        }
        many_args += ")";
        refuse(many_args.c_str());
    }
    {
        TestPage page;
        bool syntax_threw = false;
        try {
            (void)page.js.compile_to_bytecode("new.target");
        } catch (const std::runtime_error&) {
            syntax_threw = true;
        }
        assert(syntax_threw);
    }
}
