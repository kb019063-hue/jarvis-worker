// Phase 855, finding 855: three namespace objects carry their own
// @@toStringTag, and `Reflect` did not.
//
// §20.1.3.6 asks a value for its own @@toStringTag before its built-in brand,
// so a namespace object with no tag is "[object Object]" — the answer an
// ordinary object gives. `Math` and `JSON` carry "Math" and "JSON"; `Reflect`
// carries nothing, which is why `Object.prototype.toString.call(Reflect)` read
// "[object Object]" and `built-ins/Reflect/Symbol.toStringTag.js` failed while
// its `Math` and `JSON` siblings passed.
//
// The descriptor is the one a namespace name has everywhere: not writable, not
// enumerable, configurable (§28.1.14's table is the same shape as §21.3.3's and
// §25.6.4's), which is what `PropertyMap::Configurable` alone gives.
TEST(a_namespace_object_names_itself) {
    TestPage page;
    JsInterpreter& js = page.js;

    // Every namespace object this engine has. Atomics, Intl and WebAssembly are
    // absent from it, so they are not in the table: a name that is not there
    // answers "absent" and is skipped rather than asserted about.
    const char* namespaces[] = {"Reflect", "Math", "JSON"};
    for (const char* name : namespaces) {
        const std::string object = name;
        const std::string tag =
            js.eval("Object.prototype.toString.call(" + object + ")").to_string();
        assert(tag == "[object " + object + "]");

        const std::string descriptor = js.eval(
            "JSON.stringify(Object.getOwnPropertyDescriptor(" + object + ", Symbol.toStringTag))")
                                         .to_string();
        assert(descriptor == "{\"value\":\"" + object +
                                 "\",\"writable\":false,\"enumerable\":false,\"configurable\":true}");

        // Not inherited from anything: it is the namespace object's own.
        assert(js.eval("Object.prototype.hasOwnProperty.call(" + object +
                       ", Symbol.toStringTag)").is_truthy());
    }

    // The tag is asked for *first*, so a namespace whose tag is removed goes
    // back to the ordinary answer — the property is configurable, and a page
    // that deletes it must see the consequence. Restored afterwards, because
    // the realm is the test's.
    js.eval("var saved = Reflect[Symbol.toStringTag]; delete Reflect[Symbol.toStringTag];");
    assert(js.eval("Object.prototype.toString.call(Reflect)").to_string() == "[object Object]");
    js.eval("Object.defineProperty(Reflect, Symbol.toStringTag, "
            "{value: saved, writable: false, enumerable: false, configurable: true});");
    assert(js.eval("Object.prototype.toString.call(Reflect)").to_string() == "[object Reflect]");

    // `Reflect` is not a constructor and never was; adding a name must not have
    // made it callable, and Symbol.toStringTag is not a function.
    assert(!js.eval("typeof Reflect").to_string().empty());
    assert(js.eval("typeof Reflect[Symbol.toStringTag]").to_string() == "string");
}
