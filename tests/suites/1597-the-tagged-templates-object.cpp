// Phase 1597, finding 1597: what a tagged template's object is.
//
// §13.2.8 GetTemplateObject: the strings array and its `raw` are built once
// per call site per realm, frozen as arrays, `raw` its own hidden frozen
// array — and `new tag`...`` is `new (tag`...`)`: the tagged template is the
// MemberExpression `new` names, the tag runs with the template object, and
// the tag's result is what the `new` constructs (constructor-invocation.js).
// The engine built the object fresh on every evaluation and left it open,
// and the template never attached to `new`'s callee at all.

TEST(the_tagged_templates_object_is_the_realm_s_own) {
    TestPage page;
    JsInterpreter& js = page.js;
    auto run = [&](const std::string& source) { return js.eval(source).to_string(); };
    auto truthy = [&](const std::string& source) { return js.eval(source).is_truthy(); };

    // One call site, two evaluations: the same object (cache-same-site.js).
    assert(run("var log = []; function tag(t) { log.push(t); return t; }"
               "function site() { return tag`head${1}tail`; }"
               "site(); site();"
               "log[0] === log[1]") == "true");

    // A different call site is a different object (template-object-template-map.js).
    assert(run("var other = tag`head${1}tail`;"
               "log[0] !== other") == "true");

    // Two closures made from one factory share the site's object — the same
    // source location in the same script (cache-different-functions-same-site.js).
    assert(truthy("function factory() { return function () { return tag`head${1}tail`; }; }"
                  "var one = factory(), two = factory();"
                  "one() === two()"));
    assert(truthy("var loop = [];"
                  "for (var i = 0; i < 2; i++) loop.push(tag`head${1}tail`);"
                  "loop[0] === loop[1]"));

    // A re-parse of the same text is a new location (cache-eval-inner-function.js).
    assert(truthy("var evaled = []; function tag2(t) { evaled.push(t); return t; }"
                  "for (var a = 0; a < 2; a++) {"
                  "  eval(\"(function () { for (var b = 0; b < 2; b++) { tag2`x${a}${b}y`; } })();\");"
                  "}"
                  "evaled[0] === evaled[1] && evaled[1] !== evaled[2] && evaled[2] === evaled[3]"));

    // The object is a frozen array; `raw` is its own frozen array (template-object.js).
    assert(truthy("var t = log[0];"
                  "Array.isArray(t) && Array.isArray(t.raw) && Object.isFrozen(t) && Object.isFrozen(t.raw)"));
    // Its `raw` is {writable: false, enumerable: false, configurable: false},
    // an index {enumerable: true, writable: false, configurable: false}, and
    // `length` {enumerable: false, writable: false, configurable: false}.
    assert(run("JSON.stringify(Object.getOwnPropertyDescriptor(t, 'raw'))") ==
           "{\"value\":[\"head\",\"tail\"],\"writable\":false,\"enumerable\":false,\"configurable\":false}");
    assert(run("JSON.stringify(Object.getOwnPropertyDescriptor(t, '0'))") ==
           "{\"value\":\"head\",\"writable\":false,\"enumerable\":true,\"configurable\":false}");
    assert(run("JSON.stringify(Object.getOwnPropertyDescriptor(t, 'length'))") ==
           "{\"value\":2,\"writable\":false,\"enumerable\":false,\"configurable\":false}");
    // A write is refused: silently when the caller is sloppy, with the
    // language's TypeError when it is strict (template-object-frozen-*).
    assert(truthy("t.test262Prop = true; t.test262Prop === undefined"));
    assert(truthy("(function () {"
                  "  try { (function () { 'use strict'; t.test262Prop = true; })(); return false; }"
                  "  catch (e) { return e instanceof TypeError; }"
                  "})()"));
    // `raw` takes writes the same way, and the element too.
    assert(truthy("t.raw.test262Prop = true; t.raw.test262Prop === undefined &&"
                  "(function () {"
                  "  try { (function () { 'use strict'; t[0] = 'x'; })(); return false; }"
                  "  catch (e) { return e instanceof TypeError; }"
                  "})()"));

    // `new tag`...``: the tag runs with the template object and the `new`
    // constructs what the tag returned, with the parenthesized arguments —
    // and nothing else (constructor-invocation.js).
    assert(run("function C(x) { this.first = x ? x[0] : 'none'; this.argc = arguments.length; }"
               "var made = null;"
               "function tagc(t) { made = t; return C; }"
               "var inst = new tagc`first template`;") == "undefined");
    assert(truthy("inst instanceof C"));
    assert(truthy("made[0] === 'first template'"));
    assert(truthy("inst.argc === 0 && inst.first === 'none'"));
    // With a substitution the tag still receives only the template object;
    // the substitution is not an argument of the constructor either.
    assert(truthy("var made2 = null; function tagd(t) { made2 = t; return C; }"
                  "var inst2 = new tagd`a${5}b`;"
                  "inst2.argc === 0 && made2[1] === 'b'"));
    // Two evaluations of one `new` site see the same template object.
    assert(truthy("var seen = []; function tage(t) { seen.push(t); return C; }"
                  "function twice() { new tage`s`; }"
                  "twice(); twice();"
                  "seen[0] === seen[1]"));
}
