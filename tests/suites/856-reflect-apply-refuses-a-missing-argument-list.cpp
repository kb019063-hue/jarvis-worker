// Phase 856, finding 856: `Reflect.apply`'s third argument is read by
// CreateListFromArrayLike (ECMA-262 §28.1.1 step 3), which has no nullish
// clause. Node v22.22.3 throws `TypeError: CreateListFromArrayLike called on
// non-object` for a missing list, for null and for undefined alike, where
// this engine read them as the empty list `Function.prototype.apply` is
// allowed to take (§20.2.3.1 step 2.a) — the shortcut in
// `array_like_to_vector` is that method's, and it was answering for
// `Reflect` too. test262's `built-ins/Reflect/apply/
// arguments-list-is-not-array-like.js` is the failing test. The target is
// refused first (step 1 before step 3): a non-callable one runs no `length`
// getter in the list, as Node does not.
TEST(a_reflect_apply_list_that_is_not_an_object_is_refused) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    const std::string failures = js.eval(R"JS(
        (function () {
            var failures = [];
            var SENTENCE = 'TypeError: CreateListFromArrayLike called on non-object';
            function outcome(fn) {
                try { return 'value ' + fn(); }
                catch (e) { return e.name + ': ' + e.message; }
            }
            function check(name, want, got) {
                if (got !== want) failures.push(name + ': got "' + got + '", want "' + want + '"');
            }
            function f() { return arguments.length; }
            var count = 0;
            function g() { count++; return arguments.length; }

            // 1. Node's sentence for every list that is not an object: no
            //    third argument at all, then null, undefined and each
            //    primitive Node measures, Symbol among them.
            check('missing list', SENTENCE, outcome(function () { Reflect.apply(f, null); }));
            var bad = [undefined, null, 5, NaN, Infinity, -Infinity, true, false, 'ab', '', Symbol('s')];
            for (var i = 0; i < bad.length; ++i) {
                check('list ' + i, SENTENCE, (function (v) {
                    return outcome(function () { Reflect.apply(f, null, v); });
                })(bad[i]));
            }

            // 2. An object list still reads: no length, a length, an array.
            check('{} is the empty list', 'value 0', outcome(function () { return Reflect.apply(f, null, {}); }));
            check('array-like takes its one', 'value 1', outcome(function () { return Reflect.apply(f, null, { length: 1, 0: 7 }); }));
            check('array takes both', 'value 2', outcome(function () { return Reflect.apply(f, null, [1, 2]); }));

            // 3. The list is read before the call: a `length` getter runs
            //    for a callable target, its error is what escapes, and the
            //    target never runs.
            check('getter runs', 'Error: length getter ran', outcome(function () {
                return Reflect.apply(g, null, { get length() { throw new Error('length getter ran'); } });
            }));

            // 4. A non-callable target is refused before the list is read
            //    (step 1, not step 3): the words are `js_call`'s, the same
            //    `Reflect.apply(5, null, [1])` answers, and the getter in a
            //    bad list does not run for it.
            var nonCallable = outcome(function () { return Reflect.apply(5, null, [1]); });
            check('non-callable is a TypeError', 'TypeError', nonCallable.split(':')[0]);
            check('non-callable before a null list', nonCallable,
                  outcome(function () { return Reflect.apply(5, null, null); }));
            check('non-callable before a getter list', nonCallable, outcome(function () {
                return Reflect.apply(5, null, { get length() { throw new Error('length getter ran'); } });
            }));

            // 5. `Function.prototype.apply` keeps its nullish clause: the
            //    empty list for null and undefined, the sentence for a
            //    primitive — the shortcut in `array_like_to_vector` stays
            //    for it.
            check('fn.apply undefined', 'value 0', outcome(function () { return f.apply(null, undefined); }));
            check('fn.apply null', 'value 0', outcome(function () { return f.apply(null, null); }));
            check('fn.apply 5', SENTENCE, outcome(function () { return f.apply(null, 5); }));

            // Nothing called g: every throw above is before the call.
            check('g never ran', '0', String(count));
            return failures;
        })()
    )JS").to_string();

    if (!failures.empty()) std::cerr << failures << "\n";
    assert(failures.empty());
}
