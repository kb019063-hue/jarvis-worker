// Phase 1706, finding 1706: a for loop's initializer value is not its
// completion value.
//
// §13.7.4.7 evaluates the initializer expression and discards its
// value; §13.7.4.8 starts the loop's completion at `undefined` and
// keeps only the body's non-empty completions. exec_for cleared the
// completion tracking before running the initializer, so an
// expression initializer seeded the loop's completion and survived
// whenever the body wrote no value of its own. Chromium 158 answers
// every case here the same way (probed differentially).
TEST(a_for_loops_initializer_value_is_not_its_completion_value) {
    using namespace litebird;
    TestPage page;
    JsValue result = page.js.eval(R"JS(
(function () {
    var failures = [];
    function check(name, fn) {
        try { if (fn() !== true) failures.push(name); }
        catch (e) { failures.push(name + ': ' + (e && e.message || e)); }
    }

    // The leaked shapes: the initializer's value reached the caller
    // because neither the test nor the body overwrote it.
    check('empty for, false initializer and test', function () {
        return eval("for(false;false;false);") === undefined;
    });
    check('assigning initializer, empty body', function () {
        return eval('var runA; 1; for (runA = true; runA; runA = false) { }') === undefined;
    });
    check('initializer value, break in first body', function () {
        return eval('for (5;;) { break; }') === undefined;
    });

    // The overwriting shapes, pinned so the clear stays after the
    // initializer and nowhere else.
    check('body value kept over the initializer', function () {
        return eval('var runB; 2; for (runB = true; runB; runB = false) { 3; }') === 3;
    });
    check('last body value', function () {
        return eval('for (var i = 0; i < 3; i++) i;') === 2;
    });
    check('var initializer, empty body', function () {
        return eval('for (var q = true; q; q = false) { }') === undefined;
    });
    check('nested for answers its body', function () {
        return eval('for (var a = 0; a < 2; a++) { for (var b = 0; b < 2; b++) b; }') === 1;
    });
    check('labeled break keeps the body value before it', function () {
        return eval('outer: for (var c = 0; ; c++) { c; break outer; }') === 0;
    });

    // The other loops were already right; pin them against a fix that
    // reaches too far.
    check('while false', function () {
        return eval('while (false) 1;') === undefined;
    });
    check('while body value', function () {
        return eval('var x = 0; while (x < 3) { x++; }') === 2;
    });
    check('do-while body value', function () {
        return eval('var y = 0; do { y++; } while (y < 3);') === 2;
    });
    check('for-in completion', function () {
        return eval('var o = {a:1}; for (var key in o) key;') === 'a';
    });
    check('for-of completion', function () {
        return eval('for (var v of [10, 20]) v;') === 20;
    });
    if (failures.length) return failures.join('; ');
    return 'ok';
})()
)JS");
    assert(result.to_string() == "ok");
}
