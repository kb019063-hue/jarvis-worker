// Phase 582: return from finally replaces a pending completion.
TEST(the_bytecode_vm_returns_from_a_finalizer) {
    auto agree = [](const char* source, const char* expected) {
        TestPage walked;
        TestPage compiled;
        assert(walked.js.eval(source).to_string() == expected);
        assert(compiled.js.eval_bytecode(source).to_string() == expected);
    };
    // The original oracle refusal comes first.
    agree("function f(){try{}finally{return 2}}f()", "2");
    agree("function f(){try{throw 1}finally{return 2}}f()", "2");
    agree("function f(){try{return 1}finally{return 2}}f()", "2");
    agree("var s=\"\";function f(){try{try{return 1}finally{return 2}}finally{s+=\"o\"}}String(f()+\"/\"+s)", "2/o");
    agree("var s=\"\";function f(){try{try{throw 1}finally{return 2}}finally{s+=\"o\"}}String(f()+\"/\"+s)", "2/o");
    agree("var s=\"\";function f(){try{try{return 1}finally{try{return 2}finally{return 3}}}finally{s+=\"o\"}}String(f()+\"/\"+s)", "3/o");
    agree("var s=\"\";function f(){try{throw 1}catch(e){return e}finally{return 2}}f()", "2");
    agree("function f(){try{return 1}finally{try{return 2}finally{throw 3}}}try{f()}catch(e){String(e)}", "3");
    agree("function f(){try{throw 1}finally{try{return 2}catch(e){return 4}}}f()", "2");
    agree("function f(){try{throw 1}finally{try{return missing_name}catch(e){return e.name}}}f()", "ReferenceError");
    agree("var s=\"\";function f(){try{throw 1}finally{let x=4;try{throw 2}catch(e){return x+e}}}String(f()+\"/\"+s)", "6/");
    agree("var s=\"\";function f(){try{throw 1}finally{try{return {v:2}}finally{gc()}}}String(f().v)", "2");
    agree("var s=\"\";function f(){try{throw 1}finally{let [a,b]=[2,3];return a+b}}f()", "5");
    agree("function f(){try{throw 1}finally{return {v:2}}}var o={};Object.defineProperty(o,\"x\",{get:f});String(o.x.v)", "2");
    agree("function f(){try{throw 1}finally{try{throw 2}finally{return 3}}}f()", "3");
    agree("var s=\"\";function f(){try{try{s+=\"t\"}finally{s+=\"f\";return 2}}finally{s+=\"o\"}}try{var r=f();s+=\"/\"+String(r)}catch(e){s+=\"/E\"+String(e)}String(s)", "tfo/2");
    agree("var s=\"\";function f(){try{try{s+=\"t\"}finally{s+=\"f\";return 2}}finally{s+=\"o\";throw \"O\"}}try{var r=f();s+=\"/\"+String(r)}catch(e){s+=\"/E\"+String(e)}String(s)", "tfo/EO");
    agree("var s=\"\";function f(){try{try{s+=\"t\"}finally{s+=\"f\";return 2}}finally{s+=\"o\";return 3}}try{var r=f();s+=\"/\"+String(r)}catch(e){s+=\"/E\"+String(e)}String(s)", "tfo/3");
    agree("var s=\"\";function f(){try{try{s+=\"t\";return 1}finally{s+=\"f\";return 2}}finally{s+=\"o\"}}try{var r=f();s+=\"/\"+String(r)}catch(e){s+=\"/E\"+String(e)}String(s)", "tfo/2");
    agree("var s=\"\";function f(){try{try{s+=\"t\";throw \"T\"}finally{s+=\"f\";return 2}}finally{s+=\"o\"}}try{var r=f();s+=\"/\"+String(r)}catch(e){s+=\"/E\"+String(e)}String(s)", "tfo/2");
    agree("var s=\"\";function f(){try{try{s+=\"t\";throw \"T\"}finally{s+=\"f\";return 2}}finally{s+=\"o\";throw \"O\"}}try{var r=f();s+=\"/\"+String(r)}catch(e){s+=\"/E\"+String(e)}String(s)", "tfo/EO");
    agree("var s=\"\";function f(){try{try{s+=\"t\";throw \"T\"}finally{s+=\"f\";return 2}}finally{s+=\"o\";return 3}}try{var r=f();s+=\"/\"+String(r)}catch(e){s+=\"/E\"+String(e)}String(s)", "tfo/3");
    agree("var s='',a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='c';return {}}}};function f(){try{for(var x of a){try{return 1}finally{s+=\"f\";return 2}}}catch(e){s+='h'+String(e);return 7}finally{s+='o'}}try{var r=f();s+='/'+String(r)}catch(e){s+='/E'+String(e)}String(s)", "fco/2");
    agree("var s='',a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='c';return {}}}};function f(){try{for(var x of a){try{return 1}finally{s+=\"f\";return missing_name}}}catch(e){s+='h'+String(e);return 7}finally{s+='o'}}try{var r=f();s+='/'+String(r)}catch(e){s+='/E'+String(e)}String(s)", "fchReferenceError: missing_name is not definedo/7");
    agree("var s='',a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='c';return {}}}};function f(){try{for(var x of a){try{throw \"T\"}finally{s+=\"f\";throw \"F\"}}}catch(e){s+='h'+String(e);return 7}finally{s+='o'}}try{var r=f();s+='/'+String(r)}catch(e){s+='/E'+String(e)}String(s)", "fchFo/7");
    agree("var s='',a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='c';throw \"C\"}}};function f(){try{for(var x of a){try{return 1}finally{s+=\"f\";return 2}}}catch(e){s+='h'+String(e);return 7}finally{s+='o'}}try{var r=f();s+='/'+String(r)}catch(e){s+='/E'+String(e)}String(s)", "fchCo/7");
    agree("var s='',a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='c';throw \"C\"}}};function f(){try{for(var x of a){try{return 1}finally{s+=\"f\";return missing_name}}}catch(e){s+='h'+String(e);return 7}finally{s+='o'}}try{var r=f();s+='/'+String(r)}catch(e){s+='/E'+String(e)}String(s)", "fchReferenceError: missing_name is not definedo/7");
    agree("var s='',a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='c';return 3}}};function f(){try{for(var x of a){try{return 1}finally{s+=\"f\";return 2}}}catch(e){s+='h'+String(e);return 7}finally{s+='o'}}try{var r=f();s+='/'+String(r)}catch(e){s+='/E'+String(e)}String(s)", "fchTypeError: Iterator result 3 is not an objecto/7");
    agree("var s='',a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+='c';return 3}}};function f(){try{for(var x of a){try{return 1}finally{s+=\"f\";return missing_name}}}catch(e){s+='h'+String(e);return 7}finally{s+='o'}}try{var r=f();s+='/'+String(r)}catch(e){s+='/E'+String(e)}String(s)", "fchReferenceError: missing_name is not definedo/7");
    agree("var s=\"\";function f(){let a=1;try{let a=2;try{return 3}finally{let b=4;return a+b}}finally{s+=a}}String(f()+\"/\"+s)", "6/1");
    agree("var s=\"\";function f(){let a=1;try{let a=2;try{throw 3}finally{let b=4;return a+b}}finally{s+=a}}String(f()+\"/\"+s)", "6/1");
    agree("var s=\"\";function f(){try{try{return 1}finally{try{return missing_name}catch(e){s+=e.name;return 2}}}finally{s+=\"o\"}}String(f()+\"/\"+s)", "2/ReferenceErroro");
    agree("var s=\"\";function f(){try{try{throw 1}finally{try{return 2}finally{s+=\"i\"}}}catch(e){s+=\"c\"}finally{s+=\"o\"}}String(f()+\"/\"+s)", "2/io");
    agree("var s=\"\";var a={},b={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+=\"a\";return {}}}};b[Symbol.iterator]=function(){return {next:function(){return {value:2,done:false}},return:function(){s+=\"b\";return {}}}};function f(){try{for(var x of a){try{for(var y of b){try{throw y}finally{s+=\"i\";return {v:y}}}}finally{s+=\"m\"}}}finally{s+=\"o\"}}String(f().v+\"/\"+s)", "2/ibmao");
    agree("var s=\"\";var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+=\"c\";throw \"C\"}}};function f(){try{for(var x of a){try{throw \"T\"}finally{return 2}}}catch(e){s+=e;return 7}finally{s+=\"o\"}}String(f()+\"/\"+s)", "7/cCo");
    agree("var s=\"\";var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+=\"c\";throw \"C\"}}};function f(){try{for(var x of a){try{throw \"T\"}finally{throw \"F\"}}}catch(e){s+=e;return 7}finally{s+=\"o\"}}String(f()+\"/\"+s)", "7/cFo");
    agree("var s=\"\";var a={};a[Symbol.iterator]=function(){return {next:function(){return {value:1,done:false}},return:function(){s+=\"c\";gc();return {}}}};function f(){try{for(var x of a){try{throw {v:3}}finally{return {v:5}}}}finally{gc();s+=\"o\"}}String(f().v+\"/\"+s)", "5/co");
    agree("var s=\"\";function f(){try{return 1}finally{try{throw 2}catch(e){s+=e;return 3}finally{s+=\"i\"}}}String(f()+\"/\"+s)", "3/2i");
    agree("var s=\"\";function f(){try{return 1}finally{try{return 2}catch(e){s+=\"c\"}finally{s+=\"i\"}}}String(f()+\"/\"+s)", "2/i");
    // Other abrupt completion forms are not implemented here.
    for (const char* source : {"function f(){while(true){try{return 1}finally{break}}return 2}f()",
                               "try{}finally{let x=2;var f=function(){return x};f()}"}) {
        TestPage page;
        bool refused = false;
        try { page.js.eval_bytecode(source); }
        catch (const std::exception& e) {
            refused = std::string(e.what()).find("not supported by the bytecode compiler") != std::string::npos;
        }
        assert(refused);
    }
}
