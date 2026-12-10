// Phase 988, finding 988: three of a function's scope — the inner of two
// block functions of one name installs and wins, a block function named
// `arguments` installs and replaces the arguments object, and a default
// parameter's closure sees what the body assigns when the body declares
// no `var` of its own.
//
// Row 93 of the table: three programs the landing session measured
// against Chromium 158 on 8 December 2026, wrong before #958 and after
// it. The first two are Annex B.3.3 installs the eligibility pass was
// refusing (an enclosing block's function, and the name `arguments`,
// neither of which conflicts with the replacement `var`); the third is
// the body's variable environment copying the parameters instead of
// chaining to them.
TEST(three_of_a_functions_scope) {
    auto agree = [](const char* source, const char* expected) {
        TestPage walked, compiled;
        assert(walked.js.eval(source).to_string() == expected);
        assert(compiled.js.eval_bytecode(source).to_string() == expected);
    };
    auto ast_eq = [](const char* source, const char* expected) {
        TestPage page;
        assert(page.js.eval(source).to_string() == expected);
    };
    auto refused_with_ast = [](const char* source, const char* expected_ast) {
        TestPage walked, compiled;
        assert(walked.js.eval(source).to_string() == expected_ast);
        bool failed = false;
        try {
            compiled.js.eval_bytecode(source);
        } catch (const std::exception& e) {
            failed = std::string(e.what()).find("not supported by the bytecode compiler") != std::string::npos;
        }
        assert(failed);
    };

    // The row's three programs, in both paths that can run them.
    agree("(function () { { function f() { return 1; } { function f() { return 2; } } } return f(); })()", "2");
    // `typeof arguments` makes the outer function use `arguments`, which
    // `require_simple_function` refuses for the VM: the interpreter runs
    // it, and the bytecode path must decline rather than answer wrongly.
    refused_with_ast("(function () { { function arguments() {} } return typeof arguments; })(1)", "function");
    refused_with_ast("JSON.stringify((function (a, b = () => a) { a = 2; return [a, b()]; })(1))", "[2,2]");

    // Guards: what must not install still does not, and what must not
    // share still does not.
    refused_with_ast("(function (arguments) { { function arguments() {} } return typeof arguments; })(1)", "number");
    ast_eq("JSON.stringify((function (a, b = () => a) { var a; a = 2; return [a, b()]; })(1))", "[2,1]");
    agree("(function () { { let f = 1; { function f() { return 2; } } } return typeof f; })()", "undefined");
    agree("(function () { { function f() { return 1; } { function g() { return 2; } } } return f() + ':' + g(); })()", "1:2");
    agree("(function () { { function f() { return 1; } } { function f() { return 2; } } return f(); })()", "2");
}
