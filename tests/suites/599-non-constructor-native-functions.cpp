// Phase 599, finding 599: a native function that the standard gives no
// [[Construct]] is refused by `new`, by `Reflect.construct` and as a class
// parent, and the refusal comes from the construction path rather than from
// the function's own body.
TEST(non_constructor_native_functions_are_refused_by_construction) {
    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var checks = 0, failures = [];
            function check(name, fn) {
                checks++;
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + e.name); }
            }
            function throwsTypeError(fn) {
                try { fn(); } catch (e) { return e instanceof TypeError; }
                return false;
            }
            function throwsTypeErrorSaying(fn, words) {
                try { fn(); } catch (e) {
                    return e instanceof TypeError && String(e.message).indexOf(words) >= 0;
                }
                return false;
            }
            // The four global numeric functions: §20.1.2.8, §20.1.2.11,
            // §20.1.2.13 and §20.1.2.14 give them no [[Construct]]. The mark
            // is on the cell, so `Number.parseInt` — the same function object
            // — is refused as well.
            var nonConstructors = [
                { name: 'parseInt', fn: parseInt, call: function (f) { return f('7') === 7; } },
                { name: 'parseFloat', fn: parseFloat, call: function (f) { return f('1.5') === 1.5; } },
                { name: 'isNaN', fn: isNaN, call: function (f) { return f(1) === false; } },
                { name: 'isFinite', fn: isFinite, call: function (f) { return f(1) === true; } },
                { name: 'Number.parseInt', fn: Number.parseInt, call: function (f) { return f('7') === 7; } },
                { name: 'Number.parseFloat', fn: Number.parseFloat, call: function (f) { return f('1.5') === 1.5; } }
            ];
            nonConstructors.forEach(function (entry) {
                var f = entry.fn;
                check(entry.name + ' refuses new', function () {
                    return throwsTypeError(function () { new f(); });
                });
                check(entry.name + ' refuses Reflect.construct', function () {
                    return throwsTypeError(function () { Reflect.construct(f, []); });
                });
                check(entry.name + ' refuses to be extended', function () {
                    // The refusal has to be the IsConstructor check, not the
                    // prototype-property check that catches a bound function.
                    return throwsTypeErrorSaying(function () { class X extends f {} }, 'not a constructor');
                });
                check(entry.name + ' still answers when called', function () {
                    return entry.call(f);
                });
            });
            // The test262 case of the row: a super call whose parent is a
            // non-constructor throws after the arguments were evaluated.
            check('super of a non-constructor throws after arguments', function () {
                var evaluatedArg = false, caught;
                class C extends Object {
                    constructor() {
                        try { super(evaluatedArg = true); } catch (err) { caught = err; }
                    }
                }
                Object.setPrototypeOf(C, parseInt);
                try { new C(); } catch (_) {}
                return caught instanceof TypeError && evaluatedArg === true;
            });
            // An accessor function has no [[Construct]] either, and the
            // refusal has to come from the construction path: before the mark
            // the getter's own body answered with its receiver error.
            var getters = [
                { name: 'Map.prototype.size', desc: Object.getOwnPropertyDescriptor(Map.prototype, 'size') },
                { name: 'Set.prototype.size', desc: Object.getOwnPropertyDescriptor(Set.prototype, 'size') },
                { name: 'Symbol.prototype.description', desc: Object.getOwnPropertyDescriptor(Symbol.prototype, 'description') }
            ];
            getters.forEach(function (entry) {
                check(entry.name + ' getter refuses new', function () {
                    return throwsTypeError(function () { new entry.desc.get(); });
                });
                check(entry.name + ' getter refuses Reflect.construct', function () {
                    return throwsTypeError(function () { Reflect.construct(entry.desc.get, []); });
                });
            });
            check('Map.prototype.size still reads', function () { return new Map().size === 0; });
            check('Symbol.prototype.description still reads', function () { return Symbol('x').description === 'x'; });
            // Built-ins the standard does give a [[Construct]] keep it: the
            // mark is on the cell of the ones above, not a rule about natives.
            var constructors = [
                { name: 'Number', fn: Number, args: [5], test: function (x) { return x instanceof Number && x.valueOf() === 5; } },
                { name: 'Array', fn: Array, args: [], test: function (x) { return x.length === 0; } },
                { name: 'Date', fn: Date, args: [0], test: function (x) { return x.getTime() === 0; } },
                { name: 'RegExp', fn: RegExp, args: ['a'], test: function (x) { return x.source === 'a'; } },
                { name: 'Map', fn: Map, args: [], test: function (x) { return x.size === 0; } },
                { name: 'Promise', fn: Promise, args: [function () {}], test: function (x) { return x instanceof Promise; } }
            ];
            constructors.forEach(function (entry) {
                check(entry.name + ' still constructs', function () {
                    return entry.test(new entry.fn(...entry.args));
                });
                check(entry.name + ' still passes Reflect.construct', function () {
                    return entry.test(Reflect.construct(entry.fn, entry.args));
                });
                check(entry.name + ' still extends', function () {
                    var X = class X extends entry.fn {};
                    return entry.test(new X(...entry.args));
                });
            });
            return failures.length ? failures.join('; ') : 'ok ' + checks;
        })();
    )JS");
    assert(result.type == JsType::String);
    if (result.string_val.str() != "ok 51") std::cerr << result.to_string() << '\n';
    assert(result.string_val.str() == "ok 51");
}
