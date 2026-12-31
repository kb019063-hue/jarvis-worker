// Phase 1592, finding 1592: %AsyncIteratorPrototype%[@@asyncDispose].
//
// The async twin of %IteratorPrototype%[@@dispose] was never installed, so
// Symbol.asyncDispose read undefined off every async iterator. The method
// never throws synchronously: a throwing `return` getter, a non-callable
// `return`, a throwing call, and a rejected result all reject the returned
// promise with the original reason (the standard's IfAbruptRejectPromise
// steps); no `return` fulfils undefined; a result fulfils undefined with
// its own value discarded; and the `return()` call itself is synchronous,
// with no arguments and the receiver as `this`. Chromium 158 answers each
// case here the same way (probed), as do test262's nine
// Symbol.asyncDispose cases at the pinned commit.
TEST(async_iterator_prototype_has_an_async_dispose) {
    using namespace litebird;
    TestPage page;
    JsValue result = page.js.eval(R"JS(
var settled = [], identity = [];
(function () {
    var failures = [], checks = 0;
    function check(name, fn) {
        checks++;
        try { if (fn() !== true) failures.push(name + ': wrong result'); }
        catch (e) { failures.push(name + ': unexpected ' + (e && e.name + ': ' + e.message || e)); }
    }
    var AIP = Object.getPrototypeOf(Object.getPrototypeOf((async function* () {}).prototype));
    var dispose = AIP[Symbol.asyncDispose];
    function observe(name, p) {
        settled.push(name + ':' + (p instanceof Promise));
        p.then(function (v) { settled.push(name + ':F:' + String(v)); },
               function (e) { settled.push(name + ':R:' + (e && e.tag || e && e.name)); });
    }

    check('present with the right name, length and descriptor', function () {
        var d = Object.getOwnPropertyDescriptor(AIP, Symbol.asyncDispose);
        return typeof dispose === 'function' && dispose.length === 0 &&
            dispose.name === '[Symbol.asyncDispose]' &&
            d.value === dispose && d.writable === true && d.enumerable === false && d.configurable === true;
    });

    // The call into `return` is synchronous, zero-argument, this-bound;
    // its fulfilment value is discarded.
    var callArgs = -1, callThis = null;
    observe('invokes', dispose.call({
        return: function () { callArgs = arguments.length; callThis = this; return Promise.resolve(42); }
    }));
    check('return is called synchronously with no arguments', function () {
        return callArgs === 0 && callThis !== null && callThis.return !== undefined;
    });

    observe('no-return', dispose.call({}));
    observe('primitive-result', dispose.call({ return: function () { return 42; } }));

    var getterError = { tag: 'getter-err' };
    var getterObj = {}; Object.defineProperty(getterObj, 'return', { get: function () { throw getterError; } });
    observe('getter-throws', dispose.call(getterObj));

    var callError = { tag: 'call-err' };
    observe('call-throws', dispose.call({ return: function () { throw callError; } }));

    var rejectError = { tag: 'reject-err' };
    observe('result-rejects', dispose.call({ return: function () { return Promise.reject(rejectError); } }));

    observe('not-callable', dispose.call({ return: 42 }));
    observe('this-undefined', dispose.call(undefined));

    // Identity of reasons is asserted after the microtasks drain, below:
    // the handlers above record only tags/names, so this second pass uses
    // direct catches on fresh promises.
    dispose.call(getterObj).catch(function (e) { identity.push(e === getterError); });
    dispose.call({ return: function () { throw callError; } }).catch(function (e) { identity.push(e === callError); });
    return failures.join('\n') + (checks ? '' : 'no checks ran');
})();
)JS");
    const std::string early = result.to_string();
    if (!early.empty()) std::cerr << early << "\n";
    assert(early.empty());

    // Let every reaction above run, then read the recorded settlements.
    EventLoop::default_loop().tick();
    JsValue after = page.js.eval(R"JS(
(function () {
    return settled.join('|') + ' #' + identity.join(',');
})();
)JS");
    const std::string got = after.to_string();
    // Reaction order: the immediately settled promises (no return at all,
    // and the four synchronous failures) react first, in registration
    // order; the three adopted results follow, also in theirs.
    const std::string want =
        "invokes:true|no-return:true|primitive-result:true|getter-throws:true|"
        "call-throws:true|result-rejects:true|not-callable:true|this-undefined:true|"
        "no-return:F:undefined|getter-throws:R:getter-err|call-throws:R:call-err|"
        "not-callable:R:TypeError|this-undefined:R:TypeError|"
        "invokes:F:undefined|primitive-result:F:undefined|result-rejects:R:reject-err #true,true";
    if (got != want) std::cerr << "settlements: got <" << got << ">\n";
    assert(got == want);
}
