// Phase 1540, finding 1540: Function.prototype.apply and .call installed in one
// realm throw that realm's TypeError, whichever realm is current when they
// run. The non-callable check and CreateListFromArrayLike's non-object
// refusal used the current realm's error, so a second realm's apply —
// called from here — threw this realm's TypeError: two test262 cross-realm
// tests (`apply/this-not-callable-realm`, `apply/argarray-not-object-realm`)
// failed on the constructor. The installing realm's %TypeError.prototype%
// is now captured where call/apply are defined (the pattern the
// Error.prototype.stack setter uses for its home), and
// array_like_to_vector takes it for the one caller that is a realm's own
// built-in; Reflect.apply keeps the current realm's error, as before.
TEST(apply_and_call_throw_their_own_realms_typeerror) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><html><head></head><body></body></html>");
    js.notify_document_loaded();
    js.eval(R"JS(
        function caught(fn) {
            try { fn(); } catch (e) { return e; }
            return null;
        }
    )JS");

    // Another realm's apply, on receivers that are not callable: the error
    // is that realm's TypeError, by constructor and by prototype.
    assert(js.eval(R"JS(
        (function () {
            var f = document.createElement('iframe');
            document.body.appendChild(f);
            var w = f.contentWindow;
            if (!w || w.Function === Function) return false;
            var stray = [undefined, null, {}, /re/];
            for (var i = 0; i < stray.length; ++i) {
                var e = caught(function () {
                    w.Function.prototype.apply.call(stray[i], {}, []);
                });
                if (!e || e.constructor !== w.TypeError) return false;
                if (Object.getPrototypeOf(e) !== w.TypeError.prototype) return false;
            }
            return true;
        })()
    )JS").is_truthy());

    // Another realm's function, apply with a non-object argument list:
    // CreateListFromArrayLike refuses with that realm's TypeError too.
    assert(js.eval(R"JS(
        (function () {
            var f = document.createElement('iframe');
            document.body.appendChild(f);
            var w = f.contentWindow;
            var fn = new w.Function('return 1');
            var bad = [false, 1234.5678, '', Symbol('desc')];
            for (var i = 0; i < bad.length; ++i) {
                var e = caught(function () { fn.apply(null, bad[i]); });
                if (!e || e.constructor !== w.TypeError) return false;
            }
            return true;
        })()
    )JS").is_truthy());

    // This realm's own apply still throws this realm's TypeError, and both
    // methods still call through normally.
    assert(js.eval(R"JS(
        (function () {
            var e = caught(function () { Function.prototype.apply.call({}); });
            if (!e || e.constructor !== TypeError) return false;
            var e2 = caught(function () { (function () {}).apply(null, 42); });
            if (!e2 || e2.constructor !== TypeError) return false;
            function add(a, b) { return this.k + a + b; }
            return add.apply({ k: 10 }, [1, 2]) === 13 &&
                   add.call({ k: 10 }, 1, 2) === 13 &&
                   (function (a) { return a; }).apply(null, undefined) === undefined;
        })()
    )JS").is_truthy());

    // Reflect.apply is not a realm's Function.prototype method and is
    // unchanged: it still refuses a non-object list (with the current
    // realm's TypeError) and still calls through.
    assert(js.eval(R"JS(
        (function () {
            var e = caught(function () {
                Reflect.apply(function (a) { return a; }, null, 42);
            });
            if (!e || e.constructor !== TypeError) return false;
            return Reflect.apply(function (a) { return a; }, null, [42]) === 42;
        })()
    )JS").is_truthy());
}
