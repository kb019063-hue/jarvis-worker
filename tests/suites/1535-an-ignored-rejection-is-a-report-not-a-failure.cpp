// Phase 1535, finding 1535: an ignored rejection is a report, not a failure.
//
// `js_report_unhandled_rejection` shared the uncaught-exception counter
// that `--run-js`/`--run-script` exit on, so a script ending with a
// rejected promise nobody handled exited 1 — including the shape of
// most of test262's `built-ins/Promise` combinator cases, whose
// assertions all pass and whose result promise is simply dropped. The
// report (suites 269/816 pin its wording) and its place in
// `js_uncaught_error_count` (suite 522) stay; the exit status now
// follows the new exception-only count, because the script ran to
// completion and the rejection is a host report about a promise.
//
// The combinator close matrix is pinned here too, measured against
// Chromium 158: it was already the standard's (the walk closes on a
// resolve/`then` error, not on a step or finish error), and 1512's
// lesson applies — behaviour that is correct but unmeasured is one
// refactor from wrong.
TEST(an_ignored_rejection_is_a_report_not_a_failure) {
    using namespace litebird;

    // The counters themselves: a rejection report moves only the total,
    // an exception report moves both.
    {
        JsInterpreter js(nullptr);
        JsValue reason = js.eval("'ignored reason'");
        auto* previous_handler = js_uncaught_handler;
        js_uncaught_handler = nullptr;
        std::ostringstream sink;
        auto* previous_buffer = std::cerr.rdbuf(sink.rdbuf());
        const int total0 = js_uncaught_error_count();
        const int exc0 = js_uncaught_exception_count();
        js_report_unhandled_rejection(reason);
        const int total1 = js_uncaught_error_count();
        const int exc1 = js_uncaught_exception_count();
        js_report_uncaught(reason);
        const int total2 = js_uncaught_error_count();
        const int exc2 = js_uncaught_exception_count();
        std::cerr.rdbuf(previous_buffer);
        js_uncaught_handler = previous_handler;
        assert(total1 == total0 + 1 && exc1 == exc0);
        assert(total2 == total1 + 1 && exc2 == exc1 + 1);
        assert(sink.str().find("Uncaught (in promise) ignored reason\n") != std::string::npos);
    }

    // End to end: a rejection the script drops is reported when the
    // loop ticks, counted in the total, and is not an exception.
    {
        const std::string page = "<!doctype html><html><body></body></html>";
        auto doc = HtmlParser::parse(page);
        JsInterpreter interp(doc);
        const int total0 = js_uncaught_error_count();
        const int exc0 = js_uncaught_exception_count();
        std::ostringstream sink;
        auto* previous_buffer = std::cerr.rdbuf(sink.rdbuf());
        interp.eval("var p = Promise.reject(new Error('dropped'));");
        EventLoop::default_loop().tick();
        std::cerr.rdbuf(previous_buffer);
        assert(js_uncaught_error_count() == total0 + 1);
        assert(js_uncaught_exception_count() == exc0);
        assert(sink.str().find("Uncaught (in promise) Error: dropped") != std::string::npos);
    }

    // The close matrix, as measured on Chromium 158: resolve and
    // `then` errors close the iterator (a `return()` that itself throws
    // does not replace the pending reason); step errors and finish
    // errors do not close; a completed walk does not close.
    {
        TestPage page;
        const std::string out = page.js.eval(R"JS(
(function () {
    var results = [];
    function tag(e) { return e && e.tag || (e && e.name || e); }
    function iterOf(values, opts) {
        opts = opts || {};
        var i = 0, state = { ret: 0 };
        var it = {
            next: function () {
                if (opts.nextThrows) throw { tag: 'next-err' };
                if (i >= values.length) {
                    if (opts.doneThrows) { var o = {}; Object.defineProperty(o, 'done', { get: function () { throw { tag: 'done-err' }; } }); return o; }
                    return { done: true };
                }
                var v = values[i++];
                if (opts.valueThrows) { var o2 = {}; Object.defineProperty(o2, 'done', { get: function () { return false; } }); Object.defineProperty(o2, 'value', { get: function () { throw { tag: 'value-err' }; } }); return o2; }
                return { value: v, done: false };
            },
            return: function () { state.ret++; if (opts.returnThrows) throw { tag: 'return-err' }; return {}; }
        };
        var iterable = {}; iterable[Symbol.iterator] = function () { return it; };
        return { iterable: iterable, state: state };
    }
    function run(name, method, h, opts) {
        opts = opts || {};
        var rec = { reason: 'pending' };
        function Ctor(executor) { return new Promise(function (res, rej) { executor(res, function (r) { rec.reason = r; }); }); }
        Ctor.resolve = opts.resolveImpl || Promise.resolve;
        try {
            Promise[method].call(Ctor, h.iterable);
            results.push(name + ':' + tag(rec.reason) + ':' + h.state.ret);
        } catch (e) { results.push(name + ':sync-' + tag(e) + ':' + h.state.ret); }
    }
    run('resolve-throws', 'all', iterOf([1]), { resolveImpl: function () { throw { tag: 'resolve-err' }; } });
    run('close-throws-too', 'all', iterOf([1], { returnThrows: true }), { resolveImpl: function () { throw { tag: 'resolve-err' }; } });
    run('then-get-throws', 'all', iterOf([1]), { resolveImpl: function () { var o = {}; Object.defineProperty(o, 'then', { get: function () { throw { tag: 'then-get-err' }; } }); return o; } });
    run('next-throws', 'all', iterOf([1], { nextThrows: true }));
    run('done-throws', 'all', iterOf([], { doneThrows: true }));
    run('value-throws', 'all', iterOf([1], { valueThrows: true }));
    run('settled-resolve-throws', 'allSettled', iterOf([1]), { resolveImpl: function () { throw { tag: 'resolve-err' }; } });
    run('race-then-throws', 'race', iterOf([1]), { resolveImpl: function () { return { then: function () { throw { tag: 'then-call-err' }; } }; } });
    run('normal', 'all', iterOf([1, 2]));
    return results.join('|');
})()
)JS").to_string();
        assert(out == "resolve-throws:resolve-err:1|close-throws-too:resolve-err:1|"
                      "then-get-throws:then-get-err:1|next-throws:next-err:0|"
                      "done-throws:done-err:0|value-throws:value-err:0|"
                      "settled-resolve-throws:resolve-err:1|race-then-throws:then-call-err:1|"
                      "normal:pending:0");
    }
}
