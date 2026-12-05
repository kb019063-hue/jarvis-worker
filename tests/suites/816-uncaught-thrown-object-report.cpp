TEST(uncaught_reports_stringify_thrown_objects_without_losing_native_error_text) {
    JsInterpreter js(nullptr);
    auto previous_handler = js_uncaught_handler;
    js_uncaught_handler = nullptr;

    JsValue test262_error = js.eval(
        "var calls=0; var e={message:'boom',toString:function(){calls++;return 'Test262Error: '+this.message}}; e;");
    JsValue plain_object = js.eval("({name:'PretendError',message:'not an Error'})");
    JsValue native_error = js.eval("new TypeError('native failure')");
    JsValue rejection = js.eval("({toString:function(){return 'rejection reason'}})");
    JsValue bad_stringifier = js.eval("({toString:function(){throw 'format failure'}})");

    std::ostringstream output;
    auto* previous_buffer = std::cerr.rdbuf(output.rdbuf());
    js_report_uncaught(test262_error);
    js_report_uncaught(plain_object);
    js_report_uncaught(native_error);
    js_report_unhandled_rejection(rejection);
    js_report_uncaught(bad_stringifier);
    std::cerr.rdbuf(previous_buffer);
    js_uncaught_handler = previous_handler;

    assert(output.str() ==
        "Uncaught Test262Error: boom\n"
        "Uncaught [object Object]\n"
        "Uncaught TypeError: native failure\n"
        "Uncaught (in promise) rejection reason\n"
        "Uncaught [object Object]\n");
    assert(js.eval("calls").to_string() == "1");
}
