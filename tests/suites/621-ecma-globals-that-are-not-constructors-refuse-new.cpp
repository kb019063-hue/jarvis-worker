// Phase 621, finding 621: the seven ECMA globals — `eval`, `decodeURI`,
// `decodeURIComponent`, `encodeURI`, `encodeURIComponent`, `escape` and
// `unescape` — had no `not_constructor` mark, so `new eval()`,
// `Reflect.construct(decodeURI, [])` and `class X extends escape {}` all
// constructed where the language gives them no [[Construct]] (§19.2.1.1,
// §18.2.6.2/§18.2.6.3, B.2.1/B.2.2). Found by the Phase 599 audit; re-measured
// here, because the audit's own list was partly the trap its subject invites:
// the TypeError Node v22.22.3 answers `new setTimeout()` with comes from the
// body's argument validation, not from the construct refusal — the function's
// own `prototype` exists and jsdom constructs its timers too, so the timer
// globals and `structuredClone` agreed all along and are asserted here as
// controls, not fixed.
//
// Every expected value is Node v22.22.3's, by evaluating the same expression
// there; the seven refusals were also read against jsdom's window, which
// refuses `eval` the same way and constructs its timers the same way.
TEST(the_ecma_globals_that_are_not_constructors_refuse_new) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto run = [&](const char* source) { return js.eval(source).to_string(); };

    // ------------------------------------------------------------------
    // 1. Each of the seven refuses new, Reflect.construct and extends
    // ------------------------------------------------------------------
    run(R"JS(
        var failures = [];
        function check(label, fn) {
            try {
                if (fn() !== true) failures.push(label + ': returned non-true');
            } catch (e) {
                failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
            }
        }
        function throwsNotAConstructor(fn) {
            try { fn(); return false; } catch (e) {
                return e instanceof TypeError && e.message.indexOf('not a constructor') !== -1;
            }
        }
        var globals = [
            { name: 'eval', call: function (f) { return f('1 + 2') === 3; } },
            { name: 'decodeURI', call: function (f) { return f('%C3%A9') === 'é'; } },
            { name: 'decodeURIComponent', call: function (f) { return f('%C3%A9') === 'é'; } },
            { name: 'encodeURI', call: function (f) { return f('é') === '%C3%A9'; } },
            { name: 'encodeURIComponent', call: function (f) { return f('é') === '%C3%A9'; } },
            { name: 'escape', call: function (f) { return f('a b') === 'a%20b'; } },
            { name: 'unescape', call: function (f) { return f('a%20b') === 'a b'; } },
        ];
        globals.forEach(function (entry) {
            var f = globalThis[entry.name];
            check(entry.name + ' is a function', function () { return typeof f === 'function'; });
            check(entry.name + ' refuses new', function () {
                return throwsNotAConstructor(function () { new f(); });
            });
            check(entry.name + ' refuses Reflect.construct', function () {
                return throwsNotAConstructor(function () { Reflect.construct(f, []); });
            });
            check(entry.name + ' refuses to be extended', function () {
                return throwsNotAConstructor(function () { class X extends f {}; return X; });
            });
            check(entry.name + ' still answers when called', function () {
                return entry.call(f);
            });
        });
    )JS");
    const std::string failures = run("failures.join('\\n')");
    if (!failures.empty()) std::cerr << "621 suite: " << failures << "\n";
    assert(run("failures.length") == "0");

    // ------------------------------------------------------------------
    // 2. The construct refusal is the IsConstructor check, not the
    //    prototype-property check that catches a bound function
    // ------------------------------------------------------------------
    assert(run("(function(){"
               "var bound = decodeURI.bind(null);"
               "try { new bound(); return 'no throw'; } catch (e) { return e.name; }"
               "})()") == "TypeError");
    // A marked global's `name` still reads, and the functions stay identical
    // to what the spec table says of them: `length` 1, `name` as written.
    assert(run("eval.length === 1 && decodeURI.name === 'decodeURI' && escape.length === 1") == "true");

    // ------------------------------------------------------------------
    // 3. Controls: what both oracles construct still constructs
    // ------------------------------------------------------------------
    // The timer globals and `structuredClone` are where the Phase 599
    // audit's list went wrong, and the trap is worth stating in the
    // assertions: the TypeError Node v22.22.3 answers `new setTimeout()`
    // with comes from the body's argument validation, not from the
    // construct refusal — the function's own `prototype` exists, and jsdom
    // constructs its timers too. The engine agrees with both (its own body
    // validates differently — Node throws on a missing callback where this
    // engine returns 0 and jsdom sits quietly, which is a body question and
    // not this row's), so the construct refusal would be the divergence.
    assert(run("(function(){"
               "var o = Reflect.construct(clearTimeout, []); return o && typeof o === 'object' ? 'constructed' : 'odd';"
               "})()") == "constructed");
    assert(run("(function(){"
               "var o = Reflect.construct(setTimeout, []); return o && typeof o === 'object' ? 'constructed' : 'odd';"
               "})()") == "constructed");
    // The constructible library built-ins keep constructing.
    assert(run("new Number(3).valueOf() === 3 && new Date(0).getTime() === 0 && new Map().size === 0") == "true");
    // The Phase 599 set is untouched.
    assert(run("(function(){try { new parseInt('1'); return 'no throw'; } catch (e) { return e.name; }})()") == "TypeError");
    assert(run("(function(){try { new Math.max(); return 'no throw'; } catch (e) { return e.name; }})()") == "TypeError");

    // ------------------------------------------------------------------
    // 4. The mark reaches the same function by every spelling
    // ------------------------------------------------------------------
    // eval's function is kept as well as installed (a script that replaces
    // the global has not replaced which function the direct call belongs
    // to), and the direct call still evaluates in the caller's scope.
    assert(run("(function(){ var x = 41; return (function(){ eval('x = 42'); return x; })(); })()") == "42");
    assert(run("(function(){ var kept = eval; try { new kept(); return 'no throw'; } catch (e) { return e.name; } })()") == "TypeError");
    // An indirect eval keeps running in the global scope: it writes the
    // global, not the caller's local.
    assert(run("var indirectTarget = 0;"
               "(function(){ var local = 0; (0, eval)('indirectTarget = 7'); return local; })()") == "0");
    assert(run("indirectTarget") == "7");
}
