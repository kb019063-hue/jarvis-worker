// Phase 958, finding 958: bytecode compiler refuses closures over enclosing
// locals (and named function expression self-references) instead of falling
// back to globals, and sloppy block/switch/if-arm plain function declarations
// follow ECMA-262 Annex B.3.3 and B.3.4 in both the interpreter and the VM.
TEST(vm_refuses_closures_and_block_functions_hoist) {
    auto agree = [](const char* source, const char* expected) {
        TestPage walked, compiled;
        assert(walked.js.eval(source).to_string() == expected);
        assert(compiled.js.eval_bytecode(source).to_string() == expected);
    };
    auto ast_eq = [](const char* source, const char* expected) {
        TestPage page;
        assert(page.js.eval(source).to_string() == expected);
    };

    // Phase 1312: the VM captures enclosing locals in upvalue cells and
    // resolves named function expression self-references directly.
    agree("{ function f() { return x; } let x = 1; f() }", "1");
    agree("{ var f = function () { return x; }; let x = 2; f() }", "2");
    agree("{ let f = () => x; let x = 3; f() }", "3");
    agree("{ let x = 1; var f = () => { x++; return x; }; f(); f() }", "3");
    agree("function f() { let x = 1; function g() { return x; } x = 7; return g(); } f()", "7");

    // Additional closure-capture forms: typeof, plain/compound/for-of assignment, const,
    // enclosing param/var, multi-level nesting, sibling/self hoisted functions, switch scope,
    // and named function expression self-references.
    agree("{ let x = 1; function f() { return typeof x; } f() }", "number");
    agree("{ let x = 1; function f() { x = 9; } f(); x }", "9");
    agree("{ let x = 1; function f() { x += 2; } f(); x }", "3");
    agree("{ let x = 1; function f() { for (x of [4, 5]) {} } f(); x }", "5");
    agree("{ const x = 5; function f() { return x; } f() }", "5");
    agree("function f(a) { function g() { return a; } return g(); } f(4)", "4");
    agree("function f() { var a = 4; function g() { return a; } return g(); } f()", "4");
    agree("function f() { let x = 1; function g() { function h() { return x; } return h(); } return g(); } f()", "1");
    agree("{ function f() { return g(); } function g() { return 42; } f() }", "42");
    agree("{ function f() { return typeof f; } f() }", "function");
    agree("function o() { function f() { return g(); } function g() { return 42; } return f(); } o()", "42");
    agree("function o() { let x = 1; function f() { return x; } return f; } var x = 99; o()()", "1");
    agree("switch (1) { case 1: let x = 9; function f() { return x; } f(); }", "9");
    agree("var f = function self(n) { return n <= 1 ? 1 : n * self(n - 1); }; f(4)", "24");
    agree("function o() { var f = function self() { return () => self; }; return typeof f()(); } o()", "function");
    // Strict-mode assignment to a named function expression's own binding
    // throws TypeError in the interpreter and stays refused by the bytecode compiler.
    {
        TestPage walked, compiled;
        assert(walked.js.eval("var f = function self() { 'use strict'; try { self = 1; } catch (e) { return e.name; } return 'ok'; }; f()").to_string() == "TypeError");
        bool refused = false;
        try {
            compiled.js.eval_bytecode("var f = function self() { 'use strict'; self = 1; return self; }; f()");
        } catch (const std::exception& e) {
            refused = std::string(e.what()).find("not supported by the bytecode compiler") != std::string::npos;
        }
        assert(refused);
    }

    // Non-capturing nested functions (shadowed locally or top-level recursion) stay compiled on the VM.
    agree("function o() { let x = 1; function f() { var x = 2; return x; } return f() + ':' + x; } o()", "2:1");
    agree("function o() { let x = 1; function f(x) { return x; } return f(2) + ':' + x; } o()", "2:1");
    agree("function o() { let x = 1; function f() { { let x = 2; return x; } } return f() + ':' + x; } o()", "2:1");
    agree("function fact(n) { return n <= 1 ? 1 : n * fact(n - 1); } fact(4)", "24");
    agree("{ let x = 1; var f = function self() { return 42; }; f() }", "42");
    agree("{ let x = 1; var f = () => 123; f() }", "123");

    // Row 86 case 6 + Annex B.3.3 & B.3.4 in both interpreter and VM.
    agree("{ function g() { return 1; } } typeof g", "function");
    agree("{ function g() { return 1; } } g()", "1");
    agree("var b = typeof g; { function g() { return 1; } } b + ':' + g()", "undefined:1");
    agree("if (false) { function g() { return 1; } } typeof g + ':' + g", "undefined:undefined");
    agree("if (true) function g() { return 1; } g()", "1");
    agree("if (false) function g() { return 1; } else function g() { return 2; } g()", "2");
    agree("if (false) function g() { return 1; } typeof g + ':' + g", "undefined:undefined");
    agree("let g = 1; if (true) function g() { return 2; } g", "1");
    agree("function h() { var b = g; { function g() { return 9; } } return typeof b + ':' + g(); } h()", "undefined:9");
    agree("function h(g) { { function g() { return 2; } } return g; } h(1)", "1");
    agree("function h(c) { if (c) function g() { return 1; } return typeof g; } h(true) + ':' + h(false)", "function:undefined");
    agree("function h() { function f() { return 1; } var a = f(); { function f() { return 2; } } return a + ':' + f(); } h()", "1:2");
    agree("switch (1) { case 1: function g() { return 4; } } g()", "4");
    agree("switch (2) { case 1: function g() { return 4; } } typeof g + ':' + g", "undefined:undefined");
    agree("var f = 1; { f = 2; function f() { return 3; } } f", "2");
    agree("var f = 1; { function f() { return 2; } f = 3; } typeof f + ':' + f()", "function:2");
    // Both blocks' functions install: the inner block's runs later, so the
    // function scope keeps 2 — Chromium and Node's answer, and row 93's
    // first program (this suite's first cut had the nested install
    // blocked and asserted 1).
    agree("function o() { { function f() { return 1; } { function f() { return 2; } } } return f(); } o()", "2");
    agree("for (var i = 0; i < 1; i++) { break; function f() { return 1; } } typeof f + ':' + f", "undefined:undefined");
    agree("try { throw 1; function f() { return 1; } } catch (e) {} typeof f + ':' + f", "undefined:undefined");
    agree("1; { function g() { return 1; } }", "1");
    agree("1; if (true) function g() { return 1; }", "undefined");

    // Strict mode, lexical skips, and non-plain functions must not hoist.
    agree("'use strict'; { function g() { return 1; } } typeof g", "undefined");
    agree("function o() { 'use strict'; { function g() { return 1; } } return typeof g; } o()", "undefined");
    agree("function o() { { function g() { 'use strict'; return 5; } } return g(); } o()", "5");
    agree("let g = 10; { function g() { return 20; } } g", "10");
    agree("const g = 10; { function g() { return 20; } } g", "10");
    ast_eq("{ async function g() {} } typeof g", "undefined");
    ast_eq("{ function* g() {} } typeof g", "undefined");
    ast_eq("for (let g = 0; g < 1; g++) { function g() { return 2; } } typeof g", "undefined");
    ast_eq("for (let g of [1]) { function g() { return 2; } } typeof g", "undefined");
    ast_eq("for (let g in {a:1}) { function g() { return 2; } } typeof g", "undefined");
    ast_eq("switch (1) { case 1: let g = 9; { function g() { return 2; } } } typeof g", "undefined");
    ast_eq("try { throw 1; } catch (g) { { function g() { return 2; } } } g()", "2");
    ast_eq("try { throw {g:1}; } catch ({g}) { { function g() { return 2; } } } typeof g", "undefined");
    // The block's `function arguments` installs: with no parameter of that
    // name it replaces the arguments object, as Chromium and Node answer
    // (row 93; this suite's first cut had the replacement blocked).
    ast_eq("(function() { { function arguments() { return 2; } } return arguments.toString(); })()", "function arguments() { return 2; }");
    ast_eq("(() => { { function arguments() { return 2; } } return arguments(); })()", "2");

    // Block-scoped binding independence, `with` bypass, global descriptors, and direct/indirect eval.
    ast_eq("(function() { var a, b; { function f() { a = f; f = 123; b = f; return 'ok'; } } var g = f; f(); return a() + ':' + b + ':' + g(); })()", "ok:123:ok");
    ast_eq("(function() { var o = { f: 1 }; with (o) { { function f() { return 2; } } } return o.f + ':' + f(); })()", "1:2");
    ast_eq("(function(f) { var a; eval('a = f; { function f() { return 2; } }'); return a + ':' + f(); })(123)", "123:2");
    ast_eq("var r; { let f = 1; eval('{ function f() { return 2; } }'); r = f; } r + ':' + typeof f", "1:undefined");
    ast_eq("eval('{ function g() { return 1; } }'); [typeof g, delete g, typeof g].join(',')", "function,true,undefined");
    ast_eq("{ function g() { return 1; } } [delete g, typeof g].join(',')", "false,function");
    ast_eq("Object.defineProperty(globalThis, 'g', { value: 'x', enumerable: false, writable: true, configurable: true }); (0, eval)('var b = g; { function g() { return 7; } } b + \":\" + g() + \":\" + Object.getOwnPropertyDescriptor(globalThis, \"g\").enumerable')", "x:7:false");
    ast_eq("var hit = ''; Object.defineProperty(globalThis, 'g', { set(v) { hit = typeof v; }, configurable: true }); eval('{ function g() {} }'); hit", "function");
    ast_eq("Object.defineProperty(globalThis, 'g', { value: 42, writable: false, configurable: false }); eval('{ function g() {} }'); g", "42");

    // Cross-script global lexical binding suppresses hoisting without throwing SyntaxError.
    {
        TestPage page;
        page.js.run("let sharedFn = 11;");
        page.js.run("{ function sharedFn() { return 22; } }");
        assert(page.js.eval("sharedFn").to_string() == "11");
    }
}
