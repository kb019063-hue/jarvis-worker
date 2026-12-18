// Phase 1131: the own-key lists that `assign_keys` builds (Reflect.ownKeys,
// Object.getOwnPropertyDescriptors, Object.assign) see the symbol keys of a
// native function, which live in its loose property table until a cell is
// made for it. Node v22.22.3 is the reference for every answer below; the
// questions and the table they walk are the row's (task 1101's file).
TEST(reflect_ownkeys_lists_the_symbol_keys_of_a_native_function) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><div id='e'></div>");
    {
        // The five constructors whose species used to be invisible to the
        // list, and ArrayBuffer, the one whose cell is already made (its
        // answers must not move).
        const char* ctors[] = {"Promise", "Array", "RegExp", "Map", "Set", "ArrayBuffer"};
        for (const char* ctor : ctors) {
            page.js.eval(std::string("var C = ") + ctor);
            // Species is an own symbol key, listed exactly once, after every
            // string key (ECMA-262 [[OwnPropertyKeys]]: indices, strings,
            // symbols in creation order — the species is installed last).
            assert(page.js.eval("Reflect.ownKeys(C).at(-1) === Symbol.species").to_string() == "true");
            assert(page.js.eval("Reflect.ownKeys(C).filter(function (k) { return typeof k === 'symbol'; }).length")
                       .to_string() == "1");
            // The string side is what it was: `length` still heads the list.
            assert(page.js.eval("Reflect.ownKeys(C)[0]").to_string() == "length");
            // The list agrees with the one `Object.getOwnPropertySymbols` and
            // `js_own_property_keys` were already taking from the same table.
            assert(page.js.eval("String(Reflect.ownKeys(C).at(-1)) === String(Object.getOwnPropertySymbols(C).at(-1))")
                       .to_string() == "true");
        }
        // An own symbol key is described as it was read: the species accessor
        // of a native constructor is non-enumerable and configurable
        // (Node v22.22.3).
        assert(page.js.eval("var d = Object.getOwnPropertyDescriptor(Promise, Symbol.species); d.enumerable === false && d.configurable === true && typeof d.get === 'function'")
                   .to_string() == "true");
    }
    {
        // The second half of the defect: every own symbol key of a native
        // function was missing from the list, not only the species.
        page.js.eval("var x = Symbol('x'); Promise[x] = 1");
        assert(page.js.eval("String(Reflect.ownKeys(Promise).at(-1)) === 'Symbol(x)'").to_string() == "true");
        assert(page.js.eval("Object.getOwnPropertySymbols(Promise).length").to_string() == "2");
        assert(page.js.eval("var ds = Object.getOwnPropertyDescriptors(Promise); ds[x] && ds[x].value === 1 && ds[x].writable === true && ds[x].enumerable === true && ds[x].configurable === true")
                   .to_string() == "true");
        // `Object.assign` copies the enumerable symbols of a native function.
        assert(page.js.eval("var t = {}; Object.assign(t, Promise); t[x] === 1 && Object.getOwnPropertySymbols(t).length === 1")
                   .to_string() == "true");
        // `hasOwnProperty` and `in` saw the key all along; the description and
        // the copy agree with them now.
        assert(page.js.eval("Promise.hasOwnProperty(x)").to_string() == "true");
    }
    {
        // The species accessors are non-enumerable, so `Object.assign` copies
        // none of them, from a constructor or from anything else (Node
        // v22.22.3 copies none from Array either). Array is used here — the
        // sections share the page, and Promise above has taken an enumerable
        // symbol of its own.
        assert(page.js.eval("Object.getOwnPropertySymbols(Object.assign({}, Array)).length").to_string() == "0");
        assert(page.js.eval("Object.getOwnPropertySymbols(Object.assign({}, Map)).length").to_string() == "0");
        // A symbol made non-enumerable by hand is listed by
        // [[OwnPropertyKeys]] and described, but not copied.
        page.js.eval("var y = Symbol('y'); Object.defineProperty(Array, y, {value: 2, enumerable: false, configurable: true, writable: true})");
        assert(page.js.eval("Array[y] === 2").to_string() == "true");
        assert(page.js.eval("Reflect.ownKeys(Array).includes(y)").to_string() == "true");
        assert(page.js.eval("Object.getOwnPropertySymbols(Object.assign({}, Array)).length").to_string() == "0");
    }
    {
        // The table an ordinary object keeps in its cell is read through the
        // same `own_table`; every answer it gives must be the one it gave.
        page.js.eval("var o = {a: 1, b: 2}; var s1 = Symbol('s1'); o[s1] = 3; o.c = 4");
        assert(page.js.eval("JSON.stringify(Reflect.ownKeys(o).map(function (k) { return typeof k === 'string' ? k : 'sym'; }))")
                   .to_string() == "[\"a\",\"b\",\"c\",\"sym\"]");
        assert(page.js.eval("var t = {}; Object.assign(t, o); t.a === 1 && t.b === 2 && t.c === 4 && t[s1] === 3 && Object.keys(t).length === 3")
                   .to_string() == "true");
        assert(page.js.eval("Object.getOwnPropertyDescriptors(o)[s1].value === 3").to_string() == "true");
        // An array: indices are elements, not table entries, and they still
        // come first; a symbol key follows the strings.
        page.js.eval("var a = [7, 8]; var s2 = Symbol('s2'); a[s2] = 9; a.extra = 10");
        assert(page.js.eval("JSON.stringify(Reflect.ownKeys(a).map(function (k) { return typeof k === 'string' ? k : 'sym'; }))")
                   .to_string() == "[\"0\",\"1\",\"length\",\"extra\",\"sym\"]");
        // A script function: its cell is the one table, unchanged.
        page.js.eval("function f() {} f.z = 1; var s3 = Symbol('s3'); f[s3] = 2");
        assert(page.js.eval("JSON.stringify(Reflect.ownKeys(f).map(function (k) { return typeof k === 'string' ? k : 'sym'; }))")
                   .to_string() == "[\"length\",\"name\",\"arguments\",\"caller\",\"prototype\",\"z\",\"sym\"]");
        assert(page.js.eval("Object.getOwnPropertySymbols(Object.assign({}, f)).length === 1").to_string() == "true");
    }
    {
        // The species is installed when the constructor is built; a symbol
        // added later follows it, and a second one follows the first — the
        // order the table keeps, which `Object.getOwnPropertySymbols` was
        // already reading. (`String` of an array of symbols would throw —
        // `join` calls ToString on each element — so the comparison spells
        // each element with `String` before joining. Set is used here — the
        // sections share the page, and Promise above has taken a symbol of
        // its own.)
        page.js.eval("var p1 = Symbol('p1'), p2 = Symbol('p2'); Set[p1] = 1; Set[p2] = 2");
        assert(page.js.eval("Reflect.ownKeys(Set).slice(-3).map(String).join(',') === [Symbol.species, p1, p2].map(String).join(',')")
                   .to_string() == "true");
        assert(page.js.eval("Object.getOwnPropertySymbols(Set).map(String).join(',') === Reflect.ownKeys(Set).filter(function (k) { return typeof k === 'symbol'; }).map(String).join(',')")
                   .to_string() == "true");
    }
}
