// Phase 1725, finding 1725: `document.all` is the [[IsHTMLDDA]] exotic
// object -- a callable non-constructor masquerading as undefined.
// Calling it returns null; typeof is "undefined"; it is falsy; `==`
// equates it only with null, undefined and itself; `===` and
// Object.is do not masquerade at all. The engine previously had no
// document.all (reading it yielded undefined) and the runner handed
// over no $262.IsHTMLDDA, so the 25 annexB `emulates-undefined`
// files failed; they pin null from the call explicitly ("it's
// specified to return `null` under these conditions").
TEST(document_all_is_the_html_dda_exotic_object) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><html><head></head><body></body></html>");
    js.notify_document_loaded();
    js.eval(R"JS(
        function throwsTypeError(fn) {
            try { fn(); } catch (e) { return e instanceof TypeError; }
            return false;
        }
    )JS");

    auto run = [&](const char* code) { return js.eval(code).is_truthy(); };

    // The masquerades: callable returning null, typeof undefined, falsy,
    // one cached object per document.
    assert(run(R"JS(
        (function () {
            var all = document.all;
            return typeof all === "undefined" &&
                   all() === null &&
                   all(1, "x") === null &&
                   !all &&
                   document.all === all &&
                   Object.prototype.toString.call(all) === "[object Function]";
        })()
    )JS"));

    // Equality: loose equates only with null/undefined/itself and never
    // converts; strict and SameValue never equate with undefined.
    assert(run(R"JS(
        (function () {
            var all = document.all;
            return all == null && all == undefined &&
                   null == all && undefined == all &&
                   !(all == false) && !(all == 0) && !(all == "") &&
                   all !== undefined && all !== null &&
                   all === all &&
                   !Object.is(all, undefined) && Object.is(all, all);
        })()
    )JS"));

    // Not a constructor: `new` refuses, and `class extends` refuses
    // without ever reading `prototype`.
    assert(run(R"JS(
        (function () {
            var all = document.all;
            var gets = 0;
            Object.defineProperty(all, "prototype", {
                get: function () { gets += 1; },
            });
            return throwsTypeError(function () { new all(); }) &&
                   throwsTypeError(function () { class C extends all {} }) &&
                   gets === 0;
        })()
    )JS"));

    // GetMethod finds and calls it like any callable: String.prototype
    // methods return its null; Array.from over an @@iterator of it
    // throws because null is not an object.
    assert(run(R"JS(
        (function () {
            var all = document.all;
            var gets = 0;
            Object.defineProperty(all, Symbol.match, {
                get: function () { gets += 1; return all; },
                configurable: true,
            });
            var matched = "".match(all) === null && gets === 1;
            delete all[Symbol.match];
            var items = {};
            items[Symbol.iterator] = all;
            return matched && throwsTypeError(function () { Array.from(items); });
        })()
    )JS"));

    // No undefined checks anywhere treat it as undefined: defaults,
    // coalesce, destructuring defaults, and switch cases all pass it
    // through untouched; iterator close calls it and then throws on
    // the null it returns.
    assert(run(R"JS(
        (function () {
            var all = document.all;
            var inits = 0;
            var counter = function () { inits += 1; };
            function fn(x, y = counter()) { return y; }
            var iter = {
                [Symbol.iterator]() { return this; },
                next() { return {}; },
                return: all,
            };
            var closed = throwsTypeError(function () {
                for (var v of iter) break;
            });
            return fn(1, all) === all && inits === 0 &&
                   (all ?? counter()) === all && inits === 0 &&
                   (function () {
                       var x;
                       ([x = counter()] = [all]);
                       return x === all && inits === 0;
                   })() &&
                   (function () {
                       switch (all) {
                           case undefined: return false;
                           case null: return false;
                           case all: return true;
                       }
                       return false;
                   })() &&
                   closed;
        })()
    )JS"));
}
