// Phase 618, finding 618: iterator next functions require the right internal brand.
TEST(iterator_next_checks_each_internal_brand) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        var failures = [];
        function same(label, got, want) { if (got !== want) failures.push(label + ': ' + String(got) + ' != ' + String(want)); }
        function rejects(label, f, receiver) {
            try { f.call(receiver); failures.push(label + ': no TypeError'); }
            catch (e) { if (!e || e.name !== 'TypeError') failures.push(label + ': wrong exception'); }
        }
        try {
            function arr() { return [7].values(); }
            function typed() { return new Uint8Array([8]).values(); }
            function map() { return new Map([[1, 2]]).keys(); }
            function set() { return new Set([3]).values(); }
            function str() { return 'z'[Symbol.iterator](); }
            function regexp() { return 'ab'.matchAll(/a/g); }
            function dom() { return new URLSearchParams('a=1').entries(); }
            var factories = [arr, map, set, str, regexp, dom];
            var names = ['array', 'map', 'set', 'string', 'regexp', 'dom'];
            for (var i = 0; i < factories.length; i++) {
                var next = Object.getPrototypeOf(factories[i]()).next;
                for (var j = 0; j < factories.length; j++) {
                    if (i !== j) {
                        var target = factories[j]();
                        rejects(names[i] + ' on ' + names[j], next, target);
                        same('rejection does not consume ' + names[j], target.next().done, false);
                    }
                }
                rejects(names[i] + ' on object', next, {});
                rejects(names[i] + ' on forged prototype', next, Object.create(Object.getPrototypeOf(factories[i]())));
                var exhausted = factories[i](); exhausted.next(); exhausted.next();
                same(names[i] + ' exhausted', next.call(exhausted).done, true);
            }
            same('array next accepts typed', Object.getPrototypeOf(arr()).next.call(typed()).value, 8);
            same('typed next accepts array', Object.getPrototypeOf(typed()).next.call(arr()).value, 7);
            var mapNext = Object.getPrototypeOf(map()).next;
            var altered = map(); Object.setPrototypeOf(altered, Object.prototype);
            same('internal brand survives prototype change', mapNext.call(altered).value, 1);
            var iterator = map(); gc(); same('live iterator survives gc', mapNext.call(iterator).value, 1);
        } catch (e) { failures.push('unexpected: ' + String(e)); }
        failures.join('|');
    )JS");
    if (result.to_string() != "") std::cerr << result.to_string() << std::endl;
    assert(result.to_string() == "");

    // Each interpreter creates its own intrinsics. Borrow next across them,
    // checking the prototypes are genuinely distinct before the call.
    JsValue local = page.js.eval("new Map([[4,5]]).keys()");
    TestPage other_page;
    JsValue foreign = other_page.js.eval("new Map([[6,7]]).keys()");
    assert(local.prototype_object() != foreign.prototype_object());
    JsValue local_next = local.get_property("next");
    JsValue foreign_next = foreign.get_property("next");
    assert(js_call(local_next, foreign, {}).get_property("value").to_string() == "6");
    assert(js_call(foreign_next, local, {}).get_property("value").to_string() == "4");
}
