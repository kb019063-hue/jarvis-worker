// Phase 713: VM host entry must perform the same outer script checkpoint as
// the AST while preserving the result across garbage collection.
TEST(bytecode_host_script_microtasks_run_at_outer_checkpoint) {
    {
        TestPage page;
        JsValue value = page.js.eval_bytecode(
            "var v=1,o={toString:function(){return String(v)}};"
            "Promise.resolve().then(function(){v=2});o");
        assert(value.to_string() == "2");
        assert(page.js.eval_ast("v").to_string() == "2");
        assert(page.js.eval_bytecode("v").to_string() == "2");
    }
    {
        TestPage page;
        JsValue value = page.js.eval_bytecode(
            "Promise.resolve().then(function(){gc()});"
            "({x:123,toString:function(){return String(this.x)}})");
        assert(value.to_string() == "123");
    }
    {
        TestPage page;
        JsValue result;
        {
            JsScriptScope outer;
            result = page.js.eval_bytecode(
                "var o={x:1,toString:function(){return String(this.x)}};"
                "queueMicrotask(function(){o.x=7});o");
            assert(result.to_string() == "1");
        }
        assert(result.to_string() == "7");
    }
}
