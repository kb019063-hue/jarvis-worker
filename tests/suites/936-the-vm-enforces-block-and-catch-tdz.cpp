// Phase 936, finding 936: block, function-body, for-head, and catch-parameter TDZ plus function hoisting.
TEST(the_vm_enforces_block_and_catch_tdz) {
    auto agree = [](const char* source, const char* expected) {
        TestPage walked, compiled;
        assert(walked.js.eval(source).to_string() == expected);
        assert(compiled.js.eval_bytecode(source).to_string() == expected);
    };
    auto throws_name = [](const char* source, const char* err_name) {
        {
            TestPage page;
            bool threw = false;
            try { page.js.run(source); }
            catch (const JsThrow& e) {
                threw = e.value.get_property("name").to_string() == err_name;
            }
            assert(threw);
        }
        {
            TestPage page;
            bool threw = false;
            try { page.js.eval_bytecode(source); }
            catch (const JsThrow& e) {
                threw = e.value.get_property("name").to_string() == err_name;
            }
            assert(threw);
        }
    };
    auto refused = [](const char* source) {
        TestPage page;
        bool failed = false;
        try { page.js.eval_bytecode(source); }
        catch (const std::exception& e) {
            failed = std::string(e.what()).find("not supported by the bytecode compiler") != std::string::npos;
        }
        assert(failed);
    };

    // Block TDZ: shadowing globals and outer lexicals, typeof, assignment RHS order, const immutability, loop re-entry.
    agree("var a=1;{try{a}catch(e){e.name};let a=2}", "ReferenceError");
    agree("var a=1;{try{a}catch(e){e.name};let a=2;a}", "2");
    agree("var a=1;var r='';{try{r+=a}catch(e){r+=e.name}let a=2;r+=':'+a}r+=':'+a", "ReferenceError:2:1");
    throws_name("var a=1;{let a=a}", "ReferenceError");
    throws_name("{let {a}=[1].length?{a:a}:{a:1}}", "ReferenceError");
    throws_name("try{{let a=1;{typeof a;let a=2}}}catch(e){throw e}", "ReferenceError");
    agree("try{{let a=1;{typeof a;let a=2}}}catch(e){e.name}", "ReferenceError");
    agree("var s='';function rhs(){s+='r';return 2}{try{x=rhs()}catch(e){s+=e.name}let x=1}s", "rReferenceError");
    agree("var s='';function rhs(){s+='r';return 2}{try{x+=rhs()}catch(e){s+=e.name}let x=1}s", "ReferenceError");
    agree("function f(){try{a=1}catch(e){return e.name}const a=2}f()", "ReferenceError");
    agree("function f(){var s='';for(let i=0;i<2;i++){try{if(i===1){s+=typeof a;continue}}catch(e){s+=e.name}const a=i+1;s+=a}return s}f()", "1ReferenceError2");
    agree("function f(){let a=1;{const a=2;try{a=3}catch(e){return e.name+':'+a}}return a}f()", "TypeError:2");
    agree("function f(){let a=1;{{a=2}let a=3}}try{f()}catch(e){e.name}", "ReferenceError");

    // Function-body TDZ and GC over uninitialized TDZ slots.
    agree("var a=9;function f(){try{return typeof a}catch(e){return e.name}let a=1}f()", "ReferenceError");
    agree("function f(){try{return a}catch(e){return e.name}const [a]=[1]}f()", "ReferenceError");
    agree("function f(){try{return a}catch(e){return e.name}const {a}={a:1}}f()", "ReferenceError");
    agree("function f(){var s='';try{gc();s+=a}catch(e){gc();s+=e.name}let a='ok';gc();return s+':'+a}f()", "ReferenceError:ok");

    // Function hoisting in blocks, function bodies, and script top-level.
    agree("{var r=typeof g;function g(){return 1}function g(){return 2}r+':'+g()}", "function:2");
    agree("function f(){let g=9;{var r=typeof g;function g(){return 1}r=r+':'+g()}return r+':'+g}f()", "function:1:9");
    // Phase 958 implements Annex B.3.3 sloppy block-function hoisting (so sloppy
    // code sees "function" after the block, matching Node 22); strict mode stays
    // block-scoped ("undefined").
    agree("function f(){{{function g(){return 2}}return typeof g}}f()", "function");
    agree("function f(){'use strict';{{function g(){return 2}}return typeof g}}f()", "undefined");
    agree("function f(g){var r=typeof g;function g(){return 1}return r+':'+g()}f(42)", "function:1");
    agree("function f(){var g=9;function g(){return 1}return g}f()", "9");
    agree("function f(){function g(){return 1}var g;return typeof g}f()", "function");
    agree("var r=typeof g;function g(){return 1}r", "function");
    agree("var g=9;function g(){return 1}typeof g", "number");
    agree("function g(){return 1}var g;typeof g", "function");
    agree("1;function g(){return 1}", "1");

    // For-head TDZ and const enforcement.
    agree("var j=9;try{for(let i=j,j=1;false;){}}catch(e){e.name}", "ReferenceError");
    agree("var i=9;try{for(let i=i;false;){}}catch(e){e.name}", "ReferenceError");
    agree("for(let a=1,b=a+2;a<2;a++){b}", "3");
    agree("try{for(const a=3;a<4;a++){}}catch(e){e.name}", "TypeError");

    // Destructuring catch defaults, computed keys, scope separation, getter/TDZ order, IteratorClose, GC.
    agree("try{throw []}catch([a=1]){String(a)}", "1");
    agree("try{throw [[]]}catch([[a=1]]){String(a)}", "1");
    agree("try{throw {}}catch({a=1}){String(a)}", "1");
    agree("try{throw {a:1}}catch({['a']:a}){String(a)}", "1");
    agree("try{throw {a:undefined}}catch({['a']:a=2}){String(a)}", "2");
    throws_name("var a=9;try{throw []}catch([a=a]){a}", "ReferenceError");
    throws_name("try{throw []}catch([a=b,b=1]){a}", "ReferenceError");
    agree("try{throw [1,undefined]}catch([a,b=a+2]){String(b)}", "3");
    throws_name("try{throw {}}catch({[a]:b,a=1}){b}", "ReferenceError");
    agree("try{throw {k:5}}catch({a='k',[a]:b}){String(b)}", "5");
    agree("var x=1;try{throw []}catch([a=x]){let x=2;String(a+':'+x)}", "1:2");
    throws_name("try{throw [1]}catch([a]){try{throw [undefined]}catch([a=a]){a}}", "ReferenceError");
    agree("try{throw [1]}catch([a]){try{throw [undefined]}catch([b=a]){String(b)}}", "1");
    agree("var o={},s='';Object.defineProperty(o,'b',{get:function(){s+='g';return 2}});try{try{throw o}catch({[b]:x,b}){s+='c'}}catch(e){s+=e.name}s", "ReferenceError");
    agree("var o={},s='';Object.defineProperty(o,'a',{get:function(){s+='g';return undefined}});try{try{throw o}catch({a=b,b}){s+='c'}}catch(e){s+=e.name}s", "gReferenceError");
    agree("var s='';var it={};it[Symbol.iterator]=function(){return {next:function(){s+='n';return {value:undefined,done:false}},return:function(){s+='r';return {}}}};try{try{throw it}catch([a=b,b]){s+='body'}}catch(e){s+=':'+e.name}s", "nr:ReferenceError");
    throws_name("var k=function(){throw 'K'};try{throw null}catch({[k()]:a}){'bad'}", "TypeError");
    agree("function g(){gc();return 5}try{throw [undefined,undefined]}catch([a=g(),b=a+2]){a+':'+b}", "5:7");

    // Disassembly includes the checked local opcodes emitted for block TDZ and const.
    {
        JsLexer lexer("{ let x = 1; const y = x; x = 2; x; }");
        JsParser parser(lexer.tokenize_all());
        auto program = parser.parse_program();
        BytecodeCompiler compiler;
        auto fn = compiler.compile(program.get());
        std::ostringstream out;
        fn->chunk.disassemble(out, "tdz");
        const std::string text = out.str();
        assert(text.find("OP_MARK_TDZ") != std::string::npos);
        assert(text.find("OP_INIT_LOCAL") != std::string::npos);
        assert(text.find("OP_INIT_CONST_LOCAL") != std::string::npos);
        assert(text.find("OP_GET_LOCAL_CHECKED") != std::string::npos);
        assert(text.find("OP_SET_LOCAL_CHECKED") != std::string::npos);
    }

    // 8-bit opcode bounds guards refuse >255 entries cleanly instead of truncating.
    auto make_list = [](int n, const std::string& elem) {
        std::string s;
        for (int i = 0; i < n; ++i) {
            if (i) s += ",";
            s += elem;
        }
        return s;
    };
    const std::string big_arr = "[" + make_list(256, "1") + "]";
    const std::string big_call = "function f(){} f(" + make_list(256, "1") + ")";
    const std::string big_new = "function f(){} new f(" + make_list(256, "1") + ")";
    std::string big_obj = "({";
    for (int i = 0; i < 256; ++i) {
        if (i) big_obj += ",";
        big_obj += "p" + std::to_string(i) + ":1";
    }
    big_obj += "})";
    std::string big_tpl = "function t(){return 1} t`";
    for (int i = 0; i < 256; ++i) big_tpl += "${0}";
    big_tpl += "`";

    refused(big_arr.c_str());
    refused(big_call.c_str());
    refused(big_new.c_str());
    refused(big_obj.c_str());
    refused(big_tpl.c_str());
    // Phase 1429: array literal spread and holes compile with OpArrayPush/OpArrayHole/OpArraySpread.
    agree("try{throw [1]}catch([a]){{let [...a]=[...[3]];a}}", "3");
    refused("var x=1;try{throw [2]}catch([x]){eval(\"x\")}");
    // Phase 1410: closures inside object catch compile with upvalues.
    agree("try{throw {a:1}}catch({a}){function f(){return a}f()}", "1");
}
