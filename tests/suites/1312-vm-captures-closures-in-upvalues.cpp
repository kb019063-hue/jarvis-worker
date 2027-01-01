// Phase 1312, finding 1312: the bytecode VM captures enclosing locals in
// upvalue cells and resolves named function expression self-references.
TEST(vm_captures_closures_in_upvalues) {
    auto agree = [](const char* source, const char* expected) {
        TestPage walked, compiled;
        assert(walked.js.eval(source).to_string() == expected);
        assert(compiled.js.eval_bytecode(source).to_string() == expected);
    };
    auto refused = [](const char* source) {
        TestPage page;
        bool failed = false;
        try {
            page.js.eval_bytecode(source);
        } catch (const std::exception& e) {
            failed = std::string(e.what()).find("not supported by the bytecode compiler") != std::string::npos;
        }
        assert(failed);
    };

    // Open and closed upvalues with shared mutable state and independent cells per call.
    agree("function make(){let n=0;return {inc:function(){return ++n;},dec:function(){return --n;},get:function(){return n;}};}var a=make(),b=make();a.inc();a.inc();b.inc();a.dec();a.get()+':'+b.get()", "1:1");
    agree("function outer(){let x=10;return function(){return x;};}var g=outer();gc();g()", "10");
    agree("var saved;{let x=42;saved=function(){return x;};}gc();saved()", "42");
    agree("var fns;function o(){let x=1;fns=[()=>++x,()=>x];}o();gc();fns[0]()+':'+fns[1]()", "2:2");
    agree("function f(){let x=1;let g=()=>x;x=2;let h=()=>{x+=5;return x;};return [g(),h(),g()].join(',');}f()", "2,7,7");

    // Multi-level closure forwarding (read and write, open and closed).
    agree("function a(x){return function(y){return function(z){return x+y+z;};};}a(1)(2)(3)", "6");
    agree("function o(){let x=1;return ()=>{return ()=>{return ()=>{x+=10;return x;};};};}var fn=o()()();gc();fn()+':'+fn()", "11:21");
    agree("function o(){let x=10;{let y=20;return ()=>{let z=30;return ()=>x+y+z;};}}o()()()", "60");

    // TDZ and const enforcement on both open and closed upvalues, including typeof and RHS order.
    agree("function f(){let s='';function g(){return x;}try{g();}catch(e){s+=e.name;}try{let h=()=>typeof x;s+=':'+h();}catch(e){s+=':'+e.name;}let x=7;s+=':'+g();return s;}f()", "ReferenceError:ReferenceError:7");
    agree("var g;{let h=()=>x;try{h();}catch(e){}let x=9;g=h;}g()", "9");
    agree("var g;function f(){let h=()=>x;g=h;throw 'E';let x=2;}try{f();}catch(e){}gc();try{g();}catch(e){e.name}", "ReferenceError");
    agree("var g;function f(){let h=()=>typeof x;g=h;throw 'E';let x=2;}try{f();}catch(e){}gc();try{g();}catch(e){e.name}", "ReferenceError");
    agree("var g;{const c=5;g=function(){c=6;};}try{g();}catch(e){e.name}", "TypeError");
    agree("var s='';function rhs(){s+='r';return 2;}{let f=()=>{x=rhs();};try{f();}catch(e){s+=e.name;}let x=1;}s", "rReferenceError");
    agree("var s='';function rhs(){s+='r';return 2;}{let f=()=>{x+=rhs();};try{f();}catch(e){s+=e.name;}let x=1;}s", "ReferenceError");

    // for-of assignment targeting captured let, const, and TDZ bindings.
    agree("{ let x = 1; function f() { for (x of [4, 5]) {} } f(); x }", "5");
    agree("var g;function o(){let x=1;g=function(){for(x of [2,3]){}};return ()=>x;}var r=o();g();gc();r()", "3");
    agree("var g;function o(){const c=1;g=function(){for(c of [2]){}};}o();try{g();}catch(e){e.name}", "TypeError");
    agree("var g;function o(){g=function(){for(x of [2]){}};throw 'E';let x=1;}try{o();}catch(e){}try{g();}catch(e){e.name}", "ReferenceError");

    // Upvalue closing across break, continue, return, finally, and thrown exceptions.
    agree("function f(){let x=1;var k=0;while(k<2){if(k===1){let y=k*10;var saved=()=>y;break;}k++;}return saved()+':'+x;}f()", "10:1");
    agree("var out=[];var i=0;while(i<3){let y=i*10;out.push(()=>y);i++;continue;}gc();out.map(f=>f()).join(',')", "0,10,20");
    agree("var out;function f(){let x=10;try{return ()=>{x=20;return x;};}finally{out=x;}}var fn=f();out+':'+fn()+':'+out", "10:20:10");
    agree("var g;try{let x=11;g=()=>x;throw 'E';}catch(e){}gc();g()", "11");
    agree("var g;function o(){let x=1;try{g=()=>x;x=2;throw 'E';}catch(e){x=3;throw 'E2';}}try{o();}catch(e){}gc();g()", "3");
    agree("var g;function f(){let x=1;if(true){let y=2;g=()=>x+y;return x;}}f()+':'+g()", "1:3");

    // Distinct open upvalues across re-entrant recursive frames and GC rooting.
    agree("function f(n){let v=n;return function(){return v;};}var a=f(1),b=f(2),c=f(3);gc();a()+':'+b()+':'+c()", "1:2:3");
    agree("function f(n){if(n<=0)return ()=>0;let inner=f(n-1);return ()=>n+inner();}f(4)()", "10");
    agree("function f(n){let x=n;function g(){return x;}var s=g();if(n>0)s+=f(n-1);return s+g();}f(5)", "30");

    // Native bridge callbacks (getters, setters, Array.prototype.map) capturing upvalues.
    agree("function f(){let x=5;var arr=[1,2,3];return arr.map(v=>v+x).join(',');}f()", "6,7,8");
    agree("var o={};function f(){let x=7;Object.defineProperty(o,'v',{get:()=>x,set:v=>{x=v;}});}f();o.v=9;gc();o.v", "9");

    // Pre-allocated hoisted sibling and mutually recursive functions.
    agree("{function even(n){return n===0?true:odd(n-1);}function odd(n){return n===0?false:even(n-1);}even(4)+':'+odd(3)}", "true:true");
    agree("function o(){function f(){return g();}function g(){return 42;}return f();}o()", "42");
    agree("{function f(){return typeof f;}f()}", "function");

    // Named function expression self-references (open, forwarded, sloppy write no-op).
    agree("var f=function self(n){return n<=1?1:n*self(n-1);};var g=f;f=null;g(5)", "120");
    agree("function o(){var f=function self(){return ()=>self;};return typeof f()();}o()", "function");
    agree("var f=function self(){var r=(self=123);return r+':'+typeof self;};f()", "123:function");
    agree("var f=function self(){return [()=>(self=99),()=>typeof self];};var p=f();p[0]()+':'+p[1]()", "99:function");
    agree("var f=function self(){var a=(self+=1);var b=(self++);return typeof self;};f()", "function");

    // Disassembly includes the six new closure/upvalue opcodes.
    {
        JsLexer lexer("function o(){var v=1;{let x=1;function g(){v=2;x=2;return v+x;}return g;}}");
        JsParser parser(lexer.tokenize_all());
        auto program = parser.parse_program();
        BytecodeCompiler compiler;
        auto fn = compiler.compile(program.get());
        assert(!fn->sub_functions.empty());
        std::ostringstream o_out;
        fn->sub_functions[0]->chunk.disassemble(o_out, "o");
        const std::string o_dis = o_out.str();
        assert(o_dis.find("OP_CLOSURE") != std::string::npos);
        assert(o_dis.find("OP_CLOSE_UPVALUES") != std::string::npos);
        assert(!fn->sub_functions[0]->sub_functions.empty());
        std::ostringstream g_out;
        fn->sub_functions[0]->sub_functions[0]->chunk.disassemble(g_out, "g");
        const std::string g_dis = g_out.str();
        assert(g_dis.find("OP_GET_UPVALUE") != std::string::npos);
        assert(g_dis.find("OP_SET_UPVALUE") != std::string::npos);
        assert(g_dis.find("OP_GET_UPVALUE_CHECKED") != std::string::npos);
        assert(g_dis.find("OP_SET_UPVALUE_CHECKED") != std::string::npos);
    }

    // Phase 1410 enabled closures inside catch and finally.
    agree("try{throw 3}catch(e){function f(){return e}f()}", "3");
    agree("try{}finally{let x=2;var f=function(){return x};f()}", "undefined");
    // Phase 1593 enabled per-iteration for(let) closures and strict NFE writes.
    agree("var fs=[];for(let i=0;i<3;i++){fs.push(()=>i);}fs.map(f=>f()).join(',')", "0,1,2");
    agree("var f = function self() { 'use strict'; try { self = 1; } catch (e) { return e.name; } }; f()", "TypeError");
    // Phase 1771 enabled closures inside `with`.
    agree("with ({x:1}) { (() => x)(); }", "1");
    // Retained boundary refusal (async generator).
    refused("async function* g() {}");
}
