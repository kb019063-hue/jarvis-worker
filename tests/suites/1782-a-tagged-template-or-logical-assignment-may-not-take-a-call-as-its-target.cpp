// Phase 1782, finding 1782: a tagged template or logical assignment
// may not take a call as its target.
//
// In sloppy code a plain call in an assignment position parses and
// throws a runtime ReferenceError (the parser's call-target desugar:
// evaluate the call, then refuse the store). Two shapes are refused
// at parse time instead, in every mode: a tagged template is never a
// target (f()` = 1`, ++f()`, for (f()` in o)), and a logical
// assignment's target must be simple (f() &&= 1). The desugar gate
// in JsParser.cpp was keyed on CallExpression alone, so tagged
// templates desugared like calls and logical operators desugared
// like plain ones; the gate now excludes tagged templates at all
// four sites (assignment, prefix, postfix, for-head) and drops the
// desugar for &&=, ||= and ??=, letting those fall through to the
// parse-time failure. Plain-call forms keep the runtime
// ReferenceError in sloppy code and were SyntaxErrors in strict
// code already. Chromium 158 agrees on every case here (probed
// differentially; the VM checked through verify-bytecode).
TEST(a_tagged_template_or_logical_assignment_may_not_take_a_call_as_its_target) {
    using namespace litebird;
    TestPage page;
    JsValue result = page.js.eval(R"JS(
(function () {
    var failures = [];
    function outcome(src) {
        try { eval('(function(){' + src + '})()'); return 'ran'; }
        catch (e) { return (e && e.constructor && e.constructor.name) || 'threw'; }
    }
    function check(name, src, expected) {
        var got = outcome(src);
        if (got !== expected) failures.push(name + ': got ' + got);
    }

    // Logical assignment over a call or tagged template: the
    // target must be simple, so these are SyntaxErrors in sloppy
    // code too, not eval-then-throw.
    check('sloppy call &&=', 'function f() {} f() &&= 1;', 'SyntaxError');
    check('sloppy call ||=', 'function f() {} f() ||= 1;', 'SyntaxError');
    check('sloppy call ??=', 'function f() {} f() ??= 1;', 'SyntaxError');
    check('sloppy paren call ||=', 'function f() {} (f()) ||= 1;', 'SyntaxError');
    check('sloppy method call ||=', 'var o = {f: function() {}}; o.f() ||= 1;', 'SyntaxError');
    check('sloppy new call &&=', 'function C() {} new C() &&= 1;', 'SyntaxError');
    check('sloppy tagged &&=', 'function t() {} t`x` &&= 1;', 'SyntaxError');

    // A tagged template is never a target, sloppy or strict.
    check('sloppy tagged =', 'function t() {} t`x` = 1;', 'SyntaxError');
    check('sloppy paren tagged =', 'function t() {} (t`x`) = 1;', 'SyntaxError');
    check('sloppy member tagged =', 'var o = {}; function t() {} o.t`x` = 1;', 'SyntaxError');
    check('sloppy tagged +=', 'function t() {} t`x` += 1;', 'SyntaxError');
    check('sloppy prefix tagged', 'function t() {} ++t`x`;', 'SyntaxError');
    check('sloppy postfix tagged', 'function t() {} t`x`++;', 'SyntaxError');
    check('sloppy for-in tagged', 'function t() {} var o = {}; for (t`x` in o) {}', 'SyntaxError');

    // Plain calls keep the sloppy runtime desugar: the call runs,
    // the store throws. Compound operators, prefix/postfix, and
    // for-heads included.
    check('sloppy plain call =', 'function f() {} f() = 1;', 'ReferenceError');
    check('sloppy paren call =', 'function f() {} (f()) = 1;', 'ReferenceError');
    check('sloppy call +=', 'function f() {} f() += 1;', 'ReferenceError');
    check('sloppy call ^=', 'function f() {} f() ^= 1;', 'ReferenceError');
    check('sloppy call <<=', 'function f() {} f() <<= 1;', 'ReferenceError');
    check('sloppy call **=', 'function f() {} f() **= 1;', 'ReferenceError');
    check('sloppy prefix call', 'function f() {} ++f();', 'ReferenceError');
    check('sloppy postfix call', 'function f() {} f()++;', 'ReferenceError');
    check('sloppy for-in call', 'function f() {} var o = {}; for (f() in o) {}', 'ReferenceError');
    check('sloppy for-of call', 'function f() {} for (f() of []) {}', 'ReferenceError');

    // Strict mode refuses every one of these at parse time, as
    // before.
    check('strict plain call =', "'use strict'; function f() {} f() = 1;", 'SyntaxError');
    check('strict call ||=', "'use strict'; function f() {} f() ||= 1;", 'SyntaxError');

    // The valid neighbours still run: tagged-template and call
    // statements, member targets of logical assignment.
    function valid(name, fn) {
        try { if (fn() !== true) failures.push(name); }
        catch (e) { failures.push(name + ': ' + (e && e.message || e)); }
    }
    valid('valid forms run', function () {
        var t = function (s) { return s[0]; };
        var o = {x: 0};
        var tag = t`ok`;
        var call = (function () { return 7; })();
        o.x ||= 5; o.x &&= 9;
        return tag === 'ok' && call === 7 && o.x === 9;
    });

    if (failures.length) return failures.join('; ');
    return 'ok';
})()
)JS");
    assert(result.to_string() == "ok");
}
