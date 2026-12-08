// Phase 634: one safe array-destructuring shadow of a catch binding.
TEST(the_bytecode_vm_destructures_a_nested_catch_shadow) {
    auto agree = [](const char* source, const char* expected) {
        {
            TestPage walked;
            assert(walked.js.eval(source).to_string() == expected);
        }
        {
            TestPage compiled;
            assert(compiled.js.eval_bytecode(source).to_string() == expected);
        }
    };
    // original refusal.
    agree("try{throw [1]}catch([a]){{let [a]=[3];a}}", "3");
    // outer binding restored.
    agree("var s=\"\";try{throw [1]}catch([a]){{let [a]=[3];s+=a}s+=\"/\"+a}String(s)", "3/1");
    // empty array binds undefined.
    agree("var s=\"\";try{throw [1]}catch([a]){{let [a]=[];s+=String(a)}s+=\"/\"+a}String(s)", "undefined/1");
    // surplus elements.
    agree("var s=\"\";try{throw [1]}catch([a]){{let [a]=[3,4];s+=a}s+=a}String(s)", "31");
    // string element.
    agree("var s=\"\";try{throw [1]}catch([a]){{let [a]=[\"x\"];s+=a}s+=a}String(s)", "x1");
    // boolean and null.
    agree("var s=\"\";try{throw [1]}catch([a]){{let [a]=[false,null];s+=a}s+=a}String(s)", "false1");
    // assigned shadow.
    agree("var s=\"\";try{throw [1]}catch([a]){{let [a]=[3];a=4;s+=a}s+=a}String(s)", "41");
    // nested shadows.
    agree("var s=\"\";try{throw [1]}catch([a]){{let [a]=[3];s+=a;{let [a]=[4];s+=a}s+=a}s+=a}String(s)", "3431");
    // two catch names.
    agree("var s=\"\";try{throw [1,2]}catch([a,b]){{let [a]=[3];s+=a+b}{let [b]=[4];s+=a+b}s+=a+b}String(s)", "553");
    // nested catch.
    agree("var s=\"\";try{throw [1]}catch([a]){try{throw [2]}catch([a]){{let [a]=[3];s+=a}s+=a}s+=a}String(s)", "321");
    // if block.
    agree("var s=\"\";try{throw [1]}catch([a]){if(true){let [a]=[3];s+=a}s+=a}String(s)", "31");
    // if false.
    agree("var s=\"\";try{throw [1]}catch([a]){if(false){let [a]=[3];s+=a}s+=a}String(s)", "1");
    // repeated in while.
    agree("var n=0,s=\"\";try{throw [1]}catch([a]){while(n++<3){let [a]=[3];s+=a}s+=a}String(s)", "3331");
    // for of enclosing.
    agree("var s=\"\";try{throw [1]}catch([a]){for(var k of [1,2]){let [a]=[3];s+=a}s+=a}String(s)", "331");
    // nested try and finalizer.
    agree("var s=\"\";try{throw [1]}catch([a]){try{let [a]=[3];s+=a}finally{s+=a}}String(s)", "31");
    // return from shadow.
    agree("function f(){try{throw [1]}catch([a]){{let [a]=[3];return a}}}String(f())", "3");
    // return and finalizer.
    agree("var s=\"\";function f(){try{throw [1]}catch([a]){{let [a]=[3];return a}}finally{s+=\"f\"}}String(f()+\"/\"+s)", "3/f");
    // object catch binding rooted.
    agree("function f(){let x={v:7};try{throw [{v:1}]}catch([a]){{let [a]=[3];gc()}gc();return a.v+x.v}}String(f())", "8");
    // catch break cleans inner slot.
    agree("function f(){var s=\"\";while(true){try{throw [1]}catch([a]){{let [a]=[3];s+=a;break}}}return s}String(f())", "3");
    // catch continue cleans inner slot.
    agree("function f(){var n=0,s=\"\";while(n++<3){try{throw [1]}catch([a]){{let [a]=[3];s+=a;continue}}}return s}String(f())", "333");
    // catch break closes for of.
    agree("function f(){var s=\"\";for(var x of [1,2]){try{throw [1]}catch([a]){{let [a]=[3];s+=a;break}}}return s}String(f())", "3");
    // custom iterator and early close.
    agree("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){s+=\"i\";return {next:function(){s+=\"n\";return {value:9,done:false}},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [a]=[3];s+=a}}finally{Array.prototype[Symbol.iterator]=old}s+=a}String(s)", "inr91");
    // iterator next throws.
    agree("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){s+=\"i\";return {next:function(){s+=\"n\";throw \"E\"},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [a]=[3];s+=a}}catch(e){s+=e}finally{Array.prototype[Symbol.iterator]=old}s+=a}String(s)", "inE1");
    // iterator close throws.
    agree("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){s+=\"i\";return {next:function(){s+=\"n\";return {value:9,done:false}},return:function(){s+=\"r\";throw \"E\"}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [a]=[3];s+=a}}catch(e){s+=e}finally{Array.prototype[Symbol.iterator]=old}s+=a}String(s)", "inrE1");
    // iterator step GC.
    agree("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){s+=\"i\";return {next:function(){gc();s+=\"n\";return {value:{v:9},done:false}},return:function(){gc();s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [a]=[3];gc();s+=a.v}}finally{Array.prototype[Symbol.iterator]=old}s+=a}String(s)", "inr91");
    // The array count opcode holds one byte: 255 is valid, 256 refuses.
    auto sized = [](int n) {
        std::string source = "try{throw [1]}catch([a]){{let [a]=[";
        for (int i = 0; i < n; ++i) { if (i) source += ","; source += "true"; }
        return source + "];String(a)}}";
    };
    const std::string max_array = sized(255);
    agree(max_array.c_str(), "true");
    const std::string too_large = sized(256);
    // These clash with the destructuring catch parameter itself, so they are a
    // SyntaxError before the bytecode compiler is reached (Phase 747).
    for (const char* source : {
        "try{throw [1]}catch([a]){{var [a]=[3];a}}",
        "try{throw [1]}catch([a]){let [a]=[3];a}",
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
    // Phase 936 enabled general block lexicals/TDZ/multi-binding patterns; these now agree.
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
    throws_ref("try{throw [1]}catch([a]){{let [a]=[a];a}}");
    throws_ref("try{throw [1]}catch([a]){{let [a=a]=[];a}}");
    throws_ref("try{throw [1]}catch([a]){{let [a]=a;a}}");
    throws_ref("try{throw [1]}catch([a]){{a;let [a]=[3];a}}");
    agree("try{throw [1]}catch([a]){{let [a]=[String(3)];a}}", "3");
    agree("try{throw [1]}catch([a]){{let [[a]]=[[3]];a}}", "3");
    agree("try{throw [1]}catch([a]){{let [a,b]=[3,4];a}}", "3");
    agree("try{throw [1]}catch([a]){{let [a]=[3],b=4;a}}", "3");
    agree("try{throw [1]}catch([a]){switch(2){case 1:let x=3;case 2:{let [a]=[3];a}}}", "3");
    // Array spread literals and >255-element array literals stay guarded.
    for (const char* source : {
        "try{throw [1]}catch([a]){{let [a]=[...[3]];a}}",
        too_large.c_str(),
    }) {
        TestPage page;
        bool refused = false;
        try { page.js.eval_bytecode(source); }
        catch (const std::exception& e) {
            refused = std::string(e.what()).find("not supported by the bytecode compiler") != std::string::npos;
        }
        assert(refused);
    }
}
