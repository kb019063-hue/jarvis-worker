// A bound function is a constructor exactly when its target is one.
//
// Phase 1046: `js_is_constructor` asked the *function's own* payload whether
// it could be constructed. A bound function is a native function with
// `forwards_construct` set, so it answered yes whatever it was bound from.
// §10.2.3 says otherwise: BoundFunctionCreate gives the bound function
// [[Construct]] only when the target has one, so a bound arrow, a bound
// method, and a bound async or generator function are not constructors.
//
// The defect was visible before `new` reached anything, because
// ClassDefinitionEvaluation asks IsConstructor (§15.7.14 step 5.f) *before*
// it reads `superclass.prototype` (step 5.g). With the bound function taken
// for a constructor, this engine went on to read `prototype` — so a getter
// there ran, where Node v22.22.3 throws the TypeError and never looks:
//
//     var b = (() => {}).bind();
//     Object.defineProperty(b, 'prototype', { get: function () {
//         throw new Error('PROTOTYPE REACHED'); } });
//     class C extends b {}
//         Node v22.22.3: TypeError · here, before: Error: PROTOTYPE REACHED
//
// `bind` already kept the target for `instanceof` (Extra::bound_target, the
// same shared reference), so the answer was one function call away: ask the
// target. Every expected value below is Node v22.22.3's, run on the same
// source; the messages are not asserted, only the error's name.
TEST(a_bound_function_is_not_a_constructor) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto value = [&](const char* source) { return js.eval(source).to_string(); };

    // ---- the finding: IsConstructor comes before the prototype read ------
    // The getter throws if it is reached at all, so a TypeError here says the
    // engine asked whether it could construct and stopped, as the language
    // says; any other error says the read happened.
    assert(value("var f = () => {}; var b = f.bind(); "
                 "Object.defineProperty(b, 'prototype', { get: function () { "
                 "throw new Error('PROTOTYPE REACHED'); } }); "
                 "(function () { try { class C extends b {} } "
                 "catch (e) { return e.constructor.name; } return 'no throw'; })()") == "TypeError");
    // The same for a bound method and a bound generator function.
    assert(value("var o = { m() {} }; var bm = o.m.bind(); "
                 "Object.defineProperty(bm, 'prototype', { get: function () { "
                 "throw new Error('PROTOTYPE REACHED'); } }); "
                 "(function () { try { class C extends bm {} } "
                 "catch (e) { return e.constructor.name; } return 'no throw'; })()") == "TypeError");
    assert(value("var bg = (function* () {}).bind(); "
                 "Object.defineProperty(bg, 'prototype', { get: function () { "
                 "throw new Error('PROTOTYPE REACHED'); } }); "
                 "(function () { try { class C extends bg {} } "
                 "catch (e) { return e.constructor.name; } return 'no throw'; })()") == "TypeError");

    // ---- the other two doors into [[Construct]] --------------------------
    assert(value("(function () { try { new ((() => {}).bind())(); } "
                 "catch (e) { return e.constructor.name; } return 'no throw'; })()") == "TypeError");
    assert(value("(function () { try { Reflect.construct((() => {}).bind(), []); } "
                 "catch (e) { return e.constructor.name; } return 'no throw'; })()") == "TypeError");
    // A bound arrow is still a function, and still passes `instanceof Function`.
    assert(value("typeof (() => {}).bind()") == "function");
    assert(value("((() => {}).bind()) instanceof Function") == "true");

    // ---- what does not move: a bound constructor -------------------------
    // §10.2.3 step 4 gives a bound function of a constructor [[Construct]],
    // which forwards to the target with the bound `this` replaced.
    assert(value("function F(a, b) { this.a = a; this.b = b; } "
                 "var B = F.bind(null, 1); var o = new B(2); "
                 "[o.a, o.b, o instanceof F, o instanceof B].join()") == "1,2,true,true");
    // A bound function has no `prototype` of its own, and `new` on it never
    // asked: it constructs the target on a fresh object.
    assert(value("function F() {} F.bind().hasOwnProperty('prototype')") == "false");
    // Bound again, it is still a constructor because its target is one.
    assert(value("function F() {} var B2 = F.bind().bind(); "
                 "(new B2()) instanceof F") == "true");
    // `instanceof` a bound function walks the target's `prototype`, which is
    // the same kept reference this fix reads for IsConstructor.
    assert(value("function F() {} class K extends F {} "
                 "var kb = K.bind(); (new kb()) instanceof K") == "true");
}
