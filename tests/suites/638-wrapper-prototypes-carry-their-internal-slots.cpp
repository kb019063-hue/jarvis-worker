// Phase 638, finding 638: the wrapper prototypes carry their internal slots.
//
// ECMA-262 does not make `Number.prototype`, `Boolean.prototype`,
// `String.prototype` and `Symbol.prototype` plain objects. §20.1.3.7 makes
// `Number.prototype` "an ordinary object ... that has a [[NumberData]] internal
// slot whose value is +0", §20.3.3 gives `Boolean.prototype` [[BooleanData]]
// false, §22.1.3 gives `String.prototype` [[StringData]] "" (and therefore an
// own non-writable, non-enumerable, non-configurable `length` of 0, with no
// index properties), and §20.5.1.2 gives `Symbol.prototype` the Symbol brand
// with no [[SymbolData]] at all.
//
// The engine created all four with `make(object_proto)` and no class and no
// slot, so the brand and the default receiver were missing: `Number.prototype
// + 0` and `Number.prototype.toFixed(2)`, `Boolean.prototype.toString()`,
// `String.prototype.charAt(0)` and `JSON.stringify(Number.prototype)` were
// TypeErrors or `[object Object]` where every other engine answers 0, "0.00",
// "false", "" and `0`. The slot is what `js_wrapped_primitive` reads, so the
// class and the internal value are set where the prototypes are created, and
// every method that reads them — valueOf, toString, toFixed, charAt, the
// Object.prototype.toString brand, JSON — follows without a change of its own.
//
// The expectations here were taken from Node running the same expressions.
TEST(wrapper_prototypes_carry_their_internal_slots) {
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
    var protos = [[Number.prototype, 'Number', 'number'], [Boolean.prototype, 'Boolean', 'boolean'],
                  [String.prototype, 'String', 'string'], [Symbol.prototype, 'Symbol', 'symbol']];
    protos.forEach(function (p) {
        var proto = p[0], brand = '[object ' + p[1] + ']';
        check('brand ' + p[1], function () { return Object.prototype.toString.call(proto) === brand; });
        check('toString/valueOf are inherited functions ' + p[1], function () {
            return typeof proto.valueOf === 'function' && typeof proto.toString === 'function';
        });
        check('is an object ' + p[1], function () { return typeof proto === 'object' && proto !== null; });
        check('owns its constructor link ' + p[1], function () {
            return Object.prototype.hasOwnProperty.call(proto, 'constructor') &&
                proto.constructor.name.indexOf(p[1]) === 0;
        });
    });
    check('Number.prototype + 0', function () { return Number.prototype + 0 === 0; });
    check('Boolean.prototype + ""', function () { return Boolean.prototype + '' === 'false'; });
    check('String.prototype + ""', function () { return String.prototype + '' === ''; });
    check('Symbol.prototype + "" throws', function () { return typeError(function () { return Symbol.prototype + ''; }); });
    check('Number(Number.prototype)', function () { return Number(Number.prototype) === 0; });
    check('String(String.prototype)', function () { return String(String.prototype) === ''; });
    // A Boolean wrapper object is truthy whatever its [[BooleanData]] says.
    check('Boolean(Boolean.prototype) is true', function () { return Boolean(Boolean.prototype) === true; });
    check('Number.prototype.valueOf', function () { var v = Number.prototype.valueOf(); return v === 0 && 1 / v === Infinity; });
    check('Number.prototype.toFixed(2)', function () { return Number.prototype.toFixed(2) === '0.00'; });
    check('Number.prototype.toString()', function () { return Number.prototype.toString() === '0'; });
    check('Boolean.prototype.valueOf', function () { return Boolean.prototype.valueOf() === false; });
    check('Boolean.prototype.toString', function () { return Boolean.prototype.toString() === 'false'; });
    check('String.prototype.valueOf', function () { return String.prototype.valueOf() === ''; });
    check('String.prototype.toString', function () { return String.prototype.toString() === ''; });
    check('String.prototype.length', function () { return String.prototype.length === 0; });
    check('String.prototype.charAt(0)', function () { return String.prototype.charAt(0) === ''; });
    check('String.prototype.toUpperCase()', function () { return String.prototype.toUpperCase() === ''; });
    check('String.prototype[0] absent', function () { return String.prototype[0] === undefined && !(0 in String.prototype); });
    check('String.prototype length descriptor', function () {
        var d = Object.getOwnPropertyDescriptor(String.prototype, 'length');
        return d.value === 0 && !d.writable && !d.enumerable && !d.configurable;
    });
    check('own key order starts with length, constructor', function () {
        var names = Object.getOwnPropertyNames(String.prototype);
        return names[0] === 'length' && names[1] === 'constructor';
    });
    check('String.prototype own index keys', function () {
        return !Object.getOwnPropertyNames(String.prototype).some(function (k) { return k === '0'; });
    });
    check('JSON.stringify(Number.prototype)', function () { return JSON.stringify(Number.prototype) === '0'; });
    check('JSON.stringify(String.prototype)', function () { return JSON.stringify(String.prototype) === '""'; });
    check('JSON.stringify(Boolean.prototype)', function () { return JSON.stringify(Boolean.prototype) === 'false'; });
    // Symbol values are skipped, but Symbol.prototype is an object, so it
    // serialises as an ordinary empty object rather than a bare `undefined`.
    check('JSON.stringify(Symbol.prototype)', function () { return JSON.stringify(Symbol.prototype) === '{}'; });
    check('Symbol.prototype valueOf throws', function () { return typeError(function () { Symbol.prototype.valueOf(); }); });
    check('Symbol.prototype toString throws', function () { return typeError(function () { Symbol.prototype.toString(); }); });
    check('Symbol.prototype @@toPrimitive', function () { return typeof Symbol.prototype[Symbol.toPrimitive] === 'function'; });
    check('Symbol.prototype @@toStringTag', function () { return Symbol.prototype[Symbol.toStringTag] === 'Symbol'; });
    check('Symbol.prototype @@toStringTag descriptor', function () {
        var d = Object.getOwnPropertyDescriptor(Symbol.prototype, Symbol.toStringTag);
        return d.value === 'Symbol' && !d.writable && !d.enumerable && d.configurable;
    });
    check('Symbol.prototype keyToString', function () { return Symbol.keyFor(Symbol.for('k')) === 'k'; });
    check('boxed wrapper still separate', function () {
        return new Number(5).valueOf() === 5 && new String('ab').length === 2 &&
            new Boolean(true).valueOf() === true;
    });
    check('prototype chain', function () {
        return Object.getPrototypeOf(Number.prototype) === Object.prototype &&
            Object.getPrototypeOf(String.prototype) === Object.prototype &&
            Object.getPrototypeOf(Boolean.prototype) === Object.prototype &&
            Object.getPrototypeOf(Symbol.prototype) === Object.prototype;
    });
    check('constructor links', function () {
        return Number.prototype.constructor === Number && String.prototype.constructor === String &&
            Boolean.prototype.constructor === Boolean && Symbol.prototype.constructor === Symbol;
    });
    check('not extensible-hostile: extensible', function () {
        return Object.isExtensible(Number.prototype) && Object.isExtensible(String.prototype);
    });
    check('Date.prototype and RegExp.prototype keep no wrapper slot', function () {
        return Object.prototype.toString.call(Date.prototype) === '[object Object]' &&
            Object.prototype.toString.call(RegExp.prototype) === '[object Object]';
    });
    check('Array.prototype is still an array', function () {
        return Array.isArray(Array.prototype) && Array.prototype.length === 0;
    });
    check('frozen-ish: prototype is writable-deletable own props', function () {
        var d = Object.getOwnPropertyDescriptor(Number.prototype, 'toFixed');
        return d.writable && !d.enumerable && d.configurable;
    });
    check('Object.prototype.toString ignores a broken caller', function () {
        return Object.prototype.toString.call(Number.prototype) !== Object.prototype.toString.call({});
    });
    // Each wrapper prototype owns the accessors of its own type.
    check('wrapper prototypes own their accessors', function () {
        return Object.prototype.hasOwnProperty.call(Number.prototype, 'valueOf') &&
            Object.prototype.hasOwnProperty.call(String.prototype, 'toString') &&
            Object.prototype.hasOwnProperty.call(Symbol.prototype, 'description');
    });
    check('typeof boxing', function () {
        return typeof Object(Number.prototype) === 'object' && Object(Number.prototype) === Number.prototype;
    });
    check('valueOf brand check rejects other receivers', function () {
        return typeError(function () { Number.prototype.valueOf.call('x'); }) &&
            typeError(function () { String.prototype.valueOf.call(1); }) &&
            typeError(function () { Boolean.prototype.valueOf.call(0); });
    });
    return failures.length ? failures.join('; ') : 'ok ' + checks;
})();
    )JS");

    assert(result.type == JsType::String);
    const std::string answer = result.string_val.str();
    if (answer.rfind("ok ", 0) != 0) std::cerr << answer << '\n';
    assert(answer.rfind("ok ", 0) == 0);
}
