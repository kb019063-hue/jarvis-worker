// Phase 608, finding 608: engine slots are not string properties.
TEST(engine_slots_are_not_properties) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        // 1. DOM slots are not forgeable via "%" properties
        var el = document.createElement("div");
        el.classList.add("x");
        var beforeClassList = el.classList.value;
        el["%classList"] = 5;
        var afterClassList = el.classList.value;
        var domPropValue = el["%classList"];
        var domHasOwn = Object.prototype.hasOwnProperty.call(el, "%classList");
        var domIn = "%classList" in el;
        var domDesc = Object.getOwnPropertyDescriptor(el, "%classList");
        var domKeysHas = Object.keys(el).indexOf("%classList") !== -1;
        var domOwnNamesHas = Object.getOwnPropertyNames(el).indexOf("%classList") !== -1;
        var domJson = JSON.stringify({a:1, b: Object.create(null)});
        // Also test dataset and other slots via generic element
        var el2 = document.createElement("div");
        el2.dataset.foo = "bar";
        var beforeDataset = el2.dataset.foo;
        el2["%dataset"] = "evil";
        var afterDataset = el2.dataset.foo;

        // 2. Script properties named "%..." are ordinary and enumerate
        var m = {};
        m["%x"] = 1;
        m["%classList"] = 2;
        m["#/route"] = 3; // "#" was never hidden, but ensure it still enumerates
        var mJson = JSON.stringify(m);
        var mKeys = Object.keys(m);
        var mOwnNames = Object.getOwnPropertyNames(m);
        var mHasOwnPercX = Object.prototype.hasOwnProperty.call(m, "%x");
        var mDescEnum = Object.getOwnPropertyDescriptor(m, "%x").enumerable;
        var mDescConfig = Object.getOwnPropertyDescriptor(m, "%x").configurable;
        var mDescWrite = Object.getOwnPropertyDescriptor(m, "%x").writable;
        var mIn = "%x" in m;
        // for...in
        var forInKeys = [];
        for (var k in m) forInKeys.push(k);
        // Object.assign / spread
        var assigned = Object.assign({}, m);
        var spreadKeys = Object.keys({...m});
        // Delete
        var canDelete = delete m["%x"];
        var afterDeleteHas = "%x" in m;

        // 3. %home (super) is not forgeable
        class B { foo(){ return 1; } bar(){ return 10; } }
        class D extends B { foo(){ return super.foo() + 10; } }
        let d = new D();
        var superBefore = d.foo();
        // Check engine slot not visible before forging
        let methPre = d.foo;
        var methHasOwnHomeBefore = Object.prototype.hasOwnProperty.call(methPre, "%home");
        var methDescHomeBefore = Object.getOwnPropertyDescriptor(methPre, "%home");
        var methOwnNamesHasHomeBefore = Object.getOwnPropertyNames(methPre).indexOf("%home") !== -1;
        var methInHomeBefore = "%home" in methPre;
        // Try to forge via instance
        d["%home"] = "evil";
        var superAfterInstanceForge = d.foo();
        // Forge via method object
        let meth = d.foo;
        meth["%home"] = { foo(){ return 99; } };
        var superAfterMethodForge = d.foo();
        var methHasOwnHome = Object.prototype.hasOwnProperty.call(meth, "%home");
        var methHasOwnHomeProto = Object.prototype.hasOwnProperty.call(D.prototype.foo, "%home");
        var methInHome = "%home" in meth;
        var methDescHome = Object.getOwnPropertyDescriptor(meth, "%home");
        var methOwnNamesHasHome = Object.getOwnPropertyNames(meth).indexOf("%home") !== -1;

        // Object literal with super
        let proto = { greet(){ return "hi"; } };
        let obj = { greet(){ return super.greet() + " there"; } };
        Object.setPrototypeOf(obj, proto);
        var objSuperBefore = obj.greet();
        obj["%home"] = "evil2";
        var objSuperAfter = obj.greet();
        let objMeth = obj.greet;
        objMeth["%home"] = null;
        var objSuperAfterMethodForge = obj.greet();

        // 4. Private fields survive forging of "%privates" etc.
        class Priv { #x = 42; getX(){ return this.#x; } }
        let priv = new Priv();
        var privBefore = priv.getX();
        var privHasOwnPrivatesBefore = Object.prototype.hasOwnProperty.call(Priv, "%privates");
        var privDescPrivatesBefore = Object.getOwnPropertyDescriptor(Priv, "%privates");
        var privInPrivatesBefore = "%privates" in Priv;
        Priv["%privates"] = "evil";
        Priv["%field_keys"] = "evil2";
        priv["%privates"] = "evil3";
        var privAfter = priv.getX();
        var privHasOwnPrivates = Object.prototype.hasOwnProperty.call(Priv, "%privates");
        var privDescPrivates = Object.getOwnPropertyDescriptor(Priv, "%privates");

        // 5. Other % slots: Array.prototype.toString slot is not visible
        var arrProtoHasSlot = Object.prototype.hasOwnProperty.call(Array.prototype, "%ObjProto_toString%");
        var arrProtoInSlot = "%ObjProto_toString%" in Array.prototype;
        var arrProtoDescSlot = Object.getOwnPropertyDescriptor(Array.prototype, "%ObjProto_toString%");
        var arrToStringWorks = (function(){ var a=[1,2]; a.join = null; return Array.prototype.toString.call(a); })();

        // 6. Ensure that after forging, original functionality still works
        // (reuse el.classList and dataset)
        var finalDatasetCheck = el2.dataset.foo === "bar";
    )JS");

    // 1. DOM slot isolation
    assert(js.eval("beforeClassList === 'x'").to_string() == "true");
    assert(js.eval("afterClassList === 'x'").to_string() == "true");
    assert(js.eval("domPropValue === 5").to_string() == "true"); // script property is separate
    assert(js.eval("domHasOwn === true").to_string() == "true"); // script property is own
    assert(js.eval("domIn === true").to_string() == "true");
    assert(js.eval("domDesc !== undefined && domDesc.value === 5 && domDesc.enumerable === true").to_string() == "true");
    assert(js.eval("domKeysHas === true").to_string() == "true");
    assert(js.eval("domOwnNamesHas === true").to_string() == "true");
    assert(js.eval("beforeDataset === 'bar'").to_string() == "true");
    assert(js.eval("afterDataset === 'bar'").to_string() == "true");

    // 2. Script % enumeration
    assert(js.eval("mJson === '{\"%x\":1,\"%classList\":2,\"#/route\":3}'").to_string() == "true");
    assert(js.eval("mKeys.length === 3 && mKeys[0] === '%x' && mKeys[1] === '%classList' && mKeys[2] === '#/route'").to_string() == "true");
    assert(js.eval("mOwnNames.length === 3 && mOwnNames.indexOf('%x') !== -1").to_string() == "true");
    assert(js.eval("mHasOwnPercX === true").to_string() == "true");
    assert(js.eval("mDescEnum === true && mDescConfig === true && mDescWrite === true").to_string() == "true");
    assert(js.eval("mIn === true").to_string() == "true");
    assert(js.eval("forInKeys.length === 3 && forInKeys.indexOf('%x') !== -1").to_string() == "true");
    assert(js.eval("assigned['%x'] === 1 && assigned['%classList'] === 2").to_string() == "true");
    assert(js.eval("spreadKeys.length === 3 && spreadKeys.indexOf('%x') !== -1").to_string() == "true");
    assert(js.eval("canDelete === true && afterDeleteHas === false").to_string() == "true");

    // 3. %home not forgeable
    assert(js.eval("superBefore === 11").to_string() == "true");
    assert(js.eval("methHasOwnHomeBefore === false").to_string() == "true");
    assert(js.eval("methDescHomeBefore === undefined").to_string() == "true");
    assert(js.eval("methOwnNamesHasHomeBefore === false").to_string() == "true");
    assert(js.eval("methInHomeBefore === false").to_string() == "true");
    assert(js.eval("superAfterInstanceForge === 11").to_string() == "true");
    assert(js.eval("superAfterMethodForge === 11").to_string() == "true");
    assert(js.eval("methHasOwnHome === true").to_string() == "true");
    assert(js.eval("methHasOwnHomeProto === true").to_string() == "true");
    assert(js.eval("methInHome === true").to_string() == "true");
    assert(js.eval("methDescHome !== undefined && methDescHome.value !== undefined").to_string() == "true");
    assert(js.eval("methOwnNamesHasHome === true").to_string() == "true");
    assert(js.eval("objSuperBefore === 'hi there'").to_string() == "true");
    assert(js.eval("objSuperAfter === 'hi there'").to_string() == "true");
    assert(js.eval("objSuperAfterMethodForge === 'hi there'").to_string() == "true");

    // 4. Private fields
    assert(js.eval("privBefore === 42").to_string() == "true");
    assert(js.eval("privHasOwnPrivatesBefore === false").to_string() == "true");
    assert(js.eval("privDescPrivatesBefore === undefined").to_string() == "true");
    assert(js.eval("privInPrivatesBefore === false").to_string() == "true");
    assert(js.eval("privAfter === 42").to_string() == "true");
    assert(js.eval("privHasOwnPrivates === true").to_string() == "true");
    assert(js.eval("privDescPrivates !== undefined && privDescPrivates.value === 'evil'").to_string() == "true");

    // 5. Array toString slot not visible but still works
    assert(js.eval("arrProtoHasSlot === false").to_string() == "true");
    assert(js.eval("arrProtoInSlot === false").to_string() == "true");
    assert(js.eval("arrProtoDescSlot === undefined").to_string() == "true");
    assert(js.eval("arrToStringWorks === '[object Array]'").to_string() == "true");

    // 6. Final dataset
    assert(js.eval("finalDatasetCheck === true").to_string() == "true");
}
