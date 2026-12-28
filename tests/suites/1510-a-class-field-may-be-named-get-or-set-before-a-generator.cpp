// Phase 1510, finding 1510: `get` and `set` at the start of a class element are
// accessor modifiers only when a ClassElementName can follow them. `*`
// cannot start one, so
//
//   class A { get
//             *a() {} }
//
// is a field named `get` (the line break ends it, by ASI) and a generator
// method `a` — in both the instance and `static` spellings. The parser used
// to take every `get`/`set` whose next token was not `(`, `=`, `;` or `}`
// as a modifier and then choke on the `*`: two test262 grammar tests
// (`grammar-field-named-{get,set}-followed-by-generator-asi`) failed with
// "Unexpected token '*'". On one line the same text is still a SyntaxError,
// matching Node, because no line terminator ends the field.
TEST(a_class_field_may_be_named_get_or_set_before_a_generator) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><html><head></head><body></body></html>");
    js.notify_document_loaded();

    // The two test262 shapes, instance and static, with their assertions.
    assert(js.eval(R"JS(
        (function () {
            var A = eval('(class A { get\n*a() {} })');
            var B = eval('(class B { static get\n*a() {} })');
            return A.prototype.hasOwnProperty('a') &&
                   new A().hasOwnProperty('get') &&
                   B.prototype.hasOwnProperty('a') &&
                   B.hasOwnProperty('get');
        })()
    )JS").is_truthy());
    assert(js.eval(R"JS(
        (function () {
            var A = eval('(class A { set\n*a(x) {} })');
            var B = eval('(class B { static set\n*a(x) {} })');
            return A.prototype.hasOwnProperty('a') &&
                   new A().hasOwnProperty('set') &&
                   B.prototype.hasOwnProperty('a') &&
                   B.hasOwnProperty('set');
        })()
    )JS").is_truthy());

    // The field really is installed, with its initialiser's absence reading
    // as undefined, and the generator is the next element, not a getter.
    assert(js.eval(R"JS(
        (function () {
            var A = eval('(class A { get\n*a() { yield 1; } })');
            var a = new A();
            return a.hasOwnProperty('get') && a.get === undefined &&
                   a.a.constructor.name === 'GeneratorFunction';
        })()
    )JS").is_truthy());

    // On one line there is no ASI to end the field, so it stays an error.
    assert(js.eval(R"JS(
        (function () {
            try { eval('(class A { get *a() {} })'); } catch (e) {
                return e.constructor.name === 'SyntaxError';
            }
            return false;
        })()
    )JS").is_truthy());

    // The neighbouring shapes the modifier rule already served still work:
    // a getter, a method named `get`, a field named `get` with an
    // initialiser, and a generator method named `get`.
    assert(js.eval(R"JS(
        (function () {
            var G = eval('(class G { get x() { return 5; } })');
            var M = eval('(class M { get() { return 6; } })');
            var F = eval('(class F { get = 7; })');
            var H = eval('(class H { *get() { yield 8; } })');
            return new G().x === 5 && new M().get() === 6 &&
                   new F().get === 7 &&
                   new H().get.constructor.name === 'GeneratorFunction';
        })()
    )JS").is_truthy());
}
