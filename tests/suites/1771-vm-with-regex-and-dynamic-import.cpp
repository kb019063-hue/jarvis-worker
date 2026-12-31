// Phase 1771, finding 1771: the bytecode VM compiles `with` statements
// (`WithStmt`), regular-expression literals (`RegexLiteralExpr`), and dynamic
// `import()` (`ImportCallExpr`, including referrer `ScriptOrModule` propagation
// through compiled closures and `m_interpreter == nullptr` fallback).
TEST(vm_with_regex_and_dynamic_import) {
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
                    std::string(e.what()).find("AST interpreter") != std::string::npos ||
                    std::string(e.what()).find("Too many local variables in scope") != std::string::npos ||
                    std::string(e.what()).find("Too many nested 'with' scopes") != std::string::npos;
        }
        assert(threw);
    };

    // 1. Regex literals: fresh instances, flags, captures, named groups, and inside `with`.
    agree("/abc/gi.source + ':' + /abc/gi.flags", "abc:gi");
    agree(R"JS(
        var seen = [];
        for (var i = 0; i < 3; i++) {
            var re = /a/g;
            seen.push(re.lastIndex);
            re.exec("aa");
        }
        seen.join(",")
    )JS", "0,0,0");
    agree("'hi42'.match(/(\\w+?)(\\d+)/)[2] + '|' + /(?<k>\\d+)/u.exec('a99b').groups.k", "42|99");
    agree("with ({ s: 'x12y' }) { /(?<n>\\d+)/.exec(s).groups.n }", "12");

    // 2. Dynamic import(): Promise return, ToString ordering, options validation, and inside `with`.
    agree("typeof import('./a.js').then", "function");
    agree(R"JS(
        var log = [];
        try {
            import({ toString() { log.push("spec"); return "./a.js"; } },
                   { get with() { log.push("opts"); return {}; } });
        } catch (e) {}
        log.join(",")
    )JS", "spec,opts");
    agree(R"JS(
        var log = [];
        try {
            import({ toString() { log.push("s"); throw "stop"; } },
                   { get with() { log.push("o"); return {}; } });
        } catch (e) { log.push(e); }
        log.join(",")
    )JS", "s,stop");
    agree("var o = { sp: './x.js' }; with (o) { typeof import(sp) }", "object");
    {
        // Dynamic import validation rejections match tree-walker Promise rejections,
        // and custom dynamic import handler receives captured ScriptOrModule referrer
        // across compiled function boundaries (including exception unwind).
        TestPage page;
        struct RecordedImport {
            std::string spec;
            JsInterpreter::ImportAttributes attrs;
            std::string referrer;
        };
        std::vector<RecordedImport> seen;
        page.js.set_dynamic_import_handler(
            [&](const std::string& spec,
                const JsInterpreter::ImportAttributes& attrs,
                const JsInterpreter::ScriptOrModuleRecord& referrer) -> JsValue {
                seen.push_back({spec, attrs, referrer.has_script ? referrer.base_url : "<none>"});
                return Promise::make_resolved(JsValue::make_string("ok:" + spec));
            });

        assert(page.js.push_script_or_module({true, "https://a.example/dir/mod1.js"}));
        page.js.eval_bytecode(R"JS(
            globalThis.loadFromA = function() {
                return import('./m.json', { with: { type: 'json' } });
            };
            globalThis.failAfterImport = function() {
                import('./during.js');
                throw new Error('unwind');
            };
        )JS");
        page.js.pop_script_or_module();

        assert(page.js.push_script_or_module({true, "https://b.example/main.js"}));
        page.js.eval_bytecode(R"JS(
            globalThis.resA = '';
            loadFromA().then(function(v) { globalThis.resA = v; });
            try { failAfterImport(); } catch (e) {}
            import('./after.js');
            globalThis.badOpts = '';
            import('./c.js', 42).catch(function(e) { globalThis.badOpts = e.name; });
            globalThis.badType = '';
            import('./c.js', { with: { type: 1 } }).catch(function(e) { globalThis.badType = e.name; });
        )JS");
        page.js.pop_script_or_module();

        EventLoop::default_loop().run_microtasks();
        assert(seen.size() == 3);
        assert(seen[0].spec == "./m.json");
        assert(seen[0].attrs.size() == 1 && seen[0].attrs[0].first == "type" && seen[0].attrs[0].second == "json");
        assert(seen[0].referrer == "https://a.example/dir/mod1.js");
        assert(seen[1].spec == "./during.js");
        assert(seen[1].referrer == "https://a.example/dir/mod1.js");
        assert(seen[2].spec == "./after.js");
        assert(seen[2].referrer == "https://b.example/main.js");
        assert(page.js.eval("resA + '|' + badOpts + '|' + badType").to_string() ==
               "ok:./m.json|TypeError|TypeError");
    }

    // 3. Standalone VM (m_interpreter == nullptr) handles OpImportCall & OpWith cleanly.
    {
        TestPage parser_host;
        auto fn = parser_host.js.compile_to_bytecode(
            "var o = { x: 4, s: './x.js' }; with (o) { typeof import(s) + ':' + x }");
        VM vm;
        assert(vm.interpret(fn).to_string() == "object:4");

        auto bad = parser_host.js.compile_to_bytecode("import('./x.js', 123)");
        JsValue p = vm.interpret(bad);
        auto st = Promise::state_of(p);
        assert(st != nullptr && st->state == PromiseState::Rejected);
    }

    // 4. `with` lookups, prototype shadow, ToObject boxing, and nullish throws.
    agree(R"JS(
        var x = 1, y = 2, z = 3;
        var a = { x: 10, y: 20 }, b = { y: 200 };
        var out = [];
        with (a) {
            out.push(x, y, z);
            with (b) { out.push(x, y, z); y = 201; x = 11; z = 31; }
            out.push(x, y, z);
        }
        out.concat([x, y, z, a.x, a.y, b.y]).join(",")
    )JS", "10,20,3,10,200,3,11,20,31,1,2,31,11,20,201");
    agree(R"JS(
        var proto = { p: 1, q: 2 };
        var obj = Object.create(proto);
        obj.q = 20;
        var p = 99;
        var out = [];
        with (obj) {
            out.push(p, q);
            p = 5;
            out.push(p, proto.p, Object.prototype.hasOwnProperty.call(obj, "p"));
        }
        out.concat([p]).join(",")
    )JS", "1,20,5,1,true,99");
    agree(R"JS(
        var out = [];
        with ("hello") { out.push(length, toUpperCase()); }
        with (3.5) { out.push(toFixed(2)); }
        with (true) { out.push(valueOf()); }
        for (var v of [null, undefined]) {
            try { with (v) { out.push("bad"); } } catch (e) { out.push(e.name); }
        }
        out.join(",")
    )JS", "5,HELLO,3.50,true,TypeError,TypeError");

    // 5. Symbol.unscopables (Array.prototype + custom + Proxy has ordering).
    agree(R"JS(
        var at='A', copyWithin='CW', entries='E', fill='F', find='FI', findIndex='FX',
            findLast='FL', findLastIndex='FLX', flat='FT', flatMap='FM', includes='I',
            keys='K', toReversed='TR', toSorted='TS', toSpliced='TP', values='V';
        var arr = [10, 20];
        with (arr) {
            push(30);
            [at, copyWithin, entries, fill, find, findIndex, findLast, findLastIndex,
             flat, flatMap, includes, keys, toReversed, toSorted, toSpliced, values,
             length, join("-")].join(",")
        }
    )JS", "A,CW,E,F,FI,FX,FL,FLX,FT,FM,I,K,TR,TS,TP,V,3,10-20-30");
    agree(R"JS(
        var log = [], p = new Proxy({ a: 1, [Symbol.unscopables]: { a: true } }, {
            has(t, k) { log.push(String(k)); return k in t; }
        });
        var missLog = [], pMiss = new Proxy({}, {
            has(t, k) { missLog.push(String(k)); return false; },
            get(t, k) { missLog.push("get:" + String(k)); return {}; }
        });
        var a = 99, z = 7, r1, r2;
        with (p) { r1 = a; }
        with (pMiss) { r2 = z; }
        [r1, log.join(","), r2, missLog.join(",")].join("|")
    )JS", "99|r1,a|7|r2,z");

    // 6. WithBaseObject, typeof, delete, var hoisting, lexical shadowing, TDZ, and NFE.
    agree(R"JS(
        var outer = function() { 'use strict'; return this === undefined; };
        var obj = {
            tag: "OBJ",
            m() { 'use strict'; return this === obj ? this.tag : "bad"; },
            t(s, v) { 'use strict'; return (this === obj) + ":" + s[0] + v; },
            opt(x) { return this === obj ? x * 2 : -1; },
            'this': 999
        };
        with (obj) {
            [m(), (m)(), (0, m).call(undefined), outer(), t`k=${42}`, opt?.(5), this !== 999].join(",")
        }
    )JS", "OBJ,OBJ,bad,true,true:k=42,10,true");
    agree(R"JS(
        var log = [], u = "oU", x = "oX";
        var o = {
            get a() { log.push("a"); return 1; },
            get u() { log.push("u"); return 2; },
            x: "iX",
            [Symbol.unscopables]: { u: true }
        };
        Object.defineProperty(o, "nc", { value: 3, configurable: false });
        globalThis.g1771 = 8;
        with (o) {
            [typeof a, typeof u, typeof nope1771, delete x, "x" in o, x,
             delete nc, o.nc, delete u, o.u, delete g1771, typeof g1771,
             delete missing1771].concat(log).join(",")
        }
    )JS", "number,string,undefined,true,false,oX,false,3,false,2,true,undefined,true,a,u");
    agree(R"JS(
        (function() {
            var o = { x: 10, a: 1 };
            with (o) { var x = 20; var y = 30; var [a, b] = [100, 200]; }
            return [o.x, o.y, typeof x, x, y, o.a, o.b, typeof a, a, b].join(",");
        })()
    )JS", "20,,undefined,,30,100,,undefined,,200");
    agree(R"JS(
        var o = { v: "with", a: 77 };
        var out = [];
        with (o) {
            out.push(v);
            { let v = "let"; out.push(v); }
            out.push(v);
            try { ((a = a) => a)(); } catch (e) { out.push(e.name); }
        }
        out.join(",")
    )JS", "with,let,with,ReferenceError");
    agree(R"JS(
        var o = { a: 77 };
        try { with (o) { try { throw {}; } catch ({ a = a }) {} } }
        catch (e) { e.name }
    )JS", "ReferenceError");

    // 7. Compound/logical/update operators, strict deletion & non-writable checks, destructuring & loops.
    agree(R"JS(
        var o = { x: 5, f: 0, t: 1, z: null };
        with (o) {
            x += 3;
            [x++, ++x, x--, x, f ||= 7, t &&= 9, z ??= 11, f &&= 99, o.x, o.f, o.t, o.z].join(",")
        }
    )JS", "8,10,10,9,7,9,11,99,9,99,9,11");
    agree(R"JS(
        (function() {
            var y = 10;
            return (function() {
                with ({}) {
                    return [y++, ++y, y--, --y, (y += 5), (y ||= 99), (y &&= 7), y].join(",");
                }
            })();
        })()
    )JS", "10,12,12,10,15,15,7,7");
    agree(R"JS(
        var o = { x: 1 };
        with (o) { x = (delete o.x, 42); }
        var o2 = { x: 1 }, s1, s2;
        Object.defineProperty(o2, "ro", { value: 5, writable: false });
        with (o2) {
            s1 = function() { 'use strict'; return x = (delete o2.x, 42); };
            s2 = function() { 'use strict'; ro = 6; };
        }
        var r1, r2;
        try { s1(); } catch (e) { r1 = e.name; }
        try { s2(); } catch (e) { r2 = e.name; }
        [o.x, r1, r2].join(",")
    )JS", "42,ReferenceError,TypeError");
    agree(R"JS(
        var o = { a: 0, b: 0, r: 0, k: "" };
        var seen = [];
        with (o) {
            [a, b, ...r] = [10, 20, 30, 40];
            ({ x: a = 7, b } = { x: undefined, b: 8 });
            for (k in { p: 1, q: 2 }) seen.push(o.k);
            for (k of [3, 4]) seen.push(o.k);
        }
        [o.a, o.b, o.r.join("-"), seen.join(",")].join("|")
    )JS", "7|8|30-40|p,q,3,4");

    // 8. Closures outliving `with`, classes, depth boundaries, NFE/arguments/Annex B, and control flow.
    agree(R"JS(
        function mk(o) { with (o) { return () => ++c; } }
        var box = { c: 10 };
        var inc = mk(box);
        var C;
        with ({ base: 5 }) { C = class { v = base; m() { return base + 1; } }; }
        var inst = new C();
        var depthRes = (function() {
            var o1 = { a: 1, b: 2 };
            with (o1) {
                let a = 100;
                return (function() { with ({ b: 20 }) { return a + b; } })();
            }
        })();
        [inc(), inc(), box.c, inst.v, inst.m(), depthRes].join(",")
    )JS", "11,12,12,5,6,120");
    agree(R"JS(
        (function f() {
            var o = { f: 99, arguments: 55 };
            with (o) {
                var inner = function f() { return typeof f + ':' + (() => typeof f)(); };
                return [f, inner(), arguments].join(",");
            }
        })()
    )JS", "99,function:function,55");
    agree("(function() { var o = { f: 1 }; with (o) { { function f() { return 2; } } } return o.f + ':' + f(); })()", "1:2");
    agree(R"JS(
        (function() {
            var f;
            for (var i = 0; i < 2; i++) {
                var o = { x: 10 + i };
                with (o) {
                    try { if (i === 0) continue; break; }
                    finally { if (i === 1) f = () => x; }
                }
            }
            return f();
        })()
    )JS", "11", JsType::Number);
    agree(R"JS(
        (function(k) {
            var o = { x: 7 };
            switch (k) {
                case 1:
                    with (o) { if (x === 7) break; }
                    return 0;
            }
            return 42;
        })(1)
    )JS", "42", JsType::Number);
    agree("5; with ({}) {}", "undefined", JsType::Undefined);
    agree("5; with ({ a: 3 }) { a }", "3", JsType::Number);
    agree("5; lbl: with ({}) { 9; break lbl; }", "9", JsType::Number);
    agree("5; while (true) { 9; with ({}) { break; } }", "undefined", JsType::Undefined);

    // 9. GC stress while live `with` references, `@@unscopables`, and `import()` values sit on VM stack.
    agree(R"JS(
        var o = {
            x: 10,
            get y() { gc(); return 20; },
            get [Symbol.unscopables]() { gc(); return { hidden: true }; },
            hidden: 999
        };
        var hidden = 5;
        var p = new Proxy(o, {
            has(t, k) { gc(); return k in t; }
        });
        var res;
        with (p) {
            x = (gc(), y + hidden);
            res = [x, typeof import({ toString() { gc(); return "./g.js"; } },
                                      { get with() { gc(); return {}; } }).then].join(":");
        }
        res + ":" + o.x
    )JS", "25:function:25");

    // 10. Disassembly verifies all 9 opcodes are emitted.
    {
        TestPage page;
        auto fn = page.js.compile_to_bytecode(R"JS(
            var re = /abc/i;
            var p = import("./x.js");
            with ({ a: 1, b() { return 2; }, c: 3 }) {
                a = a + b();
                delete c;
            }
        )JS");
        std::ostringstream out;
        fn->chunk.disassemble(out, "with_regex_import");
        std::string asm_text = out.str();
        for (const char* op : {
                 "OP_REGEXP",
                 "OP_TO_STRING",
                 "OP_IMPORT_CALL",
                 "OP_TO_OBJECT",
                 "OP_RESOLVE_WITH_READ",
                 "OP_RESOLVE_WITH_CALL",
                 "OP_RESOLVE_WITH_REF",
                 "OP_SET_PROPERTY_WITH",
                 "OP_DELETE_WITH",
             }) {
            assert(asm_text.find(op) != std::string::npos);
        }
    }

    // 11. Retained refusal boundaries (direct eval inside with, deep >255 nesting, generators/async).
    refuse("with ({ a: 1 }) { eval('a'); }");
    refuse("with ({ eval: function(x) { return x; } }) { eval('1'); }");
    {
        std::string deep;
        for (int i = 0; i < 257; ++i) deep += "with ({}) { ";
        deep += "1;";
        for (int i = 0; i < 257; ++i) deep += " }";
        refuse(deep.c_str());
    }
    refuse("function* g() { yield 1; }");
}
