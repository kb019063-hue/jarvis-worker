// Phase 1115, finding 1115: Annex B.2.5.2's nineteen legacy `RegExp`
// accessors brand their getters and stop at the setters the table gives them
// — the two names `input`/`$_`, and no other.
//
// The oracle is test262 (`annexB/built-ins/RegExp/legacy-accessors`, the whole
// directory) and Chromium 158, which agree with B.2.5.2 against Node v22.22.3:
// `desc.get.call({})` is a TypeError and `Object.getOwnPropertyDescriptor(
// RegExp, "$1").set` is undefined. The probe is the suite's own script, so
// every line can be re-measured by hand with `litebird --run-js`.
TEST(the_legacy_regexp_statics_brand_their_getters_and_only_two_carry_a_setter) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    const std::string probe = R"JS(
        (function () {
            var R = function (f) {
                try { return String(f()); } catch (e) { return 'THROW:' + e.constructor.name; }
            };
            var out = [];
            function line(name, value) { out.push(name + '=' + value); }
            // The statics are realm state; a realm is born with nothing matched.
            /()/.exec('');
            RegExp.input = '';
            // The names B.2.5.2's table gives, in its order.
            var getterOnly = ['lastMatch', '$&', 'lastParen', '$+', 'leftContext', '$`',
                              'rightContext', "$'", '$1', '$2', '$3', '$4', '$5', '$6', '$7',
                              '$8', '$9'];
            var withSetter = ['input', '$_'];
            // 1. Every getter is a function of length 0 whose `name` is `get X`.
            line('getters', getterOnly.concat(withSetter).map(function (n) {
                var d = Object.getOwnPropertyDescriptor(RegExp, n);
                return typeof d.get + ',' + d.get.length + ',' + d.get.name;
            }).join('|'));
            // 2. Eighteen have no [[Set]]: the descriptor's `set` is undefined.
            line('setters', getterOnly.map(function (n) {
                return typeof Object.getOwnPropertyDescriptor(RegExp, n).set;
            }).join(','));
            // 3. The two that do are functions of length 1 named `set X`.
            line('set-pair', withSetter.map(function (n) {
                var d = Object.getOwnPropertyDescriptor(RegExp, n);
                return typeof d.set + ',' + d.set.length + ',' + d.set.name;
            }).join('|'));
            // 4. The brand: %RegExp% itself reads; every other receiver throws.
            var foreign = [undefined, null, {}, [], /a/, /a/g, RegExp.prototype,
                           function () {}, 0, 1, NaN, '', 'x', true, false,
                           Date, Math, Object, globalThis];
            line('own-read', R(function () { 'ab'.match(/(b)/); return [RegExp.$1, RegExp.lastMatch].join(','); }));
            line('foreign-readers', foreign.map(function (v) {
                return R(function () { return Object.getOwnPropertyDescriptor(RegExp, '$1').get.call(v); });
            }).join(','));
            line('foreign-input', foreign.map(function (v) {
                return R(function () { return Object.getOwnPropertyDescriptor(RegExp, 'input').get.call(v); });
            }).join(','));
            // 5. The setter's brand check, on both of the two that have one.
            line('foreign-setters', foreign.map(function (v) {
                return R(function () { Object.getOwnPropertyDescriptor(RegExp, 'input').set.call(v, 'x'); });
            }).join(','));
            line('own-setter-works', R(function () {
                Object.getOwnPropertyDescriptor(RegExp, 'input').set.call(RegExp, 'zz');
                return RegExp.input;
            }));
            // 6. A subclass constructor reaches the getter through `RegExp` and
            //    is still refused: the receiver is the subclass, not %RegExp%.
            line('subclass', R(function () {
                class MyRegExp extends RegExp {}
                var reads = ['$1', 'input', 'lastMatch', 'leftContext', 'rightContext'].map(function (n) {
                    return R(function () { return MyRegExp[n]; });
                });
                var writes = R(function () { MyRegExp.input = 'q'; });
                return reads.join(',') + '|' + writes;
            }));
            // 7. Reading through %RegExp% after the setter above keeps the slot.
            line('slot', [RegExp.input, RegExp.$_, RegExp.$1].join(','));
            // 8. A plain assignment to a getter-only name in sloppy code is a
            //    no-op (no setter to call) — B.2.5.2 does not make it a throw.
            line('sloppy-write', R(function () { RegExp.lastMatch = 'q'; return RegExp.lastMatch; }));
            return out.join('\n');
        })()
    )JS";

    // The foreign list above is nineteen values, so each of the three
    // comma-joined lines is nineteen TypeError names.
    std::string foreign;
    for (int i = 0; i < 19; ++i) foreign += (i ? "," : "") + std::string("THROW:TypeError");

    // The four names that cannot be an `IdentifierName` carry the plain
    // `get` (finding 1077: `%RegExp%.$&` answers `function get()` in Node,
    // and `built-in-function-object.js` reads the source text).
    const std::string want =
        "getters=" +
        std::string("function,0,get lastMatch|function,0,get|function,0,get lastParen|"
                    "function,0,get|function,0,get leftContext|function,0,get|"
                    "function,0,get rightContext|function,0,get|function,0,get $1|"
                    "function,0,get $2|function,0,get $3|function,0,get $4|function,0,get $5|"
                    "function,0,get $6|function,0,get $7|function,0,get $8|function,0,get $9|"
                    "function,0,get input|function,0,get $_") + "\n" +
        "setters=" + [] {
            std::string s;
            for (int i = 0; i < 17; ++i) s += (i ? "," : "") + std::string("undefined");
            return s;
        }() + "\n" +
        "set-pair=function,1,set input|function,1,set $_\n"
        "own-read=b,b\n"
        "foreign-readers=" + foreign + "\n"
        "foreign-input=" + foreign + "\n"
        "foreign-setters=" + foreign + "\n"
        "own-setter-works=zz\n"
        "subclass=THROW:TypeError,THROW:TypeError,THROW:TypeError,THROW:TypeError,"
        "THROW:TypeError|THROW:TypeError\n"
        "slot=zz,zz,b\n"
        "sloppy-write=b";

    assert(js.eval(probe).to_string() == want);
}
