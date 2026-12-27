// Phase 1449: the failures left in built-ins/Array after Phase 1416 — the
// cross-realm species step of ArraySpeciesCreate, CreateDataPropertyOrThrow
// through a proxy's defineProperty trap, and find's walk past the 16-million
// bound — with two claims measured, recorded so they are not re-chased:
// Array.prototype.toString's non-callable join on a plain receiver answers
// the captured Object.prototype.toString (probe below), and splice's
// species-length-exceeding-integer-limit case is a hang on the before-binary
// (measured: 20 s, no output) whose slowness is the spec-shaped loop the
// test itself counts, not a wrong answer.
//
// test262, built-ins/Array: 3072/3083 before, 3082/3083 after, 10 gained,
// 0 lost. The one failure left is the toString case's proxy assertion —
// object_tag for a proxy receiver, in BuiltinsObject.cpp, measured and left
// open in the phase doc and deliberately not pinned here (the landing lot's
// object_tag work changes that answer, as the lot run of 06:39 UTC showed
// against the pin this suite first carried). The first version of this
// suite also asked for `$262.createRealm()`, which the unit harness does
// not provide: that block threw a ReferenceError the eval swallowed and
// tested nothing, which the lot run's deterministic failure exposed. Both
// blocks are mended below: the realm comes from an iframe, as the test262
// runner's own `$262.createRealm` makes it, and a throw lands in the
// failures list where the assert can see it.
TEST(array_species_steps_and_find_boundaries) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    // ---- cross-realm @@species is never read -------------------------------
    // §10.4.2.3 steps 5-6: where the array's constructor is the %Array% of
    // another realm, the species constructor is this realm's %Array% and the
    // other realm's @@species getter must not run. One getter serves both
    // realms here, and it counts; the before-binary ran it once per method.
    {
        js.eval(R"JS(
            var failures = [];
            try {
                var root = document.documentElement;
                var frame = root.appendChild(document.createElement('iframe'));
                var OArray = frame.contentWindow.Array;
                function makeCase(label, body) {
                    var callCount = 0;
                    var speciesDesc = {
                        get: function() { callCount += 1; }
                    };
                    var array = [];
                    array.constructor = OArray;
                    Object.defineProperty(Array, Symbol.species, speciesDesc);
                    Object.defineProperty(OArray, Symbol.species, speciesDesc);
                    var result = body(array);
                    if (Object.getPrototypeOf(result) !== Array.prototype) failures.push(label + ': proto');
                    if (callCount !== 0) failures.push(label + ': species read ' + callCount + ' times');
                }
                makeCase('map', function(a) { return a.map(function() {}); });
                makeCase('filter', function(a) { return a.filter(function() { return true; }); });
                makeCase('slice', function(a) { return a.slice(); });
                makeCase('splice', function(a) { return a.splice(0); });
                makeCase('concat', function(a) { return a.concat(); });
            } catch (e) {
                failures.push('threw: ' + (e && e.message));
            }
            failures.length === 0 ? "ok" : failures.join("; ");
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1449 failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ---- find past the bound asks the last place ---------------------------
    // With length past kMaxWalkedIndices the walk visits the places that are
    // there; a predicate that answers truthily first at the maximum index is
    // found there, asked once, without walking the holes. From the start the
    // first hole is asked after the places before it.
    {
        js.eval(R"JS(
            var failures = [];
            function check(label, fn) {
                try { if (fn() !== true) failures.push(label); }
                catch (e) { failures.push(label + ': threw'); }
            }
            var tooBig = Number.MAX_VALUE;
            check('findLast maximum-index', () => {
                var calls = [];
                Array.prototype.findLast.call({length: tooBig}, function(_v, i) { calls.push(i); return true; });
                return calls.length === 1 && calls[0] === 9007199254740990;
            });
            check('findLastIndex maximum-index', () => {
                var calls = [];
                Array.prototype.findLastIndex.call({length: tooBig}, function(_v, i) { calls.push(i); return true; });
                return calls.length === 1 && calls[0] === 9007199254740990;
            });
            check('findLast on a short array-like still walks down', () => {
                var order = [];
                Array.prototype.findLast.call({length: 5}, function(_v, i) { order.push(i); return false; });
                return order.join(",") === "4,3,2,1,0";
            });
            check('find from the start asks index 0 past the bound', () => {
                var calls = [];
                Array.prototype.find.call({length: 9007199254740992}, function(_v, i) { calls.push(i); return true; });
                return calls.length === 1 && calls[0] === 0;
            });
            check('findLast with a place at the end asks it first', () => {
                var calls = [];
                var a = {[9007199254740990]: 42, length: 9007199254740991};
                Array.prototype.findLast.call(a, function(_v, i) { calls.push(i); return i === 9007199254740990; });
                return calls.length === 1 && calls[0] === 9007199254740990;
            });
            failures.length === 0 ? "ok" : failures.join("; ");
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1449 failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ---- CreateDataPropertyOrThrow through a proxy trap --------------------
    // A species constructor that hands back a Proxy: the places land through
    // the defineProperty trap, in the standard's order, and the values are
    // the ones the trap received (splice/property-traps-order-with-species).
    {
        js.eval(R"JS(
            var failures = [];
            var log = [];
            var a = [0, 1];
            a.constructor = {};
            a.constructor[Symbol.species] = function(len) {
                return new Proxy(new Array(len), new Proxy({}, {
                    get(t, pk, r) { log.push(pk); }
                }));
            };
            var r = a.splice(0);
            if (log.join(",") !== "defineProperty,defineProperty,set,getOwnPropertyDescriptor,defineProperty")
                failures.push('splice trap order: ' + log.join(","));
            if (r.length !== 2 || r[0] !== 0 || r[1] !== 1) failures.push('splice values: ' + JSON.stringify(r));
            failures.length === 0 ? "ok" : failures.join("; ");
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1449 failures:\n" << failed << "\n";
        assert(failed.empty());
    }

    // ---- Array.prototype.toString's non-callable join ----------------------
    // The captured Object.prototype.toString answers, so a deleted
    // Object.prototype.toString does not change the answer for a plain
    // receiver. The proxy-of-array tag is not pinned here: it is the open
    // remainder in the phase doc (object_tag in BuiltinsObject.cpp), and
    // the landing lot's fix for it changes the answer this block first
    // recorded in the lot run of 06:39 UTC on 27 December.
    {
        js.eval(R"JS(
            var failures = [];
            function check(label, fn) {
                try { if (fn() !== true) failures.push(label); }
                catch (e) { failures.push(label + ': threw ' + (e && e.message)); }
            }
            var saved = Object.prototype.toString;
            try {
                delete Object.prototype.toString;
                check('join null', () => Array.prototype.toString.call({join: null}) === "[object Object]");
                check('join true', () => Array.prototype.toString.call({join: true}) === "[object Object]");
                check('join 0', () => Array.prototype.toString.call({join: 0}) === "[object Object]");
                check('join string', () => Array.prototype.toString.call({join: "join"}) === "[object Object]");
                check('join object', () => Array.prototype.toString.call({join: {}}) === "[object Object]");
                check('arguments object', () =>
                    Array.prototype.toString.call((function() { return arguments; })()) === "[object Arguments]");
                check('error', () => Array.prototype.toString.call(new Error) === "[object Error]");
                check('date', () => Array.prototype.toString.call(new Date) === "[object Date]");
                check('regexp', () => Array.prototype.toString.call(new RegExp) === "[object RegExp]");
                check('symbol tag object', () =>
                    Array.prototype.toString.call({[Symbol.toStringTag]: "Foo"}) === "[object Foo]");
            } finally {
                Object.prototype.toString = saved;
            }
            failures.length === 0 ? "ok" : failures.join("; ");
        )JS");
        const std::string failed = js.eval("failures.join('\\n')").to_string();
        if (!failed.empty()) std::cerr << "1449 failures:\n" << failed << "\n";
        assert(failed.empty());
    }
}
