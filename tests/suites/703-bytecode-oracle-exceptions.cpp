// Phase 703: raw tree-walker completions expose uncaught throws while retaining
// eval's outer script checkpoint. The command-line protocol is tested by
// tools/conformance/test_bytecode_probe.py.
TEST(bytecode_oracle_sees_uncaught_script_exceptions) {
    const char* sources[] = {
        "throw undefined",
        "throw 42",
        "throw new TypeError('boom')",
        "try{throw 'x'}finally{throw 'y'}",
        "try{throw [1]}catch([a]){{const a=3;a=4}}",
    };
    const char* expected[] = {
        "undefined", "42", "TypeError: boom", "y",
        "TypeError: Assignment to constant variable.",
    };
    for (size_t i = 0; i < 5; ++i) {
        {
            TestPage page;
            bool threw = false;
            try {
                JsScriptScope scope;
                page.js.run(sources[i]);
            } catch (const JsThrow& error) {
                threw = true;
                assert(error.value.to_string() == expected[i]);
            }
            assert(threw);
        }
        {
            TestPage page;
            bool threw = false;
            try {
                page.js.eval_bytecode(sources[i]);
            } catch (const JsThrow& error) {
                threw = true;
                assert(error.value.to_string() == expected[i]);
            }
            assert(threw);
        }
    }
    {
        TestPage page;
        JsValue value = [&] {
            JsScriptScope scope;
            return page.js.run(
                "var v=1,o={toString:function(){return String(v)}};"
                "Promise.resolve().then(function(){v=2});o");
        }();
        assert(value.to_string() == "2");
    }
}
