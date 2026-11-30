// Phase 591, finding 591: super call arguments precede IsConstructor.
TEST(super_call_evaluates_arguments_before_constructor_check) {
    TestPage page;
    auto result = page.js.eval(R"JS(
        var failures = [];
        function same(name, got, want) { if (got !== want) failures.push(name + ':' + got + ' != ' + want); }
        var log = [];
        class Base { constructor(x) { log.push('base:' + x); } }
        class Child extends Base { constructor() { super((log.push('arg'), 7)); } }
        Object.setPrototypeOf(Child, {});
        try { new Child(); } catch (e) { log.push(Object.getPrototypeOf(e) === TypeError.prototype ? 'type' : 'wrong'); }
        same('invalid parent', log.join(','), 'arg,type');

        var marker = {};
        class Throws extends Base { constructor() { super((log.push('throwarg'), (() => { throw marker; })())); } }
        Object.setPrototypeOf(Throws, null);
        log = [];
        try { new Throws(); } catch (e) { log.push(e === marker ? 'marker' : 'wrong'); }
        same('abrupt argument', log.join(','), 'throwarg,marker');

        class Spread extends Base { constructor() { super(...iterable); } }
        Object.setPrototypeOf(Spread, {});
        log = [];
        var iterable = { [Symbol.iterator]() { log.push('iterator'); return { next() { log.push('next'); return {done:true}; } }; } };
        try { new Spread(); } catch (e) { log.push(Object.getPrototypeOf(e) === TypeError.prototype ? 'type' : 'wrong'); }
        same('spread', log.join(','), 'iterator,next,type');

        class Switch extends Base { constructor() { super((Object.setPrototypeOf(Switch, {}), log.push('switch'), 4)); } }
        log = [];
        new Switch();
        same('valid parent retained', log.join(','), 'switch,base:4');

        class Restore extends Base { constructor() { super((Object.setPrototypeOf(Restore, Base), log.push('restore'))); } }
        Object.setPrototypeOf(Restore, {});
        log = [];
        try { new Restore(); } catch (e) { log.push(Object.getPrototypeOf(e) === TypeError.prototype ? 'type' : 'wrong'); }
        same('invalid parent retained', log.join(','), 'restore,type');

        class Collected extends Base { constructor() { super((Object.setPrototypeOf(Collected, null), gc(), log.push('gc'), 8)); } }
        log = [];
        new Collected();
        same('parent survives collection', log.join(','), 'gc,base:8');

        var poison = { [Symbol.iterator]() { throw marker; } };
        class SpreadThrows extends Base { constructor() { super(...poison); } }
        Object.setPrototypeOf(SpreadThrows, {});
        log = [];
        try { new SpreadThrows(); } catch (e) { log.push(e === marker ? 'marker' : 'wrong'); }
        same('abrupt spread', log.join(','), 'marker');
        failures.join('|');
    )JS");
    assert(result.to_string() == "");
}
