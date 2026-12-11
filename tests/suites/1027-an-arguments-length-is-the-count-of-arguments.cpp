// Phase 1027, finding 1027: an `arguments` object's `length` is its own data
// property, the count of arguments passed (ECMA-262 §10.4.4.1). Nothing in
// §10.4.4 raises it, so a place written past the end leaves it where it is;
// it is writable, configurable and not enumerable; `arguments.length = n` is an
// ordinary write (no ArraySetLength, so -1 is stored, not refused); and a delete
// removes it. `make_array` had made the object an Array, whose length the
// writes raised. The answers are Node v22.22.3's.
TEST(an_arguments_length_is_the_count_of_arguments) {
    TestPage page;
    const std::string result = page.js.eval(R"JS(
        (function () {
            var out = [];
            out.push((function () { arguments[3] = NaN; return arguments.length; })(1, 2, 3));
            out.push((function () {
                var d = Object.getOwnPropertyDescriptor(arguments, 'length');
                return [d.value, d.writable, d.enumerable, d.configurable].join(',');
            })(1, 2));
            out.push((function () { arguments.length = 7; return arguments.length; })(1, 2));
            out.push((function () { arguments.length = 7; return Object.keys(arguments).join(','); })(1, 2));
            out.push((function () { arguments[5] = 9; return Object.keys(arguments).join(','); })(1, 2));
            out.push((function () { try { arguments.length = -1; return 'no throw'; } catch (e) { return e.name; } })(1));
            out.push((function () { arguments[3] = 1; return [...arguments].length; })(1, 2, 3));
            out.push((function () { arguments[3] = 1; return Array.prototype.join.call(arguments, '-'); })(1, 2, 3));
            out.push((function () { return delete arguments.length; })(1, 2));
            out.push((function () { delete arguments.length; return String(arguments.length); })(1, 2));
            out.push((function () { Object.defineProperty(arguments, 'length', { value: 5 }); return arguments.length; })(1, 2));
            out.push((function () { var r = []; for (var v of arguments) r.push(v); return r.join(','); })(1, 2));
            return out.join('|');
        })()
    )JS").to_string();
    assert(result == "3|2,true,false,true|7|0,1|0,1,5|no throw|3|1-2-3|true|undefined|5|1,2");
}
