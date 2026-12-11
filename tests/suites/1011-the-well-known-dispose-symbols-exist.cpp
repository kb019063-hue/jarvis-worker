// The two well-known symbols of explicit resource management exist.
//
// Phase 1011: ES2026's explicit resource management adds `Symbol.dispose` and
// `Symbol.asyncDispose` (§6.1.5.1), the names a `using` declaration looks a
// disposer up by. `using` is not parsed here, so nothing in the engine reads
// them yet — but the symbols are language surface on their own, and they were
// absent: `typeof Symbol.dispose` answered `"undefined"`.
//
// Four test262 tests fail on exactly that absence, in `built-ins/Symbol`:
// `dispose/prop-desc`, `dispose/no-key`, `asyncDispose/prop-desc` and
// `asyncDispose/no-key`. The attributes `prop-desc` asks for are the part that
// is easy to get wrong: §6.1.5.1 gives a well-known symbol's property
// `{ [[Writable]]: false, [[Enumerable]]: false, [[Configurable]]: false }`,
// so the value cannot afterwards be replaced or deleted.
//
// Not Node's answers: Node v22.22.3 describes them `nodejs.dispose` and
// `nodejs.asyncDispose`, which is its own registry key and not the standard's
// description (`"Symbol.dispose"`); the assertions below are §6.1.5.1's and
// test262's, and the description is compared for what the engine gives every
// other well-known symbol rather than against Node.
TEST(the_well_known_dispose_symbols_exist) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto value = [&](const char* source) { return js.eval(source).to_string(); };

    // ---- the symbols exist, and are symbols ----------------------------
    assert(value("typeof Symbol.dispose") == "symbol");
    assert(value("typeof Symbol.asyncDispose") == "symbol");
    // Two different symbols, and each is the same value every time.
    assert(value("Symbol.dispose === Symbol.dispose") == "true");
    assert(value("Symbol.asyncDispose === Symbol.asyncDispose") == "true");
    assert(value("Symbol.dispose === Symbol.asyncDispose") == "false");

    // ---- §6.1.5.1's attributes -----------------------------------------
    // `prop-desc`: not writable, not enumerable, not configurable.
    assert(value("var d = Object.getOwnPropertyDescriptor(Symbol, 'dispose'); "
                 "[d.writable, d.enumerable, d.configurable].join()") == "false,false,false");
    assert(value("var d = Object.getOwnPropertyDescriptor(Symbol, 'asyncDispose'); "
                 "[d.writable, d.enumerable, d.configurable].join()") == "false,false,false");
    // The attribute that stops a script replacing one: §6.1.5.1 makes the
    // property non-configurable, so a strict assignment throws a TypeError and
    // a delete is refused.
    assert(value("(function () { 'use strict'; try { Symbol.dispose = 1; } "
                 "catch (e) { return e.constructor.name; } return 'no throw'; })()") == "TypeError");
    assert(value("delete Symbol.dispose") == "false");
    assert(value("typeof Symbol.dispose") == "symbol");
    // Not enumerable, so it is not a key anything walks.
    assert(value("Object.keys(Symbol).indexOf('dispose')") == "-1");

    // ---- not in the global symbol registry -----------------------------
    // `no-key`: §20.4.2.6 reads the GlobalSymbolRegistry, which only
    // `Symbol.for` writes, so `keyFor` of any well-known symbol is undefined.
    assert(value("Symbol.keyFor(Symbol.dispose)") == "undefined");
    assert(value("Symbol.keyFor(Symbol.asyncDispose)") == "undefined");
    // They sit beside the well-known symbols that were already there.
    assert(value("Object.getOwnPropertyNames(Symbol).indexOf('dispose') >= 0") == "true");
    assert(value("Object.getOwnPropertyNames(Symbol).indexOf('asyncDispose') >= 0") == "true");
    assert(value("Object.getOwnPropertyNames(Symbol).indexOf('unscopables') >= 0") == "true");
}
