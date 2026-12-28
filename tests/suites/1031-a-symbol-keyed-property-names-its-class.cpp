// Phase 1031, finding 1031: SetFunctionName (§10.2.9, §12.2.6.8) applies to a
// class as it does to a function, the key a definition is named after is the
// symbol's description, and the *order* the language fixes is the part that
// bites: a class's own name is set after its methods and before its static
// fields, so a static field or block called `name` is the last word on it, and a
// class that wrote its own name keeps a static method `name` where the class was
// declared but not where it was written as a value.
//
// Every expected segment was recorded from Node v22.22.3. Node, not Chromium,
// for segments 3 and 4: `class C { static name() {} }` keeps the method in both,
// and the browser page's own answers for the else branch are the same.
TEST(a_symbol_keyed_property_names_its_class) {
    using namespace litebird;

    TestPage page;
    page.load("<!DOCTYPE html><body><div id=\"t\"></div></body>");
    const std::string result = page.js.eval(R"JS(
        (function () {
            var out = [];
            var s = Symbol('a');
            var empty = Symbol('');
            var bare = Symbol();
            function desc(f) {
                var d = Object.getOwnPropertyDescriptor(f, 'name');
                return d ? [typeof d.value, d.writable, d.enumerable, d.configurable].join('/') : 'none';
            }
            // 1. An object literal, and the two symbols that print alike.
            out.push(({ [s]: function () {} })[s].name);
            out.push(({ [s]: class {} })[s].name);
            out.push(({ [empty]: class {} })[empty].name);
            out.push(({ [bare]: class {} })[bare].name);
            out.push(Object.getOwnPropertyDescriptor({ get [empty]() {} }, empty).get.name);
            out.push(desc(({ [s]: class {} })[s]));
            // 2. A static field, computed field or block called `name` runs after
            //    the class's name and is the last word on it -- the regression a
            //    watch found in the first attempt at this phase.
            out.push(({ [s]: class { static name = 'f' } })[s].name);
            out.push(({ [bare]: class { static name = 'f' } })[bare].name);
            out.push(({ [empty]: class { static name = 'f' } })[empty].name);
            out.push(({ [Symbol.iterator]: class { static name = 'f' } })[Symbol.iterator].name);
            out.push(({ ...{ [s]: class { static name = 'f' } } })[s].name);
            out.push(({ [s]: class { static ['name'] = 'c' } })[s].name);
            out.push(({ [s]: class { static { Object.defineProperty(this, 'name', { value: 'b' }) } } })[s].name);
            // 3. An own `name` before the class's name is set: a class that wrote
            //    a name keeps a static method `name`; one written as a value of
            //    a symbol-keyed property takes the key's name over it.
            var Named = ({ [s]: class Named { static name() { return 'm' } } })[s];
            out.push(typeof Named.name);
            class Declared { static name() { return 'm' } }
            out.push(typeof Declared.name);
            class Getter { static get name() { return 'g' } }
            out.push(Getter.name);
            out.push(typeof ({ [s]: class { static name() {} } })[s].name);
            // 4. A name inferred from a binding or a default is not the value of
            //    a property: the own `name` is left alone there.
            var inferred = class { static name() { return 'm' } };
            out.push(typeof inferred.name);
            var [d1 = class { static name() { return 'm' } }] = [];
            out.push(typeof d1.name);
            // 5. A static field's initialiser is named after its key, an
            //    instance field's travels to the instance, and a private field
            //    keeps the spelling it was written with.
            class Fields {
                static [s] = class {};
                static ['k'] = class {};
                static #p = class {};
                #i = class {};
                static get private_name() { return this.#p.name; }
                get instance_name() { return this.#i.name; }
            }
            out.push(Fields[s].name);
            out.push(Fields.k.name);
            out.push(Fields.private_name);
            out.push(new Fields().instance_name);
            class Instance { [s] = class {}; ['k'] = class {}; }
            var one = new Instance();
            out.push(one[s].name);
            out.push(one.k.name);
            // 6. What was already right.
            class Method { [s]() {} }
            out.push(Method.prototype[s].name);
            out.push(({ x: class {} }).x.name);
            out.push(({ ['k']: class {} }).k.name);
            return out.join('|');
        })()
    )JS").to_string();
    assert(result ==
           "[a]|[a]|[]||get []|string/false/false/true|"   // 1. the object literal
           "f|f|f|f|f|c|b|"                                 // 2. a static `name` wins
           "function|function|g|string|"                    // 3. an own `name`
           "function|function|"                             // 4. an inferred name
           "[a]|k|#p|#i|[a]|k|"                             // 5. fields
           "[a]|x|k");                                      // 6. already right
}
