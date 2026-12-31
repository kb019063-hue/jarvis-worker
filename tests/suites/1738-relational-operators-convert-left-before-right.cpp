// Phase 1738, finding 1738: `>` and `<=` convert their left operand
// before their right, like `<` and `>=`.
//
// §13.5.2 compares `>`/`<=` right-to-left but converts left-to-right.
// Both evaluators implemented them by calling js_less_than on swapped
// operands, and js_less_than converts its first argument first — so
// the right operand's valueOf ran before the left one's. Chromium 158
// answers every case here the same way (probed differentially, and
// the bytecode VM checked through bytecode_probe).
TEST(relational_operators_convert_left_before_right) {
    using namespace litebird;
    TestPage page;
    JsValue result = page.js.eval(R"JS(
(function () {
    var failures = [];
    function check(name, fn) {
        try { if (fn() !== true) failures.push(name); }
        catch (e) { failures.push(name + ': ' + (e && e.message || e)); }
    }
    function order(op) {
        var log = [];
        var L = {}; Object.defineProperty(L, 'v', {get: function () { log.push('evalL'); return {valueOf: function () { log.push('primL'); return 1; }}; }});
        var R = {}; Object.defineProperty(R, 'v', {get: function () { log.push('evalR'); return {valueOf: function () { log.push('primR'); return 2; }}; }});
        var r;
        if (op === '>') r = L.v > R.v;
        else if (op === '<=') r = L.v <= R.v;
        else if (op === '<') r = L.v < R.v;
        else r = L.v >= R.v;
        return log.join(',') + '|' + r;
    }
    check('greater-than order and result', function () {
        return order('>') === 'evalL,evalR,primL,primR|false';
    });
    check('less-than-or-equal order and result', function () {
        return order('<=') === 'evalL,evalR,primL,primR|true';
    });
    check('less-than order unchanged', function () {
        return order('<') === 'evalL,evalR,primL,primR|true';
    });
    check('greater-than-or-equal order unchanged', function () {
        return order('>=') === 'evalL,evalR,primL,primR|false';
    });
    check('throwing left conversion wins for >', function () {
        var x = {valueOf: function () { throw 'x'; }};
        var y = {valueOf: function () { throw 'y'; }};
        try { x > y; } catch (e) { return e === 'x'; }
        return false;
    });
    check('throwing left conversion wins for <=', function () {
        var x = {valueOf: function () { throw 'x'; }};
        var y = {valueOf: function () { throw 'y'; }};
        try { x <= y; } catch (e) { return e === 'x'; }
        return false;
    });
    check('string comparison still lexicographic', function () {
        return ('b' > 'a') === true && ('a' <= 'a') === true && ('a' > 'b') === false;
    });
    check('NaN makes every form false', function () {
        return (NaN > 1) === false && (NaN <= 1) === false && (1 > NaN) === false && (1 <= NaN) === false;
    });
    check('mixed bigint and number still compare', function () {
        return (2n > 1) === true && (1n <= 1) === true && ('2' > 1n) === true;
    });
    check('dates convert by valueOf then value', function () {
        return (new Date(2) > new Date(1)) === true && (new Date(1) <= new Date(1)) === true;
    });
    if (failures.length) return failures.join('; ');
    return 'ok';
})()
)JS");
    assert(result.to_string() == "ok");
}
