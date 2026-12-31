// Phase 1765, finding 1765: in sloppy code, a call expression used as an
// assignment target is a runtime ReferenceError, not a SyntaxError.
// The 2025 web-compat semantics (hosts supporting runtime errors for
// function call assignment targets) evaluate the call -- callee,
// arguments, this -- then throw, before the right-hand side evaluates
// and before the call's result is converted. Strict code keeps the
// early SyntaxError (IsStrict of the call expression). The parser
// desugars the sloppy form to `call, (() => { throw ...; })()`; the
// seven annexB assignmenttargettype files pin the order.
TEST(a_call_as_assignment_target_is_a_runtime_reference_error) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><html><head></head><body></body></html>");
    js.notify_document_loaded();
    js.eval(R"JS(
        function caughtName(fn) {
            try { fn(); } catch (e) { return e && e.constructor && e.constructor.name; }
            return null;
        }
    )JS");

    auto run = [&](const char* code) { return js.eval(code).is_truthy(); };

    // `=`: the call runs, the right-hand side and valueOf do not, and
    // the error is a ReferenceError thrown after the call.
    assert(run(R"JS(
        (function () {
            var fCalled = false, gCalled = false, vCalled = false;
            function f() {
                fCalled = true;
                return { valueOf: function () { vCalled = true; return 1; } };
            }
            function g() { gCalled = true; return 1; }
            var name = caughtName(function () { f() = g(); });
            return name === "ReferenceError" && fCalled && !gCalled && !vCalled;
        })()
    )JS"));

    // Compound assignment and both updates take the same path.
    assert(run(R"JS(
        (function () {
            var fCalled = false, gCalled = false;
            function f() { fCalled = true; return { valueOf: function () { return 1; } }; }
            function g() { gCalled = true; return 1; }
            var a = caughtName(function () { f() += g(); });
            var b = (fCalled = false, caughtName(function () { ++f(); }));
            var c = (fCalled = false, caughtName(function () { f()++; }));
            var d = (fCalled = false, caughtName(function () { f() -= g(); }));
            return a === "ReferenceError" && b === "ReferenceError" &&
                   c === "ReferenceError" && d === "ReferenceError" &&
                   fCalled && !gCalled;
        })()
    )JS"));

    // for-of and for-in heads: evaluated, then thrown before binding.
    assert(run(R"JS(
        (function () {
            var fCalled = false;
            function f() { fCalled = true; return {}; }
            var a = caughtName(function () { for (f() of [1]) {} });
            var b = (fCalled = false, caughtName(function () { for (f() in {x: 1}) {} }));
            return a === "ReferenceError" && b === "ReferenceError" && fCalled;
        })()
    )JS"));

    // A function literally named `async` is a call, not an async arrow
    // head: same runtime error in every position.
    assert(run(R"JS(
        (function () {
            function async() { return {}; }
            return caughtName(function () { async() = 1; }) === "ReferenceError" &&
                   caughtName(function () { async() += 1; }) === "ReferenceError" &&
                   caughtName(function () { async()++; }) === "ReferenceError" &&
                   caughtName(function () { ++async(); }) === "ReferenceError" &&
                   caughtName(function () { for (async() in [1]) {} }) === "ReferenceError" &&
                   caughtName(function () { for (async() of [1]) {} }) === "ReferenceError";
        })()
    )JS"));

    // Strict code keeps the SyntaxError, thrown by eval before anything
    // runs (the call is not evaluated).
    assert(run(R"JS(
        (function () {
            var fCalled = false;
            function f() { fCalled = true; return {}; }
            var name = caughtName(function () {
                eval('"use strict"; f() = 1');
            });
            var name2 = caughtName(function () {
                eval('"use strict"; ++f()');
            });
            return name === "SyntaxError" && name2 === "SyntaxError" && !fCalled;
        })()
    )JS"));

    // Ordinary targets are untouched, and a member call target (a
    // property reference, not a call result) still assigns.
    assert(run(R"JS(
        (function () {
            var o = { x: 1 };
            o.x = 2; o.x += 3; o.x++; ++o.x;
            var i = 0; i = i + 1;
            for (i of [9]) {}
            return o.x === 7 && i === 9;
        })()
    )JS"));
}
