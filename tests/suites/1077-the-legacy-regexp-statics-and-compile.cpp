// Phase 1077, finding 1077: Annex B.2.5's legacy `RegExp` statics — the
// fourteen names `input`/`$_` through `$9` — exist on the constructor, are
// written by every successful match, and `RegExp.prototype.compile` makes a
// second pattern of the object it is called on.
//
// Every answer below was measured on Node v22.22.3 first (the probe is the
// suite's own script, run under `node` and under `litebird --run-js`, the two
// outputs diffed): the engine answers these lines byte for byte as Node does,
// except what Phase 1115 took away from Node on purpose. Annex B.2.5.2 brands
// the getters and gives seventeen of the nineteen no setter at all; Node
// answers the stored string for any receiver and carries a setter on every
// name, and the lines `desc`, `inert`, `unbranded*` and `no-argument*` below
// record the standard's answer now (finding 1115, and
// `tests/suites/1115-the-legacy-regexp-getters-are-branded.cpp` for the whole
// family).
TEST(the_legacy_regexp_statics_and_compile) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    // The statics are the realm's and `make test` runs every suite in one
    // process, so the probe opens by putting them in the state a realm is born
    // in rather than assuming a neighbour left them empty (see `empty`).
    const std::string probe = R"JS(
        (function () {
            var R = function (f) {
                try { return String(f()); } catch (e) { return 'THROW:' + e.constructor.name; }
            };
            var out = [];
            function line(name, value) { out.push(name + '=' + value); }
            // The statics are realm state, and `make test` runs every suite in
            // one process: one that matched before this one would leave its
            // subject in `input`. One match on the empty string, with `input`
            // written back, is the state a realm is born in for every reader
            // below — the seven are `""` for a match that took part in nothing.
            /()/.exec('');
            RegExp.input = '';
            var d1 = Object.getOwnPropertyDescriptor(RegExp, '$1');
            var din = Object.getOwnPropertyDescriptor(RegExp, 'input');
            line('own-names', Object.getOwnPropertyNames(RegExp).slice(-10).join(','));
            line('dollar-names', Object.getOwnPropertyNames(RegExp).filter(function (n) {
                return n.charCodeAt(0) === 36;
            }).join(','));
            line('desc', [typeof d1.get, typeof d1.set, d1.get.length,
                          d1.enumerable, d1.configurable].join(','));
            line('names', [d1.get.name, din.get.name, din.set.name].join(','));
            line('source', [String(d1.get), String(din.set)].join('|'));
            line('empty', [RegExp.input, RegExp['$_'], RegExp.lastMatch, RegExp['$&'],
                           RegExp.lastParen, RegExp['$+'], RegExp.leftContext, RegExp['$`'],
                           RegExp.rightContext, RegExp["$'"], RegExp.$1, RegExp.$9].join(','));
            /(b)(c)?/.exec('xbcx');
            line('after', [RegExp.input, RegExp.lastMatch, RegExp['$&'], RegExp.lastParen,
                           RegExp['$+'], RegExp.leftContext, RegExp.rightContext, RegExp.$1,
                           RegExp.$2, RegExp.$3].join('|'));
            line('failed', [/zzz/.test('abc'), RegExp.input, RegExp.lastMatch].join('|'));
            /(a)|(b)/.exec('a');   line('paren-a', RegExp.lastParen);
            /(a)(b)?/.exec('a');   line('paren-b', RegExp.lastParen);
            /(a)(b)?(c)?/.exec('a'); line('paren-c', RegExp.lastParen);
            RegExp.input = 5;         line('to-string', RegExp.input);
            RegExp.input = undefined; line('undefined', RegExp.input);
            line('inert', R(function () { 'use strict'; RegExp.lastMatch = Symbol('s'); return RegExp.lastMatch; }));
            line('unbranded', R(function () { return d1.get.call({}); }));
            line('unbranded-regexp', R(function () { return d1.get.call(/a/); }));
            // The setter's brand check is B.2.5.4's first step too: `din.set()`
            // is a call whose receiver is the descriptor object, and throws;
            // `din.set.call(RegExp)` is the no-argument write, which stores
            // "undefined" as before.
            line('no-argument-unbranded', R(function () { din.set(); }));
            line('no-argument', R(function () { din.set.call(RegExp); return RegExp.input; }));
            var re = /a/g;
            re.lastIndex = 2;
            line('compile-returns-receiver', R(function () { return re.compile('b') === re; }));
            line('compile-state', [re.source, re.global, re.lastIndex, re.test('ab')].join(','));
            line('compile-from', R(function () {
                var q = /x/;
                q.compile(/b/i);
                return [q.source, q.ignoreCase, q.global].join(',');
            }));
            line('compile-with-flags', R(function () { return /x/.compile(/a/, 'g'); }));
            line('compile-symbol', R(function () { return /x/.compile(Symbol('s')); }));
            line('compile-on-plain', R(function () { return RegExp.prototype.compile.call({}); }));
            line('compile-subclass', R(function () {
                var sub = new (class extends RegExp {})('a');
                sub.compile('b');
                return [sub.source, sub.test('b')].join(',');
            }));
            line('subclass-match', R(function () {
                var sub = new (class extends RegExp {})('q');
                sub.exec('zqz');
                return [RegExp.input, RegExp.lastMatch, RegExp.leftContext].join(',');
            }));
            return out.join('\n');
        })()
    )JS";


    const std::string want =
        "own-names=$',$1,$2,$3,$4,$5,$6,$7,$8,$9\n"
        "dollar-names=$_,$&,$+,$`,$',$1,$2,$3,$4,$5,$6,$7,$8,$9\n"
        "desc=function,undefined,0,false,true\n"
        "names=get $1,get input,set input\n"
        "source=function get $1() { [native code] }|function set input() { [native code] }\n"
        "empty=,,,,,,,,,,,\n"
        "after=xbcx|bc|bc|c|c|x|x|b|c|\n"
        "failed=false|xbcx|bc\n"
        "paren-a=\n"
        "paren-b=\n"
        "paren-c=\n"
        "to-string=5\n"
        "undefined=undefined\n"
        "inert=THROW:TypeError\n"
        "unbranded=THROW:TypeError\n"
        "unbranded-regexp=THROW:TypeError\n"
        "no-argument-unbranded=THROW:TypeError\n"
        "no-argument=undefined\n"
        "compile-returns-receiver=true\n"
        "compile-state=b,false,0,true\n"
        "compile-from=b,true,false\n"
        "compile-with-flags=THROW:TypeError\n"
        "compile-symbol=THROW:TypeError\n"
        "compile-on-plain=THROW:TypeError\n"
        "compile-subclass=b,true\n"
        "subclass-match=zqz,q,z";

    assert(js.eval(probe).to_string() == want);

    // Nineteen of the twenty — input and $_ are one slot with two names — are
    // `{ [[Enumerable]]: false, [[Configurable]]: true }` with a getter, and so
    // is `Symbol.match`; Node v22.22.3 answers 19 as well.
    assert(js.eval(
               "Object.getOwnPropertyNames(RegExp).filter(function (n) {"
               "  var d = Object.getOwnPropertyDescriptor(RegExp, n);"
               "  return !d.enumerable && d.configurable && typeof d.get === 'function';"
               "}).length").to_number() == 19);

    // The statics are the realm's — one `shared_ptr` beside the intrinsics, not
    // a field of the expression that matched — so the readers answer from the
    // last successful match whatever object made it, and a `class R extends
    // RegExp` instance's match is the realm's like any other (line
    // `subclass-match` above).
    JsIntrinsics& realm = js.intrinsics();
    assert(realm.legacy->matched);
    assert(realm.legacy->input.view() == "zqz");
    // `/q/` has no group of its own, so the slot holds group 0 alone: "zqz" 1..2.
    assert(realm.legacy->captures.size() == 1);
    assert(realm.legacy->captures[0].first == 1 && realm.legacy->captures[0].second == 2);
}
