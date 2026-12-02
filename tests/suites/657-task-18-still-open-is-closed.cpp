// Phase 657, finding 657: the Still open of task 18 (%-slot half) is closed.
// This suite re-asserts the 609 invariants that the task's Still open named:
// el['%classList'] must not forge the DOM slot, and m["%x"] must enumerate.
TEST(task_18_still_open_is_closed) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        // 1. DOM slot isolation: el['%classList']=5 must not change el.classList
        var el = document.createElement("div");
        el.classList.add("x");
        var beforeClassList = el.classList.value;
        el["%classList"] = 5;
        var afterClassList = el.classList.value;
        var domPropValue = el["%classList"];
        var domHasOwn = Object.prototype.hasOwnProperty.call(el, "%classList");
        var domKeysHas = Object.keys(el).indexOf("%classList") !== -1;
        // 2. Script "%x" enumerates
        var m = {}; m["%x"] = 1; m.a = 2;
        var mJson = JSON.stringify(m);
        var mKeys = Object.keys(m);
        var mHasOwn = Object.prototype.hasOwnProperty.call(m, "%x");
        var mDescEnum = Object.getOwnPropertyDescriptor(m, "%x").enumerable;
        // 3. %home not forgeable (super)
        class B { foo(){ return 1; } }
        class D extends B { foo(){ return super.foo() + 10; } }
        let d = new D();
        var superBefore = d.foo();
        let meth = d.foo;
        meth["%home"] = { foo(){ return 99; } };
        var superAfter = d.foo();
        var methHasOwnHome = Object.prototype.hasOwnProperty.call(meth, "%home");
        var methHasOwnBefore = Object.prototype.hasOwnProperty.call(d.foo, "%home");
    )JS");

    assert(js.eval("beforeClassList === 'x'").to_string() == "true");
    assert(js.eval("afterClassList === 'x'").to_string() == "true");
    assert(js.eval("domPropValue === 5").to_string() == "true");
    assert(js.eval("domHasOwn === true").to_string() == "true");
    assert(js.eval("domKeysHas === true").to_string() == "true");
    assert(js.eval("mJson === '{\"%x\":1,\"a\":2}' || mJson === '{\"a\":2,\"%x\":1}'").to_string() == "true");
    assert(js.eval("mKeys.length === 2 && mKeys.indexOf('%x') !== -1").to_string() == "true");
    assert(js.eval("mHasOwn === true").to_string() == "true");
    assert(js.eval("mDescEnum === true").to_string() == "true");
    assert(js.eval("superBefore === 11").to_string() == "true");
    assert(js.eval("superAfter === 11").to_string() == "true");
    assert(js.eval("methHasOwnHome === true").to_string() == "true");
}
