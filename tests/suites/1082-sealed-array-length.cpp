// Phase 1082: sealed array length can cross holes but stops just after the
// highest own index, including mapped and sparse properties.
TEST(a_sealed_array_can_shrink_across_absent_indices) {
    TestPage page;
    auto result = page.js.eval(R"JS(
    (function () {
        var failures = [];
        function check(name, ok) { if (!ok) failures.push(name); }
        function typeError(f) { try { f(); return false; } catch (e) { return e instanceof TypeError; } }
        function own(a, n) { return Object.prototype.hasOwnProperty.call(a, String(n)); }
        function writable(a) { return Object.getOwnPropertyDescriptor(a, 'length').writable; }
        var a = [1, 2, , ,]; Object.seal(a);
        a.length = 3;
        check('sloppy removes an absent tail', a.length === 3 && own(a, 1) && !own(a, 2));
        check('reflect successful shrink', Reflect.set(a, 'length', 2) && a.length === 2);
        a.length = 8;
        check('grow still works', a.length === 8);
        a.length = 0;
        check('sloppy partial shrink', a.length === 2 && own(a, 1));
        var b = [1, , 3, , ,]; Object.seal(b);
        check('strict fails after shrinking tail', typeError(function () { 'use strict'; b.length = 0; }) && b.length === 3 && own(b, 2));
        var c = [1, , 3, , ,]; Object.seal(c);
        check('Reflect.set false with partial shrink', !Reflect.set(c, 'length', 1) && c.length === 3 && own(c, 2));
        var d = [1, , ,]; Object.seal(d);
        check('Reflect.defineProperty succeeds', Reflect.defineProperty(d, 'length', {value:1}) && d.length === 1);
        var e = [1, , 3, , ,]; Object.seal(e);
        check('Reflect.defineProperty false with partial shrink', !Reflect.defineProperty(e, 'length', {value:0, writable:false}) && e.length === 3 && !writable(e));
        var f = [1, , 3, , ,]; Object.seal(f);
        check('defineProperty throws with partial shrink', typeError(function () { Object.defineProperty(f, 'length', {value:0, writable:false}); }) && f.length === 3 && !writable(f));
        var g = [1, 2, , ,]; Object.seal(g);
        check('invalid configurable does not delete', !Reflect.defineProperty(g, 'length', {value:0, configurable:true}) && g.length === 4 && own(g, 1));
        check('invalid enumerable does not delete', !Reflect.defineProperty(g, 'length', {value:1, enumerable:true}) && g.length === 4 && own(g, 1));
        var h = [1, , ,]; Object.seal(h);
        h.pop(); h.pop();
        check('pop across holes', h.length === 1 && h[0] === 1);
        var i = [1]; i[70000] = 7; i.length = 4294967295; Object.seal(i);
        check('sparse bound reflected', !Reflect.set(i, 'length', 0) && i.length === 70001 && i[70000] === 7);
        var j = [1]; Object.defineProperty(j, '70000', {get:function(){return 7;}, configurable:true}); j.length = 4294967295; Object.seal(j);
        check('mapped accessor is sealed', !Reflect.defineProperty(j, 'length', {value:0}) && j.length === 70001 && j[70000] === 7);
        var k = [1, 2, 3]; Object.defineProperty(k, '1', {value:2, configurable:false});
        check('unsealed mapped barrier returns false', !Reflect.defineProperty(k, 'length', {value:0}) && k.length === 2 && !own(k,2));
        var l = [1, 2, 3]; Object.preventExtensions(l);
        check('preventExtensions alone still deletes', Reflect.set(l, 'length', 1) && l.length === 1 && !own(l,2));
        var m = Object.freeze([1, , ,]);
        check('frozen length stays readonly', !Reflect.set(m, 'length', 1) && m.length === 3);
        var n = [1, 2, , ,], calls = 0;
        var v = {valueOf:function(){calls++; Object.seal(n); return 0;}};
        check('conversion side effect before deletion', !Reflect.defineProperty(n, 'length', {value:v}) && n.length === 2 && calls === 2);
        return failures.length ? failures.join(', ') : 'OK';
    })()
    )JS").to_string();
    if (result != "OK") std::cerr << result << std::endl;
    assert(result == "OK");
}
