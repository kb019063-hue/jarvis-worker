// Phase 1429, finding 1429: array literal holes and spread compile in the bytecode VM.
TEST(vm_array_holes_and_spread) {
    auto agree = [](const char* source, const char* expected) {
        TestPage walked;
        TestPage compiled;
        const std::string w = walked.js.eval(source).to_string();
        const std::string c = compiled.js.eval_bytecode(source).to_string();
        assert(w == expected);
        assert(c == expected);
    };
    auto refused = [](const char* source) {
        JsInterpreter interp;
        bool threw = false;
        try {
            (void)interp.compile_to_bytecode(source);
        } catch (const std::runtime_error&) {
            threw = true;
        }
        assert(threw);
    };

    // Former REFUSES entry from verify_bytecode_agreement.py.
    agree("try{throw [1]}catch([a]){{let [...a]=[...[3]];a}}", "3");

    // Array literal elisions (holes) vs explicit undefined vs trailing commas.
    agree("let a=[,];[a.length,a.hasOwnProperty(0),a[0]===undefined].join(',')", "1,false,true");
    agree("let a=[,,];[a.length,a.hasOwnProperty(0),a.hasOwnProperty(1)].join(',')", "2,false,false");
    agree("let a=[1,,3];[a.length,a.hasOwnProperty(0),a.hasOwnProperty(1),a.hasOwnProperty(2),a[0],a[1],a[2]].join(',')",
          "3,true,false,true,1,,3");
    agree("let a=[1,,3,];[a.length,a.hasOwnProperty(0),a.hasOwnProperty(1),a.hasOwnProperty(2),a.hasOwnProperty(3)].join(',')",
          "3,true,false,true,false");
    agree("let a=[1,,3,,];[a.length,a.hasOwnProperty(0),a.hasOwnProperty(1),a.hasOwnProperty(2),a.hasOwnProperty(3)].join(',')",
          "4,true,false,true,false");
    agree("let a=[,1,,2,];[a.length,a.hasOwnProperty(0),a.hasOwnProperty(1),a.hasOwnProperty(2),a.hasOwnProperty(3),Object.keys(a).join('|')].join(',')",
          "4,false,true,false,true,1|3");
    agree("let a=[1,undefined,,4];[a.hasOwnProperty(0),a.hasOwnProperty(1),a.hasOwnProperty(2),a.hasOwnProperty(3)].join(',')",
          "true,true,false,true");
    agree("JSON.stringify([1,,3,,])", "[1,null,3,null]");
    agree("let a=[1,,3].map(function(x){return x*2});[a.length,a.hasOwnProperty(0),a.hasOwnProperty(1),a.hasOwnProperty(2),a[0],a[2]].join(',')",
          "3,true,false,true,2,6");

    // Spread fills holes, mixes freely with holes, and evaluates left to right.
    agree("let a=[...[,1,,2,]];[a.length,a.hasOwnProperty(0),a.hasOwnProperty(1),a.hasOwnProperty(2),a.hasOwnProperty(3),a.join('|')].join(',')",
          "4,true,true,true,true,|1||2");
    agree("let a=[...[1,2],,4];[a.length,a.hasOwnProperty(0),a.hasOwnProperty(1),a.hasOwnProperty(2),a.hasOwnProperty(3)].join(',')",
          "4,true,true,false,true");
    agree("let a=[,,...[1,2],,,...[3],,];[a.length,Object.keys(a).join('|'),a.join(':')].join(',')",
          "8,2|3|6,::1:2:::3:");
    agree("let a=[...[...[,]]];[a.length,a.hasOwnProperty(0),a[0]===undefined].join(',')", "1,true,true");
    agree("let log=[];function p(v){log.push(v);return v}function s(v,r){log.push(v);return r}"
          "let a=[p(1),...s(2,[3,4]),p(5),,p(6)];a.join(',')+'|'+log.join(',')",
          "1,3,4,5,,6|1,2,5,6");

    // Strings, nested spreads, getters, Symbols, and source mutation isolation.
    agree("[...'abc'].join(',')", "a,b,c");
    agree("[...'a\\u{1F600}b'].length", "3");
    agree("[...''].length", "0");
    agree("[...[]].length", "0");
    agree("[...[...[1,,2]],,...[3]].length", "5");
    agree("let arr=[1,2,3];let a=[0,...arr,9];arr[1]=99;[a.join(','),arr.join(',')].join('|')", "0,1,2,3,9|1,99,3");
    agree("let s=[1,2];Object.defineProperty(s,1,{get:function(){return 99}});[...s].join(',')", "1,99");
    agree("let s=Symbol('k');let a=[s,,...[s]];[a.length,a[0]===s,a[2]===s].join(',')", "3,true,true");

    // Custom iterables, re-entrant compiled next(), return() not called on normal completion, and stress length.
    agree("let it={};it[Symbol.iterator]=function(){let i=0;return {next:function(){return i<4?{value:i++,done:false}:{done:true}}}};"
          "[...it].join(',')", "0,1,2,3");
    agree("function helper(n){return n>0?helper(n-1)+1:0}"
          "let it={};it[Symbol.iterator]=function(){let i=0;return {next:function(){return i<5?{value:helper(i++*2),done:false}:{done:true}}}};"
          "[...it].join(',')", "0,2,4,6,8");
    agree("let closed=0;let it={};it[Symbol.iterator]=function(){let i=0;return {next:function(){return i<2?{value:i++,done:false}:{done:true}},return:function(){closed++;return {done:true}}}};"
          "[...it].join(',')+'|'+closed", "0,1|0");
    agree("let it={};it[Symbol.iterator]=function(){let i=0;return {next:function(){return i<500?{value:i++,done:false}:{done:true}}}};"
          "let a=[-1,...it,500];[a.length,a[0],a[1],a[500],a[501]].join(',')", "502,-1,0,499,500");

    // GC rooting: target array, earlier pushed object, and iterable stay alive across collections inside next().
    agree("let first={v:100};let it={};it[Symbol.iterator]=function(){let i=0;return {next:function(){"
          "let junk={w:i};gc();if(i<3){return {value:{v:i++},done:false}}return {done:true}}}};"
          "let a=[first,,...it,{v:200}];gc();"
          "[a.length,a[0].v,a.hasOwnProperty(1),a[2].v,a[3].v,a[4].v,a[5].v].join(',')",
          "6,100,false,0,1,2,200");

    // Errors and stack unwinding across iterator lookup, next(), non-iterables, and later elements.
    agree("let it={};it[Symbol.iterator]=function(){let i=0;return {next:function(){if(i===2)throw 'boom';return {value:i++,done:false}}}};"
          "let r='ok';try{[1,...it,9]}catch(e){r='caught:'+e}r", "caught:boom");
    agree("let o={};Object.defineProperty(o,Symbol.iterator,{get:function(){throw 'bad'}});"
          "try{[...o];'ok'}catch(e){'caught:'+e}", "caught:bad");
    agree("let it={};it[Symbol.iterator]=function(){return {next:function(){return 42}}};"
          "try{[...it];'ok'}catch(e){e.name}", "TypeError");
    agree("try{[...null];'ok'}catch(e){e.name}", "TypeError");
    agree("try{[...undefined];'ok'}catch(e){e.name}", "TypeError");
    agree("try{[...42];'ok'}catch(e){e.name}", "TypeError");
    agree("try{[...{}];'ok'}catch(e){e.name}", "TypeError");
    agree("let log=[];function boom(){log.push('boom');throw 'E'}let r='ok';"
          "try{let a=[...[1,2],boom(),3]}catch(e){r='caught:'+e}finally{log.push('fin')}r+'|'+log.join(',')",
          "caught:E|boom,fin");

    // Arrays with >255 elements succeed via spread or hole; plain dense >255 stays refused.
    agree("let src=[];for(let i=0;i<300;i++)src.push(i);let a=[...src];[a.length,a[0],a[299]].join(',')", "300,0,299");
    std::string big_hole = "[";
    for (int i = 0; i < 255; ++i) big_hole += "1,";
    big_hole += ",256]";
    agree(("let a=" + big_hole + ";a.length").c_str(), "257");
    std::string big_plain = "[";
    for (int i = 0; i < 256; ++i) {
        if (i) big_plain += ",";
        big_plain += "1";
    }
    big_plain += "]";
    refused(big_plain.c_str());

    // Disassembly emits OP_ARRAY_PUSH, OP_ARRAY_HOLE, and OP_ARRAY_SPREAD with zero operands.
    {
        JsInterpreter interp;
        auto fn = interp.compile_to_bytecode("[1,,...[2]]");
        std::ostringstream out;
        fn->chunk.disassemble(out, "arr");
        const std::string dis = out.str();
        assert(dis.find("OP_ARRAY_PUSH") != std::string::npos);
        assert(dis.find("OP_ARRAY_HOLE") != std::string::npos);
        assert(dis.find("OP_ARRAY_SPREAD") != std::string::npos);
    }
}
