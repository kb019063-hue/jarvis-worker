// Phase 1776, finding 1776: the other well-known symbols are keyed by their
// names no longer.
//
// Phase 1726 gave `Symbol.iterator` and `Symbol.asyncIterator` keys no script
// string can be. The other thirteen well-known symbols kept the string a
// script spells: their key was `"@@species"`, `"@@toStringTag"` and so on, so
// a script's own property with one of those string names was read as the
// symbol's slot — `Object.keys({'@@species':1})` was empty, `JSON.stringify`
// wrote `{}`, `for…in` visited nothing, and an object whose own string key was
// `@@toStringTag` answered as that tag to `Object.prototype.toString`
// (`[object X]` where Node answers `[object Object]`). Each key now carries a
// byte after the `@@` that no script's string carries, as the iterator's does,
// and the two key filters already asked the registry.
//
// Every expected value below is Node v22.22.3's answer, asked with
// `String(...)` of the same expression, and every one is asked of the
// tree-walker and of the bytecode VM.
TEST(the_other_well_known_symbols_keep_keys_of_their_own) {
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

    agree("'@@species' in {}", "false");
    agree("typeof ({})['@@species']", "undefined");
    agree("typeof Symbol.species", "symbol");
    agree("String(Symbol.species)", "Symbol(Symbol.species)");
    agree("'@@toStringTag' in {}", "false");
    agree("typeof ({})['@@toStringTag']", "undefined");
    agree("typeof Symbol.toStringTag", "symbol");
    agree("String(Symbol.toStringTag)", "Symbol(Symbol.toStringTag)");
    agree("'@@toPrimitive' in {}", "false");
    agree("typeof ({})['@@toPrimitive']", "undefined");
    agree("typeof Symbol.toPrimitive", "symbol");
    agree("String(Symbol.toPrimitive)", "Symbol(Symbol.toPrimitive)");
    agree("'@@hasInstance' in {}", "false");
    agree("typeof ({})['@@hasInstance']", "undefined");
    agree("typeof Symbol.hasInstance", "symbol");
    agree("String(Symbol.hasInstance)", "Symbol(Symbol.hasInstance)");
    agree("'@@match' in {}", "false");
    agree("typeof ({})['@@match']", "undefined");
    agree("typeof Symbol.match", "symbol");
    agree("String(Symbol.match)", "Symbol(Symbol.match)");
    agree("'@@matchAll' in {}", "false");
    agree("typeof ({})['@@matchAll']", "undefined");
    agree("typeof Symbol.matchAll", "symbol");
    agree("String(Symbol.matchAll)", "Symbol(Symbol.matchAll)");
    agree("'@@replace' in {}", "false");
    agree("typeof ({})['@@replace']", "undefined");
    agree("typeof Symbol.replace", "symbol");
    agree("String(Symbol.replace)", "Symbol(Symbol.replace)");
    agree("'@@search' in {}", "false");
    agree("typeof ({})['@@search']", "undefined");
    agree("typeof Symbol.search", "symbol");
    agree("String(Symbol.search)", "Symbol(Symbol.search)");
    agree("'@@split' in {}", "false");
    agree("typeof ({})['@@split']", "undefined");
    agree("typeof Symbol.split", "symbol");
    agree("String(Symbol.split)", "Symbol(Symbol.split)");
    agree("'@@unscopables' in {}", "false");
    agree("typeof ({})['@@unscopables']", "undefined");
    agree("typeof Symbol.unscopables", "symbol");
    agree("String(Symbol.unscopables)", "Symbol(Symbol.unscopables)");
    agree("'@@dispose' in {}", "false");
    agree("typeof ({})['@@dispose']", "undefined");
    agree("typeof Symbol.dispose", "symbol");
    agree("'@@asyncDispose' in {}", "false");
    agree("typeof ({})['@@asyncDispose']", "undefined");
    agree("typeof Symbol.asyncDispose", "symbol");
    agree("'@@isConcatSpreadable' in {}", "false");
    agree("typeof ({})['@@isConcatSpreadable']", "undefined");
    agree("typeof Symbol.isConcatSpreadable", "symbol");
    agree("String(Symbol.isConcatSpreadable)", "Symbol(Symbol.isConcatSpreadable)");
    agree("JSON.stringify({'@@species':1})", "{\"@@species\":1}");
    agree("Object.keys({'@@toStringTag':1}).join(',')", "@@toStringTag");
    agree("Object.getOwnPropertyNames(Array.prototype).filter(function(k){return k.indexOf('@@')===0;}).length", "0");
    agree("Object.getOwnPropertyNames(RegExp.prototype).filter(function(k){return k.indexOf('@@')===0;}).length", "0");
    agree("Object.getOwnPropertyNames(Object.prototype).filter(function(k){return k.indexOf('@@')===0;}).length", "0");
    agree("Object.getOwnPropertyNames(new Map()).filter(function(k){return k.indexOf('@@')===0;}).length", "0");
    agree("(function(){var o={'@@toStringTag':'X'};return Object.prototype.toString.call(o);})()", "[object Object]");
    agree("(function(){var o={'@@toPrimitive':function(){return 42;}};return String(+o);})()", "NaN");
    agree("(function(){var o={'@@toPrimitive':function(){return 42;}};return String(o+'');})()", "[object Object]");
    agree("(function(){class C{get [Symbol.toStringTag](){return 'C';}}return Object.prototype.toString.call(new C());})()", "[object C]");
    agree("(function(){class K{static [Symbol.hasInstance](x){return true;}}return 1 instanceof K;})()", "true");
    agree("Object.prototype.toString.call(Math)", "[object Math]");
    agree("Object.prototype.toString.call(JSON)", "[object JSON]");
    agree("Object.prototype.toString.call(Intl)", "[object Intl]");
    agree("Object.prototype.toString.call(new Intl.NumberFormat())", "[object Intl.NumberFormat]");
    agree("Object.prototype.toString.call(Array.prototype)", "[object Array]");
    agree("Object.prototype.toString.call(Object.create(null))", "[object Object]");
    agree("Array[Symbol.species] === Array", "true");
    agree("RegExp[Symbol.species] === RegExp", "true");
    agree("typeof RegExp.prototype[Symbol.match]", "function");
    agree("Object.getOwnPropertySymbols(RegExp.prototype).map(String).sort().join('|')", "Symbol(Symbol.match)|Symbol(Symbol.matchAll)|Symbol(Symbol.replace)|Symbol(Symbol.search)|Symbol(Symbol.split)");
    agree("Object.getOwnPropertySymbols(Array.prototype).map(String).sort().join('|')", "Symbol(Symbol.iterator)|Symbol(Symbol.unscopables)");
    agree("(function(){var seen=[];for(var k in {'@@unscopables':1,'@@species':2})seen.push(k);return seen.sort().join('|');})()", "@@species|@@unscopables");
    agree("delete ({'@@match':1})['@@match']", "true");
    agree("Object.getOwnPropertyDescriptor({'@@search':1},'@@search').enumerable", "true");
    agree("Object.getOwnPropertyDescriptor({'@@search':1},'@@search').writable", "true");
    agree("JSON.stringify(Object.assign({}, {'@@x':1,'@@species':2}))", "{\"@@x\":1,\"@@species\":2}");
    agree("Symbol.dispose === Symbol.dispose", "true");
    agree("String(Symbol.keyFor(Symbol.toStringTag))", "undefined");
    agree("Symbol.iterator in []", "true");
    agree("(function(){var n=0;for(var k in {'@@a':1})n++;return n;})()", "1");
    agree("String(Object.getOwnPropertySymbols(Array.prototype).filter(function(s){return String(s)==='Symbol(Symbol.unscopables)';}).length)", "1");
    agree("Symbol.dispose === Symbol.dispose", "true");
    agree("Symbol.asyncDispose === Symbol.asyncDispose", "true");
}
