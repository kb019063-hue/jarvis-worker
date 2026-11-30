// Phase 623, finding 623: break and continue from catch without crossing live handlers.
TEST(the_bytecode_vm_jumps_from_catch) {
    auto agree = [](const char* source, const char* expected) {
        TestPage walked, compiled;
        assert(walked.js.eval(source).to_string() == expected);
        assert(compiled.js.eval_bytecode(source).to_string() == expected);
    };
    // The original refusal and basic script-level targets.
    agree("while(true){try{throw 1}catch(e){break}}", "undefined");
    agree("for(var i=0;i<3;i++){try{if(i===1)throw 1}catch(e){break}}String(i)", "1");
    agree("var n=0;do{try{throw 1}catch(e){break}}while(n++<3);String(n)", "0");
    agree("for(var x of [1,2]){try{throw 1}catch(e){break}}String(x)", "1");
    agree("switch(1){case 1:try{throw 1}catch(e){break}}", "undefined");
    agree("function f(){var sw='';switch(1){case 1:try{throw 'k'}catch(e){sw=e;break}sw='bad'}return sw}f()", "k");

    // Break and continue across while, for, do-while, for-of, and switch.
    agree("function f(){var i=0,s='';while(i<4){i++;try{if(i===2)throw 'c';if(i===3)throw 'b'}catch(e){if(e==='c')continue;break}s+=i}return s}f()", "1");
    agree("function f(){var s='';for(var i=0;i<5;i++){try{if(i%2===1)throw 'c';if(i===4)throw 'b'}catch(e){if(e==='c')continue;break}s+=i}return s}f()", "02");
    agree("function f(){var i=0,s='';do{i++;try{if(i===2)throw 'c';if(i===4)throw 'b'}catch(e){if(e==='c')continue;break}s+=i}while(i<5);return s}f()", "13");
    agree("function f(){var s='';for(var x of [1,2,3,4]){try{if(x===2)throw 'c';if(x===3)throw 'b'}catch(e){if(e==='c')continue;break}s+=x}return s}f()", "1");
    agree("function f(){var n=0;while(true){n++;try{throw 1}catch{if(n<3)continue;break}}return String(n)}f()", "3");

    // Stack and local-slot preservation across breaks and continues.
    agree("function f(){let a=9;for(var i=0;i<3;i++){let x=4;break}let b=2;return String(a+b)}f()", "11");
    agree("function f(){let a=9,i=0;do{let x=5;break}while(i++<3);let b=2;return String(a+b)}f()", "11");
    agree("function f(){let a=9;switch(1){case 1:{let x=5;break}}let b=2;return String(a+b)}f()", "11");
    agree("function f(){let a=9;for(var i=0;i<3;i++){try{throw 1}catch(e){let x=4;break}}let b=2;return String(a+b)}f()", "11");
    agree("function f(){let a=9,s=0;for(var i=0;i<3;i++){try{throw i}catch(e){let x=10;s+=e+x;continue}}let b=2;return String(a+b+s)}f()", "44");
    agree("function f(){let a=9,i=0,s=0;do{i++;try{throw i}catch(e){let x=5;if(i<2){s+=e;continue}break}}while(i<5);let b=2;return String(a+b+s)}f()", "12");
    agree("function f(){let a=9,s=0;for(var x of [1,2,3]){try{throw x}catch(e){let t=5;if(x===1){s+=t;continue}break}}let b=2;return String(a+b+s)}f()", "16");
    agree("function f(){let a=9;switch(1){case 1:try{throw 5}catch(e){let t=1;break}}let b=2;return String(a+b)}f()", "11");
    agree("function f(){let a=9,s=0;for(let i=0;i<5;i++){try{if(i===1||i===3)throw i}catch(e){s+=e;continue}if(i===4)break;s+=10}let b=2;return String(a+b+s)}f()", "35");
    agree("function f(){let a=9,s='';for(var i=0;i<4;i++){try{throw i}catch(e){switch(e){case 1:{let y=5;continue}case 3:break}s+=e}}let b=2;return s+':'+(a+b)}f()", "023:11");

    // Array destructuring catch bindings and custom iterator close semantics.
    agree("while(true){try{throw [1]}catch([a]){break}}", "undefined");
    agree("function f(){let x=9;while(true){try{throw [1]}catch([a]){{let a=3;break}}}let y=2;return x+y}f()", "11");
    agree("function f(){let a=9;while(true){try{throw [1,[2,3]]}catch([x,[y,z]]){let t=x+y+z;if(t===6)break}}let b=2;return String(a+b)}f()", "11");
    agree("function f(){let a=9,s=0;for(var i=0;i<3;i++){try{throw [i,i+10]}catch([x,y]){let t=y;if(x<2){s+=t;continue}s+=x;break}}let b=2;return String(a+b+s)}f()", "34");
    agree("var n=0,s='';var it={};it[Symbol.iterator]=function(){return {next:function(){n++;return {value:n,done:n>3}},return:function(){s+='R';return {done:true}}}};function f(){for(var x of it){try{if(x===1)throw 'c';if(x===2)throw 'b'}catch(e){s+=e;if(e==='c')continue;break}}return s}f()", "cbR");
    agree("var n=0,s='';var it={};it[Symbol.iterator]=function(){return {next:function(){n++;return {value:n,done:false}},return:function(){s+='R';throw 'ret'}}};function f(){try{for(var x of it){try{throw x}catch(e){s+=e;break}}}catch(o){s+=':'+o}return s}f()", "1R:ret");

    // Loops inside catch, nested catches, catch inside finalizers, and GC roots.
    agree("function f(){let a=9,s='';for(var i=0;i<3;i++){try{throw i}catch(e){try{if(e===1)throw 'in'}catch(e2){s+=e2;continue}if(e===2)break;s+=e}}let b=2;return s+':'+(a+b)}f()", "0in:11");
    agree("function f(){let a=9,s='';try{throw 1}catch(e){for(var i=0;i<4;i++){if(i===1)continue;if(i===3)break;s+=e+':'+i+','}}let b=2;return s+(a+b)}f()", "1:0,1:2,11");
    agree("function f(){let a=9,s='';while(true){try{try{throw 1}catch(e){s+='c';return 2}}finally{try{throw 3}catch(e2){s+='f'+e2;break}}}let b=2;return s+':'+(a+b)}f()", "cf3:11");
    agree("function f(){let a=9,s='';while(true){try{s+='t';throw 1}finally{try{throw 2}catch(e){s+='c'+e;break}}}let b=2;return s+':'+(a+b)}f()", "tc2:11");
    agree("function f(){let a={v:9},acc=0;for(var i=0;i<30;i++){try{throw {v:i}}catch(e){let box={x:e.v};gc();acc+=box.x;if(i<29)continue;break}}gc();return String(acc+':'+a.v)}f()", "435:9");
    agree("function g(v){try{throw v+1}catch(e){return e*10}}function f(){let a=9,s=0;for(var i=0;i<3;i++){try{throw i}catch(e){s+=g(e);if(i<2)continue;break}}let b=2;return s+':'+(a+b)}f()", "60:11");

    // Live outer handler jumps and switch case lexicals now agree; unsafe script completions stay refused.
    agree("function f(){while(true){try{try{throw 1}catch(e){break}}catch(o){}}}f()", "undefined");
    agree("function f(){while(true){try{try{throw 1}catch(e){break}}finally{}}}f()", "undefined");
    agree("function f(){switch(2){case 1:let x=3;case 2:try{throw 1}catch(e){break}}}f()", "undefined");
    agree("function f(){for(var i=0;i<2;i++){try{throw 1}catch(e){switch(2){case 1:let x=3;case 2:continue}}}}f()", "undefined");
    agree("function f(){switch(2){case 1:let x=3;case 2:while(true){try{throw 1}catch(e){break}}}}f()", "undefined");
    for (const char* source : {
        "while(true){try{1;throw 2}catch(e){break}}",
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
