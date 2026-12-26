// Phase 613: catch array bindings use lexical slots and iterator cleanup.
TEST(the_bytecode_vm_binds_a_catch_array) {
    auto agree = [](const char* source, const char* expected) {
        TestPage walked, compiled;
        assert(walked.js.eval(source).to_string() == expected);
        assert(compiled.js.eval_bytecode(source).to_string() == expected);
    };
    // original catch array refusal.
    agree("try { throw [1]; } catch ([e]) { e; }", "1");
    // two names.
    agree("try{throw [1,2]}catch([a,b]){String(a+\"/\"+b)}", "1/2");
    // holes and undefined.
    agree("try{throw [1,2]}catch([,a,b]){String(a+\"/\"+b)}", "2/undefined");
    // empty pattern.
    agree("var s=\"\";try{throw [1]}catch([]){s+=\"ok\"}String(s)", "ok");
    // rest binding.
    agree("try{throw [1,2,3]}catch([a,...r]){String(a+\"/\"+r.join(\"-\"))}", "1/2-3");
    // nested pattern.
    agree("try{throw [[1,2],3]}catch([[a,b],c]){String(a+\"/\"+b+\"/\"+c)}", "1/2/3");
    // string iterator.
    agree("try{throw \"abc\"}catch([a,,c]){String(a+c)}", "ac");
    // outer shadowing restored.
    agree("var a=7,s=\"\";try{throw [3]}catch([a]){s+=a}String(s+\"/\"+a)", "3/7");
    // local scopes restored.
    agree("function f(){let a=9,s=\"\";try{throw [3,4]}catch([a,b]){let x=5;s+=a+b+x}let z=6;return s+\"/\"+a+\"/\"+z}String(f())", "12/9/6");
    // assignment to catch name.
    agree("var a=7,s=\"\";try{throw [3]}catch([a]){a=4;s+=a}String(s+\"/\"+a)", "4/7");
    // catch without throw.
    agree("var s=\"\";try{s+=\"t\"}catch([a]){s+=\"c\"}finally{s+=\"f\"}String(s)", "tf");
    // outer handler catches non iterable.
    agree("var s=\"\";try{try{throw null}catch([a]){s+=\"body\"}}catch(e){s+=e.name}String(s)", "TypeError");
    // nested catch bindings.
    agree("var s=\"\";try{throw [1]}catch([a]){try{throw [2]}catch([b]){s+=a+b}}String(s)", "3");
    // finally after binding.
    agree("var s=\"\";try{throw [3]}catch([a]){s+=a}finally{s+=\"f\"}String(s)", "3f");
    // catch return with finally.
    agree("var s=\"\";function f(){try{throw [3]}catch([a]){return a}finally{s+=\"f\"}}String(f()+\"/\"+s)", "3/f");
    // binding references and gc.
    agree("function f(){let a={v:9};try{throw [{v:3}]}catch([b]){gc();return a.v+b.v}}String(f())", "12");
    // iterator early close.
    agree("var s=\"\",it={};it[Symbol.iterator]=function(){return {next:function(){s+=\"n\";return {value:3,done:false}},return:function(){s+=\"c\";return {}}}};try{throw it}catch([a]){s+=a}String(s)", "nc3");
    // iterator holes.
    agree("var s=\"\",it={};it[Symbol.iterator]=function(){return {next:function(){s+=\"n\";return {value:3,done:false}},return:function(){s+=\"c\";return {}}}};try{throw it}catch([,a]){s+=a}String(s)", "nnc3");
    // iterator close throws.
    agree("var s=\"\",it={};it[Symbol.iterator]=function(){return {next:function(){s+=\"n\";return {value:3,done:false}},return:function(){s+=\"c\";throw \"E\"}}};try{try{throw it}catch([a]){s+=\"b\"}finally{s+=\"f\"}}catch(e){s+=e}String(s)", "ncfE");
    // nested iterator binding failure.
    agree("var s=\"\",it={};it[Symbol.iterator]=function(){return {next:function(){s+=\"n\";return {value:null,done:false}},return:function(){s+=\"c\";return {}}}};try{try{throw it}catch([[a]]){s+=\"b\"}}catch(e){s+=e.name}String(s)", "ncTypeError");
    // iterator next throws.
    agree("var s=\"\",it={};it[Symbol.iterator]=function(){return {next:function(){s+=\"n\";throw \"E\"},return:function(){s+=\"c\";return {}}}};try{try{throw it}catch([a]){s+=\"b\"}}catch(e){s+=e}String(s)", "nE");
    // for of enclosing catch binding.
    agree("var s=\"\";for(var x of [1,2]){try{throw [x]}catch([a]){s+=a}}String(s)", "12");
    // repeated catches.
    agree("var s=\"\",n=0;while(n++<3){try{throw [n]}catch([a]){s+=a}}String(s)", "123");
    // gc during iteration and close.
    agree("var n=0,it={};it[Symbol.iterator]=function(){return {next:function(){gc();n++;return {value:{v:n},done:n>2}},return:function(){gc();return {}}}};try{throw it}catch([a,b]){gc();String(a.v+\"/\"+b.v)}", "1/2");
    // empty pattern rejects nonobject close result.
    agree("var s=\"\",it={};it[Symbol.iterator]=function(){return {next:function(){s+=\"n\";return {value:1,done:false}},return:function(){s+=\"r\";return 3}}};try{try{throw it}catch([]){s+=\"b\"}finally{s+=\"f\"}}catch(e){s+=e.name}String(s)", "rfTypeError");
    // nested array closes outer iterator.
    agree("var s=\"\",it={};it[Symbol.iterator]=function(){return {next:function(){s+=\"n\";return {value:[3],done:false}},return:function(){s+=\"r\";return {}}}};try{throw it}catch([[a]]){s+=a}String(s)", "nr3");
    // abrupt binding preserves original error over close error.
    agree("var s=\"\",it={};it[Symbol.iterator]=function(){return {next:function(){s+=\"n\";return {value:null,done:false}},return:function(){s+=\"r\";throw \"C\"}}};try{try{throw it}catch([[a]]){s+=\"b\"}}catch(e){s+=e.name}String(s)", "nrTypeError");
    // inner next failure closes only outer cursor.
    agree("var s=\"\",i={};i[Symbol.iterator]=function(){return {next:function(){s+=\"n\";throw \"E\"},return:function(){s+=\"i\";return {}}}};var o={};o[Symbol.iterator]=function(){return {next:function(){s+=\"N\";return {value:i,done:false}},return:function(){s+=\"o\";return {}}}};try{try{throw o}catch([[x]]){s+=\"b\"}}catch(e){s+=e}String(s)", "NnoE");
    // A destructuring catch parameter clashing with a binding of the same name in
    // its body is a SyntaxError before any compiler sees it (Phase 747), so these
    // are refused for that reason rather than by the bytecode compiler.
    for (const char* source : {
        "try{throw [1,2]}catch([a,a]){a}",
        "try{throw [1]}catch([a]){let a=3;a}",
        "try{throw [1]}catch([a]){var a=3;a}",
    }) {
        TestPage page;
        bool refused = false;
        try { page.js.eval_bytecode(source); }
        catch (const std::exception& e) {
            refused = std::string(e.what()).find("Identifier 'a' has already been declared") !=
                      std::string::npos;
        }
        assert(refused);
    }
    // Catch parameter defaults and computed keys now execute on the VM.
    agree("try{throw []}catch([a=1]){String(a)}", "1");
    agree("try{throw [[]]}catch([[a=1]]){String(a)}", "1");
    agree("try{throw {}}catch({a=1}){String(a)}", "1");
    agree("try{throw {a:1}}catch({['a']:a}){String(a)}", "1");
    // Phase 1410: closures inside destructuring catch compile with upvalues.
    agree("try{throw [1]}catch([a]){function f(){return a}f()}", "1");
    // Direct eval inside destructuring catch remains refused.
    for (const char* source : {
        "var x=1;try{throw [2]}catch([x]){eval(\"x\")}",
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
