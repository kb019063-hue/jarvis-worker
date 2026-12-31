// Phase 1645, finding 1645: the bytecode VM compiles non-simple parameters
// (default expressions with TDZ and inferred names, rest parameters, and
// destructuring parameter patterns), ECMA-262 §10.2.11 parameter/body scope
// separation, and mapped/unmapped `arguments` exotic objects while keeping
// direct `eval` inside functions and local scopes explicitly refused.
TEST(vm_non_simple_params_and_arguments) {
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
            threw = std::string(e.what()).find("not supported by the bytecode compiler") != std::string::npos;
        }
        assert(threw);
    };

    // 1. Default parameters, TDZ ordering, Function.length, and name inference.
    agree(R"JS(
        function f(a = 1, b = a + 2, c = b * 3) { return [a, b, c].join(","); }
        [f(), f(10), f(undefined, 5), f(null, false)].join("|")
    )JS", "1,3,9|10,12,36|1,5,15|,false,0");
    agree(R"JS(
        var arrow = (a = 1, b = a + 2) => a + ":" + b;
        arrow() + "|" + arrow(4) + "|" + arrow(undefined, 9)
    )JS", "1:3|4:6|1:9");
    agree(R"JS(
        function errName(fn) {
            try { fn(); return "ok"; } catch (e) { return e.name; }
        }
        [
            errName(() => ((a = b, b = 1) => a)()),
            errName(() => ((a = () => b, b = (a(), 1)) => a())()),
            errName(() => (function({ a = b }, b = 1) { return a; })({}))
        ].join(",")
    )JS", "ReferenceError,ReferenceError,ReferenceError");
    agree(R"JS(
        [
            (function(a = 1) {}).length,
            (function(a, b = 1, c) {}).length,
            (function(a, b, ...r) {}).length,
            (function([a], { b }) {}).length
        ].join(",")
    )JS", "0,1,2,2");
    agree(R"JS(
        (function(a = function(){}, b = () => {}, [c = function(){}], { d = () => {} }) {
            return [a.name, b.name, c.name, d.name].join(",");
        })(undefined, undefined, [], {})
    )JS", "a,b,c,d");

    // 2. Rest parameters, destructuring patterns, computed keys, iterator closing, and prototype immunity.
    agree(R"JS(
        function pack(a, ...rest) { return [a, Array.isArray(rest), rest.join(":")].join("|"); }
        [pack(1), pack(1, 2, 3, 4), ((...r) => r.join(","))(7, 8)].join(";")
    )JS", "1|true|;1|true|2:3:4;7,8");
    agree(R"JS(
        (function(a, ...[b, c, ...d]) { return [a, b, c, d.join(":")].join("|"); })(1, 2, 3, 4, 5)
        + ";" +
        (function(...{ length, 0: first }) { return length + ":" + first; })(9, 8)
    )JS", "1|2|3|4:5;2:9");
    agree(R"JS(
        var n = 0;
        var out = (function([a, b = 2], { [n++]: c, d: [e = 5] = [] }) {
            return [a, b, c, e, n].join(",");
        })([1], { 0: 3 });
        var log = [];
        var it = {
            [Symbol.iterator]() {
                return {
                    i: 0,
                    next() { log.push("n"); return { value: ++this.i, done: false }; },
                    return() { log.push("r"); return {}; }
                };
            }
        };
        out + "|" + (function([x]) { return x + ":" + log.join(","); })(it)
    )JS", "1,2,3,5,1|1:n,r");
    agree(R"JS(
        var errs = [];
        try { (function([a]) {})(null); } catch (e) { errs.push(e.name); }
        try { (function({ a }) {})(undefined); } catch (e) { errs.push(e.name); }
        errs.join(",")
    )JS", "TypeError,TypeError");
    agree(R"JS(
        (() => {
            Object.defineProperty(Array.prototype, "0", { value: 99, configurable: true });
            try {
                return (function(a = 1, ...r) {
                    return [a, r.length, arguments.length].join(",");
                })();
            } finally {
                delete Array.prototype[0];
            }
        })()
    )JS", "1,0,0");

    // 3. ECMA-262 §10.2.11 parameter/body scope separation and Annex B blocks.
    agree(R"JS(
        [
            JSON.stringify((function(a, b = () => a) { a = 2; return [a, b()]; })(1)),
            JSON.stringify((function(a, b = () => a) { var a; a = 2; return [a, b()]; })(1)),
            JSON.stringify((function(a, b = () => a) { var a = 9; return [a, b()]; })(1)),
            JSON.stringify((function(a, b = () => a) { function a() { return 7; } return [a(), b()]; })(1)),
            JSON.stringify((function(a, b = () => a) { { var a = 3; } return [a, b()]; })(1)),
            JSON.stringify((function(a, b = () => a) { for (var a of [4]) {} return [a, b()]; })(1)),
            JSON.stringify((function(a, b = () => a) { try { throw 5; } catch (e) { var a = e; } return [a, b()]; })(1))
        ].join("|")
    )JS", "[2,2]|[2,1]|[9,1]|[7,1]|[3,1]|[4,1]|[5,1]");
    agree(R"JS(
        var x = 100;
        var a = (function(p = () => x, q = typeof y) { var x = 200; let y = 300; return p() + ":" + q + ":" + x + ":" + y; })();
        var b = (function(p = () => bval, bval = () => cval, cval = 42) { return p()(); })();
        var c = (function(x, d = () => arguments) { var arguments = 99; return d()[0] + ":" + arguments; })(7);
        var d = (function(x, d = () => arguments) { function arguments() { return 55; } return d()[0] + ":" + arguments(); })(7);
        [a, b, c, d].join("|")
    )JS", "100:undefined:200:300|42|7:99|7:55");
    agree(R"JS(
        [
            (function() { { function arguments() {} } return typeof arguments; })(1),
            (function(arguments) { { function arguments() {} } return typeof arguments; })(1),
            (function(a = 1) { { function b() { return 2; } } return b(); })()
        ].join(",")
    )JS", "function,number,2");

    // 4. arguments exotic objects: mapped, partial redefine, strict/non-simple unmapped, arrow, and >255 spread.
    agree(R"JS(
        (function(a, b) {
            var base = [
                Object.prototype.toString.call(arguments),
                Array.isArray(arguments),
                Object.getPrototypeOf(arguments) === Object.prototype,
                arguments.length,
                0 in arguments,
                1 in arguments
            ].join(",");
            a = 10;
            arguments[1] = 20;
            return base + "|" + [a, b, arguments[0], arguments[1]].join(",");
        })(1)
    )JS", "[object Arguments],false,true,1,true,false|10,,10,20");
    agree(R"JS(
        var dup = (function(a, a) {
            a = 9;
            var r = [arguments[0], arguments[1], a];
            arguments[0] = 5;
            return r.concat([a, arguments[0], arguments[1]]).join(",");
        })(1, 2);
        var del = (function(a) {
            delete arguments[0];
            a = 9;
            return [a, 0 in arguments, arguments[0]].join(",");
        })(1);
        dup + "|" + del
    )JS", "1,9,9,9,5,9|9,false,");
    agree(R"JS(
        var r1 = (function(a) {
            Object.defineProperty(arguments, "0", { configurable: false });
            var out = [delete arguments[0], a, arguments[0]];
            a = 2; out.push(a, arguments[0]);
            arguments[0] = 3; out.push(a, arguments[0]);
            Object.defineProperty(arguments, "0", { value: 4 });
            out.push(a, arguments[0]);
            Object.defineProperty(arguments, "0", { writable: false });
            a = 9;
            out.push(a, arguments[0]);
            return out.join(",");
        })(1);
        var r2 = (function(a) {
            Object.defineProperty(arguments, "0", { enumerable: false });
            a = 7;
            Object.defineProperty(arguments, "0", { get() { return 99; }, configurable: true });
            a = 11;
            return a + "," + arguments[0];
        })(1);
        var r3 = (function(a) {
            Object.freeze(arguments);
            a = 13;
            return [a, arguments[0], Object.isFrozen(arguments)].join(",");
        })(1);
        r1 + "|" + r2 + "|" + r3
    )JS", "false,1,1,2,2,3,3,4,4,9,4|11,99|13,1,true");
    agree(R"JS(
        var fpT = Object.getOwnPropertyDescriptor(Function.prototype, "caller").get;
        var sArgs = (function() { "use strict"; return arguments; })(1);
        var sDesc = Object.getOwnPropertyDescriptor(sArgs, "callee");
        var nsDesc, nsErr = "no";
        (function(a = 1) {
            a = 9;
            nsDesc = Object.getOwnPropertyDescriptor(arguments, "callee");
            try { arguments.callee; } catch (e) { nsErr = e.name; }
        })(2);
        var methodRes = ({ m(a) { arguments[0] = 9; return [a, arguments[0], typeof arguments.callee].join(","); } }).m(2);
        var arrowRes = (function(x) { return ((a = arguments[0]) => a + ":" + x)(); })(55);
        [
            sDesc.get === fpT, sDesc.get === sDesc.set, sDesc.enumerable, sDesc.configurable,
            nsDesc.get === fpT, nsErr, methodRes, arrowRes
        ].join("|")
    )JS", "true|true|false|false|true|TypeError|2,9,function|55:55");
    agree(R"JS(
        var t = (function(a) { return [() => a, v => { a = v; }, arguments]; })(1);
        t[1](42);
        var seen = t[2][0];
        t[2][0] = 99;
        var fin = (function(a) { try { return arguments[0]; } finally { a = 9; } })(1)
                + ":" +
                (function(a) { try { return arguments; } finally { a = 9; } })(1)[0];
        seen + ":" + t[0]() + ":" + t[2][0] + "|" + [...t[2]].join(",") + "|" + fin
    )JS", "42:99:99|99|1:9");
    agree(R"JS(
        var arr = [];
        for (var i = 0; i < 260; i++) arr.push(i);
        (function(a, ...r) {
            return [a, r.length, r[r.length - 1], arguments.length, arguments[259]].join(",");
        })(...arr)
    )JS", "0,259,259,260,259");

    // 5. Constructors, Reflect.construct, re-entrant call_compiled, indirect eval, and Window global isolation.
    agree(R"JS(
        function C(a = new.target, ...rest) {
            this.ok = (a === C);
            this.sub = a;
            this.rest = rest.join(",");
        }
        function Sub() {}
        var x = new C(undefined, 1, 2);
        var y = Reflect.construct(C, [undefined, 3, 4], Sub);
        var cb = [10, 20].map((v, ...r) => v + ":" + r.length).join("|");
        var ap = ((...a) => a.join(",")).apply(null, [7, 8, 9]);
        [x.ok, x.rest, y.sub === Sub, y instanceof Sub, y.rest, cb, ap].join(";")
    )JS", "true;1,2;true;true;3,4;10:2|20:2;7,8,9");
    agree("(function(x){ return (0, eval)('1 + 2') + ':' + eval?.('3 + 4') + ':' + x; })(9)", "3:7:9");
    {
        TestPage page;
        assert(page.js.eval_bytecode(
            "var g1645 = 1;"
            "(function(a = (g1645 = 5), ...r) { var g1645 = 9; return g1645 + ':' + a + ':' + r.length; })(undefined, 2, 3)")
                   .to_string() == "9:5:2");
        assert(page.js.eval_bytecode("g1645 + ':' + this.g1645").to_string() == "5:5");
    }

    // 6. GC churn parity across default closures, rest, destructuring params, and mapped arguments.
    {
        auto measure_churn = [](bool bytecode) {
            TestPage page;
            const char* warmup = R"JS(
                function step(n) {
                    var mapped = (function(a, b) {
                        var getter = () => a;
                        a = n + 2;
                        arguments[0] = n + 3;
                        return getter() + arguments[0] + b;
                    })(n, n + 1);
                    var mapped_redef = (function(a) {
                        Object.defineProperty(arguments, "0", { configurable: false });
                        a = n + 5;
                        return arguments[0];
                    })(n);
                    var non_simple = (function([x, y = 2], ...r) {
                        var c = () => x + y + r.length;
                        return c() + arguments[1];
                    })([n], n + 4, n + 5);
                    var unmapped = (function(a = n + 6, b = () => a) {
                        delete arguments[0];
                        return arguments.length + (b() === a ? 1 : 0);
                    })(undefined);
                    return mapped + mapped_redef + non_simple + unmapped;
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

    // 7. Disassembly emits OpGetArg/OpBuildRest/OpCreateArguments only when needed.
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
        const std::string complex_dis = dis(
            "function complex(a = 1, ...r) { return a + r.length + arguments.length; }");
        assert(complex_dis.find("OP_GET_ARG") != std::string::npos);
        assert(complex_dis.find("OP_BUILD_REST") != std::string::npos);
        assert(complex_dis.find("OP_CREATE_ARGUMENTS") != std::string::npos);

        const std::string simple_dis = dis("function simple(a, b) { return a + b; }");
        assert(simple_dis.find("OP_GET_ARG") == std::string::npos);
        assert(simple_dis.find("OP_BUILD_REST") == std::string::npos);
        assert(simple_dis.find("OP_CREATE_ARGUMENTS") == std::string::npos);
    }

    // 8. Retained refusal boundaries stay explicitly refused.
    refuse("(function(x) { return eval('x'); })(1)");
    refuse("{ let x = 5; eval('x'); }");
    refuse("(function(a = eval('1')) { return a; })()");
    refuse("let x = 5; eval('x');");
    {
        std::string many = "function tooMany(";
        for (int i = 0; i < 256; ++i) {
            if (i > 0) many += ",";
            many += "p" + std::to_string(i);
        }
        many += ") {}";
        refuse(many.c_str());
    }
}
