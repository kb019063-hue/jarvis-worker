// Phase 1010, finding 1010: `var()` is replaced during value computation, so
// `getComputedStyle` answers the value the custom property names, never the text
// that was written (CSS Variables 1 §3). Measured on Chromium 158 and jsdom 31,
// which agree on every answer here: a nested reference, a fallback that is
// itself a `var()`, an inherited custom property, a reference that is not set
// with no fallback (the property takes its initial value, or the parent's for
// an inherited one), and an empty custom property, which is set and so does
// not use its fallback. A substituted value is checked by the grammar a write is
// checked by: a fallback of two lengths is not a margin, and it is the initial
// value.
TEST(var_is_answered_as_substituted) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><body>"
                 "<div id=nested style='--a: 7px; --b: var(--a); margin-top: var(--b)'></div>"
                 "<div id=fallback style='--x: 7px; margin-top: var(--nope, var(--x))'></div>"
                 "<div id=comma style='margin-top: var(--nope, 4px)'></div>"
                 "<div id=parent style='--x: 5px'><div id=inherited style='margin-top: var(--x)'></div></div>"
                 "<div id=unset style='margin-top: var(--nope)'></div>"
                 "<div id=colour style='--c: red; color: var(--c)'></div>"
                 "<div id=parentcolour style='--c: red; color: var(--c)'><span id=coloured>x</span></div>"
                 "<div id=green style='color: green'><span id=uncoloured style='color: var(--nope)'>x</span></div>"
                 "<div id=empty style='--e: ; margin-top: var(--e, 6px)'></div>"
                 "<div id=shorthand style='--m: 2px; margin: var(--m)'></div>"
                 "<div id=width style='--w: 50px; width: var(--w)'></div>"
                 "<div id=calc style='--w: calc(2px + 3px); margin-top: var(--w)'></div>"
                 "<div id=list style='margin-top: var(--nope, 1px 2px)'></div>"
                 "<div id=family style='font-family: var(--nope, Arial, serif)'></div>"
                 "<div id=size style='--s: 12px; font-size: var(--s)'></div>"
                 "<div id=weight style='--w: 700; font-weight: var(--w)'></div>"
                 "<div id=ownparent style='--a: 99px; font-size: 16px'>"
                 "<div id=ownempty style='--a: ; font-size: var(--a)'></div>"
                 "<div id=ownfallback style='--a: ; font-size: var(--a, 5px)'></div>"
                 "<div id=ownread style='--a: ;'></div>"
                 "<div id=inheritsize style='font-size: var(--a)'></div></div>"
                 "<div id=calcsign style='margin-top: calc( + 1px)'></div>"
                 "<div id=calcmul style='margin-top: calc(1px * - 2)'></div>"
                 "<div id=calcunary style='margin-top: calc(+1px)'></div>"
                 "<div id=calcdouble style='margin-top: calc(1px + + 1px)'></div>"
                 "<div id=calcminus style='margin-top: calc(1px + -1px)'></div>"
                 "<div id=calcmax style='margin-top: max(1px, - 2px)'></div>"
                 "<div id=sizesign style='font-size: calc( + 1px)'></div>"
                 "<div id=ownsum style='--a: 99px'><div id=ownsumempty style='--a: ; font-size: calc(var(--a, 1px) + 1px)'></div></div>"
                 "<div id=hashvar style='--a: 10px; --x: #var(--a)'></div>"
                 "<div id=calcvar style='--a: 2px; margin-top: calc(var(--a) * 2)'></div>"
                 "<div id=joinsize style='--a: 1; font-size: calc(1px + var(--a)px)'></div>"
                 "<div id=joinfallback style='--a: 1; font-size: var(--a)var(--b, 2px)'></div>"
                 "</body>");
    js.notify_document_loaded();
    js.eval(R"JS(
        var failures = [];
        function ok(label, got, want) {
            if (String(got) !== String(want)) failures.push(label + ': ' + got + ' != ' + want);
        }
        function at(id, prop) {
            return getComputedStyle(document.getElementById(id)).getPropertyValue(prop);
        }

        ok('nested reference', at('nested', 'margin-top'), '7px');
        ok('fallback that is a var()', at('fallback', 'margin-top'), '7px');
        ok('fallback with a value', at('comma', 'margin-top'), '4px');
        ok('inherited custom property', at('inherited', 'margin-top'), '5px');
        ok('unset, no fallback: initial', at('unset', 'margin-top'), '0px');
        ok('colour from a custom property', at('colour', 'color'), 'rgb(255, 0, 0)');
        ok('colour inherited from a var()', at('coloured', 'color'), 'rgb(255, 0, 0)');
        ok('unset colour inherits the parent', at('uncoloured', 'color'), 'rgb(0, 128, 0)');
        ok('empty custom property is set', at('empty', 'margin-top'), '0px');
        ok('a var() in a shorthand', at('shorthand', 'margin-top'), '2px');
        ok('a var() in width', at('width', 'width'), '50px');
        ok('calc in a custom property', at('calc', 'margin-top'), '5px');
        ok('a fallback that is two values is not a margin', at('list', 'margin-top'), '0px');
        ok('a fallback with a comma', at('family', 'font-family'), 'Arial, serif');
        ok('font-size from a var()', at('size', 'font-size'), '12px');
        ok('font-weight from a var()', at('weight', 'font-weight'), '700');
        // An element's own empty custom property is a value: it is what
        // var() finds, and an invalid font-size inherits the parent's 16px.
        ok('own empty custom property is not passed over', at('ownempty', 'font-size'), '16px');
        ok('own empty custom property with a fallback', at('ownfallback', 'font-size'), '16px');
        ok('own empty custom property reads empty', at('ownread', '--a'), '');
        ok('no own custom property: the parent\'s is used', at('inheritsize', 'font-size'), '99px');
        // A sign is part of its number: `+ 1px` and `- 2` are no term, so the
        // declaration is invalid (Chromium 158). `calc(+1px)` is a number.
        ok('a sign with a space after it is no term', at('calcsign', 'margin-top'), '0px');
        ok('a sign after * with a space is no term', at('calcmul', 'margin-top'), '0px');
        ok('a sign attached to its number is a number', at('calcunary', 'margin-top'), '1px');
        ok('a second sign with a space is no term', at('calcdouble', 'margin-top'), '0px');
        ok('a binary minus on a negative term', at('calcminus', 'margin-top'), '0px');
        ok('a sign with a space in max()', at('calcmax', 'margin-top'), '0px');
        ok('font-size: calc( + 1px) is invalid', at('sizesign', 'font-size'), '16px');
        ok('own empty custom property in calc()', at('ownsumempty', 'font-size'), '16px');
        // A `#` before var( makes a hash token, so the var is not replaced.
        ok('a var() after # is no function', at('hashvar', '--x'), '#var(--a)');
        // A calc() that names a custom property is a calc(), whatever the `-` of its name.
        ok('calc with a var() in margin', at('calcvar', 'margin-top'), '4px');
        // Substituted tokens do not join the tokens after the `)`: `1` and `px`
        // are two tokens, so the declaration is invalid (Chromium 158).
        ok('a var() joined to px is invalid', at('joinsize', 'font-size'), '16px');
        ok('a var() joined to a second var() is invalid', at('joinfallback', 'font-size'), '16px');
    )JS");
    assert(js.eval("failures.join('; ')").to_string().empty());
}
