// Phase 650, finding 650: switch case lexicals, TDZ/const enforcement, function hoisting, and jump unwinding.
TEST(the_bytecode_vm_handles_switch_case_lexicals_const_and_hoisting) {
    auto agree = [](const char* source, const char* expected) {
        TestPage walked, compiled;
        assert(walked.js.eval(source).to_string() == expected);
        assert(compiled.js.eval_bytecode(source).to_string() == expected);
    };

    // Six previously refused switch-lexical jump cases now agree.
    agree("function f(){let a=9;while(true){try{switch(2){case 1:let x=3;case 2:return 1}}finally{break}}let z=4;return a+z}String(f())", "13");
    agree("function f(){let a=9;switch(2){case 1:let x=3;case 2:while(true){try{throw 1}finally{break}}}let z=4;return a+z}f()", "13");
    agree("function f(){let a=9,n=0;while(n++<2){try{throw 1}finally{switch(2){case 1:let x=3;case 2:continue}}}let z=4;return a+z}f()", "13");
    agree("function f(){switch(2){case 1:let x=3;case 2:try{throw 1}catch(e){break}}}f()", "undefined");
    agree("function f(){for(var i=0;i<2;i++){try{throw 1}catch(e){switch(2){case 1:let x=3;case 2:continue}}}}f()", "undefined");
    agree("function f(){switch(2){case 1:let x=3;case 2:try{break}finally{}}}f()", "undefined");

    // Switch case lexicals and TDZ across reads, typeof, writes, updates, destructuring, and loop re-entry.
    agree("var a=9;function f(){try{switch(1){case a:return 1;case 2:let a=1}}catch(e){return e.name}}f()", "ReferenceError");
    agree("var a=9;function f(){try{switch(1){case typeof a:return 1;case 2:let a=1}}catch(e){return e.name}}f()", "ReferenceError");
    agree("function f(){try{switch(2){case 1:let a=1;case 2:return a}}catch(e){return e.name}}f()", "ReferenceError");
    agree("function f(){try{switch(2){case 1:const a=1;case 2:return typeof a}}catch(e){return e.name}}f()", "ReferenceError");
    agree("var s='';function rhs(){s+='r';return 2}function f(){switch(2){case 1:let x=1;case 2:try{x=rhs()}catch(e){s+=e.name}}}f();s", "rReferenceError");
    agree("var s='';function rhs(){s+='r';return 2}function f(){switch(2){case 1:let x=1;case 2:try{x+=rhs()}catch(e){s+=e.name}}}f();s", "ReferenceError");
    agree("function f(){try{switch(2){case 1:let x=1;case 2:x++}}catch(e){return e.name}}f()", "ReferenceError");
    agree("function f(){try{switch(1){case 1:let a=a}}catch(e){return e.name}}f()", "ReferenceError");
    agree("function f(){try{switch(1){case 1:let [a=a]=[]}}catch(e){return e.name}}f()", "ReferenceError");
    agree("function f(){try{switch(1){case 1:let [a=b,b=1]=[]}}catch(e){return e.name}}f()", "ReferenceError");
    agree("function f(){switch(1){case 1:let [a,b=a]=[3];return a+b}}f()", "6");
    // Two names from one destructuring pattern share one scope, so these are a
    // SyntaxError at parse time rather than a repeat assignment (Phase 747).
    for (const char* duplicate : {
             "function f(){switch(1){case 1:let [a,a]=[1,2];return a}}f()",
             "function f(){switch(1){case 1:const [a,a]=[1,2];return a}}f()",
         }) {
        TestPage page;
        bool refused = false;
        try { page.js.eval_bytecode(duplicate); }
        catch (const std::exception& e) {
            refused = std::string(e.what()).find("Identifier 'a' has already been declared") !=
                      std::string::npos;
        }
        assert(refused);
    }
    agree("function f(){let r=0;for(let k=1;k>=0;k--){try{switch(k){case 1:let x=10;r+=x;break;case 0:r+=x}}catch(e){r+=100}}return r}f()", "110");
    agree("function f(){switch(1){case 1:let a=1;case 2:{let a=2;return a}}}f()", "2");
    agree("function f(){switch(2){case 1:let a=1;case 2:{let a=2}try{return a}catch(e){return e.name}}}f()", "ReferenceError");

    // const immutability across switches, blocks, destructuring, for(const ...), and slot reuse.
    agree("function f(){const a=1;try{a=2}catch(e){return e.name}}f()", "TypeError");
    agree("function f(){const a=1;try{a+=2}catch(e){return e.name}}f()", "TypeError");
    agree("function f(){const a=1;try{a++}catch(e){return e.name}}f()", "TypeError");
    agree("function f(){const a=1;try{++a}catch(e){return e.name}}f()", "TypeError");
    agree("var s='';function rhs(){s+='r';return 2}function f(){const a=1;try{a=rhs()}catch(e){s+=e.name}}f();s", "rTypeError");
    agree("var s='';function rhs(){s+='r';return 2}function f(){const a=1;try{a+=rhs()}catch(e){s+=e.name}}f();s", "rTypeError");
    agree("function f(){const [a,...r]=[1,2,3];try{r=[]}catch(e){return e.name}}f()", "TypeError");
    agree("function f(){try{for(const i=0;i<2;i++){}}catch(e){return e.name}}f()", "TypeError");
    agree("function f(){let s='';for(let i=0;i<2;i++){const k=i;s+=k;try{if(i===1)k=9}catch(e){s+=e.name}}return s}f()", "01TypeError");
    agree("function f(){switch(1){case 1:const a=1;try{a=2}catch(e){return e.name}}}f()", "TypeError");
    agree("function f(){switch(2){case 1:const a=1;case 2:try{a=2}catch(e){return e.name}}}f()", "ReferenceError");
    agree("switch(1){case 1:const a=1;try{a=2}catch(e){e.name}}", "TypeError");
    agree("function f(){{const a=1}{let b=2;b=3;return b}}f()", "3");

    // Switch function hoisting, ordering, mutability, and outer scope isolation.
    agree("function f(){switch(2){case 1:function g(){return 1}case 2:function g(){return 2}return g()}}f()", "2");
    agree("function f(){switch(1){case g():return 9;case 2:function g(){return 1}}return 0}f()", "9");
    agree("function f(){switch(2){case 1:function g(){return 1}case 2:g=42;return g}}f()", "42");
    agree("function f(g){switch(2){case 1:function g(){return 1}case 2:break}return g()}f(function(){return 9})", "9");
    agree("function f(){var g=9;switch(2){case 1:function g(){return 1}case 2:return g()+':'+typeof g}}f()", "1:function");
    agree("function f(){var g=9;switch(2){case 1:function g(){return 1}case 2:g()}return g}f()", "9");
    agree("switch(1/2){case 1:function g(){return 1}}typeof g", "undefined");
    agree("switch(2){case 1:function g(){return 1}case 2:g()}", "1");
    agree("function f(){switch(2){case 1:{function g(){return 1}}case 2:return typeof g}}f()", "undefined");
    // A `const` in one case and a function declaration in another are both
    // lexical in the switch's one scope, so this is a SyntaxError (Phase 747).
    {
        TestPage page;
        bool refused = false;
        try { page.js.eval_bytecode("function f(){switch(2){case 1:const x=1;case 2:function x(){return 2}return typeof x}}f()"); }
        catch (const std::exception& e) {
            refused = std::string(e.what()).find("Identifier 'x' has already been declared") !=
                      std::string::npos;
        }
        assert(refused);
    }

    // Jump unwinding across switches with case lexicals, iterators, handlers, nested switches, and GC.
    agree("function f(){let out='';switch(2){case 1:let x=1;case 2:try{break}finally{out+='a';try{out+=x}catch(e){out+=e.name}}}return out}f()", "aReferenceError");
    agree("function f(){let a=9,s='';for(let i=0;i<2;i++){try{switch(i){case 0:let x=10;s+=x;break;case 1:s+='c';continue}s+='.'}finally{s+='f'+i}}return s+':'+a}f()", "10.f0cf1:9");
    agree("function f(){let s=0;for(var x of [1,2,3]){try{switch(x){case 1:let a=10;s+=a;continue;case 2:let b=20;s+=b;break;case 3:throw 9}s+=100}catch(e){s+=e;break}finally{s+=1}}return s}f()", "142");
    agree("function f(){let a=9,s='';while(true){try{try{switch(2){case 1:let x=3;case 2:return 1}}finally{s+='i';switch(2){case 1:let y=7;case 2:break}}}finally{s+='o';break}}let z=4;return s+':'+(a+z)}f()", "io:13");
    agree("function f(){let a=9,n=0;while(n++<2){try{switch(2){case 1:let x=3;case 2:return 1}}finally{switch(2){case 1:let y=7;case 2:continue}}}let z=4;return a+z}f()", "13");
    agree("function f(){let s='';for(var v of [1,2,3]){try{switch(v){case 1:let x=10;s+=x;continue;case 2:let y=20;s+=y;break;case 3:return s+'!'}}finally{s+='f'}s+='.'}return s}f()", "10f20f.!");
    agree("var keep={v:11};function f(){for(var i=0;i<25;i++){try{switch(i%3){case 0:let a={x:i};gc();continue;case 1:let b={y:i};gc();break;case 2:function g(){return keep.v}gc();if(i===23)return g()+i}}finally{gc()}}}f()", "34");

    // Uncaught ReferenceError and TypeError propagate cleanly from VM execution.
    for (const auto& [source, expected_prefix] : std::vector<std::pair<const char*, const char*>>{
             {"function f(){switch(2){case 1:let x=1;case 2:return x}}f()", "ReferenceError"},
             {"function f(){const a=1;a=2}f()", "TypeError"},
             {"function f(){for(const i=0;i<2;i++){}}f()", "TypeError"},
         }) {
        TestPage page;
        bool threw = false;
        try { page.js.eval_bytecode(source); }
        catch (const JsThrow& e) {
            threw = e.value.to_string().rfind(expected_prefix, 0) == 0;
        }
        assert(threw);
    }

    // Checked local opcodes sanitize control bytes in bytecode disassembly.
    {
        using namespace litebird;
        const std::string bad = "v\x1b]0;X\x07Z";
        const std::string clean = "v\xef\xbf\xbd]0;X\xef\xbf\xbdZ";
        Chunk chunk;
        const auto idx = chunk.add_constant(JsValue::make_string(bad));
        for (const auto op : {OpCode::OpGetLocalChecked, OpCode::OpSetLocalChecked}) {
            chunk.write_opcode(op, 1);
            chunk.write(3, 1);
            chunk.write(static_cast<uint8_t>(idx), 1);
        }
        std::ostringstream out;
        chunk.disassemble(out, "checked");
        const std::string text = out.str();
        assert(text.find('\x1b') == std::string::npos);
        assert(text.find("OP_GET_LOCAL_CHECKED slot=3 '" + clean + "'") != std::string::npos);
        assert(text.find("OP_SET_LOCAL_CHECKED slot=3 '" + clean + "'") != std::string::npos);
    }

    // Catch-array shadows and switch functions in catch/finally now agree; constant limit remains refused.
    agree("try{throw [1]}catch([a]){switch(2){case 1:let x=3;case 2:{let a=3;a}}}", "3");
    agree("function f(){try{throw [1]}catch([a]){while(true){try{switch(2){case 1:1;case 2:return 1}}finally{{let [a]=[3];break}}}}}f()", "undefined");
    agree("try{}finally{switch(1){case 1:function g(){}}}", "undefined");
    agree("try{throw 1}catch(e){switch(1){case 1:function g(){}}}", "undefined");
    std::string too_many = "function f(){switch(1){case 1:let z=1;var s=";
    for (int i = 0; i < 260; ++i) {
        if (i) too_many += "+";
        too_many += "'s" + std::to_string(i) + "'";
    }
    too_many += ";return z}}f()";
    for (const char* source : {
        too_many.c_str(),
    }) {
        TestPage page;
        bool refused = false;
        try { page.js.eval_bytecode(source); }
        catch (const std::exception& e) {
            const std::string msg = e.what();
            refused = msg.find("not supported by the bytecode compiler") != std::string::npos ||
                      msg.find("Too many constants in one chunk") != std::string::npos;
        }
        assert(refused);
    }
}
