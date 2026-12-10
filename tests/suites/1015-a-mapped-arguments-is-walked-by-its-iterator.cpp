// A mapped `arguments` object is walked by its iterator, not off its elements.
//
// Phase 1015, finding 1015: `make_arguments_object` builds the object with
// `make_array`, so it is an Array exotic with dense elements, and §10.4.4.7
// gives it the *same* `@@iterator` function object as
// `%Array.prototype.values%`. Both of the questions `js_iterate` asks before
// it takes its fast path — `is_array()`, and "is the method the installed
// one" — answer yes for it, so `for (var v of arguments)` read the elements.
//
// For a **mapped** object (§10.4.4.2, a sloppy function with simple
// parameters) those elements are a snapshot of entry, and a place that is
// mapped onto a parameter is the environment binding, not the element
// (Phase 950). The installed `next` reads the place by name, and a name read
// goes through `MappedArguments::get`, so the protocol answers the binding
// and the fast path answers the snapshot:
//
//     function (a, b) { for (var v of arguments) { log(v); if (v === 1) b = 9; } }(1, 2)
//         Node v22.22.3: 1, 9   ·   here, before: 1, 2
//
// Every expected line below is Node v22.22.3's, run on the same source.
TEST(a_mapped_arguments_is_walked_by_its_iterator) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto value = [&](const char* source) { return js.eval(source).to_string(); };

    // ---- the finding: a parameter written between two steps --------------
    // The loop body writes the *second* parameter before the iterator reaches
    // it, so the second step must see the write.
    assert(value("(function (a, b) { var r = []; for (var v of arguments) { r.push(v); "
                 "if (r.length === 1) b = 9; } return r.join(','); })(1, 2)") == "1,9");
    // Through the place rather than the parameter name — §10.4.4.2 maps both
    // to the one binding, so this is the same write.
    assert(value("(function (a, b) { var r = []; for (var v of arguments) { r.push(v); "
                 "if (r.length === 1) arguments[1] = 9; } return r.join(','); })(1, 2)") == "1,9");
    // The first parameter, written after the iterator has already yielded it.
    assert(value("(function (a) { var it = arguments[Symbol.iterator](); it.next(); a = 5; "
                 "return String(it.next().done); })(1)") == "true");
    // Array spread is the same iterator: `[...arguments]` after a write.
    assert(value("(function (a) { a = 9; return [...arguments].join(','); })(1, 2)") == "9,2");
    // And so is `Array.from`, which asks the same method.
    assert(value("(function (a) { a = 9; return Array.from(arguments).join(','); })(1, 2)") == "9,2");

    // ---- the snapshot the fast path was reading is gone ------------------
    // A mapped object's place is its binding, so the element vector is never
    // what a loop over the protocol sees — in either direction.
    assert(value("(function (a) { arguments[0] = 7; var r = []; for (var v of arguments) r.push(v); "
                 "return r.join(',') + '/' + a; })(1)") == "7/7");

    // ---- unmapped arguments keep every path they had ---------------------
    // A strict function's `arguments` is not mapped, so its elements and its
    // places are the same thing, and a write shows through the fast path too.
    assert(value("(function (a) { 'use strict'; a = 9; return [...arguments].join(','); })(1, 2)") == "1,2");
    assert(value("(function () { 'use strict'; return [...arguments].join(','); })(1, 2, 3)") == "1,2,3");
    // A sloppy function with non-simple parameters is unmapped as well.
    assert(value("(function (...rest) { rest[0] = 9; return [...arguments].join(','); })(1, 2)") == "1,2");
    // Its own `@@iterator` is still the installed function object.
    assert(value("(function () { return arguments[Symbol.iterator] === Array.prototype.values; })()") == "true");

    // ---- a plain array is unchanged -------------------------------------
    assert(value("var a = [1, 2]; var r = []; for (var v of a) { r.push(v); if (r.length === 1) a[1] = 9; } "
                 "r.join(',')") == "1,9");
    assert(value("var a = [1, 2]; a[Symbol.iterator] = undefined; var r = []; "
                 "try { for (var v of a) r.push(v); } catch (e) { r.push(e.constructor.name); } r.join(',')") == "TypeError");
    // A replaced `@@iterator` still wins over the fast path — the control
    // that says this predicate did not turn into "never read an array".
    assert(value("var a = [1, 2]; a[Symbol.iterator] = function () { var i = 0; return { next: function () "
                 "{ i++; return { value: 'x', done: i > 2 }; } }; }; var r = []; for (var v of a) r.push(v); "
                 "r.join(',')") == "x,x");
}
