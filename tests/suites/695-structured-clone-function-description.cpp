// Phase 695, finding 695: clone refusals name the source description of a
// function, and the direct and message-packet paths agree with V8's wording.
TEST(structured_clone_refusal_quotes_function_source) {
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
            var cases = [
                [function(){}, 'function(){}'],
                [function () {}, 'function () {}'],
                [function named(){}, 'function named(){}'],
                [class A{}, 'class A{}'],
                [()=>{}, '()=>{}'],
                [async function f(){}, 'async function f(){}'],
                [new Function('return 1'), 'function anonymous(\n) {\nreturn 1\n}'],
                [Math.max, 'function max() { [native code] }']
            ];
            for (var i = 0; i < cases.length; i++) {
                var value = cases[i][0];
                var expected = 'DataCloneError: ' + cases[i][1] + ' could not be cloned.';
                if (describe(function () { structuredClone(value); }) !== expected)
                    failures.push('structuredClone case ' + i);
                if (portPostMessage(value) !== expected)
                    failures.push('MessagePort.postMessage case ' + i);
                if (windowPostMessage(value) !== expected)
                    failures.push('Window.postMessage case ' + i);
            }
            return failures.length === 0 ? cases.length * 3 + ' ok' : failures.join(', ');
        })()
    )JS").to_string();
    assert(result == "24 ok");
}
