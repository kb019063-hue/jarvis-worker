// Phase 1530, finding 1530: §9.4's current Realm Record follows the call. A
// call runs in the realm of the function whose code it is, and the realm that
// was current before it is current again when it returns. Both halves are
// observable through the errors the engine makes: a built-in's steps throw a
// built-in's own realm's error, and the check a `[[Construct]]` makes after a
// constructor's body throws the caller's. The suite drives a second realm
// through an iframe, as 452 and 1330 do, and holds the same-realm answers
// still.

TEST(an_error_a_built_in_throws_is_its_own_realms_and_a_call_gives_the_callers_back) {
    using namespace litebird;
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));

    auto doc = std::make_shared<Document>();
    doc->set_url("https://call-realm-1530.test/");
    JsInterpreter js(doc);
    static const char* page = R"html(<!doctype html><html><body>
      <iframe id="f" src="about:blank"></iframe>
    </body></html>)html";
    js.load_page(page, true);
    js.notify_document_loaded();
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(5));

    // Two realms, and the frame's error constructors are not the page's.
    assert(js.eval("var w = document.getElementById('f').contentWindow;"
                   " w !== window && w.TypeError !== TypeError && w.ReferenceError !== ReferenceError")
               .is_truthy());

    // 1. `Function.prototype.apply` of the frame, whose steps refuse a
    //    `this` that is not callable (§20.2.3.1 step 2): the `TypeError` is
    //    the frame's, because the built-in's steps are the frame's.
    assert(js.eval(R"js((function(){
        var otherApply = w.Function.prototype.apply, got = null;
        try { otherApply.call(undefined, {}, []); } catch (e) { got = e; }
        return got instanceof w.TypeError && !(got instanceof TypeError) ? 'ok' : 'not ok';
    })())js").to_string() == "ok");

    // 2. The same built-in refusing an `argArray` that is not an object
    //    (§7.3.18 CreateListFromArrayLike step 2) — a function of the frame
    //    and its own `apply`, so the error is the frame's too. Before Phase
    //    1530 this was the page's, whichever realm had run last.
    assert(js.eval(R"js((function(){
        var fn = new w.Function(), got = null;
        try { fn.apply(null, false); } catch (e) { got = e; }
        return got instanceof w.TypeError && !(got instanceof TypeError) ? 'ok' : 'not ok';
    })())js").to_string() == "ok");

    // 3. A derived constructor of the frame that returns `null`: the
    //    `TypeError` is §10.2.1.4's step after the body, run in the caller's
    //    realm — the page's — and not in the realm of the class.
    assert(js.eval(R"js((function(){
        var C = w.eval('0, class extends Object { constructor() { return null; } }'), got = null;
        try { new C(); } catch (e) { got = e; }
        return got instanceof TypeError && !(got instanceof w.TypeError) ? 'ok' : 'not ok';
    })())js").to_string() == "ok");

    // 4. A derived constructor of the frame that never initializes `this`:
    //    the ReferenceError of §8.1.1.3.4 step 3 is read at the same place,
    //    after the body, so it is the page's as well.
    assert(js.eval(R"js((function(){
        var D = w.eval('0, class extends Object { constructor() {} }'), got = null;
        try { new D(); } catch (e) { got = e; }
        return got instanceof ReferenceError && !(got instanceof w.ReferenceError) ? 'ok' : 'not ok';
    })())js").to_string() == "ok");

    // 5. The realm a call leaves behind is the caller's: a frame built-in
    //    that succeeds does not leave the frame current, so the next engine
    //    error is still the page's. Without the restore this is the frame's.
    assert(js.eval(R"js((function(){
        w.Array.prototype.map.call([1, 2], function (x) { return x; });
        var got = null;
        try { (null).x; } catch (e) { got = e; }   // TypeError, made by the engine
        return got instanceof TypeError && !(got instanceof w.TypeError) ? 'ok' : 'not ok';
    })())js").to_string() == "ok");

    // 6. A nested call gives back the realm it was made in, not the page's:
    //    the frame's built-in calls another of the frame's built-ins, and the
    //    error in the inner one is the frame's.
    assert(js.eval(R"js((function(){
        var got = null;
        try { w.eval('0, (function () { try { Function.prototype.apply.call(1, null, []); }' +
                     ' catch (e) { return e instanceof TypeError ? "own" : "foreign"; } })()'); }
        catch (e) { got = e; }
        var inner = w.eval('0, (function () { try { Function.prototype.apply.call(1, null, []); }' +
                           ' catch (e) { return e instanceof TypeError ? "own" : "foreign"; } })()');
        return inner === "own" && got === null ? 'ok' : 'not ok';
    })())js").to_string() == "ok");

    // 7. The mirror, which Phase 1530 fixed without a test to say so: the
    //    *page's* built-ins called from code of the frame throw the page's
    //    errors. It is the same rule — the call runs in the realm of the
    //    function whose code it is — read the other way, and before the call
    //    made its realm current the frame's error came out instead. A
    //    function made by the frame's own `Function` is the frame's code
    //    however it is invoked; the page's three built-ins and the page's two
    //    constructors are handed to it as arguments, so nothing here depends
    //    on which realm `w.eval` answers from, nor on a name resolving
    //    through the frame's global.
    assert(js.eval(R"js((function(){
        var f = new w.Function('pJSON', 'pApply', 'pAssign', 'PageSyntaxError', 'PageTypeError',
            'var r = [];' +
            'try { pJSON("{oops}"); } catch (e) { r.push(e instanceof PageSyntaxError ? "page" : "no"); }' +
            'try { pApply.call(1, null, []); } catch (e) { r.push(e instanceof PageTypeError ? "page" : "no"); }' +
            'try { pAssign(); } catch (e) { r.push(e instanceof PageTypeError ? "page" : "no"); }' +
            'return r.join(",");');
        return f(JSON.parse, Function.prototype.apply, Object.assign,
                 SyntaxError, TypeError);
    })())js").to_string() == "page,page,page");

    // 8. The same call from the page is the page's error still, so the check
    //    above is the direction and not a realm that moved under everything.
    assert(js.eval(R"js((function(){
        var got = null;
        try { JSON.parse("{oops}"); } catch (e) { got = e; }
        return got instanceof SyntaxError ? 'ok' : 'not ok';
    })())js").to_string() == "ok");

    // 9. Nothing moves in one realm: the page's own built-in errors are the
    //    page's, and a class of the page refuses as it did before.
    assert(js.eval(R"js((function(){
        var a = null, b = null;
        try { Function.prototype.apply.call(1, null, []); } catch (e) { a = e; }
        try { new (class extends Object { constructor() { return 1; } })(); } catch (e) { b = e; }
        return a instanceof TypeError && b instanceof TypeError ? 'ok' : 'not ok';
    })())js").to_string() == "ok");
}
