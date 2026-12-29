// Phase 1571, finding 1571: the decorators grammar. A DecoratorList may
// precede a class declaration or expression and each class element, and a
// decorator is `@` followed by a member expression (`@a.b.c`, `@a.#m`), a
// call of one (`@a.b(1)`), or a parenthesized expression (`@(a + b)`).
// test262's `language/{statements,expressions}/class/decorator/syntax/`
// tree is nineteen valid-syntax files; the engine refused every `@` with
// "Invalid or unexpected token" before this change.
//
// Staging, stated plainly: this change is the grammar. The decorator
// expressions are parsed and retained on the class and member nodes, but
// they are not evaluated or called yet — applying them (with the proposal's
// `(value, context)` arguments, replacement returns and initializers) is
// the class evaluator's follow-up. Until then a decorated class or member
// behaves exactly as the undecorated one, which is what the checks below
// pin. The identifier heads follow the enclosing [Yield]/[Await] grammar
// parameters the way an ordinary identifier reference does: `yield` is a
// name only outside a generator, `await` only outside an async function.
TEST(decorators_parse_on_classes_and_members) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><html><head></head><body></body></html>");
    js.notify_document_loaded();

    auto run = [&](const char* code) {
        return js.eval(code).is_truthy();
    };

    // On class declarations and expressions: member, call and parenthesized
    // forms, stacked, with member chains and escaped identifier heads.
    // A throw anywhere inside is a failed check, not a crashed suite.
    assert(run(R"JS(
        (function () {
            try {
                var dec = function () {};
                dec.foo = function () {};
                var holder = { bar: function () {} };
                var o = dec;
                eval('@dec @dec.foo class A {}');
                eval('@dec() @holder.bar(1, 2) class B {}');
                eval('@(dec) @(dec.foo) class C {}');
                eval('@\\u{6F} class E {}');
                var D = eval('(@dec @dec() @(dec) class { m() { return 7; } })');
                return typeof D === 'function' && new D().m() === 7;
            } catch (e) { return false; }
        })()
    )JS"));

    // On class elements: methods, statics, fields, accessors, privates —
    // and the decorated class still behaves as the plain one.
    assert(run(R"JS(
        (function () {
            try {
                var dec = function () {};
                var Base = eval('(class { hi() { return "base"; } })');
                var C = eval('(@dec class extends Base {' +
                    '@dec m() { return 1; }' +
                    '@dec static s() { return 2; }' +
                    '@dec f = 3;' +
                    '@dec static g = 4;' +
                    '@dec get x() { return 5; }' +
                    '@dec set x(v) {}' +
                    '@dec #p() { return 6; }' +
                    '@dec #q = 8;' +
                    'probe() { return this.#p() + this.#q; }' +
                    'hi() { return "sub"; }' +
                    '})');
                var inst = new C();
                return C.s() === 2 && inst.m() === 1 && inst.f === 3 && C.g === 4 &&
                       inst.x === 5 && inst.probe() === 14 && inst.hi() === 'sub' &&
                       inst instanceof Base;
            } catch (e) { return false; }
        })()
    )JS"));

    // A private name may end a decorator member expression (the
    // `class-valid` test262 shape): @C.#m inside a static block.
    assert(run(R"JS(
        (function () {
            try {
                var seen;
                eval('(class C {' +
                    'static #m() {}' +
                    'static { seen = (@C.#m class {}); }' +
                    '})');
                return typeof seen === 'function';
            } catch (e) { return false; }
        })()
    )JS"));

    // `yield` and `await` are ordinary decorator names where the enclosing
    // context leaves them unreserved (sloppy, neither generator nor async),
    // as identifier references are; a SyntaxError check helper rides along.
    assert(run(R"JS(
        (function () {
            try {
                function yield() {}
                function await() {}
                eval('@yield class Y1 {}');
                eval('@await class Y2 {}');
                eval('@yield() @await.foo class Y3 {}');
                eval('@(yield) class Y4 {}');
                var Y5 = eval('(@await class {})');
                return typeof Y5 === 'function';
            } catch (e) { return false; }
        })()
    )JS"));

    // Inside a generator `@yield` is not an IdentifierReference, and inside
    // an async function `@await` is not one; the other name stays a name in
    // each. (Through eval'd function sources, whose bodies parse in their
    // own generator/async contexts.)
    assert(run(R"JS(
        (function () {
            function syntaxError(code) {
                try { eval(code); return false; }
                catch (e) { return e instanceof SyntaxError; }
            }
            return syntaxError('(function* () { var C = @yield class {}; })') &&
                   syntaxError('(async function () { var C = @await class {}; })') &&
                   !syntaxError('(function* () { var C = @await class {}; })') &&
                   !syntaxError('(async function () { var C = @yield class {}; })');
        })()
    )JS"));

    // What is not a decorated class or element stays an error.
    assert(run(R"JS(
        (function () {
            var dec = function () {};
            function syntaxError(code) {
                try { eval(code); return false; }
                catch (e) { return e instanceof SyntaxError; }
            }
            return syntaxError('@dec function f() {}') &&
                   syntaxError('@dec var x;') &&
                   syntaxError('var v = @dec 5;') &&
                   syntaxError('@dec') &&
                   syntaxError('@1 class C {}') &&
                   syntaxError('@ class C {}') &&
                   syntaxError('(class { @dec static {} })') &&
                   syntaxError('(class { @dec constructor() {} })') &&
                   syntaxError('(class { @dec })') &&
                   syntaxError('(class { @(dec })');
        })()
    )JS"));

    // The class source text starts at its first decorator, the way a
    // function's starts at its first token.
    assert(run(R"JS(
        (function () {
            try {
                var dec = function () {};
                var C = eval('(@dec class C {})');
                return String(C).indexOf('@dec') === 0;
            } catch (e) { return false; }
        })()
    )JS"));
}
