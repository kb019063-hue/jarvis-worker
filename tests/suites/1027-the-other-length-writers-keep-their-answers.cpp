// Phase 1027, finding 1027: once an arguments object's `length` is its own
// property, the array methods that wrote it through the element count must
// still write it. A sloppy `push` on arguments raises the length to 4 and walks
// the pushed value; `delete arguments.length` followed by `apply` with the
// object as the argument list gives no arguments (ToLength of a missing
// length, not an error); and a negative `length` is no place at all, so
// `Array.from` of it is empty. The answers are Node v22.22.3's.
TEST(the_other_length_writers_keep_their_answers) {
    TestPage page;
    const std::string result = page.js.eval(R"JS(
        (function () {
            var out = [];
            out.push((function (a, b, c) { Array.prototype.push.call(arguments, 'p'); return arguments.length; })(1, 2, 3));
            out.push((function (a, b, c) { Array.prototype.push.call(arguments, 'p'); return [...arguments].join('/'); })(1, 2, 3));
            out.push((function () { delete arguments.length; return (function () { return arguments.length; }).apply(null, arguments); })());
            out.push((function () { arguments.length = -1; return Array.from(arguments).length; })(1, 2, 3));
            out.push((function () { arguments.length = -1; var n = 0; for (var v of arguments) n++; return n; })(1, 2, 3));
            out.push((function () { arguments[3] = 1; Array.prototype.push.call(arguments, 'p'); return arguments.length + ':' + arguments[4]; })(1, 2, 3));
            out.push((function () { Array.prototype.unshift.call(arguments, 'u'); return arguments.length; })(1, 2, 3));
            out.push((function () { Array.prototype.splice.call(arguments, 1, 0, 's', 't'); return arguments.length; })(1, 2, 3));
            out.push((function () { Array.prototype.pop.call(arguments); return arguments.length; })(1, 2, 3));
            out.push((function () { Object.defineProperty(arguments, 'length', { value: 7 }); return Object.getOwnPropertyDescriptor(arguments, 'length').configurable; })(1, 2));
            return out.join('|');
        })()
    )JS").to_string();
    assert(result == "4|1/2/3/p|0|0|0|4:undefined|4|5|2|true");
}
