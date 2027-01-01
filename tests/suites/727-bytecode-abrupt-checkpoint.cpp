// Phase 727: an uncaught script completion reaches the host only after the
// outer checkpoint, while nested calls defer it to the enclosing script.
TEST(bytecode_abrupt_completion_finishes_outer_script_checkpoint) {
    {
        TestPage page;
        bool threw = false;
        try {
            page.js.eval_bytecode(
                "var n=1;queueMicrotask(function(){n=3});n=2;throw 'boom'");
        } catch (const JsThrow& e) {
            threw = true;
            assert(e.value.to_string() == "boom");
        }
        assert(threw);
        assert(page.js.global_env()->get("n").to_string() == "3");
        assert(page.js.eval_bytecode("n").to_string() == "3");
    }
    {
        TestPage page;
        bool threw = false;
        try {
            page.js.eval_bytecode(
                "var o={x:1,toString:function(){return String(this.x)}};"
                "queueMicrotask(function(){o.x=7});throw o");
        } catch (const JsThrow& e) {
            threw = true;
            assert(e.value.to_string() == "7");
            assert(e.value.get_property("x").to_string() == "7");
        }
        assert(threw);
    }
    {
        TestPage page;
        bool threw = false;
        try {
            page.js.eval_bytecode(
                "queueMicrotask(function(){gc()});"
                "throw {x:123,toString:function(){return String(this.x)}}");
        } catch (const JsThrow& e) {
            threw = true;
            assert(e.value.get_property("x").to_string() == "123");
            assert(e.value.to_string() == "123");
        }
        assert(threw);
    }
    {
        TestPage page;
        {
            JsScriptScope outer;
            bool threw = false;
            try {
                page.js.eval_bytecode(
                    "var n=1;queueMicrotask(function(){n=7});throw 'x'");
            } catch (const JsThrow& e) {
                threw = true;
                assert(e.value.to_string() == "x");
                assert(page.js.global_env()->get("n").to_string() == "1");
            }
            assert(threw);
        }
        assert(page.js.global_env()->get("n").to_string() == "7");
    }
    {
        // A compiler refusal is not a completed script and does not drain
        // unrelated jobs already in the host queue.
        TestPage page;
        bool ran = false;
        EventLoop::default_loop().post_microtask([&ran] { ran = true; });
        bool refused = false;
        try {
            page.js.eval_bytecode("function* g() { yield 1; }");
        } catch (const std::exception&) {
            refused = true;
        }
        assert(refused && !ran);
        EventLoop::default_loop().run_microtasks();
        assert(ran);
    }
    {
        TestPage page;
        page.js.global_env()->define("nativeFail", JsValue::make_native_function(
            [](const std::vector<JsValue>&) -> JsValue {
                throw std::runtime_error("host error");
            }));
        bool threw = false;
        try {
            page.js.eval_bytecode("var n=1;queueMicrotask(function(){n=4});nativeFail()");
        } catch (const std::runtime_error& e) {
            threw = true;
            assert(std::string(e.what()) == "host error");
        }
        assert(threw);
        assert(page.js.global_env()->get("n").to_string() == "4");
    }
}
