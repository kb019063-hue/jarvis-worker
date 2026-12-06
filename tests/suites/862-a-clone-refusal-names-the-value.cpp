// Phase 862, finding 862: the refusal a structured clone raises names the
// value it could not clone, not the kind the value belongs to.
//
// Phase 695 gave a function's refusal its own words -- `function(){} could not
// be cloned.` -- and left the rest of them saying "A symbol", "A WeakMap". Node
// v22.22.3 names the value in every case, and the two refusal paths (the
// MessagePort's and `structuredClone`'s) were both wrong in the same way, which
// is why this checks all three entry points for every case.
TEST(a_clone_refusal_names_the_value) {
    using namespace litebird;

    TestPage page;
    const std::string result = page.js.eval(R"JS(
        (function () {
            var failures = [];
            function describe(operation) {
                try {
                    operation();
                    return 'no error';
                } catch (e) {
                    return e.name + ': ' + e.message;
                }
            }
            function portPostMessage(value) {
                var channel = new MessageChannel();
                var result = describe(function () { channel.port1.postMessage(value); });
                channel.port1.close();
                channel.port2.close();
                return result;
            }
            function windowPostMessage(value) {
                return describe(function () { postMessage(value, '*'); });
            }
            function structuredCloneOf(value) {
                return describe(function () { structuredClone(value); });
            }
            // Every case writes what Node v22.22.3 answers, measured on the
            // 6th of December 2026 with `MessageChannel` and `structuredClone`.
            var cases = [
                [function () { return Symbol('s'); }, 'Symbol(s) could not be cloned.'],
                [function () { return Symbol(); }, 'Symbol() could not be cloned.'],
                [function () { return Symbol('a b'); }, 'Symbol(a b) could not be cloned.'],
                [function () { return Symbol.iterator; }, 'Symbol(Symbol.iterator) could not be cloned.'],
                [function () { return new WeakMap(); }, '#<WeakMap> could not be cloned.'],
                [function () { return new WeakSet(); }, '#<WeakSet> could not be cloned.'],
                [function () { return Promise.resolve(); }, '#<Promise> could not be cloned.'],
                // The cases Phase 695 settled, kept so this cannot regress them.
                [function () { return function(){}; }, 'function(){} could not be cloned.'],
                [function () { return class A{}; }, 'class A{} could not be cloned.']
            ];
            for (var i = 0; i < cases.length; i++) {
                var value = cases[i][0]();
                var expected = 'DataCloneError: ' + cases[i][1];
                if (portPostMessage(value) !== expected)
                    failures.push('MessagePort case ' + i + ': ' + portPostMessage(value));
                if (windowPostMessage(value) !== expected)
                    failures.push('Window case ' + i + ': ' + windowPostMessage(value));
                if (structuredCloneOf(value) !== expected)
                    failures.push('structuredClone case ' + i + ': ' + structuredCloneOf(value));
            }
            // A value that clones fine still clones: the refusal must not have
            // been bought by refusing more.
            var kept = [0, '', null, undefined, true, {}, [], new Map([[1, 2]]), new Date(0)];
            for (var j = 0; j < kept.length; j++) {
                if (structuredCloneOf(kept[j]) !== 'no error') failures.push('clones case ' + j);
            }
            var roundtrip = structuredClone({ a: [1, 2], b: 'x' });
            if (roundtrip.a[1] !== 2 || roundtrip.b !== 'x') failures.push('roundtrip');
            return failures.length === 0 ? cases.length * 3 + kept.length + 1 + ' ok' : failures.join(', ');
        })()
    )JS").to_string();
    assert(result == "37 ok");
}
