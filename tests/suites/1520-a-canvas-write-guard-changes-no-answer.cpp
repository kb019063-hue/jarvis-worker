// Phase 1520, finding 1520: the head of `JsValue::set_property` asks whether
// the value carries a canvas context before anything else — the one piece of
// the write path's exotic gauntlet that ran two out-of-line reads and a
// guarded static on every ordinary write. The guard that now fronts it (the
// value's own extra block, checked inline) must change no answer: a canvas
// context lives only in an extra block, so both orders answer alike. This
// suite pins the contract the guard sits on — canvas state writes still
// handled, the HTML and offscreen shapes each their own way, functions and
// plain objects writing plainly, and the neighbours in the same head
// (wrapped-string indices, `__proto__`, array length, primitives) unmoved.
TEST(a_canvas_write_guard_changes_no_answer) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        var failures = [];
        function check(name, actual, expected) {
            var ok = actual === expected;
            if (!ok) failures.push(name + ': got ' + String(actual) + ', want ' + String(expected));
        }

        var c = document.createElement('canvas');
        c.width = 8; c.height = 6;
        var x = c.getContext('2d');                    // html2dCanvas: prototype accessors
        var o = new OffscreenCanvas(8, 6);
        var y = o.getContext('2d');                    // offscreen2dCanvas: the legacy state path

        // 1. The offscreen context's state attributes are handled by the
        //    legacy path the guard fronts, and land as own properties.
        y.fillStyle = '#ff0000';
        check('offscreen fillStyle round-trips', y.fillStyle, '#ff0000');
        y.lineWidth = 3;
        check('offscreen lineWidth round-trips', y.lineWidth, 3);
        check('offscreen state is own', Object.prototype.hasOwnProperty.call(y, 'fillStyle'), true);

        // 2. A gradient is stored as the object that was set, not a colour.
        var grad = y.createLinearGradient(0, 0, 8, 6);
        y.fillStyle = grad;
        check('offscreen fillStyle keeps the gradient', y.fillStyle === grad, true);
        y.fillStyle = '#ff0000';

        // 3. The HTML context answers through the prototype accessor, and the
        //    write never becomes an own JavaScript property.
        x.fillStyle = '#00ff00';
        check('html fillStyle round-trips', x.fillStyle, '#00ff00');
        check('html state is not own', Object.prototype.hasOwnProperty.call(x, 'fillStyle'), false);
        x.lineWidth = 2;
        check('html lineWidth round-trips', x.lineWidth, 2);

        // 4. An author's own lineWidth shadows the native state: the write is
        //    ordinary JavaScript from then on.
        Object.defineProperty(y, 'lineWidth', { value: 9, writable: true, configurable: true });
        y.lineWidth = 11;
        check('author shadow keeps the write', y.lineWidth, 11);

        // 5. Values that carry an extra block but no canvas write plainly:
        //    a function is the everyday shape.
        function writer() {}
        writer.tag = 7;
        check('function writes plainly', writer.tag, 7);
        check('function keeps its extra', typeof writer === 'function', true);

        // 6. Plain objects — the writes the guard exists for — answer as ever.
        var plain = { x: 0, y: 0 };
        plain.x = 5; plain.y = 6;
        plain.z = 7;
        check('plain writes', [plain.x, plain.y, plain.z].join(','), '5,6,7');

        // 7. The head's neighbours are unmoved by the guard.
        var wrapped = new String('abc');
        wrapped[0] = 'z';
        check('wrapped string index refuses', wrapped[0], 'a');
        var proto = { mark: 1 };
        var child = {};
        child.__proto__ = proto;
        check('dunder proto moves the chain', child.mark, 1);
        var arr = [1, 2, 3];
        arr.length = 1;
        check('array length shrinks', arr.length + ':' + arr[2], '1:undefined');
        var prim = 5;
        prim.foo = 1;
        check('primitive write refuses', prim.foo, undefined);
    )JS");

    assert(js.eval("failures.join('; ')").to_string().empty());

    // 8. Strict mode turns the read-only wrapped-string index into a throw,
    //    through the same head.
    js.eval(R"JS(
        'use strict';
        var strictFailures = [];
        var wrapped = new String('abc');
        try { wrapped[0] = 'z'; } catch (e) {
            if (e instanceof TypeError) strictFailures.push('threw');
        }
    )JS");
    assert(js.eval("strictFailures.join('; ')").to_string() == "threw");
}
