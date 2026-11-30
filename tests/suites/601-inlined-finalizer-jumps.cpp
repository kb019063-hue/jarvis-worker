// Phase 601: jumps from the copy of a finalizer inlined for a return.
TEST(the_bytecode_vm_jumps_from_an_inlined_return_finalizer) {
    auto agree = [](const char* source, const char* expected) {
        TestPage walked, compiled;
        assert(walked.js.eval(source).to_string() == expected);
        assert(compiled.js.eval_bytecode(source).to_string() == expected);
    };
    // original inlined finalizer.
    agree("function f(){while(true){try{return 1}finally{break}}return 2}String(f())", "2");
    // return value is evaluated before break.
    agree("var s=\"\";function value(){s+=\"v\";return 1}function f(){while(true){try{return value()}finally{s+=\"f\";break}}return 2}String(f()+\"/\"+s)", "2/vf");
    // continue replaces pending return.
    agree("function f(){var n=0,s=\"\";while(n++<3){try{s+=\"t\";return n}finally{s+=\"f\";continue}}return n+\"/\"+s}String(f())", "4/tftftf");
    // conditional break and continue.
    agree("function f(){var n=0,s=\"\";while(n++<4){try{return n}finally{s+=n;if(n<3)continue;break}}return s+\"/\"+n}String(f())", "123/3");
    // only some paths replace return.
    agree("function f(n){while(true){try{return 7}finally{if(n)break}}return 9}String(f(0)+\"/\"+f(1))", "7/9");
    // multiple return sites have separate fixups.
    agree("function f(){var n=0;while(n++<2){try{if(n==1)return 2;return 3}finally{if(n==1)continue;break}}return n}String(f())", "2");
    // lexicals before and after loop.
    agree("function f(){let a=1;while(true){let x=2;try{return 9}finally{let y=3;break}}let z=4;return a+z}String(f())", "5");
    // nested block locals.
    agree("function f(){let a=4;while(true){{let x=3;try{return 9}finally{{let y=2;break}}}}let z=5;return a+z}String(f())", "9");
    // continue cleans hidden return and locals.
    agree("function f(){let n=0;while(n<3){let x=8;n++;try{return n}finally{let z=2;continue}}let y=4;return n+y}String(f())", "7");
    // outer finalizer remains active.
    agree("function f(){var s=\"\";try{while(true){try{return 7}finally{s+=\"i\";break}}s+=\"a\"}finally{s+=\"o\"}return s}String(f())", "iao");
    // outer catch remains active.
    agree("function f(){var s=\"\";try{while(true){try{return 7}finally{break}}throw \"e\"}catch(e){s+=e}return s}String(f())", "e");
    // inner finalizer then continue.
    agree("function f(){var n=0,s=\"\";while(n++<3){try{try{return 5}finally{s+=\"i\"}}finally{s+=\"o\";continue}}return s}String(f())", "ioioio");
    // while inside inlined finalizer.
    agree("function f(){var n=0,s=\"\";while(n++<2){try{return 7}finally{while(true){s+=\"i\";break}s+=\"a\";continue}}return s}String(f())", "iaia");
    // nested handler inside finalizer.
    agree("function f(){var n=0,s=\"\";while(n++<2){try{return 7}finally{try{while(true){s+=\"i\";break}}finally{s+=\"o\"}continue}}return s}String(f())", "ioio");
    // enclosing iterator remains open.
    agree("var s=\"\",a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+=\"c\";return {}}}};function f(){for(var x of a){while(true){try{return 4}finally{s+=\"f\";break}}s+=\"a\";break}return s}String(f())", "fac");
    // inner iterator closes before finalizer.
    agree("var s=\"\",a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+=\"c\";return {}}}};function f(){while(true){try{for(var x of a){return 4}}finally{s+=\"f\";break}}return s}String(f())", "cf");
    // return expression throws before finalizer.
    agree("function f(){var s=\"\";while(true){try{return missing_name}finally{s+=\"f\";break}}return s}String(f())", "f");
    // finally local gc and outer root.
    agree("function f(){let a={v:4};while(true){try{return {v:9}}finally{let b={v:2};gc();break}}gc();return a.v}String(f())", "4");
    // finally falls through preserves return root.
    agree("function f(){while(true){try{return {v:9}}finally{gc();if(false)break}}}String(f().v)", "9");
    // finalizer throw overrides pending return.
    agree("function f(){var s=\"\";try{while(true){try{return 7}finally{throw \"x\";break}}}catch(e){s+=e}return s}String(f())", "x");
    // local while break preserves pending return.
    agree("function f(){try{return {v:9}}finally{while(true){let x=4;break}gc()}}String(f().v)", "9");
    // local while continue preserves pending return.
    agree("function f(){try{return {v:9}}finally{let n=0;while(n++<3){let x=4;continue}gc()}}String(f().v)", "9");
    // finalizer break overrides an inner iterator close failure.
    agree("var s=\"\",a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+=\"c\";throw \"E\"}}};function f(){try{while(true){try{for(var x of a){return 4}}finally{s+=\"f\";break}}}catch(e){s+=e}return s}String(f())", "cf");
    // Nested inlined finalizer jumps now agree; skipped switch locals stay refused.
    agree("function f(){while(true){try{try{return 1}finally{try{return 2}finally{break}}}finally{}}return 3}String(f())", "3");
    for (const char* source : {
        "function f(){let a=9;while(true){try{switch(2){case 1:let x=3;case 2:return 1}}finally{break}}let z=4;return a+z}String(f())",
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
