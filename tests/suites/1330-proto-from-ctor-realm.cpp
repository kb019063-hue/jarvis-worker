// Phase 1330, finding 1330: a function carries the realm it was made in,
// and the prototype fallback (§10.1.14 GetPrototypeFromConstructor) asks the
// newTarget for it — not whichever realm happens to be current. The suite
// drives a second realm through an iframe, as 452 does, and holds the line
// on the same-realm answers the fix must not move.

TEST(a_default_prototype_comes_from_the_newtargets_realm_not_the_current_one) {
    using namespace litebird;
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));

    auto doc = std::make_shared<Document>();
    doc->set_url("https://proto-from-ctor-realm-1330.test/");
    JsInterpreter js(doc);
    static const char* page = R"html(<!doctype html><html><body>
      <iframe id="f" src="about:blank"></iframe>
    </body></html>)html";
    js.load_page(page, true);
    js.notify_document_loaded();
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(5));

    // Two realms, and the frame's constructors are not the page's.
    assert(js.eval("var w = document.getElementById('f').contentWindow;"
                   " w !== window && w.TypeError !== TypeError")
               .is_truthy());

    // 1. An error constructor with a newTarget whose `prototype` is not an
    //    object: the error hangs under the newTarget's realm's intrinsic.
    assert(js.eval(R"js((function(){
        var C = new w.Function();
        C.prototype = null;
        var e = Reflect.construct(TypeError, [], C);
        return Object.getPrototypeOf(e) === w.TypeError.prototype ? 'ok' : 'not ok';
    })())js").to_string() == "ok");

    // 2. AggregateError, which picks its own prototype in its constructor.
    assert(js.eval(R"js((function(){
        var C = new w.Function();
        C.prototype = undefined;
        var e = Reflect.construct(AggregateError, [[]], C);
        return Object.getPrototypeOf(e) === w.AggregateError.prototype ? 'ok' : 'not ok';
    })())js").to_string() == "ok");

    // 3. Function itself: the created function belongs to the constructor's
    //    realm (§10.3.3), so the fallback finds w's Function.prototype, and
    //    the chain above it is w's Object.prototype.
    assert(js.eval(R"js((function(){
        var C = new w.Function();
        C.prototype = null;
        var f = Reflect.construct(Function, [], C);
        return Object.getPrototypeOf(f) === w.Function.prototype &&
               Object.getPrototypeOf(Object.getPrototypeOf(f)) === w.Object.prototype
               ? 'ok' : 'not ok';
    })())js").to_string() == "ok");

    // 4. The three dynamic kinds answer as Function does, each with its own
    //    kind's prototype of the newTarget's realm. The frame reaches its
    //    constructors the way a script does — off a function of its own —
    //    since GeneratorFunction is not a global here.
    assert(js.eval(R"js((function(){
        var C = new w.Function();
        C.prototype = null;
        var wGen = Object.getPrototypeOf(w.eval('(function*(){})')).constructor;
        var wAsync = Object.getPrototypeOf(w.eval('(async function(){})')).constructor;
        var g = Reflect.construct(Object.getPrototypeOf(function*(){}).constructor, [], C);
        var a = Reflect.construct(Object.getPrototypeOf(async function(){}).constructor, [], C);
        return Object.getPrototypeOf(g) === wGen.prototype &&
               Object.getPrototypeOf(a) === wAsync.prototype
               ? 'ok' : 'not ok';
    })())js").to_string() == "ok");

    // 5. Float64Array, whose views take the default from §25.2.5.1.
    assert(js.eval(R"js((function(){
        var C = new w.Function();
        C.prototype = null;
        var v = Reflect.construct(Float64Array, [4], C);
        return Object.getPrototypeOf(v) === w.Float64Array.prototype ? 'ok' : 'not ok';
    })())js").to_string() == "ok");

    // 6. Iterator, an abstract class reached only through construction.
    assert(js.eval(R"js((function(){
        var C = new w.Function();
        C.prototype = null;
        var it = Reflect.construct(Iterator, [], C);
        return Object.getPrototypeOf(it) === w.Iterator.prototype ? 'ok' : 'not ok';
    })())js").to_string() == "ok");

    // 7. Intl.NumberFormat: the realm's own NumberFormat.prototype, found
    //    through the newTarget's realm rather than the install realm's.
    assert(js.eval(R"js((function(){
        var C = new w.Function();
        C.prototype = null;
        var nf = Reflect.construct(Intl.NumberFormat, [], C);
        return Object.getPrototypeOf(nf) === w.Intl.NumberFormat.prototype ? 'ok' : 'not ok';
    })())js").to_string() == "ok");

    // 8. GetFunctionRealm through a bound function (§10.2.4 step 3): the
    //    bound newTarget's target is a frame function, so its realm answers
    //    even though the `prototype` it was given is a string.
    assert(js.eval(R"js((function(){
        var nt = new w.Function();
        nt.prototype = 'str';
        var bound = Function.prototype.bind.call(nt);
        var d = Reflect.construct(Date, [], bound);
        return Object.getPrototypeOf(d) === w.Date.prototype &&
               d instanceof w.Date ? 'ok' : 'not ok';
    })())js").to_string() == "ok");

    // 9. The same-realm answers the fix must not move: a plain `new` still
    //    finds the page's own intrinsics.
    assert(js.eval(R"js((function(){
        return new TypeError('x') instanceof TypeError &&
               new AggregateError([]) instanceof AggregateError &&
               Object.getPrototypeOf(new Map()) === Map.prototype &&
               Object.getPrototypeOf(new Float64Array(2)) === Float64Array.prototype &&
               Object.getPrototypeOf(new Date()) === Date.prototype
               ? 'ok' : 'not ok';
    })())js").to_string() == "ok");
}
