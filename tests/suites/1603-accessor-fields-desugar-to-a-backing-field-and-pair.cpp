// Phase 1603, finding 1603: auto-accessor fields. `accessor` before a class
// element name (with no line terminator in between, as with `async`) makes
// the element a field whose value lives in a private backing slot behind a
// generated get/set pair on the prototype (or the class, when static) —
// ECMA-262's FieldDefinition production for the accessor-fields proposal.
// test262's two `grammar-field-accessor` syntax files failed with
// "Unexpected identifier" because the parser took `accessor` for the field
// name and then choked on the name after it.
//
// The desugar happens here, in the parser, so both evaluators see ordinary
// members: the accessor element becomes a private field (minted name, the
// initializer rides on it, so initialization order is the element's own
// position among the fields) plus synthesized get/set members over it.
// `accessor` stays an ordinary name wherever a name is owed and nothing
// follows it that could start the element (`accessor;`, `accessor = 5;`,
// `accessor() {}`), and a line terminator after it ends the field the way
// ASI dictates. A private name, a constructor, a static `prototype`, and a
// method shape after the modifier are all SyntaxErrors, as the grammar
// asks.
TEST(accessor_fields_desugar_to_a_backing_field_and_pair) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><html><head></head><body></body></html>");
    js.notify_document_loaded();

    auto run = [&](const char* code) {
        return js.eval(code).is_truthy();
    };

    // The pair: get/set over one private backing slot, seen on the
    // prototype as an accessor descriptor, never as an own data property.
    assert(run(R"JS(
        (function () {
            try {
                var C = eval('(class { accessor x = 41; })');
                var inst = new C();
                var desc = Object.getOwnPropertyDescriptor(C.prototype, 'x');
                inst.x = 7;
                return inst.x === 7 && desc.get.length === 0 &&
                       desc.set.length === 1 && desc.enumerable === false &&
                       desc.configurable === true && !('value' in desc) &&
                       !inst.hasOwnProperty('x') &&
                       Object.keys(inst).length === 0;
            } catch (e) { return false; }
        })()
    )JS"));

    // Two accessors never alias (each mints its own backing slot), and
    // instances never share one.
    assert(run(R"JS(
        (function () {
            try {
                var C = eval('(class { accessor x = 1; accessor y = 2; })');
                var a = new C(), b = new C();
                a.x = 10; a.y = 20;
                return a.x === 10 && a.y === 20 && b.x === 1 && b.y === 2;
            } catch (e) { return false; }
        })()
    )JS"));

    // Static accessors live on the class; the initializer runs in element
    // order, reading earlier fields through `this`.
    assert(run(R"JS(
        (function () {
            try {
                var C = eval('(class {' +
                    'a = 5;' +
                    'accessor x = this.a + 1;' +
                    'static accessor s = 9;' +
                    '})');
                var inst = new C();
                C.s = 12;
                return inst.x === 6 && C.s === 12 &&
                       !C.prototype.hasOwnProperty('s') && !('s' in inst);
            } catch (e) { return false; }
        })()
    )JS"));

    // A computed name pairs both halves under the one key.
    assert(run(R"JS(
        (function () {
            try {
                var k = 'dyn';
                var C = eval('(class { accessor [k] = 3; })');
                var inst = new C();
                inst.dyn = 4;
                return inst.dyn === 4 &&
                       typeof Object.getOwnPropertyDescriptor(C.prototype, 'dyn').get === 'function';
            } catch (e) { return false; }
        })()
    )JS"));

    // Inherited and escaped names: a subclass instance uses the pair, and
    // the test262 shape (`accessor \u{6F};`) names the property `o`.
    assert(run(R"JS(
        (function () {
            try {
                var C = eval('(class { accessor \\u{6F} = 1; })');
                var Sub = eval('(class extends C {})');
                var inst = new Sub();
                inst.o = 2;
                return inst.o === 2;
            } catch (e) { return false; }
        })()
    )JS"));

    // `accessor` as an ordinary field and method name, untouched.
    assert(run(R"JS(
        (function () {
            try {
                var C = eval('(class {' +
                    'accessor;' +
                    'accessor2 = 5;' +
                    'm() { return 1; }' +
                    '})');
                var D = eval('(class { accessor = 6; accessor() { return 2; } })');
                var E = eval('(class { static accessor() { return 3; } })');
                return new C().hasOwnProperty('accessor') &&
                       new D().accessor === 6 &&
                       Object.getOwnPropertyDescriptor(D.prototype, 'accessor').value.length === 0 &&
                       E.accessor() === 3;
            } catch (e) { return false; }
        })()
    )JS"));

    // The line-terminator rule: `accessor` at end of line is the field
    // name (ASI), and the next line's name is another field.
    assert(run(R"JS(
        (function () {
            try {
                var C = eval('(class {\naccessor\nx = 3;\n})');
                var inst = new C();
                return inst.hasOwnProperty('accessor') && inst.x === 3 &&
                       !Object.getOwnPropertyDescriptor(C.prototype, 'x');
            } catch (e) { return false; }
        })()
    )JS"));

    // A decorator list may precede an accessor field (retained on the
    // backing member; decorators are not evaluated yet, Phase 1571).
    assert(run(R"JS(
        (function () {
            try {
                var dec = function () {};
                var C = eval('(class { @dec accessor x = 8; })');
                return new C().x === 8;
            } catch (e) { return false; }
        })()
    )JS"));

    // The shapes the grammar refuses.
    assert(run(R"JS(
        (function () {
            function syntaxError(code) {
                try { eval(code); return false; }
                catch (e) { return e instanceof SyntaxError; }
            }
            return syntaxError('(class { accessor #x; })') &&
                   syntaxError('(class { accessor foo() {} })') &&
                   syntaxError('(class { accessor constructor; })') &&
                   syntaxError('(class { static accessor prototype; })') &&
                   syntaxError('(class { accessor async x; })') &&
                   syntaxError('(class { accessor get x() { return 1; } })');
        })()
    )JS"));
}
