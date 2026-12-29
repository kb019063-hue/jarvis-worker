// Phase 908, finding 908: object binding patterns and catch object bindings in the bytecode VM.
TEST(the_bytecode_vm_binds_an_object_pattern) {
    auto agree = [](const char* source, const char* expected) {
        TestPage walked, compiled;
        assert(walked.js.eval(source).to_string() == expected);
        assert(compiled.js.eval_bytecode(source).to_string() == expected);
    };

    // The former refusal in REFUSES now executes on the VM.
    agree("try{throw {a:1}}catch({a}){a}", "1");

    // Shorthand, renamed, string/numeric keys, var/let/const, and block/function scope.
    agree("var {a, b} = {a: 1, b: 2}; String(a + b)", "3");
    agree("let {a: x, b: y} = {a: 10, b: 20}; String(x + y)", "30");
    agree("const {a, b} = {a: 3, b: 4}; String(a * b)", "12");
    agree("{ const {a} = {a: 1}; try { a = 2; 'ok' } catch (e) { e.name } }", "TypeError");
    agree("function f(){ const {a} = {a: 1}; try { a = 2; return 'ok'; } catch (e) { return e.name; } } f()", "TypeError");
    agree("var {'a-b': x, 0: y, 1.5: z} = {'a-b': 7, 0: 8, 1.5: 9}; String(x + y + z)", "24");
    agree("var a = 42; function f(){ var {a} = {a: 1}; return a; } String(f() + '/' + a)", "1/42");
    agree("function f(a){ var {a, b} = {a: 3, b: 4}; return a + ',' + b; } f(8)", "3,4");
    agree("function f(a){ var {b} = {b: 3}; return a + ',' + b; } f(1, 2, 3)", "1,3");
    agree("function f(){ { var {a, b: [c]} = {a: 2, b: [3]}; } return a + c; } String(f())", "5");
    agree("function f(){ let a = 1; { let {x, y} = {x: 2, y: 3}; let z = 4; return a + x + y + z; } } String(f())", "10");
    agree("var {a} = {a: 1}, {b} = {b: a + 2}; String(a + '/' + b)", "1/3");

    // Defaults trigger only on undefined, infer anonymous function names, and preserve local slots.
    agree("var {a = 5, b = 6, c = 7, d = 8} = {a: undefined, b: null, c: 0, d: ''}; String(a + '/' + b + '/' + c + '/' + d)", "5/null/0/");
    agree("function f(){ let {a = 5, b = 6, c = 7, d = 8} = {a: undefined, b: null, c: 0, d: ''}; return a + '/' + b + '/' + c + '/' + d; } f()", "5/null/0/");
    agree("function f(){ let [a = 5, b] = [undefined, 7]; return a + '/' + b; } f()", "5/7");
    agree("var {a = function(){}} = {}; a.name", "a");
    agree("var {a: fn = function(){}} = {}; fn.name", "fn");
    agree("var {['k']: fn = function(){}} = {}; fn.name", "fn");
    agree("var {a = 3, b = a + 4} = {}; String(a + b)", "10");
    agree("var {a = (function(){ let {k} = {k: 9}; return k; })()} = {}; String(a)", "9");

    // Computed keys, Symbol keys, and property evaluation order.
    agree("var n = 0; var {[n++]: a, [n++]: b} = ['x', 'y']; a + b + n", "xy2");
    agree("var k = {toString: function(){ return 'p'; }}; var {[k]: x} = {p: 42}; String(x)", "42");
    agree("var sym = Symbol('s'); var o = {a: 1}; o[sym] = 99; var {[sym]: x, ...r} = o; String(x + '/' + r.a + '/' + r[sym])", "99/1/undefined");
    agree("var calls = 0; try { let {[calls++]: a} = null; } catch (e) { e.name + '/' + calls }", "TypeError/0");

    // Rest properties and nesting with arrays/objects.
    agree("var {a, ...r} = {a: 1, b: 2, c: 3}; a + '/' + r.hasOwnProperty('a') + '/' + r.b + '/' + r.c", "1/false/2/3");
    agree("var {...c} = {x: 1, y: 2}; String(c.x + c.y)", "3");
    agree("var o = {a: 1, b: 2}; Object.defineProperty(o, 'h', {value: 9, enumerable: false}); var {...r} = o; String(r.a + '/' + r.h)", "1/undefined");
    agree("var proto = {a: 1, b: 2}; var o = Object.create(proto); o.own = 3; var {a, ...r} = o; a + '/' + r.own + '/' + r.hasOwnProperty('a') + '/' + r.hasOwnProperty('b')", "1/3/false/false");
    agree("var {a: {b: [c, ...d] = [10, 20, 30]} = {}, ...e} = {a: {b: [4, 5, 6]}, z: 7}; c + '/' + d.join(',') + '/' + e.z + '/' + e.hasOwnProperty('a')", "4/5,6/7/false");
    agree("var [{a}, {b: {c}}] = [{a: 1}, {b: {c: 2}}]; String(a + c)", "3");
    agree("var o = {a: 1, b: 2, c: 3}; var {a, ['a']: a2, b, ...r} = o; a + '/' + a2 + '/' + b + '/' + r.c + '/' + r.hasOwnProperty('a') + '/' + r.hasOwnProperty('b')", "1/1/2/3/false/false");

    // Nullish check, primitive coercion, and unbound extracted methods.
    agree("try { let {} = null; 'ok' } catch (e) { e.name }", "TypeError");
    agree("try { let {} = undefined; 'ok' } catch (e) { e.name }", "TypeError");
    agree("var {length} = 'hello'; var {1: ch, ...r} = 'abc'; length + '/' + ch + '/' + r[0] + '/' + r[1] + '/' + r[2]", "5/b/a/undefined/c");
    agree("var {toFixed} = 42; typeof toFixed", "function");
    agree("var {...r} = 42; String(Object.keys(r).length)", "0");
    agree("var {...r} = true; String(Object.keys(r).length)", "0");
    agree("var {...r} = Symbol('s'); String(Object.keys(r).length)", "0");
    agree("var {slice} = [10, 20]; String(slice.call([30, 40], 1))", "40");
    agree("var {toString} = {}; toString.call(null)", "[object Null]");

    // Getters, snapshots, GC rooting, and abrupt unwinding.
    agree("function g(){ gc(); return 5; } function f(){ let {a = g(), b} = {b: {v: 7}}; gc(); return a + b.v; } String(f())", "12");
    agree("var s = ''; var o = {}; Object.defineProperty(o, 'a', {get: function(){ s += 'g'; let {x, ...ir} = {x: 1, y: 2}; return ir.y; }, enumerable: true}); Object.defineProperty(o, 'b', {get: function(){ gc(); s += 'b'; return 3; }, enumerable: true}); var {a, ...r} = o; s + '/' + a + '/' + r.b + '/' + r.hasOwnProperty('a')", "gb/2/3/false");
    agree("var o = {a: 1, b: 2}; Object.defineProperty(o, 'c', {get: function(){ o.d = 4; return 3; }, enumerable: true}); var {a, ...r} = o; r.c + '/' + String(r.d)", "3/undefined");
    agree("var o = {a: 1, b: 2}; Object.defineProperty(o, 'a', {get: function(){ Reflect.deleteProperty(o, 'b'); return 10; }, enumerable: true}); var {a, ...r} = o; a + '/' + r.hasOwnProperty('b')", "10/false");
    agree("function inner(){ let {x = (function(){ throw 'I'; })()} = {}; } function f(){ try { let {a = inner()} = {}; } catch (e) { let {c} = {c: 3}; return e + ':' + c; } } f()", "I:3");
    agree("function badKey(){ throw 'K'; } var s = ''; try { try { let {[badKey()]: a} = {a: 1}; } finally { let {b} = {b: 2}; s += b; } } catch (e) { s += e; } s", "2K");

    // Switch TDZ & const with object patterns.
    agree("function f(){ try { switch(1){ case 1: let {a = b, b} = {b: 2}; return a; } } catch (e) { return e.name; } } f()", "ReferenceError");
    agree("function f(){ try { switch(2){ case 1: let {a, b} = {a: 1, b: 2}; case 2: return a; } } catch (e) { return e.name; } } f()", "ReferenceError");
    agree("function f(){ switch(1){ case 1: let {a = 1, b = a + 2} = {}; return a + b; } } String(f())", "4");
    agree("function f(){ try { switch(1){ case 1: const {a} = {a: 1}; a = 2; } } catch (e) { return e.name; } } f()", "TypeError");
    agree("function f(){ try { switch(2){ case 1: const {a} = {a: 1}; case 2: a = 2; } } catch (e) { return e.name; } } f()", "ReferenceError");

    // Catch object bindings: nesting, rest, nullish error, shadowing, finally, return, GC.
    agree("var a = 7, s = ''; try { throw {a: 3, b: 4}; } catch ({a, b: c}) { s = a + '/' + c; } s + '/' + a", "3/4/7");
    agree("function f(){ let a = 9, s = ''; try { throw {a: 3, b: 4}; } catch ({a, b}) { let x = 5; s = a + b + x; } let z = 6; return s + '/' + a + '/' + z; } f()", "12/9/6");
    agree("var s = ''; try { try { throw null; } catch ({a}) { s += 'bad'; } } catch (e) { s += e.name; } s", "TypeError");
    agree("var s = ''; try { throw {a: 1}; } catch ({}) { s = 'ok'; } s", "ok");
    agree("try { throw {a: 1, b: 2, c: 3}; } catch ({a, ...r}) { a + '/' + r.b + '/' + r.c + '/' + r.hasOwnProperty('a') }", "1/2/3/false");
    agree("try { throw {a: [10, {b: 20}]}; } catch ({a: [x, {b: y}]}) { String(x + y) }", "30");
    agree("var s = ''; try { throw {a: 1}; } catch ({a}) { { let a = 3; s += a; } s += '/' + a; } s", "3/1");
    agree("function f(){ let a = {v: 9}; try { throw {b: {v: 3}}; } catch ({b}) { gc(); return a.v + b.v; } } String(f())", "12");
    agree("var s = ''; function f(){ try { throw {a: 3}; } catch ({a}) { return a; } finally { s += 'f'; } } f() + '/' + s", "3/f");

    // Abrupt evaluation-order checks via native recording.
    auto abrupt = [](const char* source, const std::string& expected) {
        for (bool bytecode : {false, true}) {
            TestPage page;
            std::string trace;
            page.js.global_env()->define("record", JsValue::make_native_function(
                [&trace](const std::vector<JsValue>& args) {
                    if (!args.empty()) trace += args[0].to_string();
                    return JsValue::make_undefined();
                }));
            bool failed = false;
            try {
                if (bytecode) page.js.eval_bytecode(source);
                else { page.js.eval(source); failed = page.js.last_eval_failed(); }
            } catch (const JsThrow&) { failed = true; }
              catch (const std::exception&) { failed = true; }
            assert(failed);
            assert(trace == expected);
        }
    };
    abrupt("var o = {}; Object.defineProperty(o, 'a', {get: function(){ record('g'); throw 'E'; }}); function d(){ record('d'); return 1; } var {a = d()} = o;", "g");
    abrupt("function k(){ record('k'); return 'a'; } var {[k()]: a} = null;", "");
    abrupt("function d(){ record('d'); return 1; } var o = {a: undefined}; var {a = d(), b: {c}} = {a: undefined, b: null};", "d");

    // Disassembly of the new zero-operand opcodes produces clean names.
    {
        JsLexer lexer("var {a, ...r} = {a: 1, b: 2};");
        JsParser parser(lexer.tokenize_all());
        auto program = parser.parse_program();
        BytecodeCompiler compiler;
        auto fn = compiler.compile(program.get());
        std::ostringstream out;
        fn->chunk.disassemble(out, "obj");
        const std::string text = out.str();
        assert(text.find("OP_OBJECT_PATTERN_INIT_REST") != std::string::npos);
        assert(text.find("OP_OBJECT_PROP_GET") != std::string::npos);
        assert(text.find("OP_OBJECT_REST") != std::string::npos);
        assert(text.find("OP_OBJECT_PATTERN_CLOSE") != std::string::npos);
    }

    // Early SyntaxErrors for duplicate object catch bindings still fire in the parser.
    for (const char* source : {
        "try{throw {a:1,b:2}}catch({a,a}){a}",
        "try{throw {a:1,b:2}}catch({a:x,b:x}){x}",
        "try{throw {a:1}}catch({a}){let a=3;a}",
        "try{throw {a:1}}catch({a}){var a=3;a}",
    }) {
        TestPage page;
        bool refused = false;
        try { page.js.eval_bytecode(source); }
        catch (const std::exception& e) {
            refused = std::string(e.what()).find("has already been declared") != std::string::npos;
        }
        assert(refused);
    }

    // Phase 936 enabled catch defaults, computed keys, and nested object shadows.
    agree("try{throw {}}catch({a=1}){String(a)}", "1");
    agree("try{throw {a:1}}catch({['a']:a}){String(a)}", "1");
    agree("try{throw {a:1}}catch({a}){{let {a}={a:2};String(a)}}", "2");

    // Phase 1410: closures inside object catch compile with upvalues.
    agree("try{throw {a:1}}catch({a}){function f(){return a}f()}", "1");
    // Phase 1593: assignment destructuring and pattern loop heads agree.
    agree("var a=0; ({a}={a:1}); String(a)", "1");
    agree("var s=''; for(var {a} of [{a:1},{a:2}]){s+=a;} s", "12");
    // Retained boundary refusals stay explicitly refused.
    for (const char* source : {
        "var x=1;try{throw {x:2}}catch({x}){eval(\"x\")}",
    }) {
        TestPage page;
        bool refused = false;
        try { page.js.eval_bytecode(source); }
        catch (const std::exception& e) {
            refused = std::string(e.what()).find("not supported by the bytecode compiler") != std::string::npos;
        }
        assert(refused);
    }
}
