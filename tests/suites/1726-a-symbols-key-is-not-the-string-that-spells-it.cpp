// Phase 1726, finding 1726: an iterator's symbol key is a key of its own.
//
// Until this phase a symbol's property key *was* the string a script spells
// when it writes the well-known name — `kIteratorKey` was `"@@iterator"`, and
// the engine also defined the literal properties `"Symbol.iterator"` and
// `"@@iterator"` beside the real symbol — so `'@@iterator' in []` was true,
// `[]['@@iterator']` was a function, and `[...{'@@iterator': f}]` iterated
// where Node answers false, undefined and a TypeError. The key now carries a
// byte after the `@@` that no script's string carries in practice, the
// literal aliases are gone, and `Object.keys`, `JSON.stringify` and `for…in`
// ask the symbol registry instead of the first two bytes, so a script's own
// `@@anything` property is an ordinary property again.
//
// Every expected line below is Node v22.22.3's answer, and every one is asked
// of the tree-walker and of the bytecode VM.
TEST(a_symbols_key_is_not_the_string_that_spells_it) {
    auto agree = [](const std::string& source, const std::string& expected) {
        TestPage walked;
        TestPage compiled;
        const std::string from_walker = walked.js.eval(source).to_string();
        const std::string from_vm = compiled.js.eval_bytecode(source).to_string();
        if (from_walker != expected) {
            std::fprintf(stderr, "walker: %s -> %s, want %s\n", source.c_str(), from_walker.c_str(), expected.c_str());
        }
        if (from_vm != expected) {
            std::fprintf(stderr, "vm: %s -> %s, want %s\n", source.c_str(), from_vm.c_str(), expected.c_str());
        }
        assert(from_walker == expected);
        assert(from_vm == expected);
    };

    // The string a symbol's key used to be is a string and nothing more.
    agree("'@@iterator' in []", "false");
    agree("'@@iterator' in {}", "false");
    agree("'@@iterator' in new Map()", "false");
    agree("typeof []['@@iterator']", "undefined");
    agree("typeof ''['@@iterator']", "undefined");
    agree("typeof new Map()['@@iterator']", "undefined");

    // And the literal alias the engine kept beside the symbol is gone.
    agree("'Symbol.iterator' in []", "false");
    agree("Object.getOwnPropertyNames(Array.prototype).indexOf('Symbol.iterator')", "-1");
    agree("Object.getOwnPropertyNames(Map.prototype).indexOf('Symbol.iterator')", "-1");
    agree("Object.getOwnPropertyNames(String.prototype).indexOf('Symbol.iterator')", "-1");

    // The symbol itself still answers, and is still the one function object
    // `values` is, on the prototype and through the chain.
    agree("typeof [][Symbol.iterator]", "function");
    agree("Array.prototype[Symbol.iterator] === Array.prototype.values", "true");
    agree("[][Symbol.iterator] === [][Symbol.iterator]", "true");
    agree("typeof ''[Symbol.iterator]", "function");
    agree("typeof new Set()[Symbol.iterator]", "function");
    agree("typeof new Map()[Symbol.iterator]", "function");
    agree("typeof Iterator.prototype[Symbol.iterator]", "function");
    agree("Object.getOwnPropertySymbols(Array.prototype).indexOf(Symbol.iterator) >= 0", "true");
    agree("Object.getOwnPropertySymbols(Map.prototype).indexOf(Symbol.iterator) >= 0", "true");
    agree("Object.getOwnPropertySymbols(Iterator.prototype).indexOf(Symbol.iterator) >= 0", "true");
    agree("String(Symbol.iterator)", "Symbol(Symbol.iterator)");
    agree("Symbol.iterator === Symbol.iterator", "true");

    // A script's own `@@` name is an ordinary property: it enumerates, it is
    // stringified, and it is not what `Symbol.iterator` reads.
    agree("var a=[];a['@@iterator']=1;Object.keys(a).join()", "@@iterator");
    agree("var a=[];a['@@iterator']=1;Object.getOwnPropertySymbols(a).length", "0");
    agree("JSON.stringify({'@@iterator':1})", "{\"@@iterator\":1}");
    agree("var s='';for(var k in {'@@iterator':1})s+=k;s", "@@iterator");
    agree("var a=[];a['@@iterator']=1;String(a['@@iterator'])+'|'+('@@iterator' in a)", "1|true");
    agree("var o=Object.create(Array.prototype);String('@@iterator' in o)+'|'+typeof o['@@iterator']", "false|undefined");

    // With no symbol of its own, an object with a `@@iterator` string does
    // not iterate — the spread and the for…of both refuse it.
    agree("try{[...{'@@iterator':function(){}}];'no'}catch(e){e.constructor.name}", "TypeError");
    agree("try{for(var x of {'@@iterator':function(){}});'no'}catch(e){e.constructor.name}", "TypeError");

    // The ways a real symbol is asked still work: the loop paths, the
    // collections, and the arguments object's own iterator.
    agree("[...new Set([1,2])].join()", "1,2");
    agree("[...new Map([[1,2]])].join()", "1,2");
    agree("(function(){return String('@@iterator' in arguments)+'|'+[...arguments].join()})(1,2)", "false|1,2");
    agree("var a=[1,2];a[Symbol.iterator]=function(){var i=0;return {next:function(){return i<2?{value:[9,8][i++],done:false}:{value:undefined,done:true}}}};[...a].join()", "9,8");
}
