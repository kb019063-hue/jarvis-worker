// Phase 675, finding 675: a typed-array view's brand is its slot, not a tag.
//
// §23.2.3.38 puts *one* accessor on `%TypedArray%.prototype`, and its getter is
// TypedArrayName(this): the receiver's own [[TypedArrayName]], undefined for a
// receiver that is not a view. The engine instead gave every constructor's
// prototype a data property — `Uint8Array.prototype[Symbol.toStringTag]` was
// the string "Uint8Array", writable and enumerable — which made the tag, not
// the slot, the brand: `Object.prototype.toString.call(Uint8Array.prototype)`
// said "[object Uint8Array]" for an object that is not a view, a view's tag
// could be written over, and a subclass's view answered its prototype's name
// through a tag that had nothing to do with its own element type.
//
// §20.1.3.6 agrees with the accessor, and the two are the same answer reached
// twice: step 15's `hasTag` for a typed array is `[[TypedArrayName]] is not
// undefined`, the `Get(O, @@toStringTag)` is skipped, and step 16's
// `builtinTag` is TypedArrayName(O). With the accessor in place that skipped
// Get would read the same slot anyway — except where a script has replaced the
// accessor with a plain value, and then the value names the view, which is what
// Node v22.22.3 does. So the slot is asked only where no tag answered, and the
// brand and the accessor cannot drift apart because both read `element_name`.
//
// The expectations here were taken from Node v22.22.3 running the same checks.
TEST(a_typed_array_brand_comes_from_its_slot) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
(function () {
    var failures = [], checks = 0;
    function check(name, fn) {
        checks++;
        try { if (fn() !== true) failures.push(name + ': wrong result'); }
        catch (e) { failures.push(name + ': unexpected ' + (e && e.name)); }
    }
    function typeError(fn) { try { fn(); } catch (e) { return e instanceof TypeError; } return false; }
    var S = Object.prototype.toString;
    var TA = Object.getPrototypeOf(Uint8Array.prototype);

    // §23.2.3.38: one accessor on the shared %TypedArray%.prototype, whose
    // getter is TypedArrayName(this) — the receiver's own slot, not the tag.
    check('the shared prototype carries the accessor', function () {
        var d = Object.getOwnPropertyDescriptor(TA, Symbol.toStringTag);
        return typeof d.get === 'function' && d.set === undefined &&
            d.enumerable === false && d.configurable === true;
    });
    check('the getter answers the receiver\'s name', function () {
        var get = Object.getOwnPropertyDescriptor(TA, Symbol.toStringTag).get;
        return get.length === 0 && get.call(new Float64Array(1)) === 'Float64Array' &&
            get.call(new Int32Array(1)) === 'Int32Array';
    });
    check('the getter answers undefined off a view', function () {
        var get = Object.getOwnPropertyDescriptor(TA, Symbol.toStringTag).get;
        return get.call({}) === undefined && get.call(1) === undefined &&
            get.call(null) === undefined && get.call(Uint8Array.prototype) === undefined;
    });
    check('no constructor prototype carries a tag of its own', function () {
        return ['Int8Array', 'Uint8Array', 'Uint8ClampedArray', 'Int16Array', 'Uint16Array',
                'Int32Array', 'Uint32Array', 'Float32Array', 'Float64Array'].every(function (name) {
            return Object.getOwnPropertyDescriptor(globalThis[name].prototype, Symbol.toStringTag) === undefined;
        });
    });
    check('every kind brands itself', function () {
        var names = ['Int8Array', 'Uint8Array', 'Uint8ClampedArray', 'Int16Array', 'Uint16Array',
                     'Int32Array', 'Uint32Array', 'Float32Array', 'Float64Array'];
        return names.every(function (name) { return S.call(new globalThis[name](1)) === '[object ' + name + ']'; });
    });
    check('a constructor prototype is not itself a view', function () {
        return S.call(Uint8Array.prototype) === '[object Object]' &&
            Object.create(Uint8Array.prototype)[Symbol.toStringTag] === undefined;
    });
    check('a subclass view keeps its constructor\'s name', function () {
        class L extends Int16Array {}
        return S.call(new L(1)) === '[object Int16Array]' && new L(1)[Symbol.toStringTag] === 'Int16Array';
    });
    check('a write to the tag changes nothing', function () {
        var v = new Uint8Array(1);
        v[Symbol.toStringTag] = 'x';
        return v[Symbol.toStringTag] === 'Uint8Array' && S.call(v) === '[object Uint8Array]';
    });
    check('a strict write to the tag throws', function () {
        return typeError(function () { 'use strict'; new Uint8Array(1)[Symbol.toStringTag] = 'x'; });
    });
    check('a tag a script puts above the view still names it', function () {
        // §20.1.3.6 step 15 reads @@toStringTag, and the accessor on
        // %TypedArray%.prototype is an ordinary configurable property: replace
        // it with a plain value and the value names the view, which is what
        // Node v22.22.3 does. The default (the accessor) is the slot's answer,
        // so no tag anywhere above means the view's own kind.
        var v = new Int8Array(1);
        var saved = Object.getOwnPropertyDescriptor(TA, Symbol.toStringTag);
        Object.defineProperty(TA, Symbol.toStringTag, { value: 'y', configurable: true });
        var overridden = S.call(v);
        Object.defineProperty(TA, Symbol.toStringTag, saved);
        return overridden === '[object y]' && S.call(v) === '[object Int8Array]' &&
            TA[Symbol.toStringTag] === undefined;
    });
    check('the getter\'s name is the symbol key', function () {
        return Object.getOwnPropertyDescriptor(TA, Symbol.toStringTag).get.name === 'get [Symbol.toStringTag]';
    });
    check('a detached view keeps its brand', function () {
        var buffer = new ArrayBuffer(4);
        var view = new Uint8Array(buffer);
        buffer.transfer();
        return S.call(view) === '[object Uint8Array]' && view[Symbol.toStringTag] === 'Uint8Array';
    });
    check('DataView and ArrayBuffer keep their own tags', function () {
        return DataView.prototype[Symbol.toStringTag] === 'DataView' &&
            ArrayBuffer.prototype[Symbol.toStringTag] === 'ArrayBuffer' &&
            S.call(new DataView(new ArrayBuffer(2))) === '[object DataView]';
    });
    check('an own tag on the object still wins where it is not a view', function () {
        var o = {};
        o[Symbol.toStringTag] = 'own';
        return S.call(o) === '[object own]';
    });
    check('the accessor is not enumerable or listed', function () {
        return Object.keys(TA).indexOf('Symbol.toStringTag') === -1 &&
            Object.getOwnPropertyNames(TA).indexOf('Symbol.toStringTag') === -1;
    });
    return failures.length ? failures.join('; ') : 'ok ' + checks;
})();
    )JS");

    assert(result.type == JsType::String);
    const std::string answer = result.string_val.str();
    if (answer.rfind("ok ", 0) != 0) std::cerr << answer << '\n';
    assert(answer.rfind("ok ", 0) == 0);
}
