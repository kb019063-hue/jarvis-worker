// Phase 678: safe first-statement const shadows of array catch bindings.
TEST(the_bytecode_vm_enforces_const_catch_shadows) {
    auto agree = [](const char* source, const char* expected) {
        { TestPage page; assert(page.js.eval(source).to_string() == expected); }
        { TestPage page; assert(page.js.eval_bytecode(source).to_string() == expected); }
    };
    // const plain read and outer restored.
    agree("var s=\"\";try{throw [1]}catch([a]){{const a=3;s+=a}s+=\"/\"+a}String(s)", "3/1");
    // const plain simple assignment.
    agree("var s=\"\";try{throw [1]}catch([a]){{const a=3;try{a=4}catch(e){s+=e.name}s+=\"/\"+a}s+=\"/\"+a}String(s)", "TypeError/3/1");
    // const plain compound.
    agree("var s=\"\";try{throw [1]}catch([a]){{const a=3;try{a+=4}catch(e){s+=e.name}s+=\"/\"+a}s+=\"/\"+a}String(s)", "TypeError/3/1");
    // const postfix.
    agree("var s=\"\";try{throw [1]}catch([a]){{const a=3;try{a++}catch(e){s+=e.name}s+=\"/\"+a}s+=\"/\"+a}String(s)", "TypeError/3/1");
    // const prefix.
    agree("var s=\"\";try{throw [1]}catch([a]){{const a=3;try{++a}catch(e){s+=e.name}s+=\"/\"+a}s+=\"/\"+a}String(s)", "TypeError/3/1");
    // assignment rhs evaluated first.
    agree("var s=\"\";function rhs(){s+=\"r\";return 4}try{throw [1]}catch([a]){{const a=3;try{a=rhs()}catch(e){s+=e.name}}s+=\"/\"+a}String(s)", "rTypeError/1");
    // compound rhs evaluated first.
    agree("var s=\"\";function rhs(){s+=\"r\";return 4}try{throw [1]}catch([a]){{const a=3;try{a+=rhs()}catch(e){s+=e.name}}s+=\"/\"+a}String(s)", "rTypeError/1");
    // array const write.
    agree("var s=\"\";try{throw [1]}catch([a]){{const [a]=[3];try{a=4}catch(e){s+=e.name}s+=\"/\"+a}s+=\"/\"+a}String(s)", "TypeError/3/1");
    // elided array const write.
    agree("var s=\"\";try{throw [1]}catch([a]){{const [,a]=[3,4];try{a=5}catch(e){s+=e.name}s+=\"/\"+a}s+=\"/\"+a}String(s)", "TypeError/4/1");
    // rest const write.
    agree("var s=\"\";try{throw [1]}catch([a]){{const [...a]=[3,4];try{a=4}catch(e){s+=e.name}s+=\"/\"+a.length}s+=\"/\"+a}String(s)", "TypeError/2/1");
    // const rest contents mutable.
    agree("var s=\"\";try{throw [1]}catch([a]){{const [,...a]=[2,3];a.push(4);s+=a.join(\":\")}s+=\"/\"+a}String(s)", "3:4/1");
    // empty array binding.
    agree("var s=\"\";try{throw [1]}catch([a]){{const [a]=[];s+=String(a)}s+=\"/\"+a}String(s)", "undefined/1");
    // nested let replaces const shadow.
    agree("var s=\"\";try{throw [1]}catch([a]){{const a=3;{let a=4;a++;s+=a}s+=\"/\"+a}s+=\"/\"+a}String(s)", "5/3/1");
    // outer mutable after const.
    agree("var s=\"\";try{throw [1]}catch([a]){{const a=3;s+=a}a=4;s+=\"/\"+a}String(s)", "3/4");
    // slot reuse let after const.
    agree("var s=\"\";try{throw [1]}catch([a]){{const a=3;s+=a}{let a=4;a=5;s+=\"/\"+a}s+=\"/\"+a}String(s)", "3/5/1");
    // slot reuse const after let.
    agree("var s=\"\";try{throw [1]}catch([a]){{let a=3;a=4;s+=a}{const a=5;try{a=6}catch(e){s+=\"/\"+e.name}}s+=\"/\"+a}String(s)", "4/TypeError/1");
    // loop repeated const.
    agree("var s=\"\",n=0;try{throw [1]}catch([a]){while(n++<3){const a=3;try{a=4}catch(e){s+=e.name}}s+=\"/\"+a}String(s)", "TypeErrorTypeErrorTypeError/1");
    // nested catches.
    agree("var s=\"\";try{throw [1]}catch([a]){try{throw [2]}catch([a]){{const a=3;s+=a}s+=\"/\"+a}s+=\"/\"+a}String(s)", "3/2/1");
    // return inner const.
    agree("function f(){try{throw [1]}catch([a]){{const a=3;return a}}}String(f())", "3");
    // break after const.
    agree("function f(){var s=\"\";while(true){try{throw [1]}catch([a]){{const a=3;s+=a;break}}}return s}String(f())", "3");
    // continue after const.
    agree("function f(){var n=0,s=\"\";while(n++<3){try{throw [1]}catch([a]){{const a=3;s+=a;continue}}}return s}String(f())", "333");
    // array const protocol close.
    agree("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){s+=\"n\";return {value:9,done:false}},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{const [,a]=[3,4];s+=a;try{a=2}catch(e){s+=e.name}}}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "nnr9TypeError/1");
    // rest const protocol gc.
    agree("var n=0,old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){gc();n++;return {value:{v:n},done:n>2}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{const [...a]=[3,4];gc();var s=a[0].v+\"/\"+a[1].v;try{a=0}catch(e){s+=\"/\"+e.name}}}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "1/2/TypeError/1");
    // iterator throws before initialization.
    agree("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){s+=\"n\";throw \"E\"},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{const [a]=[3];s+=a}}catch(e){s+=e}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "nE/1");
    // The original uncaught refusals throw in both raw engines. eval_ast
    // reports uncaught script errors to the host and returns undefined, so
    // the oracle uses caught equivalents rather than hiding that distinction.
    for (const char* source : {
        "try{throw [1]}catch([a]){{const a=3;a=4}}",
        "try{throw [1]}catch([a]){{const [a]=[3];a=4}}",
        "try{throw [1]}catch([a]){{const [,a]=[3,4];a=5}}",
        "try{throw [1]}catch([a]){{const [...a]=[3];a=4}}",
    }) {
        {
            TestPage page; bool threw = false;
            try { page.js.run(source); }
            catch (const JsThrow& e) { threw = e.value.get_property("name").to_string() == "TypeError"; }
            assert(threw);
        }
        {
            TestPage page; bool threw = false;
            try { page.js.eval_bytecode(source); }
            catch (const JsThrow& e) { threw = e.value.get_property("name").to_string() == "TypeError"; }
            assert(threw);
        }
    }
    // A `const` of the catch parameter's own name is a SyntaxError before the
    // bytecode compiler is reached (Phase 747).
    {
        TestPage page; bool refused = false;
        try { page.js.eval_bytecode("try{throw [1]}catch([a]){const a=3;a}"); }
        catch (const std::exception& e) {
            refused = std::string(e.what()).find("Identifier 'a' has already been declared") !=
                      std::string::npos;
        }
        assert(refused);
    }
    // Phase 936 added block/switch const TDZ and general destructuring; these now agree.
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
    throws_ref("try{throw [1]}catch([a]){{const a=a;a}}");
    throws_ref("try{throw [1]}catch([a]){{a;const a=3;a}}");
    throws_ref("try{throw [1]}catch([a]){{const [a]=[a];a}}");
    throws_ref("try{throw [1]}catch([a]){{const [,a=a]=[3];a}}");
    throws_ref("try{throw [1]}catch([a]){{const [...a]=[a];a}}");
    agree("try{throw [1]}catch([a]){{const a=String(3);a}}", "3");
    agree("try{throw [1]}catch([a]){{const [a,b]=[3,4];a}}", "3");
    agree("try{throw [1]}catch([a]){{const [[a]]=[[3]];a}}", "3");
    agree("try{throw [1]}catch([a]){{const a=3,b=4;a}}", "3");
    agree("try{throw [1]}catch([a]){switch(2){case 1:let x=3;case 2:{const a=3;a}}}", "3");
    agree("try{throw [1]}catch([a]){{const [...a]=String(3);a}}", "3");
}
