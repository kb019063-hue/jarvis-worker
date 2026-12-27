// Phase 1410, finding 1410: functions and closures inside catch and finally compile with upvalues.
TEST(vm_catch_and_finally_closures) {
    auto agree = [](const char* source, const char* expected) {
        TestPage walked;
        TestPage compiled;
        const std::string w = walked.js.eval(source).to_string();
        const std::string c = compiled.js.eval_bytecode(source).to_string();
        assert(w == expected);
        assert(c == expected);
    };

    // Former REFUSES entries now agree with the tree-walker and Node.
    agree("try{throw 3}catch(e){function f(){return e}f()}", "3");
    agree("try{throw {a:1}}catch({a}){function f(){return a}f()}", "1");
    agree("try{}finally{let x=2;var f=function(){return x};f()}", "undefined");

    // Simple, array, object, default, and rest catch bindings captured and escaping.
    agree("try{throw [5,6]}catch([a,b]){function f(){return a+b}f()}", "11");
    agree("try{throw [5]}catch([a,b=9]){function f(){return a+b}f()}", "14");
    agree("try{throw {a:1}}catch({a,b=2}){function f(){return a*10+b}f()}", "12");
    agree("var g;try{throw {a:1,b:2,c:3}}catch({a,...r}){g=function(){return a+r.b+r.c}}g()", "6");
    agree("var g;try{throw 7}catch(e){g=function(){return e}}g()", "7");
    agree("var g;try{throw {a:11}}catch({a}){g=function(){return a}}g()", "11");
    agree("var g;try{throw [12]}catch([a]){g=function(){return a}}g()", "12");

    // Shared cell mutation and closing across throw, return, break, and continue.
    agree("var r,w;try{throw 1}catch(e){r=function(){return e};w=function(v){e=v};w(9)}r()", "9");
    agree("var r,w;try{throw 1}catch(e){r=function(){return e};w=function(v){e=v}}w(15);r()", "15");
    agree("var g;try{try{throw 42}catch(e){g=function(){return e};throw 'x'}}catch(z){}g()", "42");
    agree("var g;try{try{throw {v:9}}catch({v}){g=function(){return v};throw 'x'}}catch(z){}g()", "9");
    agree("function h(){try{throw 22}catch(e){return function(){return e}}}h()()", "22");
    agree("function h(){try{throw {k:23}}catch({k}){return function(){return k}}}h()()", "23");
    agree("var g;while(true){try{throw 31}catch(e){g=function(){return e};break}}g()", "31");
    agree("var arr=[];for(var i=0;i<3;i++){try{throw i}catch(e){arr.push(function(){return e});continue}}arr[0]()*100+arr[1]()*10+arr[2]()", "12");
    agree("var g;try{throw 5}catch(e){g=function(){return e};e=6}finally{g()}", "6");

    // Finalizer closures on normal, exception, return, and per-iteration paths.
    agree("var g;try{}finally{let x=3;g=function(){return x}}g()", "3");
    agree("var g;try{try{throw 'boom'}finally{let x=5;g=function(){return x}}}catch(z){g()}", "5");
    agree("var g;function h(){try{return 99}finally{let x=7;g=function(){return x}}}h()+g()", "106");
    agree("var arr=[];for(var i=0;i<3;i++){try{}finally{let z=i+5;arr.push(function(){return z})}}arr[0]()*100+arr[1]()*10+arr[2]()", "567");
    agree("var g;try{try{throw 10}catch(e){try{throw 20}finally{g=function(){return e}}}}catch(z){}g()", "10");

    // Inlined finalizers preserve `is_captured` on outer block/loop locals.
    agree("var g;{let x=1;while(true){try{break}finally{g=function(){return x}}}x=88}g()", "88");
    agree("var g;{let x=1;for(var i=0;i<1;i++){try{continue}finally{g=function(){return x}}}x=99}g()", "99");
    agree("var g;function h(){{let x=1;try{return 0}finally{g=function(){return x}}}}h();gc();g()", "1");
    agree("var g;{let x={v:7};switch(1){case 1:try{break}finally{g=function(){let t={v:2};gc();return x.v}}}}gc();g()", "7");
    agree("var arr=[];for(var i=0;i<2;i++){let y=i+10;try{if(i===0)continue;break}finally{arr.push(function(){return y})}}arr[0]()*100+arr[1]()", "1011");
    agree("var g1,g2;{let x=5;while(true){try{throw 1}catch(e){g1=function(){return x+e};break}finally{g2=function(){return x}}}x=50}gc();g1()*100+g2()", "5150");

    // TDZ, Annex B hoisting, named function expressions, and GC rooting.
    agree("var g;try{throw 1}catch(e){g=function(){return x};try{g()}catch(err){var bad=err.name};let x=3}bad+','+g()", "ReferenceError,3");
    agree("var g;try{}finally{g=function(){return x};try{g()}catch(err){var bad=err.name};let x=4}bad+','+g()", "ReferenceError,4");
    agree("try{throw 3}catch(e){function f(){return e}}f()", "3");
    agree("function h(){try{throw 8}catch(e){function f(){return e}}return f()}h()", "8");
    agree("var r;try{throw 5}catch(n){r=(function fact(k){return k<=1?1:k*fact(k-1)})(n)}r", "120");
    agree("var r;try{}finally{r=(function fact(k){fact=999;return k<=1?1:k*fact(k-1)})(4)}r", "24");
    agree("var g;try{throw {v:7}}catch(e){g=function(){let t={v:2};gc();return e.v}}gc();g()", "7");
    agree("var g;try{}finally{let o={v:9};g=function(){let t={v:2};gc();return o.v}}gc();g()", "9");

    // Confirm OpCloseUpvalues is emitted when an inlined finalizer captures an outer block local.
    {
        TestPage page;
        const char* src = "var g;{let x=1;while(true){try{break}finally{g=function(){return x}}}x=88}g()";
        auto fn = page.js.compile_to_bytecode(src);
        assert(fn);
        std::ostringstream out;
        fn->chunk.disassemble(out, "script");
        assert(out.str().find("OP_CLOSE_UPVALUES") != std::string::npos);
    }
}
