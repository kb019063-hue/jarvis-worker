// Phase 711, finding 711: when `%TypedArray%.prototype[@@toStringTag]` is
// deleted, a view answers "[object Object]", as Node v22.22.3 does. The engine
// used to ask the view's own [[TypedArrayName]] as a fallback, and kept naming
// the view. §20.1.3.6's builtinTag for a view is "Object", so the name comes
// from the accessor (§23.2.3.38) and from nothing else. Every expectation was
// taken from Node v22.22.3 on the same statements.
TEST(typed_array_tag_is_an_accessor_and_a_view_without_it_is_an_object) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        var failures = [];
        function same(got, want, what) {
            if (got !== want) failures.push(what + ': ' + got + ' !== ' + want);
        }

        // The shared prototype carries one accessor, named as the symbol
        // spells it, with no setter, not enumerable, and configurable.
        var TA = Object.getPrototypeOf(Uint8Array);
        var d = Object.getOwnPropertyDescriptor(TA.prototype, Symbol.toStringTag);
        same(d !== undefined && 'get' in d, true, 'tag is an accessor');
        same(d.get.name, 'get [Symbol.toStringTag]', 'getter name');
        same(d.set, undefined, 'no setter');
        same(d.enumerable, false, 'not enumerable');
        same(d.configurable, true, 'configurable');
        same(d.get.call({}), undefined, 'getter on a non-view');

        // No constructor prototype has its own tag: the brand is the slot.
        same(Object.prototype.hasOwnProperty.call(Uint8Array.prototype, Symbol.toStringTag), false,
             'Uint8Array.prototype has no own tag');
        same(Object.prototype.hasOwnProperty.call(Float64Array.prototype, Symbol.toStringTag), false,
             'Float64Array.prototype has no own tag');

        // A view is named by its own type, through the accessor.
        var u = new Uint8Array(2);
        var f = new Float64Array(1);
        same(Object.prototype.toString.call(u), '[object Uint8Array]', 'Uint8Array tag');
        same(Object.prototype.toString.call(f), '[object Float64Array]', 'Float64Array tag');
        same(u[Symbol.toStringTag], 'Uint8Array', 'instance tag read');

        // A write to the instance's tag changes nothing: no own tag, no setter.
        u[Symbol.toStringTag] = 'x';
        same(Object.prototype.toString.call(u), '[object Uint8Array]', 'sloppy write leaves the brand');
        same(Object.prototype.hasOwnProperty.call(u, Symbol.toStringTag), false, 'a write made no own tag');
        var strict_threw = false;
        try { (function () { 'use strict'; u[Symbol.toStringTag] = 'y'; })(); }
        catch (e) { strict_threw = e && e.name === 'TypeError'; }
        same(strict_threw, true, 'strict write throws TypeError');

        // A script may replace the accessor, and the view takes the new answer.
        Object.defineProperty(TA.prototype, Symbol.toStringTag, {
            get: function () { return 'Overridden'; }, configurable: true
        });
        same(Object.prototype.toString.call(u), '[object Overridden]', 'replaced getter answers');

        // Restore the accessor, then delete it: the view is an Object now.
        Object.defineProperty(TA.prototype, Symbol.toStringTag, d);
        same(Object.prototype.toString.call(u), '[object Uint8Array]', 'restored accessor answers again');
        delete TA.prototype[Symbol.toStringTag];
        same(Object.prototype.toString.call(u), '[object Object]', 'a view without the tag is an Object');
        same(Object.prototype.toString.call(f), '[object Object]', 'Float64Array without the tag is an Object');
        same(u[Symbol.toStringTag], undefined, 'no tag reads as undefined');

        // The other brands are untouched by this.
        same(Object.prototype.toString.call(new DataView(new ArrayBuffer(1))), '[object DataView]', 'DataView tag');
        same(Object.prototype.toString.call({}), '[object Object]', 'plain object');
    )JS");

    const std::string failed = js.eval("failures.join('\\n')").to_string();
    if (!failed.empty()) std::cerr << failed << "\n";
    assert(failed.empty());
}
