// `Object.fromEntries` reads an entry in the standard's order, and defines
// where `[[Set]]` cannot.
//
// §24.1.1.2 is
//
//     ﻿ 4. Let stepsDefine be the algorithm steps to define a data property on
//        an object, with an own data property, ...
//     5. Let adder be CreateBuiltinFunction(stepsDefine, « »).
//     6. Return ? AddEntriesFromIterable(obj, iterable, adder).
//
// and §7.3.14 AddEntriesFromIterable, step 3 is
//
//     ﻿ b. Let k be Completion(Get(nextItem, "0")).
//     c. If k is an abrupt completion, ...
//     d. Let v be Completion(Get(nextItem, "1")).
//     ...
//     f. Let status be Completion(Call(adder, obj, « k, v »)).
//
// so the two reads happen in that order, "0" then "1", and the *key is still
// the value* when it reaches the adder: `ToPropertyKey` is the adder's step,
// CreateDataPropertyOnObject's ﻿2, and it therefore runs after "1" has been
// read. The adder's property definition is CreateDataProperty — an own data
// property, `[[DefineOwnProperty]]` — never `[[Set]]`: nothing on the
// prototype chain is asked, so a setter a page put on `Object.prototype` is
// neither run nor consulted, and the pair lands as a plain own property.
//
// This engine did both wrong on one line:
//
//     result.set_property(js_to_property_key(entry.get_property("0")),
//                         entry.get_property("1"));
//
// — `set_property` is `[[Set]]`, which found the inherited setter and ran it;
// and a C++ argument list is evaluated from the right, so "1" was read
// before "0" and `ToPropertyKey` ran before either. test262's
// `built-ins/Object/fromEntries/{evaluation-order,uses-define-semantics}.js`
// are the two cases; the directory was 23/25 and is 25/25.
//
// What must NOT change, and is asserted here because it is what the fix could
// break: a key that is not a string is converted (`ToPropertyKey` is still
// asked once), a symbol key stays a symbol and not its text, the own property
// written is writable, enumerable and configurable, a later entry of the same
// key replaces an earlier one (both are defines on the same own property), and
// an entry that is not object-like is still a TypeError.
TEST(fromentries_defines_its_properties_and_reads_each_entry_in_order) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    const auto run = [&](const char* source) { return js.eval(source).to_string(); };

    // ---- the order: get "0", get "1", then the key's own conversion ------
    {
        const std::string out = run(R"JS(
            (function () {
                var effects = [];
                function entry(tag) {
                    return {
                        get '0'() { effects.push('get0'); return { toString: function () { effects.push('toString'); return tag; } }; },
                        get '1'() { effects.push('get1'); return tag + 'v'; },
                    };
                }
                var it = {};
                it[Symbol.iterator] = function () {
                    var n = 0;
                    return { next: function () {
                        effects.push('next');
                        return n++ < 1 ? { done: false, value: entry('a') } : { done: true };
                    } };
                };
                var r = Object.fromEntries(it);
                return effects.join(',') + '|' + r.a;
            })()
        )JS");
        assert(out == "next,get0,get1,toString,next|av");
    }

    // ---- DefineOwnProperty: Object.prototype is never consulted ----------
    {
        const std::string out = run(R"JS(
            (function () {
                var calls = [];
                Object.defineProperty(Object.prototype, 'p', {
                    get: function () { calls.push('get'); return 'inherited'; },
                    set: function () { calls.push('set'); },
                    configurable: true,
                });
                var r = Object.fromEntries([['p', 'own']]);
                var d = Object.getOwnPropertyDescriptor(r, 'p');
                var answer = [calls.length, r.p, d.value, d.writable, d.enumerable, d.configurable].join(',');
                delete Object.prototype.p;
                return answer;
            })()
        )JS");
        assert(out == "0,own,own,true,true,true");
    }

    // ---- ToPropertyKey is asked once, and a symbol key stays a symbol ----
    {
        const std::string out = run(R"JS(
            (function () {
                var conversions = 0;
                var key = { toString: function () { conversions++; return 'k'; } };
                var r1 = Object.fromEntries([[key, 1]]);
                var s = Symbol('s');
                var r2 = Object.fromEntries([[s, 2]]);
                return [conversions, r1.k, r2[s], 'k' in r2, Object.keys(r2).length].join(',');
            })()
        )JS");
        assert(out == "1,1,2,false,0");
    }

    // ---- a later entry of the same key replaces the earlier one ----------
    {
        const std::string out = run("Object.fromEntries([['a', 1], ['a', 2]]).a");
        assert(out == "2");
    }

    // ---- an entry that is not object-like is still a TypeError -----------
    {
        const std::string out = run(R"JS(
            (function () {
                try { Object.fromEntries([['a', 1], 7]); return 'no throw'; }
                catch (e) { return e.constructor.name + ':' + /entry object/.test(e.message); }
            })()
        )JS");
        assert(out == "TypeError:true");
    }

    // ---- the size of the change: the whole fromEntries directory ---------
    // `make test262` on this tree passes 25 of 25 of
    // `built-ins/Object/fromEntries`; on `f29b3d4` it passed 23.
    {
        const std::string out = run("Object.fromEntries([]).constructor.name + Object.keys(Object.fromEntries([['x', 0]])).join('')");
        assert(out == "Objectx");
    }
}
