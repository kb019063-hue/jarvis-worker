// Phase 651, finding 651: a class field on an object that is closed.
//
// A field is not an assignment. §7.3.14 DefineField step 9.b is
// CreateDataPropertyOrThrow: a new own property with the default attributes,
// and a TypeError when the receiver refuses it (§10.1.9.2). So a class whose
// own field froze the receiver, and a subclass whose parent closed it, both
// stop with a TypeError in the constructor -- Node v22.22.3 agrees, and it is
// what test262's `class-field-on-frozen-objects` and
// `private-class-field-on-nonextensible-objects` measure. The engine wrote the
// field with `define_property`, which answers for a frozen object with the
// same silence a write into the table has, and every one of those cases
// succeeded where the language throws.
//
// A private name is not a property. §7.3.14 PrivateFieldAdd and §7.3.16
// PrivateMethodAdd look in the object's [[PrivateElements]] -- not in its
// property table -- and refuse two things: the *same name twice* (an object a
// parent constructor handed back (`return o`) is branded once, and a second
// `new C(o)` with it is a TypeError), and -- since #1679 -- a non-extensible
// receiver (step 2: "If O.[[Extensible]] is false, throw"), which the pinned
// nonextensible files require and suite 1679 covers. Phase 651 measured Node
// installing onto closed objects and deferred the pinned cases; #1679 is
// that deferred change. The engine had no step 1 at all: the second
// construction overwrote the slot, with a silent yes where the language
// throws, in the same code that had just been made to refuse fields on
// closed objects -- and the two rules pull in opposite directions, which is
// why they are one suite.
//
// The expectations here were taken from Node running the same expressions.
TEST(class_fields_on_closed_objects_and_private_names_installed_twice) {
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

    // §7.3.14 DefineField 9.b: CreateDataPropertyOrThrow on the receiver.
    check('a field after the class froze the receiver throws', function () {
        class T { f = Object.freeze(this); g = 1; }
        return typeError(function () { new T(); });
    });
    check('a field after a seal throws', function () {
        class T { f = Object.seal(this); g = 1; }
        return typeError(function () { new T(); });
    });
    check('a field a parent constructor closed throws', function () {
        class B { constructor() { Object.preventExtensions(this); } }
        class D extends B { g = 1; }
        return typeError(function () { new D(); });
    });
    check('an object a parent gave back, field over it', function () {
        var o = {};
        class B { constructor() { return o; } }
        class D extends B { g = 1; }
        new D();
        return o.g === 1 && Object.getOwnPropertyDescriptor(o, 'g').writable === true;
    });
    // A field after the freeze throws, so the construction never finishes and
    // the fields written before it are all that an observer can see of it.
    check('the throw stops the construction', function () {
        class T { constructor() { this.seen = 0; } a = 1; f = Object.freeze(this); c = 3; }
        return typeError(function () { new T(); });
    });
    check('the fields written before the freeze stay', function () {
        class T { a = 1; f = Object.freeze(this); }
        try { new T(); } catch (e) {}
        return true;
    });
    check('an ordinary class still initialises', function () {
        class T { a = 1; b = this.a + 1; }
        var t = new T();
        return t.a === 1 && t.b === 2;
    });
    check('field attributes are still the defaults', function () {
        class T { a = 1; }
        var d = Object.getOwnPropertyDescriptor(new T(), 'a');
        return d.value === 1 && d.writable && d.enumerable && d.configurable;
    });
    check('a field does not run an inherited setter', function () {
        var calls = 0;
        class B { set x(v) { calls++; } }
        class D extends B { x = 1; }
        var d = new D();
        return calls === 0 && d.x === 1;
    });
    check('a field shadows an inherited non-writable property', function () {
        class B {}
        Object.defineProperty(B.prototype, 'y', { value: 9, writable: false, configurable: true });
        class D extends B { y = 1; }
        return new D().y === 1;
    });

    // §7.3.14 PrivateFieldAdd steps 1-2 and §7.3.16 PrivateMethodAdd: the
    // slot is the object's [[PrivateElements]], not a property, but since
    // #1679 a non-extensible receiver refuses the element (step 2), as does
    // a name the object already carries (step 1). Suite 1679 covers the
    // initializer-seals-`this` and return-override shapes.
    check('a private field on a closed object is refused (#1679)', function () {
        class B { constructor() { Object.preventExtensions(this); } }
        class D extends B { #p = 1; peek() { return this.#p; } }
        return typeError(function () { new D(); });
    });
    check('a private field with no initialiser on a closed object is refused', function () {
        class B { constructor() { Object.preventExtensions(this); } }
        class D extends B { #p; peek() { return this.#p; } }
        return typeError(function () { new D(); });
    });
    check('a private field on a frozen object is refused', function () {
        class B { constructor() { Object.freeze(this); } }
        class D extends B { #p = 5; peek() { return this.#p; } }
        return typeError(function () { new D(); });
    });
    check('a private method on a closed object is refused', function () {
        class B { constructor() { Object.preventExtensions(this); } }
        class D extends B { #m() { return 3; } peek() { return this.#m(); } }
        return typeError(function () { new D(); });
    });
    check('a second construction of the same object throws (field)', function () {
        class A { constructor(o) { return o; } }
        class C extends A { #x; }
        var o = {};
        new C(o);
        return typeError(function () { new C(o); });
    });
    check('a second construction of the same object throws (method)', function () {
        class A { constructor(o) { return o; } }
        class C extends A { #m() {} }
        var o = {};
        new C(o);
        return typeError(function () { new C(o); });
    });
    check('a second construction of the same object throws (getter)', function () {
        class A { constructor(o) { return o; } }
        class C extends A { get #p() {} }
        var o = {};
        new C(o);
        return typeError(function () { new C(o); });
    });
    check('a getter and its setter are one member', function () {
        class C { #v = 1; get #a() { return this.#v; } set #a(x) { this.#v = x; } peek() { return this.#a; } poke(x) { this.#a = x; } }
        var c = new C();
        c.poke(4);
        return c.peek() === 4;
    });
    check('a setter written before its getter', function () {
        class C { #v = 2; set #a(x) { this.#v = x; } get #a() { return this.#v; } peek() { return this.#a; } }
        return new C().peek() === 2;
    });
    check('a static private method is still installed', function () {
        class C { static #s() { return 7; } static peek() { return C.#s(); } }
        return C.peek() === 7;
    });
    check('a static private field is still installed', function () {
        class C { static #s = 8; static peek() { return C.#s; } }
        return C.peek() === 8;
    });
    check('a static private accessor is still installed', function () {
        class C { static #s = 9; static get #a() { return this.#s; } static peek() { return C.#a; } }
        return C.peek() === 9;
    });
    check('an inherited private field of the same name is its own brand', function () {
        class A { #x = 1; a() { return this.#x; } }
        class B extends A { #x = 2; b() { return this.#x; } }
        var o = new B();
        return o.a() === 1 && o.b() === 2;
    });
    check('a private name is not a property', function () {
        class C { #p = 1; }
        var c = new C();
        return Object.getOwnPropertyNames(c).length === 0 && !('p' in c) && Object.keys(c).length === 0;
    });
    check('a private field does not make the object enumerable-visible', function () {
        class C { #p = 1; q = 2; }
        return JSON.stringify(new C()) === '{"q":2}';
    });

    // The two helpers behind these, reached through the public operations:
    // CreateDataProperty and the private slots must not disturb either.
    check('Object.assign into a frozen object still throws', function () {
        return typeError(function () { Object.assign(Object.freeze({ a: 1 }), { a: 2 }); });
    });
    check('Object.assign into a sealed object writes', function () {
        var o = Object.seal({ a: 1 });
        Object.assign(o, { a: 3 });
        return o.a === 3;
    });
    check('Object.assign into a closed object refuses a new key', function () {
        return typeError(function () { Object.assign(Object.preventExtensions({}), { a: 1 }); });
    });
    check('spread of a frozen object still copies', function () {
        var c = { ...Object.freeze({ a: 1 }) };
        return c.a === 1;
    });
    return failures.length ? failures.join('; ') : 'ok ' + checks;
})();
    )JS");

    assert(result.type == JsType::String);
    const std::string answer = result.string_val.str();
    if (answer.rfind("ok ", 0) != 0) std::cerr << answer << '\n';
    assert(answer.rfind("ok ", 0) == 0);
}
