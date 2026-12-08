// Phase 622: a guarded lexical shadow of an array catch binding.
TEST(the_bytecode_vm_shadows_an_array_catch_binding_in_a_nested_block) {
    auto agree = [](const char* source, const char* expected) {
        TestPage walked, compiled;
        assert(walked.js.eval(source).to_string() == expected);
        assert(compiled.js.eval_bytecode(source).to_string() == expected);
    };
    // original refusal.
    agree("try{throw [1]}catch([a]){{let a=3;a}}", "3");
    // outer binding restored.
    agree("var s=\"\";try{throw [1]}catch([a]){{let a=3;s+=a}s+=\"/\"+a}String(s)", "3/1");
    // assignment to shadow.
    agree("var s=\"\";try{throw [1]}catch([a]){{let a=3;a=4;s+=a}s+=\"/\"+a}String(s)", "4/1");
    // empty initializer.
    agree("var s=\"\";try{throw [1]}catch([a]){{let a;s+=String(a);a=4;s+=a}s+=\"/\"+a}String(s)", "undefined4/1");
    // string literal.
    agree("var s=\"\";try{throw [1]}catch([a]){{let a=\"s\";s+=a}s+=a}String(s)", "s1");
    // boolean literal.
    agree("var s=\"\";try{throw [1]}catch([a]){{let a=true;s+=a}s+=a}String(s)", "true1");
    // null literal.
    agree("var s=\"\";try{throw [1]}catch([a]){{let a=null;s+=a}s+=a}String(s)", "null1");
    // two shadow levels.
    agree("var s=\"\";try{throw [1]}catch([a]){{let a=3;s+=a;{let a=4;s+=a}s+=a}s+=a}String(s)", "3431");
    // two catch bindings.
    agree("var s=\"\";try{throw [1,2]}catch([a,b]){{let a=3;s+=a+b}{let b=4;s+=a+b}s+=a+b}String(s)", "553");
    // nested catch binding.
    agree("var s=\"\";try{throw [1]}catch([a]){try{throw [2]}catch([a]){{let a=3;s+=a}s+=a}s+=a}String(s)", "321");
    // nested catch different binding.
    agree("var s=\"\";try{throw [1]}catch([a]){try{throw [2]}catch([b]){{let a=3;s+=a+b}s+=a+b}}String(s)", "53");
    // if block.
    agree("var s=\"\";try{throw [1]}catch([a]){if(true){let a=3;s+=a}s+=a}String(s)", "31");
    // if false skips inner block.
    agree("var s=\"\";try{throw [1]}catch([a]){if(false){let a=3;s+=a}s+=a}String(s)", "1");
    // loop creates shadow each iteration.
    agree("var s=\"\",n=0;try{throw [1]}catch([a]){while(n++<3){{let a=3;s+=a}}s+=a}String(s)", "3331");
    // inner try and finally.
    agree("var s=\"\";try{throw [1]}catch([a]){try{let a=3;s+=a}finally{s+=a}}String(s)", "31");
    // inner finally shadow.
    agree("var s=\"\";try{throw [1]}catch([a]){try{s+=a}finally{let a=3;s+=a}s+=a}String(s)", "131");
    // shadow inside for of.
    agree("var s=\"\";try{throw [1]}catch([a]){for(var x of [1,2]){let a=3;s+=a}s+=a}String(s)", "331");
    // return from shadow.
    agree("function f(){try{throw [1]}catch([a]){{let a=3;return a}}}String(f())", "3");
    // return through finally.
    agree("var s=\"\";function f(){try{throw [1]}catch([a]){{let a=3;return a}}finally{s+=\"f\"}}String(f()+\"/\"+s)", "3/f");
    // catch object remains rooted.
    agree("function f(){let x={v:7};try{throw [{v:1}]}catch([a]){{let a=3;gc()}gc();return a.v+x.v}}String(f())", "8");
    // local inner and outer restoration.
    agree("function f(){let a=7;try{throw [1]}catch([a]){{let a=3;gc()}gc();return a} }String(f())", "1");
    // A destructuring catch parameter clashing with a binding of the same name
    // anywhere in its body is a SyntaxError before any compiler sees it
    // (Phase 747), so these are refused for that reason, not by the VM.
    for (const char* source : {
        "try{throw [1]}catch([a]){let a=3;a}",
        "try{throw [1]}catch([a]){{var a=3;a}}",
        "try{throw [1]}catch([a]){{let a=3;let a=4;a}}",
    }) {
        TestPage page;
        bool refused = false;
        try { page.js.eval_bytecode(source); }
        catch (const std::exception& e) {
            refused = std::string(e.what()).find("Identifier 'a' has already been declared") !=
                      std::string::npos;
        }
        assert(refused);
    }
    // Phase 936 lifted the block/for-head TDZ limits; these former refusals now agree.
    auto throws_ref = [](const char* source) {
        {
            TestPage page; bool threw = false;
            try { page.js.run(source); }
            catch (const JsThrow& e) { threw = e.value.get_property("name").to_string() == "ReferenceError"; }
            assert(threw);
        }
        {
            TestPage page; bool threw = false;
            try { page.js.eval_bytecode(source); }
            catch (const JsThrow& e) { threw = e.value.get_property("name").to_string() == "ReferenceError"; }
            assert(threw);
        }
    };
    throws_ref("try{throw [1]}catch([a]){{a;let a=3}}");
    throws_ref("try{throw [1]}catch([a]){{let a=a;a}}");
    agree("try{throw [1]}catch([a]){{let a=String(3);a}}", "3");
    agree("try{throw [1]}catch([a]){{1;let a=3;a}}", "3");
    agree("try{throw [1]}catch([a]){{let a=3,b=4;a}}", "3");
    agree("try{throw [1]}catch([a]){switch(2){case 1:let x=3;case 2:{let a=3;a}}}", "3");
    agree("switch(2){case 1:let x=3;case 2:try{throw [1]}catch([a]){{let a=3;a}}}", "3");
    agree("try{throw [1]}catch([a]){for(let a=3;a<4;a++){}}", "undefined");
    // Direct eval in a block inside an array catch remains guarded.
    {
        TestPage page;
        bool refused = false;
        try { page.js.eval_bytecode("try{throw [1]}catch([a]){{let a=3;eval(\"a\")}}"); }
        catch (const std::exception& e) {
            refused = std::string(e.what()).find("not supported by the bytecode compiler") != std::string::npos;
        }
        assert(refused);
    }
}
