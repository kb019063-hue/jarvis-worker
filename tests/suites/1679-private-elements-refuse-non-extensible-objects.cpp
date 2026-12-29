// #1679: PrivateFieldAdd and PrivateMethodAdd refuse a non-extensible
// receiver, as the pinned nonextensible suite requires. Node v22.22.3
// installs the element anyway, so this deliberately departs from it to
// match the two graded files that quote the spec steps (the extensible
// check lives in JsValue::define_private / define_private_accessor,
// after the duplicate-name check, and only for a fresh declaration).
TEST(private_elements_refuse_non_extensible_objects) {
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
        function sealingBase(seal) {
            return class extends (class {
                constructor() { seal(this); }
            }) {};
        }
    )JS");

    auto check = [&](const char* src) { return js.eval(src).is_truthy(); };

    // A base that seals the instance: the subclass field, private method,
    // and private accessor all refuse to land. (The pinned graded files
    // cover the same shapes via `Object.preventExtensions` in the base.)
    assert(check(R"JS(
        (function () {
            var Sealed = sealingBase(Object.preventExtensions);
            var Sub = class extends Sealed { #x = 1; };
            return throwsTypeError(function () { new Sub(); });
        })()
    )JS"));
    assert(check(R"JS(
        (function () {
            var Sealed = sealingBase(Object.preventExtensions);
            var Sub = class extends Sealed { #m() { return 1; } };
            return throwsTypeError(function () { new Sub(); });
        })()
    )JS"));
    assert(check(R"JS(
        (function () {
            var Sealed = sealingBase(Object.preventExtensions);
            var Sub = class extends Sealed { get #x() { return 1; } };
            return throwsTypeError(function () { new Sub(); });
        })()
    )JS"));

    // An initializer that seals `this` cannot then be branded — the
    // tree-walker's initializer-first order means the check sees it.
    assert(check(R"JS(
        (function () {
            var C = class { #g = (Object.preventExtensions(this), 'sealed'); };
            return throwsTypeError(function () { new C(); });
        })()
    )JS"));

    // A base returning a sealed object over the class: field and method
    // installation both refuse.
    assert(check(R"JS(
        (function () {
            var Base = class { constructor() { return Object.preventExtensions({}); } };
            var Sub = class extends Base { #x = 1; };
            return throwsTypeError(function () { new Sub(); });
        })()
    )JS"));
    assert(check(R"JS(
        (function () {
            var Base = class { constructor() { return Object.preventExtensions({}); } };
            var Sub = class extends Base { #m() { return 1; } };
            return throwsTypeError(function () { new Sub(); });
        })()
    )JS"));

    // Controls: an unsealed return-override still brands, and an ordinary
    // private field still installs. (The suite process has no top-level
    // return; the checks are plain expressions.)
    assert(check(R"JS(
        (function () {
            var Base = class { constructor() { return {}; } };
            var Sub = class extends Base { #x = 1; get() { return this.#x; } };
            var made = new Sub();   // the base's returned object, not a Sub
            return Sub.prototype.get.call(made) === 1;
        })()
    )JS"));
    assert(check(R"JS(
        (function () {
            var C = class { #x = 1; get() { return this.#x; } };
            return new C().get() === 1;
        })()
    )JS"));
}
