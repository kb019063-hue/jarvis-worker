// Phase 1727, finding 1727: the bytecode VM compiles classes (`ClassDeclStmt` /
// `ClassExpr` with `extends`, constructors, methods, accessors, instance/static
// fields, static blocks, and `accessor` fields), `super`/`[[HomeObject]]`
// property/method/call/write/update operations (including object-literal methods
// and accessors), and private `#fields`/`#methods`/`#accessors`/`#in` brand
// checks.
TEST(vm_classes_super_and_private_members) {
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
        } catch (const std::runtime_error& e) {
            threw = std::string(e.what()).find("not supported by the bytecode compiler") != std::string::npos ||
                    std::string(e.what()).find("AST interpreter") != std::string::npos;
        }
        assert(threw);
    };

    // 1. Object-literal [[HomeObject]], super reads/writes/compounds/updates/deletes, and arrows.
    agree(R"JS(
        var base = {
            x: 10,
            get y() { return this.v + 1; },
            m(k) { return this.v + k; },
            set s(val) { this.got = val; }
        };
        var obj = {
            __proto__: base,
            v: 5,
            run() {
                super.s = 9;
                var arrow = () => super.x;
                return [arrow(), super.y, super.m(2), this.got].join(",");
            }
        };
        obj.run()
    )JS", "10,6,7,9");
    agree(R"JS(
        var base = { x: 3, z: 0 };
        var obj = {
            __proto__: base,
            run() {
                var log = "";
                var k = { toString() { log += "k"; return "x"; } };
                var c = (super[k] += 4);
                var p = super[k]++;
                super.z ||= 11;
                super.z &&= 12;
                super.w ??= 13;
                return [log, c, p, obj.x, base.x, obj.z, obj.w].join(",");
            }
        };
        obj.run()
    )JS", "kkkk,7,3,4,3,11,13");
    agree(R"JS(
        var b1 = { x: 1 }, b2 = { x: 2 };
        var o = { __proto__: b1, get g() { return super.x; }, set g(v) { super.x = v; } };
        var first = o.g;
        Object.setPrototypeOf(o, b2);
        var second = o.g;
        o.g = 99;
        [first, second, o.x, b2.x].join(",")
    )JS", "1,2,99,2");
    agree(R"JS(
        var nullSuper = {
            __proto__: null,
            r() {
                var hits = 0;
                try { return super[hits++, "x"]; } catch (e) { return hits + ":" + e.name; }
            },
            w() {
                var rhs = 0;
                try { super.x = (rhs++, 1); return "ok"; } catch (e) { return rhs + ":" + e.name; }
            }
        };
        nullSuper.r() + "|" + nullSuper.w()
    )JS", "1:TypeError|1:TypeError");
    {
        // ECMA-262 §13.3.11: super.tag`...` keeps `this === receiver` on the VM (matching Node).
        TestPage page;
        assert(page.js.eval_bytecode(R"JS(
            var o = {
                __proto__: { tag(s, v) { return this.p + ":" + s.join("|") + ":" + v; } },
                p: "H",
                m() { return super.tag`a${1}b`; }
            };
            o.m()
        )JS").to_string() == "H:a|b:1");
    }

    // 2. Classes, extends, super(), derived constructor semantics, new.target, and built-in subclasses.
    agree(R"JS(
        class Base {
            constructor(x) { this.x = x; }
            m() { return this.x + 1; }
        }
        class Derived extends Base {
            constructor(x) { super(x); this.y = x * 2; }
            m() { return super.m() + ":" + this.y; }
        }
        class DefaultDerived extends Base {}
        [new Derived(5).m(), new DefaultDerived(9).x].join("|")
    )JS", "6:10|9");
    agree(R"JS(
        class B { constructor(x) { this.x = x; } }
        class TdzBody extends B {
            constructor() { try { return this.x; } catch (e) { return { err: e.name }; } }
        }
        class TdzDefault extends B { constructor(a = this.x) { super(1); } }
        class SuperDefault extends B { constructor(a = (super(4), this.x + 1)) { this.a = a; } }
        class SuperArrow extends B { constructor() { (() => super(8))(); } }
        class PrimRet extends B { constructor() { try { return 42; } catch (e) { return {}; } } }
        class UndefRet extends B { constructor() { return; } }
        class ObjRet extends B { constructor() { return { custom: 7 }; } }
        class DupSuper extends B {
            constructor() {
                super(1);
                try { super(2); } catch (e) { this.err = e.name; }
            }
        }
        function catchName(fn) { try { fn(); return "ok"; } catch (e) { return e.name; } }
        [
            new TdzBody().err,
            catchName(() => new TdzDefault()),
            new SuperDefault().a,
            new SuperArrow().x,
            catchName(() => new PrimRet()),
            catchName(() => new UndefRet()),
            new ObjRet().custom,
            new DupSuper().err
        ].join(",")
    )JS", "ReferenceError,ReferenceError,5,8,TypeError,ReferenceError,7,ReferenceError");
    agree(R"JS(
        class NullBase extends null { constructor() { return { ok: 1 }; } }
        class NullSuper extends null { constructor() { super(); } }
        function catchName(fn) { try { fn(); return "ok"; } catch (e) { return e.name; } }
        const Anon = class {};
        class Named {}
        [
            new NullBase().ok,
            catchName(() => new NullSuper()),
            catchName(() => (class extends 123 {})),
            catchName(() => (class extends (() => {}) {})),
            catchName(() => (class extends (function() {}).bind(null) {})),
            catchName(() => Named()),
            catchName(() => Anon()),
            Anon.name
        ].join(",")
    )JS", "1,TypeError,TypeError,TypeError,TypeError,TypeError,TypeError,Anon");
    agree(R"JS(
        class List extends Array { sum() { return this.reduce((a, b) => a + b, 0); } }
        class MyErr extends Error {}
        class Base { constructor() { this.nt = new.target; } }
        class Sub extends Base {}
        var l = new List(1, 2, 3);
        var e = new MyErr("boom");
        var b = Base.bind(null);
        var boundProtoErr = "ok";
        try { class BoundSub extends b {} } catch (ex) { boundProtoErr = ex.name; }
        var p = new Proxy(Base, {});
        class ProxySub extends p { z = 5; }
        [
            l instanceof List, l instanceof Array, l.length, l.sum(), new List(3).hasOwnProperty(0),
            e instanceof MyErr, e instanceof Error, e.message,
            new Base().nt === Base, new Sub().nt === Sub, Reflect.construct(Base, [], Sub).nt === Sub,
            boundProtoErr,
            new ProxySub().z
        ].join(",")
    )JS", "true,true,3,6,false,true,true,boom,true,true,true,TypeError,5");

    // 3. Class TDZ, descriptors, SetFunctionName, static blocks, fields, and prototypes.
    agree(R"JS(
        var blockTdz;
        {
            try { new BlockCls(); } catch (e) { blockTdz = e.name; }
            class BlockCls {}
        }
        class C {
            static m() { try { C = 1; return "ok"; } catch (e) { return e.name; } }
        }
        var k = Symbol("sym");
        var o1 = { a: class { static name() {} } };
        var o2 = { [k]: class { static name() {} } };
        var o3 = { [k]: class { static name = "field"; } };
        class Src { static get [Symbol.toStringTag]() { return "Src"; } }
        [blockTdz, C.m(), typeof o1.a.name, o2[k].name, o3[k].name, Src.toString().indexOf("class Src") === 0].join(",")
    )JS", "ReferenceError,TypeError,function,[sym],field,true");
    agree(R"JS(
        class Base { static sm() { return 10; } m() { return 20; } }
        var sk = Symbol("fn");
        class Sub extends Base {
            static a = 1;
            static { this.b = this.a + super.sm(); }
            static c = () => super.sm() + this.b;
            f = super.m() + 1;
            g = () => super.m() + this.f;
            [sk] = () => {};
            namedFn = function() {};
            nt = new.target;
            static snt = new.target;
        }
        var s = new Sub();
        var frozenErr = "ok";
        try { new (class { f = Object.freeze(this); g = 1; })(); } catch (e) { frozenErr = e.name; }
        var protoErr = "ok";
        try { class Bad { static ["proto" + "type"] = 1; } } catch (e) { protoErr = e.name; }
        [Sub.a, Sub.b, Sub.c(), s.f, s.g(), s[sk].name, s.namedFn.name, String(s.nt), String(Sub.snt), frozenErr, protoErr].join(",")
    )JS", "1,11,21,21,41,[fn],namedFn,undefined,undefined,TypeError,TypeError");

    // 4. Private fields, methods, accessors, static privates, #in, accessor fields, and nested classes.
    agree(R"JS(
        class A {
            #x = 10;
            static #s = 20;
            get #y() { return this.#x + 1; }
            set #y(v) { this.#x = v; }
            #m(d) { return this.#y + d; }
            accessor acc = 3;
            static accessor sacc = 4;
            run() {
                this.#x += 2;
                var prev = this.#x++;
                [this.#x, this.#y] = [5, 30];
                ({ a: this.#x } = { a: 7 });
                var list = [];
                for (var v of [1, 2]) { this.#x += v; list.push(this.#x); }
                this.acc += 5;
                A.sacc += 6;
                return [
                    prev, this.#m(1), this.#x, A.#s,
                    #x in this, #s in A, #x in {},
                    list.join("|"), this.acc, A.sacc
                ].join(",");
            }
        }
        new A().run()
    )JS", "12,12,10,20,true,true,false,8|10,8,10");
    agree(R"JS(
        class A {
            #x = 1;
            #m() {}
            get #g() { return 1; }
            static #s = 2;
            static getS() { return this.#s; }
            errors(o) {
                var out = [];
                try { o.#x; } catch (e) { out.push(e.name); }
                try { o.#x = 2; } catch (e) { out.push(e.name); }
                try { this.#m = 1; } catch (e) { out.push(e.name); }
                try { this.#g = 2; } catch (e) { out.push(e.name); }
                try { #x in 1; } catch (e) { out.push(e.name); }
                return out.join(",");
            }
        }
        class B extends A {}
        class Outer {
            #a = 1;
            #b = 2;
            test() {
                class Inner {
                    #a = 10;
                    read(o) { return this.#a + ":" + o.#b; }
                }
                return new Inner().read(this);
            }
        }
        var statErr = "ok";
        try { B.getS(); } catch (e) { statErr = e.name; }
        [new A().errors({}), new A().errors(null), statErr, new Outer().test()].join("|")
    )JS", "TypeError,TypeError,TypeError,TypeError,TypeError|TypeError,TypeError,TypeError,TypeError,TypeError|TypeError|10:2");

    // 5. GC churn parity across classes, field initializers, super(), private brands, and closures.
    {
        auto measure_churn = [](bool bytecode) {
            TestPage page;
            const char* warmup = R"JS(
                class Base {
                    constructor(v) { this.base = v; }
                    m() { return this.base + 1; }
                }
                function step(n) {
                    class Sub extends Base {
                        #p = n;
                        static #s = 1;
                        f = () => super.m() + this.#p;
                        static { this.tag = Sub.#s; }
                        constructor(v) { super(v); }
                    }
                    var inst = new Sub(n);
                    return inst.f() + Sub.tag;
                }
                for (var i = 0; i < 60; i++) step(i);
                gc();
            )JS";
            const char* work = "for (var j = 0; j < 400; j++) step(j);";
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

    // 6. Disassembly emits dedicated class/super/private opcodes.
    {
        TestPage page;
        auto fn = page.js.compile_to_bytecode(R"JS(
            class Base { m() { return 1; } }
            class Sub extends Base {
                #p = 2;
                f = super.m();
                constructor() { super(); }
                get() { this.#p += 1; return #p in this ? this.#p : 0; }
            }
        )JS");
        std::ostringstream out;
        auto dump = [&](auto& self, const BytecodeFunction& bf) -> void {
            bf.chunk.disassemble(out, bf.name);
            for (const auto& sub : bf.sub_functions) self(self, *sub);
        };
        dump(dump, *fn);
        const std::string text = out.str();
        assert(text.find("OP_CLASS_BUILD") != std::string::npos);
        assert(text.find("OP_GET_HOME_OBJECT") != std::string::npos);
        assert(text.find("OP_GET_SUPER") != std::string::npos);
        assert(text.find("OP_SUPER_CALL") != std::string::npos);
        assert(text.find("OP_INIT_SUPER_STATE") != std::string::npos);
        assert(text.find("OP_INIT_CLASS_FIELDS") != std::string::npos);
        assert(text.find("OP_NEW_PRIVATE_NAME") != std::string::npos);
        assert(text.find("OP_GET_PRIVATE") != std::string::npos);
        assert(text.find("OP_SET_PRIVATE") != std::string::npos);
        assert(text.find("OP_HAS_PRIVATE") != std::string::npos);
    }

    // 7. Top-level lexical class isolation and cross-engine inheritance.
    {
        TestPage page;
        assert(page.js.eval_bytecode(
            "var AstBase = (0, eval)('(class { constructor(x) { this.x = x; } f = 9; })');"
            "class VmSub1727 extends AstBase { #g = 3; read() { return this.x + ':' + this.f + ':' + this.#g; } }"
            "var v1727 = new VmSub1727(4).read();"
            "v1727").to_string() == "4:9:3");
        assert(page.js.eval_bytecode("this.v1727 + ',' + (typeof this.VmSub1727)").to_string() == "4:9:3,undefined");
    }

    // Phase 1771 moved `with` statements into agreement.
    agree("with ({ x: 9 }) { String(x) }", "9");

    // 8. Retained refusal boundaries stay explicitly refused.
    refuse("function* g() { yield 1; }");
    refuse("async function a() { await 1; }");
    refuse("async function f() { for await (var x of [1]) {} }");
    refuse("class A { *m() { yield 1; } }");
    refuse("class A { m() { return eval('1'); } }");
}
