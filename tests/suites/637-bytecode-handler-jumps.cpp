// Phase 637, finding 637: break and continue across live handlers and nested inlined finalizers.
TEST(the_bytecode_vm_jumps_across_live_handlers) {
    auto agree = [](const char* source, const char* expected) {
        TestPage walked, compiled;
        assert(walked.js.eval(source).to_string() == expected);
        assert(compiled.js.eval_bytecode(source).to_string() == expected);
    };

    // Original four differential-oracle refusals now agree.
    agree("while(true){try{try{}finally{break}}finally{}}", "undefined");
    agree("function f(){while(true){try{try{return 1}finally{try{return 2}finally{break}}}finally{}}return 3}String(f())", "3");
    agree("function f(){while(true){try{try{throw 1}catch(e){break}}catch(o){}}}f()", "undefined");
    agree("function f(){while(true){try{try{throw 1}catch(e){break}}finally{}}}f()", "undefined");

    // Direct jumps from try and from finally across all loop forms and lexical-free switch.
    agree("function f(){var s='';while(true){try{s+='t';break}finally{s+='f'}}return s}f()", "tf");
    agree("function f(){var s='';for(var i=0;i<3;i++){try{s+=i;if(i==1)continue;s+='a'}finally{s+='f'}}return s}f()", "0af1f2af");
    agree("function f(){var i=0,s='';do{i++;try{s+='t'+i;if(i==2)break}finally{s+='f'}}while(i<5);return s}f()", "t1ft2f");
    agree("function f(){var s='';for(var x of [1,2,3]){try{s+=x;if(x==2)break}finally{s+='f'}}return s}f()", "1f2f");
    agree("function f(){var s='';for(var x of [1,2,3]){try{s+=x;if(x==2)continue;s+='a'}finally{s+='f'}}return s}f()", "1af2f3af");
    agree("function f(){var s='';switch(1){case 1:try{s+='t';break}finally{s+='f'}s+='x'}return s}f()", "tf");
    agree("function f(){var s='';for(var x of [1,2,3]){try{if(x==2)throw 9}finally{s+='f'+x;if(x==2)break}}return s}f()", "f1f2");
    agree("for(var x of [1,2]){try{try{break}finally{}}finally{}}", "undefined");
    agree("switch(1){case 1:try{try{break}finally{}}finally{}}", "undefined");

    // Normal and throwing jumps unwinding outer catch, outer finally, and catch+finally.
    agree("function f(){var s='';while(true){try{try{s+='t';throw 1}finally{s+='i';break}}catch(e){s+='c'}finally{s+='o'}}return s}f()", "tio");
    agree("function f(){var s='';for(var i=0;i<3;i++){try{try{if(i==1)throw 1}finally{s+='i'+i;continue}}finally{s+='o'+i}}return s}f()", "i0o0i1o1i2o2");
    agree("function f(){var s='';while(true){try{try{throw 1}catch(e){s+='c'+e;break}}catch(o){s+='o'}finally{s+='f'}}return s}f()", "c1f");
    agree("function f(){var s='';for(var i=0;i<3;i++){try{try{if(i==1)throw 'k'}catch(e){s+=e;continue}}catch(o){s+='o'}finally{s+='f'}}return s}f()", "fkff");
    agree("function f(){var s='';while(true){try{s+='t';break}catch(e){s+='c'}finally{s+='f'}}return s}f()", "tf");

    // Catch-array destructuring shadow state resets on handler unwind and preserves outer guards.
    agree("function f(){var s='';while(true){try{try{throw [7]}catch([a]){s+=a;break}}finally{let a=3;s+=':'+a}}return s}f()", "7:3");
    agree("function f(){var s='';try{throw [5]}catch([a]){while(true){try{try{throw 1}catch(e){break}}finally{{let a=3;s+=a}}}s+='/'+a}return s}f()", "3/5");
    agree("function f(){let s='';while(true){try{try{throw [1]}catch([a]){s+=a;break}}finally{{let [a]=[3];s+=':'+a}}}return s}f()", "1:3");
    agree("function f(){var s='';while(true){try{try{throw [1,[2]]}catch([a,[b]]){s+=a+','+b;break}}catch(o){s+='c'}finally{let a=9,b=8;s+='|'+a+','+b}}return s}f()", "1,2|9,8");

    // Nested inlined finalizers (2-deep, 3-deep, conditional fallthrough, all targets).
    agree("function f(){var s='';while(true){try{try{return 1}finally{s+='i';try{return 2}finally{s+='j';break}}}finally{s+='o'}}return s}f()", "ijo");
    agree("function f(){var s='';while(true){try{try{return 1}finally{try{return 2}finally{try{return 3}finally{s+='3';break}}}}finally{s+='o'}}return s}f()", "3o");
    agree("function f(c){var s='';while(true){try{try{return 10}finally{try{return 20}finally{s+='j';if(c)break}}}finally{s+='o'}}return s+':after'}f(0)+'/'+f(1)", "20/jo:after");
    agree("function f(){var s='';for(var i=0;i<3;i++){try{return 1}finally{try{return 2}finally{s+=i;continue}}}return s}f()", "012");
    agree("function f(){var s='';switch(1){case 1:try{return 1}finally{try{return 2}finally{s+='b';break}}s+='bad'}return s}f()", "b");
    agree("function f(){let a=9;while(true){try{switch(2){case 1:1;case 2:return 1}}finally{break}}let z=4;return a+z}String(f())", "13");

    // Interleaved iterators, inner switches/loops inside unwound finalizers, throw/return overrides, locals & GC.
    agree("var s='',a={},b={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='a';return {}}}};b[Symbol.iterator]=function(){return {next:function(){return {value:2,done:false}},return:function(){s+='b';return {}}}};function f(){for(var x of a){try{try{for(var y of b){return 1}}finally{s+='i';break}}finally{s+='o'}}return s}f()", "bioa");
    agree("var s='',a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='a';return {}}}};function f(){try{for(var x of a){try{break}finally{s+='f';throw 'E'}}}catch(e){s+='c'+e}return s}f()", "facE");
    agree("function f(){var s='';for(var i=0;i<3;i++){try{switch(i){case 0:try{continue}finally{s+='a';break}s+='bad';case 1:s+='1';break}s+='x'}finally{s+='o'+i}}return s}f()", "axo01xo1xo2");
    agree("function f(){var n=0,s='';while(n++<2){try{try{continue}finally{while(true){s+='w';break}if(n==2)break}}finally{s+='o'}}return s}f()", "wowo");
    agree("function f(){var s='';try{while(true){try{try{break}finally{s+='i'}}finally{s+='o';throw 'Z'}}}catch(e){s+=':'+e}return s}f()", "io:Z");
    agree("function f(){var s='';while(true){try{try{break}finally{s+='i'}}finally{s+='o';return s}}return 'bad'}f()", "io");
    agree("function f(){let a=10,s=0;for(let i=0;i<4;i++){let b=20;try{let c=30;try{let d=40;if(i<3)continue;break}finally{let e=5;s+=e}}finally{let g=1;s+=g}}let z=5;return a+z+s}String(f())", "39");
    agree("function f(){let keep={v:7};for(let i=0;i<20;i++){let tmp={x:i};try{try{return {k:i}}finally{let m={y:i};try{return {z:i}}finally{gc();if(i<19)continue;break}}}finally{gc()}}gc();return keep.v}String(f())", "7");

    // Switch case lexicals and catch-array block shadows now agree; script expression completions and labels remain refused.
    agree("function f(){switch(2){case 1:let x=3;case 2:try{break}finally{}}}f()", "undefined");
    agree("function f(){let a=9;while(true){try{switch(2){case 1:let x=3;case 2:return 1}}finally{break}}let z=4;return a+z}String(f())", "13");
    agree("function f(){try{throw [1]}catch([a]){while(true){try{switch(2){case 1:1;case 2:return 1}}finally{{let [a]=[3];break}}}}}f()", "undefined");
    // Phase 1369: script-level break/continue across try/catch/finally now agree; labels remain refused.
    agree("while(true){try{1;try{break}finally{}}catch(e){}}", "undefined");
    agree("while(true){try{1}finally{break}}", "undefined");
    agree("while(true){try{1;throw 2}catch(e){break}}", "undefined");
    for (const char* source : {
        "outer:while(true){try{break outer}finally{}}",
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
