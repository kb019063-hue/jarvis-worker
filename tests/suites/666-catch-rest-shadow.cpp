// Phase 666: a single rest shadow of an array catch binding.
TEST(the_bytecode_vm_drains_a_catch_shadow_rest) {
    auto agree = [](const char* source, const char* expected) {
        { TestPage page; assert(page.js.eval(source).to_string() == expected); }
        { TestPage page; assert(page.js.eval_bytecode(source).to_string() == expected); }
    };
    // original rest refusal.
    agree("try{throw [1]}catch([a]){{let [...a]=[3];a}}", "3");
    // original elided rest refusal.
    agree("try{throw [1]}catch([a]){{let [,...a]=[3,4];a}}", "4");
    // empty rest and outer binding.
    agree("var s=\"\";try{throw [1]}catch([a]){{let [...a]=[];s+=a.length}s+=\"/\"+a}String(s)", "0/1");
    // several literal values.
    agree("var s=\"\";try{throw [1]}catch([a]){{let [...a]=[3,4,5];s+=a.join(\":\")}s+=\"/\"+a}String(s)", "3:4:5/1");
    // elisions exceed length.
    agree("var s=\"\";try{throw [1]}catch([a]){{let [,,,...a]=[2,3];s+=a.length}s+=\"/\"+a}String(s)", "0/1");
    // fresh mutable rest.
    agree("var s=\"\";try{throw [1]}catch([a]){{let [...a]=[3,4];a.push(5);s+=a.join(\":\")}s+=\"/\"+a}String(s)", "3:4:5/1");
    // two catch names.
    agree("var s=\"\";try{throw [1,2]}catch([a,b]){{let [,...a]=[3,4,5];s+=a.length+b}s+=a+b}String(s)", "43");
    // nested rest shadows.
    agree("var s=\"\";try{throw [1]}catch([a]){{let [...a]=[3,4];s+=a.length;{let [,...a]=[4,5];s+=a.length}s+=a.length}s+=a}String(s)", "2121");
    // nested catch.
    agree("var s=\"\";try{throw [1]}catch([a]){try{throw [2]}catch([a]){{let [...a]=[3,4];s+=a.length}s+=a}s+=a}String(s)", "221");
    // loop repeated.
    agree("var n=0,s=\"\";try{throw [1]}catch([a]){while(n++<3){let [,...a]=[2,3,4];s+=a.length}s+=a}String(s)", "2221");
    // return rest array.
    agree("function f(){try{throw [1]}catch([a]){{let [...a]=[3,4];return a}}}String(f().join(\"/\"))", "3/4");
    // break from catch.
    agree("function f(){var s=\"\";while(true){try{throw [1]}catch([a]){{let [,...a]=[2,3,4];s+=a.length;break}}}return s}String(f())", "2");
    // continue from catch.
    agree("function f(){var n=0,s=\"\";while(n++<3){try{throw [1]}catch([a]){{let [...a]=[2,3];s+=a.length;continue}}}return s}String(f())", "222");
    // normal protocol drain.
    agree("var s=\"\",n=0,old=Array.prototype[Symbol.iterator];function iter(){s+=\"i\";return {next:function(){n++;s+=\"n\";return {value:n,done:n>3}},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [,...a]=[3,4];s+=\":\"+a.join(\",\")}}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "innnn:2,3/1");
    // protocol failure after yield.
    agree("var s=\"\",n=0,old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){n++;s+=\"n\";if(n==3)throw \"E\";return {value:n,done:false}},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [...a]=[3,4];s+=a.length}}catch(e){s+=e}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "nnnE/1");
    // protocol value failure.
    agree("var s=\"\",n=0,old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){n++;var r={done:false};Object.defineProperty(r,\"value\",{get:function(){s+=\"v\";if(n==2)throw \"E\";return n}});return r},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [...a]=[3,4];s+=a.length}}catch(e){s+=e}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "vvE/1");
    // rest protects accumulated objects across gc.
    agree("var n=0,old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){gc();n++;return {value:{v:n},done:n>3}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [...a]=[3,4];gc();var s=a[0].v+\"/\"+a[1].v+\"/\"+a[2].v}}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "1/2/3/1");
    // elided protocol value getter.
    agree("var s=\"\",n=0,old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){n++;var r={done:n>3};Object.defineProperty(r,\"value\",{get:function(){s+=\"v\";return n}});return r},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [,...a]=[3,4];s+=\":\"+a.join(\",\")}}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "vv:2,3/1");
    // iterator terminates immediately.
    agree("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){s+=\"n\";return {done:true}},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [...a]=[3,4];s+=a.length}}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "n0/1");
    // done getter throws while draining.
    agree("var s=\"\",n=0,old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){n++;var r={value:n};Object.defineProperty(r,\"done\",{get:function(){s+=\"d\";if(n==2)throw \"E\";return false}});return r},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [...a]=[3];s+=a.length}}catch(e){s+=e}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "ddE/1");
    // nested outer iterator closes on rest failure.
    agree("var s=\"\",n=0,o={},old=Array.prototype[Symbol.iterator];o[Symbol.iterator]=function(){return {next:function(){s+=\"N\";return {value:1,done:false}},return:function(){s+=\"R\";return {}}}};function iter(){return {next:function(){n++;s+=\"n\";if(n==2)throw \"E\";return {value:n,done:false}}}}try{for(var x of o){try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [...a]=[2];s+=a.length}}finally{Array.prototype[Symbol.iterator]=old}}}}catch(e){s+=e}String(s)", "NnnRE");
    // iterator non-object result.
    agree("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){s+=\"n\";return 1},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [...a]=[3];s+=a.length}}catch(e){s+=e.name}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "nTypeError/1");
    // loop break finalizer.
    agree("function f(){var s=\"\";while(true){try{throw [1]}catch([a]){{let [...a]=[3,4];try{s+=a.length;break}finally{s+=\"f\"}}}}return s}String(f())", "2f");
    auto sized = [](int n) {
        std::string s = "try{throw [1]}catch([a]){{let [...a]=[";
        for (int i = 0; i < n; ++i) { if (i) s += ","; s += "true"; }
        return s + "];String(a.length)}}";
    };
    const std::string max_array = sized(255), too_large = sized(256);
    agree(max_array.c_str(), "255");
    // These clash with the destructuring catch parameter itself, so they are a
    // SyntaxError before the bytecode compiler is reached (Phase 747).
    for (const char* source : {
        "try{throw [1]}catch([a]){{var [...a]=[3];a}}",
        "try{throw [1]}catch([a]){let [...a]=[3];a}",
    }) {
        TestPage page; bool refused = false;
        try { page.js.eval_bytecode(source); }
        catch (const std::exception& e) {
            refused = std::string(e.what()).find("Identifier 'a' has already been declared") != std::string::npos;
        }
        assert(refused);
    }
    // Phase 936 added block TDZ and general rest patterns; these former refusals now agree.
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
    throws_ref("try{throw [1]}catch([a]){{let [...a]=[a];a}}");
    throws_ref("try{throw [1]}catch([a]){{let [,...a]=[3,a];a}}");
    throws_ref("try{throw [1]}catch([a]){{a;let [...a]=[3];a}}");
    agree("try{throw [1]}catch([a]){{let [...a]=String(3);a}}", "3");
    agree("try{throw [1]}catch([a]){{let [b,...a]=[3,4];a}}", "4");
    agree("try{throw [1]}catch([a]){{let [...[a]]=[3];a}}", "3");
    agree("try{throw [1]}catch([a]){{let [...a]=[3],b=4;a}}", "3");
    // Phase 1429: array spread literals now compile; >255-element plain array literals stay guarded.
    agree("try{throw [1]}catch([a]){{let [...a]=[...[3]];a}}", "3");
    {
        TestPage page; bool refused = false;
        try { page.js.eval_bytecode(too_large.c_str()); }
        catch (const std::exception& e) {
            refused = std::string(e.what()).find("not supported by the bytecode compiler") != std::string::npos;
        }
        assert(refused);
    }
}
