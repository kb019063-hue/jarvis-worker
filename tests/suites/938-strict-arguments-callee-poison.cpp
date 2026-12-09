// Phase 938, finding 938: a strict function's `arguments` had no own `callee`
// at all — `arguments.callee` answered `undefined` — where the language has
// the realm's %ThrowTypeError% as a non-enumerable, non-configurable accessor
// (and sloppy code with non-simple parameters wrongly kept the sloppy data
// `callee`). %ThrowTypeError% itself was extensible with configurable
// `name`/`length`, where test262 pins it frozen with both locked.
//
// Every block below was compared line for line with Node v22.22.3 (10 probe
// lines identical; `main` at 3b6e1d5 differs on 7). test262
// `built-ins/ThrowTypeError` + `language/arguments-object`: 239 -> 256 of 277
// (+17, -0), and the whole suite 38,040 -> 38,058 (+18, -0, the extra case
// being class-heritage `arguments.callee`); the 21 still failing in the two
// target dirs are the mapped-arguments exotic family, `$262` cross-realm
// cases, and error-kind cases, none touched.

namespace {
void expect938(JsInterpreter& js, const char* what, const char* src, const std::string& want) {
    const std::string got = js.eval(src).to_string();
    if (got != want) {
        std::fprintf(stderr, "      [938] %s\n        got:  %s\n        want: %s\n",
                     what, got.c_str(), want.c_str());
    }
    assert(got == want);
}

constexpr const char* kPrelude938 = R"JS(
function errName938(f) {
    try { f(); return 'no-throw'; }
    catch (e) { return e && e.constructor ? e.constructor.name : String(e); }
}
var fpThrower938 = Object.getOwnPropertyDescriptor(Function.prototype, 'caller').get;
var strictArgs938 = (function () { 'use strict'; return arguments; })();
var argsThrower938 = Object.getOwnPropertyDescriptor(strictArgs938, 'callee').get;
)JS";
} // namespace

