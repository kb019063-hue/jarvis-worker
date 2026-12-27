// Phase 1379, finding 1379: a native function with no `prototype` was left
// answering `false` in `instanceof`, because three of the host's constructors
// (`Worker`, `IntersectionObserver`, `ResizeObserver`) were installed without
// one and the operator had a special case so that `o instanceof
// IntersectionObserver` would not start to throw. They have a per-realm
// interface prototype object now (the pattern of Phase 173's Headers,
// Response and Request and Phase 756's WebSocket), so the escape hatch is
// gone: every function whose `prototype` is not an object throws, and the
// left-hand side's own early return is what keeps `1 instanceof Math.max` at
// `false`. Every non-host answer below was read from Node v22.22.3 first;
// the host interfaces are asserted against the shape Web IDL gives them,
// which Node does not have.

TEST(a_native_function_without_a_prototype_throws_in_instanceof) {
    using namespace litebird;
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));

    auto doc = std::make_shared<Document>();
    doc->set_url("https://instanceof-native-1379.test/");
    JsInterpreter js(doc);
    js.load_page("<!doctype html><html><body></body></html>", true);
    js.notify_document_loaded();
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));

    // The matrix, read from Node v22.22.3 before the hatch was removed.
    // A primitive left-hand side is `false` before the prototype is asked
    // for; an object left-hand side meets the non-object prototype and
    // throws, native or script.
    assert(js.eval(R"js((function () {
        try { if (1 instanceof Math.max !== false) return 'no';
        } catch (e) { return 'threw'; }
        return 'ok';
    })())js").to_string() == "ok");
    assert(js.eval(R"js((function () {
        try { ({} instanceof Math.max); return 'no-throw';
        } catch (e) { return e instanceof TypeError ? 'ok' : 'wrong-error'; }
    })())js").to_string() == "ok");
    assert(js.eval(R"js((function () {
        try { ({} instanceof ({ m() {} }).m); return 'no-throw';
        } catch (e) { return e instanceof TypeError ? 'ok' : 'wrong-error'; }
    })())js").to_string() == "ok");
    assert(js.eval(R"js((function () {
        var F = function () {};
        F.prototype = 5;
        try { ({} instanceof F); return 'no-throw';
        } catch (e) { return e instanceof TypeError ? 'ok' : 'wrong-error'; }
    })())js").to_string() == "ok");
    assert(js.eval(R"js((function () {
        var F = function () {};
        F.prototype = null;
        try { ({} instanceof F); return 'no-throw';
        } catch (e) { return e instanceof TypeError ? 'ok' : 'wrong-error'; }
    })())js").to_string() == "ok");
    assert(js.eval(R"js((function () {
        var F = function () {};
        F.prototype = 5;
        try { if (1 instanceof F !== false) return 'no';
        } catch (e) { return 'threw'; }
        return 'ok';
    })())js").to_string() == "ok");

    // The three constructors that were installed without a `prototype`: it
    // exists, it is this realm's, and `constructor` points back.
    assert(js.eval("typeof IntersectionObserver.prototype === 'object' &&"
                   " typeof ResizeObserver.prototype === 'object' &&"
                   " typeof Worker.prototype === 'object'")
               .is_truthy());
    assert(js.eval("Object.getOwnPropertyNames(IntersectionObserver.prototype)"
                   ".join(',') === 'constructor' &&"
                   " Object.getOwnPropertyNames(ResizeObserver.prototype)"
                   ".join(',') === 'constructor' &&"
                   " Object.getOwnPropertyNames(Worker.prototype)"
                   ".join(',') === 'constructor'")
               .is_truthy());
    assert(js.eval("IntersectionObserver.prototype.constructor ==="
                   " IntersectionObserver &&"
                   " ResizeObserver.prototype.constructor === ResizeObserver &&"
                   " Worker.prototype.constructor === Worker")
               .is_truthy());

    // Web IDL §3.7.4: the interface's `@@toStringTag`.
    assert(js.eval("Object.prototype.toString.call(new IntersectionObserver(function () {}))"
                   " === '[object IntersectionObserver]'")
               .is_truthy());
    assert(js.eval("Object.prototype.toString.call(new ResizeObserver(function () {}))"
                   " === '[object ResizeObserver]'")
               .is_truthy());

    // An instance answers for itself; a foreign object does not meet the
    // chain and is `false`, not a throw — the prototype is an object.
    assert(js.eval("new IntersectionObserver(function () {}) instanceof"
                   " IntersectionObserver")
               .is_truthy());
    assert(js.eval("new ResizeObserver(function () {}) instanceof ResizeObserver")
               .is_truthy());
    assert(js.eval("new Worker('about:blank') instanceof Worker").is_truthy());
    assert(js.eval("({} instanceof IntersectionObserver) === false &&"
                   " ({} instanceof ResizeObserver) === false &&"
                   " ({} instanceof Worker) === false")
               .is_truthy());

    // With a prototype to read, the `extends` clause the language refuses a
    // prototype-less constructor for is accepted (Phase 403's refusal), and
    // the subclass's instances hang under the subclass's own prototype the
    // way a Headers subclass's already did.
    assert(js.eval(R"js((function () {
        class X extends IntersectionObserver {}
        var x = new X(function () {});
        return x instanceof X && x instanceof IntersectionObserver &&
               typeof x.observe === 'function';
    })())js").is_truthy());
    assert(js.eval(R"js((function () {
        class W extends Worker {}
        var w = new W('about:blank');
        return w instanceof W && w instanceof Worker &&
               typeof w.postMessage === 'function';
    })())js").is_truthy());

    // The constructors that had one already are not moved by the hatch's
    // removal (Phase 173 and Phase 756's).
    assert(js.eval("({} instanceof Headers) === false &&"
                   " ({} instanceof Response) === false &&"
                   " ({} instanceof WebSocket) === false")
               .is_truthy());
}
