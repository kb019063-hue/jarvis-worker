// Phase 692: test the actual script bytecode, not a call to eval().
TEST(the_bytecode_vm_preserves_direct_script_completions) {
    auto agree = [](const char* source, const char* expected) {
        { TestPage page; assert(page.js.eval(source).to_string() == expected); }
        { TestPage page; assert(page.js.eval_bytecode(source).to_string() == expected); }
    };
    // empty try finally replaces prior value.
    agree("1;try{}finally{}", "undefined");
    // empty try with finalizer expression.
    agree("1;try{}finally{2}", "undefined");
    // declaration only try.
    agree("1;try{var a=2}finally{3}", "undefined");
    // empty block with semicolon.
    agree("1;try{;}finally{4}", "undefined");
    // nested empty block.
    agree("1;try{{}}finally{4}", "undefined");
    // try expression remains answer.
    agree("1;try{2}finally{3}", "2");
    // try expression then declaration.
    agree("1;try{2;var a=4}finally{3}", "2");
    // empty conditional in try.
    agree("1;try{if(false){2}}finally{3}", "undefined");
    // nested empty try in try.
    agree("1;try{try{}finally{2}}finally{3}", "undefined");
    // nested expression in try.
    agree("1;try{try{2}finally{3}}finally{4}", "2");
    // finalizer nested completion ignored.
    agree("1;try{2}finally{try{}finally{3}}", "2");
    // catch arm empty.
    agree("1;try{throw 2}catch(e){}finally{3}", "undefined");
    // catch arm value.
    agree("1;try{throw 2}catch(e){4}finally{3}", "4");
    // catch not executed.
    agree("1;try{}catch(e){2}finally{3}", "undefined");
    // try block local cleanup.
    agree("1;try{let a=2}finally{let b=3}", "undefined");
    // try value and local cleanup.
    agree("1;try{let a=2;a}finally{let b=3;b}", "2");
    // try survives empty following block.
    agree("1;try{}finally{}{}", "undefined");
    // try inside loop.
    agree("1;var i=0;while(i++<2){try{}finally{3}}", "undefined");
    // try value inside loop.
    agree("1;var i=0;while(i++<2){try{2}finally{3}}", "2");
    // try inside switch.
    agree("1;switch(1){case 1:try{}finally{3};break}", "undefined");
    // try value inside switch.
    agree("1;switch(1){case 1:try{2}finally{3};break}", "2");
    // finalizer throws outer catch.
    agree("1;try{try{2}finally{throw 9}}catch(e){e}", "9");
    // outer finally after caught throw.
    agree("1;try{try{throw 7}finally{3}}catch(e){e}finally{4}", "7");
    // object roots through finalizer.
    agree("try{({v:7})}finally{gc()}", "[object Object]");
    // empty try same as undefined.
    agree("1;try{undefined}finally{2}", "undefined");
    // let shadow catch within finalizer.
    agree("try{5}finally{try{throw [1]}catch([a]){{const a=3;a}}}", "5");
    // last expression return fast path.
    agree("1;try{}finally{};\"after\"", "after");
    // empty finalizer abrupt branch false.
    agree("1;try{}finally{if(false){throw 7}}", "undefined");
    // if true preserves branch.
    agree("1;if(true){2}", "2");
    // if false no branch clears.
    agree("1;if(false){2}", "undefined");
    // if else preserves branch.
    agree("1;if(false){2}else{3}", "3");
    // if empty branch clears.
    agree("1;if(true){var x=1}", "undefined");
    // if nested try value.
    agree("1;if(true){try{2}finally{3}}", "2");
    // while value body.
    agree("var i=0;while(i++<2){i}", "2");
    // while zero iterations.
    agree("1;while(false){2}", "undefined");
    // while break preserves preceding value.
    agree("var i=0;while(i++<2){2;break}", "2");
    // while conditional break empty.
    agree("var i=0;while(i++<2){2;if(true)break}", "undefined");
    // while continue preserves body.
    agree("var i=0;while(i++<2){i;continue}", "2");
    // while prior body value with empty later.
    agree("var i=0;while(i++<2){if(i==1){2}else{}}", "undefined");
    // do while value.
    agree("var i=0;do{i}while(i++<1)", "1");
    // do while break.
    agree("do{2;break}while(true)", "2");
    // for body value.
    agree("for(var i=0;i<2;i++){i}", "1");
    // for update does not override.
    agree("for(var i=0;i<2;i++){2}", "2");
    // for break preserves body.
    agree("for(var i=0;i<2;i++){2;break}", "2");
    // for continue preserves body.
    agree("for(var i=0;i<2;i++){i;continue}", "1");
    // for of body value.
    agree("for(var x of [1,2]){x}", "2");
    // for of break preserves body.
    agree("for(var x of [1,2]){x;break}", "1");
    // for of continue preserves body.
    agree("for(var x of [1,2]){x;continue}", "2");
    // for of zero iterations.
    agree("1;for(var x of []){x}", "undefined");
    // nested loops result.
    agree("var i=0;while(i++<2){for(var x of [1,2]){x}}", "2");
    // if followed by empty block.
    agree("1;if(true){2}{}", "2");
    // function returns unaffected.
    agree("function f(){if(true){2}return 3}f()", "3");
    // The saved completion is a GC root while the finalizer runs.
    {
        TestPage page;
        auto value = page.js.eval_bytecode("try{({v:7})}finally{gc()}");
        assert(value.get_property("v").to_number() == 7);
    }
    // Script jumps with potentially non-empty completions remain refused.
    for (const char* source : {
        "while(true){try{1}finally{break}}",
        "while(true){try{1;throw 2}catch(e){break}}",
        "while(true){try{1;try{break}finally{}}catch(e){}}",
    }) {
        TestPage page; bool refused = false;
        try { page.js.eval_bytecode(source); }
        catch (const std::exception& e) {
            refused = std::string(e.what()).find("not supported by the bytecode compiler") != std::string::npos;
        }
        assert(refused);
    }
}
