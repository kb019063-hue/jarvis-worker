// Phase 648: binding elisions and iterator-result side effects.
TEST(the_bytecode_vm_shadows_catch_bindings_with_elisions) {
    auto agree = [](const char* source, const char* expected) {
        { TestPage page; assert(page.js.eval(source).to_string() == expected); }
        { TestPage page; assert(page.js.eval_bytecode(source).to_string() == expected); }
    };
    // original refusal.
    agree("try{throw [1]}catch([a]){{let [,a]=[3,4];a}}", "4");
    // earlier holes and outer binding.
    agree("var s=\"\";try{throw [1]}catch([a]){{let [,,,a]=[2,3,4,5];s+=a}s+=\"/\"+a}String(s)", "5/1");
    // later holes and restored binding.
    agree("var s=\"\";try{throw [1]}catch([a]){{let [a,,,]=[3,4,5,6];s+=a}s+=a}String(s)", "31");
    // holes around name.
    agree("var s=\"\";try{throw [1]}catch([a]){{let [,,a,,]=[3,4,5,6,7];s+=a}s+=a}String(s)", "51");
    // exhausted before binding.
    agree("var s=\"\";try{throw [1]}catch([a]){{let [,,a]=[3];s+=String(a)}s+=\"/\"+a}String(s)", "undefined/1");
    // nested shadows.
    agree("var s=\"\";try{throw [1]}catch([a]){{let [,a]=[2,3];s+=a;{let [a,,]=[4,5];s+=a}s+=a}s+=a}String(s)", "3431");
    // shadow in loop.
    agree("var n=0,s=\"\";try{throw [1]}catch([a]){while(n++<3){let [,a]=[2,3];s+=a}s+=a}String(s)", "3331");
    // catch return.
    agree("function f(){try{throw [1]}catch([a]){{let [,a]=[2,3];return a}}}String(f())", "3");
    // catch break.
    agree("function f(){var s=\"\";while(true){try{throw [1]}catch([a]){{let [,a]=[2,3];s+=a;break}}}return s}String(f())", "3");
    // catch continue.
    agree("function f(){var n=0,s=\"\";while(n++<3){try{throw [1]}catch([a]){{let [,a]=[2,3];s+=a;continue}}}return s}String(f())", "333");
    // step value ignored.
    agree("var s=\"\",i=0,o={};o[Symbol.iterator]=function(){return {next:function(){i++;var r={done:false};Object.defineProperty(r,\"value\",{get:function(){s+=\"v\";return i}});return r},return:function(){s+=\"r\";return {}}}};var [,x]=o;String(s+\"/\"+x)", "vr/2");
    // trailing elision ignores value.
    agree("var s=\"\",i=0,o={};o[Symbol.iterator]=function(){return {next:function(){i++;var r={done:false};Object.defineProperty(r,\"value\",{get:function(){s+=\"v\";return i}});return r},return:function(){s+=\"r\";return {}}}};var [x,,]=o;String(s+\"/\"+x)", "vr/1");
    // all holes no value.
    agree("var s=\"\",o={};o[Symbol.iterator]=function(){return {next:function(){var r={done:false};Object.defineProperty(r,\"value\",{get:function(){throw \"V\"}});return r},return:function(){s+=\"r\";return {}}}};var [,,]=o;String(s)", "r");
    // catch pattern elision.
    agree("var s=\"\",i=0,o={};o[Symbol.iterator]=function(){return {next:function(){i++;var r={done:false};Object.defineProperty(r,\"value\",{get:function(){s+=\"v\";return i}});return r},return:function(){s+=\"r\";return {}}}};try{throw o}catch([,x]){s+=x}String(s)", "vr2");
    // builtin array get still runs.
    agree("var s=\"\",a=[1,2];Object.defineProperty(a,\"0\",{get:function(){s+=\"g\";return 7}});var [,x]=a;String(s+x)", "g2");
    // done getter failure does not close.
    agree("var s=\"\",o={};o[Symbol.iterator]=function(){return {next:function(){var r={};Object.defineProperty(r,\"done\",{get:function(){s+=\"d\";throw \"E\"}});return r},return:function(){s+=\"r\";return {}}}};try{var [,x]=o}catch(e){s+=e}String(s)", "dE");
    // value getter failure does not close.
    agree("var s=\"\",o={};o[Symbol.iterator]=function(){return {next:function(){var r={done:false};Object.defineProperty(r,\"value\",{get:function(){s+=\"v\";throw \"E\"}});return r},return:function(){s+=\"r\";return {}}}};try{var [x]=o}catch(e){s+=e}String(s)", "vE");
    // next nonobject no close.
    agree("var s=\"\",o={};o[Symbol.iterator]=function(){return {next:function(){s+=\"n\";return 1},return:function(){s+=\"r\";return {}}}};try{var [,x]=o}catch(e){s+=e.name}String(s)", "nTypeError");
    // nested inner failure closes outer.
    agree("var s=\"\",i={},o={};i[Symbol.iterator]=function(){return {next:function(){var r={};Object.defineProperty(r,\"done\",{get:function(){s+=\"d\";throw \"E\"}});return r},return:function(){s+=\"i\";return {}}}};o[Symbol.iterator]=function(){return {next:function(){s+=\"n\";return {value:i,done:false}},return:function(){s+=\"o\";return {}}}};try{var [[,x]]=o}catch(e){s+=e}String(s)", "ndoE");
    // custom array iterator shadow.
    agree("var s=\"\",i=0,old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){i++;var r={done:false};Object.defineProperty(r,\"value\",{get:function(){s+=\"v\";return i}});return r},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [,a,,]=[2,3];s+=a}}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "vr2/1");
    // custom iterator throws after binding.
    agree("var s=\"\",i=0,old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){i++;if(i==2)throw \"E\";return {value:9,done:false}},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [a,,]=[2,3];s+=a}}catch(e){s+=e}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "E/1");
    // custom close throws.
    agree("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){s+=\"n\";return {value:9,done:false}},return:function(){s+=\"r\";throw \"E\"}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [,a]=[2,3];s+=a}}catch(e){s+=e}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "nnrE/1");
    // shadow gc iterator.
    agree("var s=\"\",old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){gc();s+=\"n\";return {value:{v:9},done:false}},return:function(){gc();s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [,a,,]=[2,3];gc();s+=a.v}}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "nnnr9/1");
    // exhaustion does not read value.
    agree("var s=\"\",o={};o[Symbol.iterator]=function(){return {next:function(){var r={done:true};Object.defineProperty(r,\"value\",{get:function(){throw \"V\"}});return r},return:function(){s+=\"r\";return {}}}};var [,x]=o;String(s+\"/\"+x)", "/undefined");
    // default failure closes iterator.
    agree("var s=\"\",o={};o[Symbol.iterator]=function(){return {next:function(){return {value:undefined,done:false}},return:function(){s+=\"r\";return {}}}};function fail(){s+=\"f\";throw \"E\"}try{var [x=fail()]=o}catch(e){s+=e}String(s)", "frE");
    // done fails after shadow initialized.
    agree("var s=\"\",i=0,old=Array.prototype[Symbol.iterator];function iter(){return {next:function(){i++;var r={value:9};Object.defineProperty(r,\"done\",{get:function(){if(i==2){s+=\"d\";throw \"E\"}return false}});return r},return:function(){s+=\"r\";return {}}}}try{throw [1]}catch([a]){Array.prototype[Symbol.iterator]=iter;try{{let [a,,]=[2,3];s+=a}}catch(e){s+=e}finally{Array.prototype[Symbol.iterator]=old}s+=\"/\"+a}String(s)", "dE/1");
    // Assignment patterns use the same cursor in the tree-walker, while the
    // bytecode compiler still refuses destructuring assignment.
    {
        TestPage page;
        assert(page.js.eval("var s='',i=0,o={};o[Symbol.iterator]=function(){return {next:function(){i++;var r={done:false};Object.defineProperty(r,'value',{get:function(){s+='v';return i}});return r},return:function(){s+='r';return {}}}};var x;[,x]=o;String(s+'/'+x)").to_string() == "vr/2");
    }
    // Phase 936 added block TDZ and general multi-name/nested patterns; these now agree.
    auto throws_ref = [](const char* source) {
        {
            TestPage page; bool threw = false;
            try { page.js.run(source); }
            catch (const JsThrow& e) { threw = e.value.get_property("name").to_string() == "ReferenceError"; }
            assert(threw);
        }
        {
            TestPage page; bool threw = false;
            try { page.js.eval_bytecode(source); }
            catch (const JsThrow& e) { threw = e.value.get_property("name").to_string() == "ReferenceError"; }
            assert(threw);
        }
    };
    throws_ref("try{throw [1]}catch([a]){{let [,a=a]=[3];a}}");
    throws_ref("try{throw [1]}catch([a]){{let [,a]=[3,a];a}}");
    throws_ref("try{throw [1]}catch([a]){{a;let [,a]=[3,4];a}}");
    agree("try{throw [1]}catch([a]){{let [,a,b]=[3,4,5];a}}", "4");
    agree("try{throw [1]}catch([a]){{let [,[a]]=[3,[4]];a}}", "4");
    agree("try{throw [1]}catch([a]){switch(2){case 1:let x=3;case 2:{let [,a]=[3,4];a}}}", "4");
}
