// Phase 1306, finding 1306: the receiver of every Annex B.2.5.2 legacy
// accessor is this realm's `%RegExp%` and nothing else — B.2.5.2's
// `GetLegacyRegExpStaticProperty` step 2 and its set twin ask
// `SameValue(C, this value)` and throw a `TypeError` when it is false, C
// being the constructor the accessor sits on. A subclass of the constructor,
// a RegExp instance, `RegExp.prototype`, a plain object, a primitive, and a
// `RegExp` built in a second realm all throw; the constructor itself
// answers, and each realm's accessors answer for their own realm.
//
// Measured, not guessed: Chromium 158.0.0 (through `tools/watch/chrome.sh`,
// 21 December 2026) answers the stored string for *every* receiver — the
// browsers keep the accessors unbranded, Node v22.22.3 with them — and
// test262's `esid: pending` `this-*` files ask for the throws. The row of
// task 1254 asks for the standard's side on purpose: the six
// `this-cross-realm-constructor.js` tests of the suite pass with this
// source, and they did not before. Suite 1077's `unbranded` and
// `no-argument` lines read the throws now; every other line of it still
// answers as Node answers.
TEST(a_cross_realm_regexp_is_not_this_realm_s_regexp) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><script></script></body></html>");

    const std::string probe = R"JS(
        (function () {
            var R = function (f) {
                try { return String(f()); } catch (e) { return 'THROW:' + e.constructor.name; }
            };
            var out = [];
            function line(name, value) { out.push(name + '=' + value); }

            "abcabc".match(/(b)c/);
            var d1 = Object.getOwnPropertyDescriptor(RegExp, '$1');
            var din = Object.getOwnPropertyDescriptor(RegExp, 'input');

            // The constructor itself answers: the accessor read through the
            // object it sits on is the one receiver B.2.5.2 allows.
            line('own', [RegExp.lastMatch, d1.get.call(RegExp)].join('|'));
            // Everything else throws, getter and setter alike: a plain
            // object, a primitive (a sloppy call's default this is the
            // global object, so a bare `d1.get()` throws the same way), a
            // RegExp instance, `RegExp.prototype`, a subclass of the
            // constructor.
            class MyReg extends RegExp {}
            line('plain', R(function () { return d1.get.call({}); }));
            line('primitive', R(function () { return d1.get.call(1); }));
            line('bare', R(function () { return d1.get(); }));
            line('instance', R(function () { return d1.get.call(/ /); }));
            line('proto', R(function () { return d1.get.call(RegExp.prototype); }));
            line('subclass', R(function () { return MyReg.input; }));
            line('subclass-set', R(function () { MyReg.input = 'x'; }));
            // `input`'s setter carries the same step: the constructor stores,
            // anything else throws without storing.
            // `Reflect.get` with an explicit receiver is the shape test262's
            // cross-realm files ask through.
            line('reflect-own', R(function () { return Reflect.get(RegExp, '$1', RegExp); }));

            // A second realm: an iframe's window is a realm of its own, its
            // `RegExp` a different constructor object, and SameValue refuses
            // it in both directions — this realm's accessors throw for the
            // frame's constructor and the frame's for ours. What the frame's
            // own constructor answers is the frame's own statics, filled by
            // the frame's own match.
            var f = document.createElement('iframe');
            document.body.appendChild(f);
            var fw = f.contentWindow;
            line('cross-get', R(function () { return d1.get.call(fw.RegExp); }));
            line('cross-set', R(function () { din.set.call(fw.RegExp, 'q'); }));
            line('cross-reflect', R(function () { return Reflect.get(RegExp, '$1', fw.RegExp); }));
            line('cross-reverse', R(function () {
                var fd = Object.getOwnPropertyDescriptor(fw.RegExp, 'input');
                return fd.get.call(RegExp);
            }));
            line('frame-own', fw.eval('"axbx".match(/x/); [RegExp.lastMatch, RegExp.input].join("|")'));
            // The statics are realm state: the frame's match left this
            // realm's slot where it was.
            line('own-slot', RegExp.input);
            // The setter carries the same step, asked last so the slot above
            // is read before it is written: the constructor stores, anything
            // else throws without storing.
            line('set-own', R(function () { din.set.call(RegExp, 'xyz'); return RegExp.input; }));
            line('set-plain', R(function () { din.set.call({}, 'zzz'); return RegExp.input; }));

            return out.join('\n');
        })()
)JS";

    const std::string want =
        "own=bc|b\n"
        "plain=THROW:TypeError\n"
        "primitive=THROW:TypeError\n"
        "bare=THROW:TypeError\n"
        "instance=THROW:TypeError\n"
        "proto=THROW:TypeError\n"
        "subclass=THROW:TypeError\n"
        "subclass-set=THROW:TypeError\n"
        "reflect-own=b\n"
        "cross-get=THROW:TypeError\n"
        "cross-set=THROW:TypeError\n"
        "cross-reflect=THROW:TypeError\n"
        "cross-reverse=THROW:TypeError\n"
        "frame-own=x|axbx\n"
        "own-slot=abcabc\n"
        "set-own=xyz\n"
        "set-plain=THROW:TypeError";

    const std::string got = page.js.eval(probe).to_string();
    if (got != want) {
        for (std::size_t i = 0; i < std::max(got.size(), want.size()); ++i) {
            if (i >= got.size() || i >= want.size() || got[i] != want[i]) {
                std::cerr << "at offset " << i << " want ... " << want.substr(i, 60) << "\n"
                          << "              got ...  "
                          << (i < got.size() ? got.substr(i, 60) : std::string("<end>")) << "\n";
                break;
            }
        }
    }
    assert(got == want);
}
