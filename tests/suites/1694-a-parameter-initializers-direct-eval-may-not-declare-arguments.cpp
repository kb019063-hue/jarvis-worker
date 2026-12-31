// Phase 1694, finding 1694: a parameter initializer's direct eval may
// not declare `arguments` for an ordinary function.
//
// §19.2.1.4 refuses a sloppy direct eval's `var`/`function` declaration
// of `arguments` from an ordinary function's parameter environment —
// the environment carrying the `arguments` object binding while the
// initializers run — whatever the body holds. Litebird refused only
// when a parameter was itself named `arguments`. Chromium 158 answers
// every case here the same way (probed differentially); arrows, body
// evals, `let` in the eval text and indirect eval stay allowed.
TEST(a_parameter_initializers_direct_eval_may_not_declare_arguments) {
    using namespace litebird;
    TestPage page;
    JsValue result = page.js.eval(R"JS(
(function () {
    var failures = [];
    function check(name, fn) {
        try { if (fn() !== true) failures.push(name); }
        catch (e) { failures.push(name + ': ' + (e && e.message || e)); }
    }
    function thrownName(fn) {
        try { fn(); } catch (e) { return e && e.name; }
        return 'no-throw';
    }

    // The refused shape, in its ordinary forms: body bindings of every
    // kind, no pre-existing binding, and the assigning form.
    check('plain function, var body', function () {
        function f(p = eval("var arguments")) { var arguments; }
        return thrownName(f) === 'SyntaxError';
    });
    check('plain function, let body', function () {
        function f(p = eval("var arguments")) { let arguments; }
        return thrownName(f) === 'SyntaxError';
    });
    check('plain function, function body', function () {
        function f(p = eval("var arguments")) { function arguments() {} }
        return thrownName(f) === 'SyntaxError';
    });
    check('plain function, no pre-existing binding', function () {
        function f(p = eval("var arguments")) {}
        return thrownName(f) === 'SyntaxError';
    });
    check('plain function, assigning eval', function () {
        function f(p = eval("var arguments = 5")) { var arguments; }
        return thrownName(f) === 'SyntaxError';
    });
    check('method', function () {
        var o = { m(p = eval("var arguments")) { var arguments; } };
        return thrownName(function () { o.m(); }) === 'SyntaxError';
    });
    check('generator throws on the call', function () {
        function* f(p = eval("var arguments")) { var arguments; }
        return thrownName(f) === 'SyntaxError';
    });
    check('async generator throws on the call', function () {
        async function* f(p = eval("var arguments")) { var arguments; }
        return thrownName(f) === 'SyntaxError';
    });
    check('class constructor', function () {
        class C { constructor(p = eval("var arguments")) {} }
        return thrownName(function () { new C(); }) === 'SyntaxError';
    });
    check('class method', function () {
        class C { m(p = eval("var arguments")) {} }
        return thrownName(function () { new C().m(); }) === 'SyntaxError';
    });
    check('function declaration named arguments in the eval text', function () {
        function f(p = eval("function arguments(){}")) {}
        return thrownName(f) === 'SyntaxError';
    });
    check('named function expression', function () {
        var g = (function arguments(p = eval("var arguments")) {});
        return thrownName(g) === 'SyntaxError';
    });
    check('parameter itself named arguments (already refused)', function () {
        function f(arguments, p = eval("var arguments")) {}
        return thrownName(f) === 'SyntaxError';
    });

    // The allowed neighbours, each pinned so the refusal stays narrow.
    check('arrow parameter eval declares in the arrow', function () {
        var f = (p = eval("var arguments = 'param'"), q = () => arguments) => q();
        return f() === 'param';
    });
    check('body eval declares and assigns', function () {
        function f() { eval("var arguments = 42"); return arguments; }
        return f(1) === 42;
    });
    check('body eval of a function declaration', function () {
        function f() { eval("function arguments(){}"); return typeof arguments; }
        return f() === 'function';
    });
    check('let in the eval text', function () {
        function f(p = eval("let arguments")) {}
        return thrownName(f) === 'no-throw';
    });
    check('indirect eval', function () {
        function f(p = (0, eval)("var arguments")) {}
        return thrownName(f) === 'no-throw';
    });
    check('another name in a parameter eval', function () {
        function f(p = eval("var zzz")) { var zzz; return zzz; }
        return f() === undefined;
    });
    check('nested function called from an initializer', function () {
        function f(p = (function () { return eval("var arguments"); })()) {}
        return thrownName(f) === 'no-throw';
    });
    check('global eval', function () {
        return eval("var arguments") === undefined;
    });
    if (failures.length) return failures.join('; ');
    return 'ok';
})()
)JS");
    assert(result.to_string() == "ok");
}
