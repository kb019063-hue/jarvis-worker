// Phase 592: a while jump from finally may replace its pending completion.
TEST(the_bytecode_vm_jumps_from_a_finalizer_to_while) {
    auto agree = [](const char* source, const char* expected) {
        TestPage walked;
        TestPage compiled;
        assert(walked.js.eval(source).to_string() == expected);
        assert(compiled.js.eval_bytecode(source).to_string() == expected);
    };
    // The original refusal comes first.
    agree("while(true){try{}finally{break}}", "undefined");
    agree("while(true){try{throw 2}finally{break}}", "undefined");
    agree("var n=0;while(n++<2){try{throw n}finally{continue}}", "undefined");
    agree("function f(){var s=\"\";while(true){try{s+=\"t\"}finally{s+=\"f\";break}}return s}f()", "tf");
    agree("function f(){var s=\"\";while(true){try{throw \"T\"}finally{s+=\"f\";break}}return s}f()", "f");
    agree("function f(){var s=\"\";try{while(true){try{throw \"T\"}finally{s+=\"f\";break}}s+=\"a\"}catch(e){s+=\"c\"}finally{s+=\"o\"}return s}f()", "fao");
    agree("function f(){var s=\"\";try{while(true){try{throw \"T\"}finally{s+=\"f\";break}}throw 7}catch(e){s+=e}return s}f()", "f7");
    agree("function f(){var s=\"\",n=0;while(n<3){n++;try{throw n}finally{s+=n;continue}}return s+\"/\"+n}f()", "123/3");
    agree("function f(){var s=\"\",n=0;try{while(n<3){n++;try{throw n}finally{let x=n;s+=x;continue}}}finally{s+=\"o\"}return s}f()", "123o");
    agree("function f(){let a=4;while(true){try{throw 1}finally{let x=2;break}}return a}f()", "4");
    agree("function f(){let a={v:4};while(true){try{throw 1}finally{let x={v:2};gc();break}}gc();return a.v}f()", "4");
    agree("function f(){var s=\"\";try{try{throw 7}finally{while(true){try{throw 8}finally{s+=\"i\";break}}s+=\"o\"}}catch(e){s+=e}return s}f()", "io7");
    agree("var s=\"\",a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+=\"r\";return {}}}};function f(){for(var x of a){while(true){try{throw 3}finally{s+=\"f\";break}}s+=\"a\";break}return s}f()", "far");
    agree("function f(){var s=\"\";while(true){try{throw 1}finally{while(true){try{throw 2}finally{s+=\"i\";break}}s+=\"o\";break}}return \"3/\"+s}f()", "3/io");
    agree("function f(){let a=4;while(true){break}return a}f()", "4");
    agree("function f(){var s=\"\",n=0;while(n<4){n++;try{if(n==2)throw 7}finally{let x=n;if(n<3){s+=x;continue}s+=\"z\";break}}return s+\"/\"+n}f()", "12z/3");
    agree("function f(){var s=\"\";let x=3;try{while(true){let x=4;try{throw 1}finally{let x=5;s+=x;break}}s+=x}finally{s+=\"o\"}return x+\"/\"+s}f()", "3/53o");
    agree("function f(){var s=\"\",n=0;while(n++<2){try{throw n}finally{try{while(true){s+=\"i\";break}}finally{s+=\"g\"}continue}}return s}f()", "igig");
    agree("function f(){var s=\"\";try{while(true){try{throw 1}finally{break}}throw \"outer\"}catch(e){s+=e}return s}f()", "outer");
    agree("function f(){var s=\"\",n=0;while(n++<2){try{throw n}finally{let x={v:n};gc();s+=x.v;continue}}return s}f()", "12");
    agree("function f(){let n=0;while(n<3){n++;try{}finally{if(n<3)continue;break}}return n}f()", "3");
    // While jumps must discard skipped block locals without popping outer slots.
    agree("function f(){let a=1;while(true){let x=2;break}let y=3;return a+y}f()", "4");
    agree("function f(){let a=1;while(true){{let x=2;let z=9;break}}let y=3;return a+y}f()", "4");
    agree("function f(){let n=0;while(n<3){let x=8;n++;continue}let y=4;return n+y}f()", "7");
    agree("function f(){let a=1;while(true){let x=2;try{throw 9}finally{break}}let y=3;return a+y}f()", "4");
    // A pending return, crossing a live handler, other loop forms, catch,
    // or script expression completion require machinery not implemented here.
    for (const char* source : {"function f(){while(true){try{return 1}finally{break}}return 2}f()",
                               "while(true){try{try{}finally{break}}finally{}}",
                               "for(var x of [1]){try{}finally{break}}",
                               "while(true){try{throw 1}catch(e){break}}",
                               "while(true){try{1}finally{break}}",
                               "function f(){let a=9;switch(2){case 1:let x=3;case 2:while(true){try{throw 1}finally{break}}}let z=4;return a+z}f()",
                               "function f(){let a=9,n=0;while(n++<2){try{throw 1}finally{switch(2){case 1:let x=3;case 2:continue}}}let z=4;return a+z}f()"}) {
        TestPage page;
        bool refused = false;
        try { page.js.eval_bytecode(source); }
        catch (const std::exception& e) {
            refused = std::string(e.what()).find("not supported by the bytecode compiler") != std::string::npos;
        }
        assert(refused);
    }
}
