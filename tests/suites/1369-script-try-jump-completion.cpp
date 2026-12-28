// Phase 1369: script-level break/continue across try/catch/finally preserve
// ECMA-262 §14.15.3 completion values in the bytecode VM.
TEST(script_try_catch_finally_jumps_preserve_completion) {
    auto agree = [](const char* source, const char* expected) {
        TestPage walked, compiled;
        assert(walked.js.eval(source).to_string() == expected);
        assert(compiled.js.eval_bytecode(source).to_string() == expected);
    };

    // The three former REFUSES cases.
    agree("while(true){try{1}finally{break}}", "undefined");
    agree("while(true){try{1;throw 2}catch(e){break}}", "undefined");
    agree("while(true){try{1;try{break}finally{}}catch(e){}}", "undefined");

    // Normal finalizer unwinding preserves the arm's completion value.
    agree("while(true){1;try{2;break}finally{3}}", "2");
    agree("while(true){1;try{2;break}finally{}}", "2");
    agree("while(true){1;try{break}finally{3}}", "undefined");

    // Finalizer abrupt completion overrides the try/catch arm (normal and
    // exception-handler copies of the finalizer).
    agree("while(true){1;try{2}finally{3;break}}", "3");
    agree("while(true){1;try{2}finally{break}}", "undefined");
    agree("while(true){1;try{2;throw 9}finally{3;break}}", "3");
    agree("while(true){1;try{2;throw 9}finally{break}}", "undefined");

    // Catch-arm abrupt completion across finalizer.
    agree("while(true){1;try{2;throw 9}catch(e){3;break}}", "3");
    agree("while(true){1;try{2;throw 9}catch(e){break}}", "undefined");
    agree("while(true){1;try{2;throw 9}catch(e){3;break}finally{4}}", "3");
    agree("while(true){1;try{2;throw 9}catch(e){break}finally{4}}", "undefined");

    // Nested try/catch/finally unwinding.
    agree("while(true){try{1;try{2;break}finally{3}}catch(e){4}}", "2");
    agree("while(true){try{1;try{2;break}finally{3}}finally{4}}", "2");
    agree("while(true){try{1;try{2;break}finally{3;break}}finally{4}}", "3");
    agree("while(true){try{1;try{2;break}finally{break}}finally{4}}", "undefined");
    agree("while(true){try{try{try{5;break}finally{6}}finally{7}}finally{8}}", "5");
    agree("while(true){try{1;throw 2}catch(e){try{3;break}finally{4}}}", "3");
    agree("while(true){try{1;throw 2}catch(e){try{3}finally{4;break}}}", "4");
    agree("while(true){try{1;throw 2}catch(e){try{3}finally{break}}}", "undefined");

    // Continue and break in while, do-while, for, for-of, and switch.
    agree("var i=0;while(i<1){i++;7;try{2;continue}finally{3}}", "2");
    agree("var i=0;while(i<1){i++;7;try{continue}finally{3}}", "undefined");
    agree("var i=0;while(i<1){i++;7;try{2}finally{3;continue}}", "3");
    agree("var i=0;while(i<1){i++;7;try{2}finally{continue}}", "undefined");
    agree("var i=0;while(i<2){i++;try{1;if(i===1){2;continue}3;break}finally{9}}", "3");
    agree("var i=0;while(i<2){i++;try{10}finally{if(i===1){20;continue}30;break}}", "30");
    agree("var i=0;do{i++;1;try{2;continue}finally{3}}while(i<1)", "2");
    agree("var i=0;do{i++;1;try{2}finally{3;continue}}while(i<1)", "3");
    agree("for(var i=0;i<1;i++){1;try{2;continue}finally{3}}", "2");
    agree("for(var i=0;i<1;i++){1;try{2;break}finally{3}}", "2");
    agree("for(var x of [1]){10;try{20;break}finally{30}}", "20");
    agree("for(var x of [1]){10;try{20;continue}finally{30}}", "20");
    agree("switch(1){case 1:7;try{2;break}finally{3}}", "2");
    agree("switch(1){case 1:7;try{2}finally{3;break}}", "3");
    agree("switch(1){case 1:7;try{1;throw 2}catch(e){3;break}finally{4}}", "3");
    agree("var i=0;while(i<1){i++;switch(1){case 1:try{2;break}finally{3;continue}}}", "3");

    // Destructuring catch and GC-rooting of the saved completion slot.
    agree("while(true){try{1;throw [7]}catch([a]){a;break}finally{9}}", "7");
    agree("while(true){try{1;throw {a:8}}catch({a}){a;break}finally{9}}", "8");
    {
        TestPage walked, compiled;
        const char* src = "var r=null;while(true){try{r={v:7};break}finally{let t={v:2};gc();({v:9})}}r.v";
        assert(walked.js.eval(src).to_string() == "7");
        assert(compiled.js.eval_bytecode(src).to_string() == "7");
    }
    {
        // Saved completion slot roots heap objects while an inlined finalizer runs gc();
        // finally's `r.v` completes normally and is discarded, so the object `{v:7}` wins.
        TestPage walked, compiled;
        const char* src = "var r;while(true){try{r={v:7};break}finally{let t={v:2};gc();r.v}}";
        auto w = walked.js.eval(src);
        auto c = compiled.js.eval_bytecode(src);
        assert(w.is_object() && w.get_property("v").to_number() == 7);
        assert(c.is_object() && c.get_property("v").to_number() == 7);
    }
    {
        // Confirm an object completion itself survives gc() in the inlined finalizer.
        TestPage walked, compiled;
        const char* src = "var r={v:7};while(true){try{r;break}finally{let t={v:2};gc();({v:9})}}";
        auto w = walked.js.eval(src);
        auto c = compiled.js.eval_bytecode(src);
        assert(w.is_object() && w.get_property("v").to_number() == 7);
        assert(c.is_object() && c.get_property("v").to_number() == 7);
    }
}
