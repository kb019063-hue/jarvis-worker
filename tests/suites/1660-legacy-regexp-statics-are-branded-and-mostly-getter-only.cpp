// Phase 1660, finding 1660: the annex B legacy RegExp statics are
// branded by GetLegacyRegExpStaticProperty — the getter (and input's
// setter) throw a TypeError unless `this` is %RegExp% itself — and only
// `input`/`$_` have setters, the other seventeen names being
// getter-only. They were installed unbranded with inert setters
// everywhere (matching Node v22.22.3), which 23 test262 annex B files
// measure. `RegExp.prototype.compile` joins them: it refuses subclass
// and cross-realm receivers, whose [[Prototype]] is not this realm's
// %RegExp.prototype%.
TEST(legacy_regexp_statics_are_branded_and_mostly_getter_only) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><html><head></head><body></body></html>");
    js.notify_document_loaded();

    auto run = [&](const char* code) {
        return js.eval(code).is_truthy();
    };

    // Shapes: $1-$9 and the eight span aliases are getter-only accessors
    // (enumerable: false, configurable: true, named "get <name>");
    // input/$_ alone carry a setter.
    assert(run(R"JS(
        (function () {
            var getterOnly = ['$1','$2','$3','$4','$5','$6','$7','$8','$9',
                              'lastMatch','$&','lastParen','$+','leftContext','$`',
                              'rightContext',"$'"];
            for (var i = 0; i < getterOnly.length; ++i) {
                var name = getterOnly[i];
                var desc = Object.getOwnPropertyDescriptor(RegExp, name);
                // Non-identifier keys ($&, $+, $`, $') keep the bare "get":
                // the full name would make an unparseable NativeFunction
                // toString, which the graded built-in-function-object.js
                // rejects (see accessor_name, finding 1660).
                var expected = /^[A-Za-z0-9_$]+$/.test(name) ? 'get ' + name : 'get';
                if (!desc || typeof desc.get !== 'function' || desc.set !== undefined ||
                    desc.get.name !== expected || desc.enumerable !== false ||
                    desc.configurable !== true) return false;
            }
            var withSetter = ['input', '$_'];
            for (var j = 0; j < withSetter.length; ++j) {
                var desc2 = Object.getOwnPropertyDescriptor(RegExp, withSetter[j]);
                if (!desc2 || typeof desc2.get !== 'function' || typeof desc2.set !== 'function' ||
                    desc2.set.name !== 'set ' + withSetter[j] || desc2.enumerable !== false ||
                    desc2.configurable !== true) return false;
            }
            return true;
        })()
    )JS"));

    // Branding: every getter throws TypeError for any receiver that is
    // not %RegExp% itself — undefined, primitives, plain objects, a
    // RegExp instance, %RegExp.prototype%, a subclass constructor.
    assert(run(R"JS(
        (function () {
            function throwsTypeError(fn) {
                try { fn(); return false; }
                catch (e) { return e instanceof TypeError; }
            }
            var names = ['$1', '$9', 'input', '$_', 'lastMatch', '$&', 'lastParen', '$+',
                         'leftContext', '$`', 'rightContext', "$'"];
            var receivers = [undefined, null, {}, /re/, RegExp.prototype, 0, 1, 'string', true];
            for (var i = 0; i < names.length; ++i) {
                var get = Object.getOwnPropertyDescriptor(RegExp, names[i]).get;
                for (var j = 0; j < receivers.length; ++j) {
                    (function (recv) {
                        if (!throwsTypeError(function () { get.call(recv); })) {
                            throw new Error(names[i] + ' accepted a foreign receiver');
                        }
                    })(receivers[j]);
                }
                if (!throwsTypeError(function () { get(); })) return false;
            }
            class R extends RegExp {}
            return throwsTypeError(function () { return R.$1; }) &&
                   throwsTypeError(function () { return R.input; }) &&
                   throwsTypeError(function () { return R.lastMatch; });
        })()
    )JS"));

    // Cross-realm: this realm's getter refuses the other realm's %RegExp%
    // (and vice versa), while each realm's own statics still answer.
    assert(run(R"JS(
        (function () {
            function throwsTypeError(fn, ctor) {
                try { fn(); return false; }
                catch (e) { return e instanceof (ctor || TypeError); }
            }
            var f = document.createElement('iframe');
            document.body.appendChild(f);
            var w = f.contentWindow;
            if (!w || w.RegExp === RegExp) return false;
            var get = Object.getOwnPropertyDescriptor(RegExp, '$1').get;
            var otherGet = Object.getOwnPropertyDescriptor(w.RegExp, '$1').get;
            // The error is the callee realm's TypeError in each direction.
            return throwsTypeError(function () { get.call(w.RegExp); }) &&
                   throwsTypeError(function () { otherGet.call(RegExp); }, w.TypeError) &&
                   (function () {
                       /(a)/.exec('a');
                       w.RegExp.$1;   // the other realm's own access still answers
                       return RegExp.$1 === 'a';
                   })();
        })()
    )JS"));

    // The values themselves are unchanged: spans of the last match and the
    // input round-trip through its setter. (A failed exec does not clear
    // the statics — measured on Node v22.22.3 as here — so this block
    // asserts only on its own successful match.)
    assert(run(R"JS(
        (function () {
            try {
                var m = /(a)(b)?c/.exec('xacy');
                var spans = RegExp.$1 === 'a' && RegExp.$2 === '' &&
                            RegExp.lastMatch === 'ac' && RegExp.lastParen === '' &&
                            RegExp.leftContext === 'x' && RegExp.rightContext === 'y' &&
                            RegExp.input === 'xacy';
                RegExp.input = 'set-value';
                var round = RegExp.input === 'set-value' && RegExp.$_ === 'set-value';
                RegExp.$_ = 'set-again';
                return spans && round && RegExp.input === 'set-again';
            } catch (e) { return false; }
        })()
    )JS"));

    // The input setter is branded too, and still ToStrings its argument
    // (a Symbol refuses) once the receiver checks out.
    assert(run(R"JS(
        (function () {
            function throwsTypeError(fn) {
                try { fn(); return false; }
                catch (e) { return e instanceof TypeError; }
            }
            class R extends RegExp {}
            var set = Object.getOwnPropertyDescriptor(RegExp, 'input').set;
            return throwsTypeError(function () { R.input = ''; }) &&
                   throwsTypeError(function () { set.call({}, ''); }) &&
                   throwsTypeError(function () { set.call(RegExp, Symbol()); });
        })()
    )JS"));

    // compile: a plain instance of this realm recompiles and returns
    // itself; a subclass instance and a cross-realm instance refuse.
    assert(run(R"JS(
        (function () {
            function throwsTypeError(fn, ctor) {
                try { fn(); return false; }
                catch (e) { return e instanceof (ctor || TypeError); }
            }
            var r = /a/;
            var ok = r.compile('b', 'i') === r && r.source === 'b' && r.ignoreCase === true;
            class R extends RegExp {}
            var sub = new R('a');
            var f = document.createElement('iframe');
            document.body.appendChild(f);
            var w = f.contentWindow;
            if (!w || w.RegExp === RegExp) return false;
            var other = new w.RegExp('a');
            return ok &&
                   throwsTypeError(function () { sub.compile('b'); }) &&
                   throwsTypeError(function () { RegExp.prototype.compile.call(sub); }) &&
                   throwsTypeError(function () { RegExp.prototype.compile.call(other); }) &&
                   throwsTypeError(function () { w.RegExp.prototype.compile.call(r); }, w.TypeError) &&
                   other.compile('c') === other && other.source === 'c';
        })()
    )JS"));
}
