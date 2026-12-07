// Phase 816, finding 816: a thrown object is reported by its String value,
// so a page's own `toString` shows in the report and a native error keeps
// its text. Phase 899, finding 899, adds the two halves the landing
// session's trial of #816 found missing: a symbol keeps its description in
// the report (`Symbol(sym)`, not `Symbol()`), and `ErrorEvent.message` —
// what `window.onerror` is given — is never the empty string where the
// report has words: an error, or an object with a `message`, gives that
// message alone, and every other thrown value gives the report's own words.
TEST(uncaught_reports_stringify_thrown_objects_without_losing_native_error_text) {
    using namespace litebird;

    // ---- the report's own words, on stderr and captured here -------------
    JsInterpreter js(nullptr);
    auto previous_handler = js_uncaught_handler;
    js_uncaught_handler = nullptr;

    JsValue test262_error = js.eval(
        "var calls=0; var e={message:'boom',toString:function(){calls++;return 'Test262Error: '+this.message}}; e;");
    JsValue plain_object = js.eval("({name:'PretendError',message:'not an Error'})");
    JsValue native_error = js.eval("new TypeError('native failure')");
    JsValue rejection = js.eval("({toString:function(){return 'rejection reason'}})");
    JsValue bad_stringifier = js.eval("({toString:function(){throw 'format failure'}})");
    JsValue named_symbol = js.eval("Symbol('sym')");
    JsValue bare_symbol = js.eval("Symbol()");

    std::ostringstream output;
    auto* previous_buffer = std::cerr.rdbuf(output.rdbuf());
    js_report_uncaught(test262_error);
    js_report_uncaught(plain_object);
    js_report_uncaught(native_error);
    js_report_unhandled_rejection(rejection);
    js_report_uncaught(bad_stringifier);
    js_report_uncaught(named_symbol);
    js_report_uncaught(bare_symbol);
    std::cerr.rdbuf(previous_buffer);
    js_uncaught_handler = previous_handler;

    assert(output.str() ==
        "Uncaught Test262Error: boom\n"
        "Uncaught [object Object]\n"
        "Uncaught TypeError: native failure\n"
        "Uncaught (in promise) rejection reason\n"
        "Uncaught [object Object]\n"
        "Uncaught Symbol(sym)\n"
        "Uncaught Symbol()\n");
    assert(js.eval("calls").to_string() == "1");

    // ---- the event's message: the same words, never nothing --------------
    // The words are this implementation's — the standard leaves them to it —
    // but a page must never be told nothing where the console says
    // something, and the two must not disagree (Phase 899, finding 899).
    auto handler_before_page = js_uncaught_handler;
    {
        TestPage page(TestPage::WithUrl{});
        JsInterpreter& page_js = page.js;
        page_js.load_page(
            "<!DOCTYPE html><html><head><title>816</title></head><body><script>"
            "window.__msgs = []; window.__err = null;"
            "window.onerror = function (m, s, l, c, e) {"
            "  window.__msgs.push(m); window.__err = e; return true; };"
            "</script></body></html>");
        page_js.notify_document_loaded();

        struct EventCase {
            const char* expr;
            const char* expected;
        };
        const EventCase event_cases[] = {
            {"({a: 1})", "[object Object]"},
            {"Symbol('sym')", "Symbol(sym)"},
            {"Symbol()", "Symbol()"},
            {"[1, 2]", "1,2"},
            {"(function named(){})", "function named(){}"},
            {"Object.create(null)", "[object Object]"},
            {"'a string'", "a string"},
            {"42", "42"},
            {"null", "null"},
            {"undefined", "undefined"},
            {"new TypeError('bad')", "bad"},
            {"({name: 'MyError', message: 'mine'})", "mine"},
            {"({toString: function () { return 'custom' }})", "custom"},
        };
        for (size_t i = 0; i < sizeof(event_cases) / sizeof(event_cases[0]); ++i) {
            const EventCase& c = event_cases[i];
            JsValue thrown = page_js.eval(c.expr);
            js_report_uncaught(thrown);
            const std::string got =
                page_js.eval("window.__msgs[window.__msgs.length - 1]").to_string();
            if (got != c.expected) {
                std::fprintf(stderr, "event message for %s: got '%s', want '%s'\n",
                             c.expr, got.c_str(), c.expected);
            }
            assert(got == c.expected);
            if (got.empty()) {
                std::fprintf(stderr, "event message for %s is the empty string\n", c.expr);
                assert(!got.empty());
            }
            // `event.error` is the thrown value itself: the first case's
            // `{a: 1}` comes back whole, not a copy or a string of it.
            if (i == 0) {
                assert(page_js.eval("String(window.__err && window.__err.a)").to_string() == "1");
            }
        }
        // Every case reached the handler.
        assert(page_js.eval("window.__msgs.length").to_string() ==
               std::to_string(sizeof(event_cases) / sizeof(event_cases[0])));
        js_uncaught_handler = handler_before_page;
    }
}
