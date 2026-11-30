// Phase 570, finding 570: Symbol.prototype[Symbol.toPrimitive] is present and correct.
TEST(symbol_to_primitive_exists_and_behaves) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        // Basic presence and descriptor
        var sym = Symbol('a');
        var wrapped = Object(sym);
        var desc = Object.getOwnPropertyDescriptor(Symbol.prototype, Symbol.toPrimitive);
        var method = Symbol.prototype[Symbol.toPrimitive];
        var wrappedMethod = wrapped[Symbol.toPrimitive];

        // Invocations
        var hintArg = null;
        // Capture hint argument via a derived wrapper that wraps the builtin
        var hintSeen = null;
        // Direct primitive this
        var primResult = Symbol.prototype[Symbol.toPrimitive].call(sym, 'string');
        // Wrapped this
        var wrappedResult = Symbol.prototype[Symbol.toPrimitive].call(wrapped, 'number');
        // Hint value is passed through but ignored — result is still the symbol
        var defaultHintResult = wrappedMethod.call(wrapped, 'default');
        // Also check that the method ignores hint entirely (any string)
        var anyHintResult = method.call(sym, 'bogus');

        // Bad this values
        var badThisMessages = [];
        function tryBad(v){
            try{ Symbol.prototype[Symbol.toPrimitive].call(v, 'string'); badThisMessages.push('no-throw'); }
            catch(e){ badThisMessages.push(e.message || String(e)); }
        }
        tryBad({});
        tryBad(null);
        tryBad(undefined);
        tryBad(123);
        tryBad('hi');
        tryBad(Symbol.iterator); // this is a symbol primitive itself — should succeed
        var symbolIteratorOk = false;
        try{ symbolIteratorOk = Symbol.prototype[Symbol.toPrimitive].call(Symbol.iterator, 'string') === Symbol.iterator; }catch(e){}

        // ToPropertyKey preservation via wrapper
        var keyObj = Object(sym);
        var holder = {};
        holder[keyObj] = 42;
        var hasOwnViaWrapper = Object.prototype.hasOwnProperty.call(holder, sym);
        var hasOwnViaToString = Object.prototype.hasOwnProperty.call(holder, 'Symbol(a)');
        var getViaWrapper = holder[keyObj];
        // Also check Symbol key via Reflect.ownKeys style access
        var symKeyPreserved = (function(){
            var o = {}; var s = Symbol('k'); var w = Object(s); o[w] = 1; return o[s] === 1;
        })();

        // Implicit conversion: String(wrapped) should throw via Symbol->string, not produce "Symbol(...)"
        var stringThrows = false;
        try{ String(wrapped); } catch(e){ stringThrows = /Cannot convert a Symbol/.test(String(e)); }
    )JS");

    // Method exists
    assert(js.eval("typeof method === 'function'").to_string() == "true");
    assert(js.eval("typeof wrappedMethod === 'function'").to_string() == "true");
    assert(js.eval("method === wrappedMethod").to_string() == "true");
    // Name/length
    assert(js.eval("method.length === 1 && method.name === '[Symbol.toPrimitive]'").to_string() == "true");
    // Not a constructor (no prototype or throws on new — at least length/name are spec, constructor check is informative)
    // Descriptor
    assert(js.eval("desc !== undefined && desc.configurable === true && desc.enumerable === false && desc.writable === false").to_string() == "true");
    // Value identity
    assert(js.eval("desc.value === method").to_string() == "true");

    // Returns the underlying symbol
    assert(js.eval("primResult === sym").to_string() == "true");
    assert(js.eval("wrappedResult === sym").to_string() == "true");
    assert(js.eval("defaultHintResult === sym").to_string() == "true");
    assert(js.eval("anyHintResult === sym").to_string() == "true");

    // Bad this throws with specified message
    assert(js.eval("badThisMessages[0].indexOf('requires that') !== -1 && badThisMessages[0].indexOf('Symbol') !== -1").to_string() == "true");
    assert(js.eval("badThisMessages[1].indexOf('requires that') !== -1").to_string() == "true");
    assert(js.eval("badThisMessages[2].indexOf('requires that') !== -1").to_string() == "true");
    assert(js.eval("badThisMessages[3].indexOf('requires that') !== -1").to_string() == "true");
    assert(js.eval("badThisMessages[4].indexOf('requires that') !== -1").to_string() == "true");
    assert(js.eval("symbolIteratorOk === true").to_string() == "true");

    // ToPropertyKey via wrapper preserves symbol
    assert(js.eval("hasOwnViaWrapper === true").to_string() == "true");
    assert(js.eval("hasOwnViaToString === false").to_string() == "true");
    assert(js.eval("getViaWrapper === 42").to_string() == "true");
    assert(js.eval("symKeyPreserved === true").to_string() == "true");

    // Implicit conversion still correctly rejects Symbol->string
    assert(js.eval("stringThrows === true").to_string() == "true");
}
