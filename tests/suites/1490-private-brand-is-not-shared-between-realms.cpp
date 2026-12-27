// Phase 1490, finding 1490: a private name is an identity minted per class
// evaluation, and the serial it is minted from belongs to the process, not
// to one interpreter. Two realms each evaluating their first class with a
// `#m` used to mint the same slot key in both, so instance of realm 2's
// class passed realm 1's brand check and its private method ran:
// twelve test262 tests in language/expressions/class failed that way
// (`private-*-multiple-evaluations-of-class-realm`), and now pass.
TEST(private_brand_is_not_shared_between_realms) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><html><head></head><body></body></html>");
    js.notify_document_loaded();
    js.eval(R"JS(
        function frame() {
            var f = document.createElement('iframe');
            document.body.appendChild(f);
            return f.contentWindow;
        }
        function throwsTypeError(fn) {
            try { fn(); } catch (e) { return e instanceof TypeError || Object.prototype.toString.call(e) === '[object Error]'; }
            return false;
        }
    )JS");

    // Two realms, one class shape each: a private method behind a public
    // accessor. Own-realm access works; cross-realm access is refused.
    assert(js.eval(R"JS(
        (function () {
            var w1 = frame(), w2 = frame();
            if (!w1 || !w2 || w1 === w2) return false;
            var src = '(class { #m() { return 7; } access(o) { return o.#m(); } })';
            var C1 = w1.eval(src), C2 = w2.eval(src);
            var c1 = new C1(), c2 = new C2();
            return c1.access(c1) === 7 && c2.access(c2) === 7 &&
                   throwsTypeError(function () { c1.access(c2); }) &&
                   throwsTypeError(function () { c2.access(c1); });
        })()
    )JS").is_truthy());

    // The same shape for a private getter: the brand is checked on read.
    assert(js.eval(R"JS(
        (function () {
            var w1 = frame(), w2 = frame();
            var src = '(class { get #g() { return 9; } read(o) { return o.#g; } })';
            var D1 = w1.eval(src), D2 = w2.eval(src);
            var d1 = new D1(), d2 = new D2();
            return d1.read(d1) === 9 &&
                   throwsTypeError(function () { d1.read(d2); });
        })()
    )JS").is_truthy());

    // And inside one realm, two evaluations of one class expression were
    // always two brands; that still holds.
    assert(js.eval(R"JS(
        (function () {
            var src = '(class { #m() { return 3; } access(o) { return o.#m(); } })';
            var E1 = eval(src), E2 = eval(src);
            var e1 = new E1(), e2 = new E2();
            return e1.access(e1) === 3 &&
                   throwsTypeError(function () { e1.access(e2); });
        })()
    )JS").is_truthy());
}
