// Phase 1069: an absent array index cannot be created on a closed receiver,
// but existing properties and inherited setters still take the write.
TEST(nonextensible_array_holes_are_not_writable_properties) {
    TestPage page;
    auto result = page.js.eval(R"JS(
    (function () {
        var failures = [];
        function check(name, condition) { if (!condition) failures.push(name); }
        function own(a, k) { return Object.prototype.hasOwnProperty.call(a, k); }
        function throws(f) { try { f(); return false; } catch (e) { return e instanceof TypeError; } }
        ['preventExtensions', 'seal'].forEach(function (kind) {
            var a = [5, , 3]; Object[kind](a);
            a[1] = 10;
            check(kind + ' sloppy', !own(a, '1') && a.length === 3);
            check(kind + ' strict', throws(function () { 'use strict'; a[1] = 10; }) && !own(a, '1'));
            check(kind + ' reflect', Reflect.set(a, '1', 10) === false && !own(a, '1'));
            a[0] = 20;
            check(kind + ' existing', a[0] === 20);
            check(kind + ' fill', throws(function () { a.fill(7, 1, 2); }) && !own(a, '1'));
            check(kind + ' copyWithin', throws(function () { a.copyWithin(1, 0, 1); }) && !own(a, '1'));
            var b = [3, , 1]; Object[kind](b);
            check(kind + ' sort', throws(function () { b.sort(); }) && b[0] === 1 && !own(b, '1'));
            var c = [1, 2, 3]; delete c[1]; Object[kind](c);
            check(kind + ' deleted', Reflect.set(c, '1', 5) === false && !own(c, '1'));
            var d = [1, undefined, 3]; Object[kind](d);
            check(kind + ' undefined is own', Reflect.set(d, '1', 6) === true && d[1] === 6);
            var e = [1, 2, 3]; e[60000] = 7; Object[kind](e);
            check(kind + ' sparse existing', Reflect.set(e, '60000', 8) && e[60000] === 8);
            check(kind + ' sparse absent', !Reflect.set(e, '59999', 8) && !own(e, '59999'));
            var f = [1, , 3]; Object.defineProperty(f, '1', {value: 2, writable: true, configurable: true}); Object[kind](f);
            check(kind + ' mapped data', Reflect.set(f, '1', 4) && f[1] === 4);
        });
        ['preventExtensions', 'seal', 'freeze'].forEach(function (kind) {
            var seen = '', a = [1, , 3], p = Object.create(Array.prototype);
            Object.defineProperty(p, '1', {set: function (v) {seen = v + ':' + (this === a);}, configurable: true});
            Object.setPrototypeOf(a, p); Object[kind](a);
            check(kind + ' inherited setter', Reflect.set(a, '1', 42) && seen === '42:true' && !own(a, '1'));
            seen = ''; a.fill(12, 1, 2);
            check(kind + ' inherited setter via fill', seen === '12:true' && !own(a, '1'));
            var called = '', b = [1, , 3];
            Object.defineProperty(b, '1', {set: function (v) {called = v + ':' + (this === b);}, configurable: true});
            Object[kind](b);
            check(kind + ' own setter', Reflect.set(b, '1', 18) && called === '18:true');
            var q = Object.create(Array.prototype), c = [1, , 3];
            Object.defineProperty(q, '1', {value: 6, writable: true, configurable: true});
            Object.setPrototypeOf(c, q); Object[kind](c);
            check(kind + ' inherited data', !Reflect.set(c, '1', 9) && !own(c, '1'));
        });
        var frozen = Object.freeze([1, , 3]);
        check('frozen own data', !Reflect.set(frozen, '0', 7) && frozen[0] === 1);
        check('frozen hole', !Reflect.set(frozen, '1', 7) && !own(frozen, '1'));
        return failures.length ? failures.join(', ') : 'OK';
    })()
    )JS").to_string();
    if (result != "OK") std::cerr << result << std::endl;
    assert(result == "OK");
}