TEST(strict_arguments_callee_is_the_realm_thrower_and_the_thrower_is_frozen) {
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(kPrelude938);

    expect938(js, "thrower identity", R"JS(
(function () {
    var d = Object.getOwnPropertyDescriptor(strictArgs938, 'callee');
    return (argsThrower938 === fpThrower938) + ',' + (d.get === d.set) + ',' +
        (Object.getOwnPropertyDescriptor(Function.prototype, 'arguments').get === fpThrower938);
})()
)JS", "true,true,true");

    expect938(js, "thrower shape", R"JS(
(function () {
    var nl = ['length', 'name'].map(function (k) {
        var d = Object.getOwnPropertyDescriptor(fpThrower938, k);
        return k + '=' + fpThrower938[k] + ':' + d.writable + d.enumerable + d.configurable;
    });
    return [typeof fpThrower938, fpThrower938.name, nl.join(','),
            Object.getOwnPropertyNames(fpThrower938).join(','),
            Object.getPrototypeOf(fpThrower938) === Function.prototype,
            Object.isFrozen(fpThrower938), Object.isExtensible(fpThrower938),
            Object.prototype.hasOwnProperty.call(fpThrower938, 'caller'),
            Object.prototype.hasOwnProperty.call(fpThrower938, 'arguments'),
            errName938(function () { fpThrower938(); }),
            errName938(function () { Reflect.construct(fpThrower938, []); })].join(' | ');
})()
)JS",
        "function |  | length=0:falsefalsefalse,name=:falsefalsefalse | length,name | true | true | "
        "false | false | false | TypeError | TypeError");

    expect938(js, "strict callee descriptor", R"JS(
(function () {
    var d = Object.getOwnPropertyDescriptor(strictArgs938, 'callee');
    return [d.enumerable, d.configurable, typeof d.get, typeof d.set,
            'value' in d, 'writable' in d, 'get' in d, 'set' in d].join(',');
})()
)JS", "false,false,function,function,false,false,true,true");

    expect938(js, "strict callee access and set throw", R"JS(
(function () {
    function reader() { 'use strict'; return arguments.callee; }
    function writer(v) { 'use strict'; arguments.callee = v; }
    return errName938(reader) + ',' + errName938(function () { writer({}); }) + ',' +
        errName938(function () { 'use strict'; strictArgs938.callee = 1; });
})()
)JS", "TypeError,TypeError,TypeError");

    expect938(js, "strict callee delete refused, defineProperty refused", R"JS(
(function () {
    function deleter() { 'use strict'; return delete arguments.callee; }
    var sloppy = Function('a', 'return delete a.callee;')(strictArgs938);
    return errName938(deleter) + ',' + sloppy + ',' +
        errName938(function () { Object.defineProperty(strictArgs938, 'callee', { value: 1 }); }) + ',' +
        Object.prototype.hasOwnProperty.call(strictArgs938, 'callee');
})()
)JS", "TypeError,false,TypeError,true");

    expect938(js, "caller absent everywhere", R"JS(
(function () {
    var sloppy = Function('x', 'return arguments;');
    var sArgs = sloppy(1);
    return [Object.getOwnPropertyDescriptor(strictArgs938, 'caller'),
            Object.getOwnPropertyDescriptor(sArgs, 'caller'),
            'caller' in strictArgs938, 'caller' in sArgs,
            strictArgs938.caller, sArgs.caller].join(',');
})()
)JS", ",,false,false,,");

    expect938(js, "sloppy simple keeps data callee and mapping", R"JS(
(function () {
    var r = Function('return (function inner(a) { a = 99; return [arguments.callee === inner, arguments[0]]; })(1);')();
    var g = Function('a', 'return arguments;');
    var d = Object.getOwnPropertyDescriptor(g(1), 'callee');
    return r.join(',') + '|' + [d.writable, d.enumerable, d.configurable, typeof d.value].join(',') + '|' +
        ('get' in d) + ',' + ('set' in d);
})()
)JS", "true,99|true,false,true,function|false,false");

    expect938(js, "sloppy non-simple is unmapped with poison callee", R"JS(
(function () {
    function g(a = 0, b) { a = 99; return [arguments[0], arguments.callee]; }
    var desc, access, has;
    function h(a = 0, b) {
        desc = Object.getOwnPropertyDescriptor(arguments, 'callee');
        has = Object.prototype.hasOwnProperty.call(arguments, 'callee');
        try { arguments.callee; access = 'no-throw'; } catch (e) { access = e.constructor.name; }
        return 0;
    }
    h(1, 2);
    return [typeof desc.get, typeof desc.set, desc.enumerable, desc.configurable,
            desc.get === fpThrower938, has, access].join(',') + '|' +
        errName938(function () { g(1, 2); });
})()
)JS", "function,function,false,false,true,true,TypeError|TypeError");

    expect938(js, "strict kinds: method and generator", R"JS(
(function () {
    var out = [];
    var o = { m(a) { 'use strict'; out.push(typeof Object.getOwnPropertyDescriptor(arguments, 'callee').get); try { arguments.callee; out.push('no-throw'); } catch (e) { out.push(e.constructor.name); } } };
    o.m(1);
    function* gf(a) { 'use strict'; out.push(typeof Object.getOwnPropertyDescriptor(arguments, 'callee').get); try { arguments.callee; out.push('no-throw'); } catch (e) { out.push(e.constructor.name); } }
    gf(1).next();
    return out.join(',');
})()
)JS", "function,TypeError,function,TypeError");

    expect938(js, "sloppy kinds keep data callee", R"JS(
(function () {
    var box = Function('return { m: function (a) { return arguments.callee === this.m; } };')();
    var gf = Function('return function* gf(a) { return typeof arguments.callee; };')();
    return box.m(1) + ',' + gf(1).next().value;
})()
)JS", "true,function");
}
