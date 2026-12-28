// Phase 668, finding 668: Object.prototype.toString asks @@toStringTag first.
//
// §20.1.3.6 answers two receivers by type — `null` is "[object Null]" and
// `undefined` is "[object Undefined]", and neither has a property to ask —
// and then, for *every* other receiver, reads `@@toStringTag` and uses it when
// it is a String. The built-in brands that follow are the fallback.
//
// The engine answered a primitive's own type before it asked anything, so a
// tag on the prototype the primitive inherits from was never reached:
// `Boolean.prototype[Symbol.toStringTag] = 'test262'` left
// `toString.call(true)` saying "[object Boolean]". A Symbol's brand is on
// `Symbol.prototype` and nowhere else — there is no [[SymbolTag]] in
// §20.1.3.6, which is why `delete Symbol.prototype[Symbol.toStringTag]` has to
// change what `toString.call(Symbol())` answers — and the engine had a
// "Symbol" case of its own, so deleting the tag changed nothing.
//
// The same question was asked of three class brands that are not §20.1.3.6's:
// a Map, a Set and a Promise are named by their `@@toStringTag` and by nothing
// else (§24.1.3.6, §24.2.3.5, §25.6.5.4), so `delete Map.prototype[
// Symbol.toStringTag]` makes `toString.call(new Map())` "[object Object]".
// The engine's class switch answered "Map" whether or not the tag stood.
//
// The expectations here were taken from Node v22.22.3 running the same checks.
TEST(tostringtag_is_asked_before_the_built_in_brand) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
(function () {
    var failures = [], checks = 0;
    function check(name, fn) {
        checks++;
        try { if (fn() !== true) failures.push(name + ': wrong result'); }
        catch (e) { failures.push(name + ': unexpected ' + (e && e.name)); }
    }
    var S = Object.prototype.toString;

    // §20.1.3.6: Type(O) answers the two that have no property to ask, and
    // every other receiver is asked for @@toStringTag before any built-in
    // brand — its prototype's included, which is what a primitive reaches.
    check('null and undefined answer by type', function () {
        return S.call(null) === '[object Null]' && S.call(undefined) === '[object Undefined]';
    });
    check('an own tag wins', function () { var o = {}; o[Symbol.toStringTag] = 'own'; return S.call(o) === '[object own]'; });
    check('an inherited tag wins', function () {
        var p = {}; p[Symbol.toStringTag] = 'proto';
        return S.call(Object.create(p)) === '[object proto]';
    });
    check('a getter tag is called', function () {
        var o = {}; Object.defineProperty(o, Symbol.toStringTag, { get: function () { return 'got'; } });
        return S.call(o) === '[object got]';
    });
    check('a getter tag that throws propagates', function () {
        var o = {}; Object.defineProperty(o, Symbol.toStringTag, { get: function () { throw new TypeError('t'); } });
        try { S.call(o); } catch (e) { return e instanceof TypeError; }
        return false;
    });
    check('a non-string tag is ignored', function () {
        var o = {}; o[Symbol.toStringTag] = 5;
        return S.call(o) === '[object Object]';
    });
    check('a boxed String tag is not unwrapped', function () {
        var o = {}; o[Symbol.toStringTag] = new String('boxed');
        return S.call(o) === '[object Object]';
    });
    check('a tag overrides an array brand', function () { var a = []; a[Symbol.toStringTag] = 'x'; return S.call(a) === '[object x]'; });
    check('an arguments object answers Arguments', function () {
        return S.call((function () { return arguments; })()) === '[object Arguments]';
    });

    // A primitive asks the prototype it inherits from.
    check('true answers its prototype tag', function () {
        Boolean.prototype[Symbol.toStringTag] = 'test262';
        var got = S.call(true);
        delete Boolean.prototype[Symbol.toStringTag];
        return got === '[object test262]' && S.call(true) === '[object Boolean]';
    });
    check('0 answers its prototype tag', function () {
        Number.prototype[Symbol.toStringTag] = 'test262';
        var got = S.call(0);
        delete Number.prototype[Symbol.toStringTag];
        return got === '[object test262]' && S.call(0) === '[object Number]';
    });
    check('"" answers its prototype tag', function () {
        String.prototype[Symbol.toStringTag] = 'test262';
        var got = S.call('');
        delete String.prototype[Symbol.toStringTag];
        return got === '[object test262]' && S.call('') === '[object String]';
    });
    check('a Symbol has no brand but its tag', function () {
        var before = S.call(Symbol('d'));
        delete Symbol.prototype[Symbol.toStringTag];
        var after = S.call(Symbol('d'));
        Symbol.prototype[Symbol.toStringTag] = 'Symbol';
        return before === '[object Symbol]' && after === '[object Object]';
    });

    // The collection and Promise brands are their tags and nothing else.
    check('Map without its tag is an Object', function () {
        var m = new Map();
        var had = Object.getOwnPropertyDescriptor(Map.prototype, Symbol.toStringTag);
        delete Map.prototype[Symbol.toStringTag];
        var gone = S.call(m);
        if (had) Object.defineProperty(Map.prototype, Symbol.toStringTag, had);
        return gone === '[object Object]' && S.call(m) === '[object Map]';
    });
    check('the collection tags name their prototypes', function () {
        ['Map', 'Set', 'WeakMap', 'WeakSet', 'Promise'].forEach(function (name) {
            if (globalThis[name].prototype[Symbol.toStringTag] !== name) throw new Error(name);
            var d = Object.getOwnPropertyDescriptor(globalThis[name].prototype, Symbol.toStringTag);
            if (d.enumerable || !d.configurable) throw new Error(name + ' attributes');
        });
        return true;
    });


    // Functions: the tag a kind carries on its own prototype, then Function.
    check('a plain function is Function', function () { return S.call(function () {}) === '[object Function]'; });
    check('a class is Function', function () { return S.call(class X {}) === '[object Function]'; });
    check('a generator function names its kind', function () { return S.call(function* () {}) === '[object GeneratorFunction]'; });
    check('an async function names its kind', function () { return S.call(async function () {}) === '[object AsyncFunction]'; });
    check('a generator object names its kind', function () { function* g() {} return S.call(g()) === '[object Generator]'; });
    check('a function with its own tag answers it', function () {
        function f() {} f[Symbol.toStringTag] = 'fn'; return S.call(f) === '[object fn]';
    });

    // %TypedArray%.prototype's tag answers the receiver's name, so the
    // prototype itself — which is not a view — is an Object.
    check('a typed array instance names its type', function () {
        return S.call(new Uint8Array(1)) === '[object Uint8Array]' &&
            S.call(new Float64Array(1)) === '[object Float64Array]';
    });
    check('a typed array subclass names its type', function () {
        class L extends Int16Array {}
        return S.call(new L(1)) === '[object Int16Array]';
    });
    check('DataView and ArrayBuffer still name themselves', function () {
        return S.call(new DataView(new ArrayBuffer(4))) === '[object DataView]' &&
            S.call(new ArrayBuffer(4)) === '[object ArrayBuffer]';
    });
    check('a Promise names itself', function () { return S.call(Promise.resolve()) === '[object Promise]'; });
    return failures.length ? failures.join('; ') : 'ok ' + checks;
})();
    )JS");

    assert(result.type == JsType::String);
    const std::string answer = result.string_val.str();
    if (answer.rfind("ok ", 0) != 0) std::cerr << answer << '\n';
    assert(answer.rfind("ok ", 0) == 0);
}
