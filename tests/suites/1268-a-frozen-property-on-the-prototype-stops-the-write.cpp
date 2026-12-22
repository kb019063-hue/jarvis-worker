// Phase 1268, finding 1268: a property that cannot be written refuses the
// write of any object that inherits it, and a *frozen* one did not — `Object.freeze`
// keeps the property map's `writable` bits as they were and answers
// `writable: false` from the bit on the object, so the prototype walk of
// `JsValue::set_property` stepped past it and the receiver grew an own
// property. ECMA-262 §10.1.9.1 OrdinarySet step 2.b.i asks the descriptor,
// which is the frozen answer as much as the `defineProperty` one.
//
// Every answer here is Node v22.22.3's, run over the same script (`node
// probe.js`; the engine takes it through `--run-script` on a blank page). The
// `defineProperty` and getter-only rows are the controls that were right
// before this phase and stay right: the two roads to a read-only property are
// one answer.
TEST(a_frozen_property_on_the_prototype_stops_the_write) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    auto ask = [&js](const char* source) { return js.eval(source).to_string(); };
    auto section = [&](const char* source, const char* want, const char* what) {
        js.eval(source);
        const std::string got = ask("results.join('|')");
        if (got != want) std::cerr << what << ": " << got << "\n";
        assert(got == want);
        return got;
    };

    // ----------------------------------------------------------------
    // 1. A frozen data property on the prototype. Sloppy mode leaves the
    //    receiver alone; strict mode throws the language's TypeError; two
    //    levels up it refuses the same way. The controls are the
    //    `defineProperty` read-only property, which was refused before, a
    //    sealed one (seal makes nothing read-only, so the write lands on the
    //    receiver), and a receiver whose own writable property shadows it.
    // ----------------------------------------------------------------
    section(R"JS(
        var results = [];
        function own(o, k) { return Object.prototype.hasOwnProperty.call(o, k); }
        var p = Object.freeze({ x: 1 });
        var o = Object.create(p);
        o.x = 2;
        results.push('sloppy ' + o.x + ' ' + own(o, 'x'));
        results.push('strict ' + (function () { 'use strict'; try { var t = Object.create(p); t.x = 2; return 'no throw ' + t.x + ' ' + own(t, 'x'); } catch (e) { return e.constructor.name + ' ' + own(t, 'x'); } })());
        var two = Object.create(Object.create(p));
        two.x = 3;
        results.push('two ' + two.x + ' ' + own(two, 'x'));
        var d = {};
        Object.defineProperty(d, 'y', { value: 1, writable: false, configurable: false });
        var od = Object.create(d);
        od.y = 2;
        results.push('defined ' + od.y + ' ' + own(od, 'y'));
        var sealed = Object.seal({ z: 1 });
        var os = Object.create(sealed);
        os.z = 5;
        results.push('sealed ' + os.z + ' ' + own(os, 'z'));
        var shadow = Object.create(p);
        Object.defineProperty(shadow, 'x', { value: 7, writable: true, configurable: true });
        shadow.x = 8;
        results.push('shadow ' + shadow.x);
    )JS",
            "sloppy 1 false|strict TypeError false|two 1 false|defined 1 false|sealed 5 true|shadow 8",
            "frozen property");

    // ----------------------------------------------------------------
    // 2. An array keeps its elements beside the property map, and `length`
    //    with them, so the walk has to see both. A plain array's element and
    //    length are writable and the receiver shadows them; a sealed array's
    //    are too; a frozen array's refuse, index and length alike, and one
    //    past its end is no property at all, so the receiver grows one.
    // ----------------------------------------------------------------
    section(R"JS(
        var results = [];
        function own(o, k) { return Object.prototype.hasOwnProperty.call(o, k); }
        var plain = [1, 2];
        var a = Object.create(plain); a[0] = 9;
        results.push('plain-index ' + a[0] + ' ' + own(a, '0'));
        var b = Object.create(plain); b.length = 5;
        results.push('plain-length ' + b.length + ' ' + own(b, 'length'));
        var sealed = Object.seal([1, 2]);
        var c = Object.create(sealed); c[0] = 9;
        results.push('sealed-index ' + c[0] + ' ' + own(c, '0'));
        var frozen = Object.freeze([1, 2]);
        var d = Object.create(frozen); d[0] = 9;
        results.push('frozen-index ' + d[0] + ' ' + own(d, '0'));
        var e = Object.create(frozen); e.length = 5;
        results.push('frozen-length ' + e.length + ' ' + own(e, 'length'));
        var f = Object.create(frozen); f[6] = 9;
        results.push('frozen-past-end ' + f[6] + ' ' + own(f, '6'));
        var sparse = [];
        sparse[5] = 6;
        var g = Object.create(sparse); g[2] = 7;
        results.push('hole ' + g[2] + ' ' + own(g, '2'));
    )JS",
            "plain-index 9 true|plain-length 5 true|sealed-index 9 true|frozen-index 1 false|"
            "frozen-length 2 false|frozen-past-end 9 true|hole 7 true",
            "frozen array");

    // ----------------------------------------------------------------
    // 3. The other doors: `Reflect.set` says `false` and makes no own
    //    property, `Object.assign` onto the inheriting object throws the
    //    language's TypeError (its `[[Set]]` returned false) while an
    //    unrelated key is copied, an inherited accessor with a setter runs,
    //    and an inherited getter with no setter is refused.
    // ----------------------------------------------------------------
    section(R"JS(
        var results = [];
        function own(o, k) { return Object.prototype.hasOwnProperty.call(o, k); }
        var p = Object.freeze({ x: 1 });
        var o = Object.create(p);
        results.push('reflect ' + Reflect.set(o, 'x', 9) + ' ' + o.x + ' ' + own(o, 'x'));
        results.push('assign ' + (function () { try { Object.assign(Object.create(p), { x: 9 }); return 'no throw'; } catch (e) { return e.constructor.name; } })());
        var q = Object.create(p);
        results.push('assign-other ' + (function () { try { Object.assign(q, { y: 9 }); return 'no throw ' + q.y; } catch (e) { return e.constructor.name; } })());
        var getset = Object.freeze({ get g() { return this.got; }, set g(v) { this.got = v * 2; } });
        var r = Object.create(getset);
        r.g = 4;
        results.push('accessor ' + r.got);
        var getterOnly = { get h() { return 1; } };
        var s = Object.create(getterOnly);
        s.h = 2;
        results.push('getter-only ' + s.h + ' ' + own(s, 'h'));
    )JS",
            "reflect false 1 false|assign TypeError|assign-other no throw 9|accessor 8|getter-only 1 false",
            "other doors");

    // ----------------------------------------------------------------
    // 4. A class prototype frozen whole, a `super.n = 2` over a read-only
    //    property (class bodies are strict, so the refusal is a TypeError and
    //    the object keeps the inherited value), a frozen function's own
    //    `name` — and a plain `Object.create(frozen)` for the ordinary case.
    // ----------------------------------------------------------------
    section(R"JS(
        var results = [];
        function own(o, k) { return Object.prototype.hasOwnProperty.call(o, k); }
        class Base {}
        Object.freeze(Base.prototype);
        class Sub extends Base { read() { return this.m; } }
        var s = new Sub();
        s.m = 5;
        results.push('frozen-class ' + s.m + ' ' + own(s, 'm'));
        class Base2 {}
        Object.defineProperty(Base2.prototype, 'n', { value: 1, writable: false, configurable: true });
        class Sub2 extends Base2 {
          write() { try { super.n = 2; return 'no throw ' + this.n; } catch (e) { return e.constructor.name + ' ' + this.n; } }
        }
        results.push('super ' + new Sub2().write());
        function fn() {}
        Object.freeze(fn);
        var o = Object.create(fn);
        o.name = 'x';
        results.push('frozen-function ' + o.name + ' ' + own(o, 'name'));
        var lit = Object.freeze({ a: 1 });
        var viaClass = Object.create(lit);
        viaClass.a = 2;
        results.push('object-literal ' + viaClass.a + ' ' + own(viaClass, 'a'));
    )JS",
            "frozen-class 5 true|super TypeError 1|frozen-function fn false|object-literal 1 false",
            "class and super");

    // A frozen object still takes nothing itself, and `Object.isFrozen` says
    // what it is: the fix reads the bit, not a new one.
    assert(ask("Object.isFrozen(Object.freeze({ x: 1 }))") == "true");
    assert(ask("(function () { 'use strict'; var f = Object.freeze({ x: 1 });"
               "try { f.x = 2; return 'no throw'; } catch (e) { return e.constructor.name + ' ' + f.x; } })()") ==
           "TypeError 1");
}
