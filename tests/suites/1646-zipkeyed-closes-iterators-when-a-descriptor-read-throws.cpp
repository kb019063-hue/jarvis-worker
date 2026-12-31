// Phase 1646, finding 1646: `Iterator.zipKeyed` did not close the iterators
// it had already opened when reading a later key's descriptor threw.
//
// §27.1.2 step 12 reads each key's descriptor with
// `iterables.[[GetOwnProperty]](key)` and puts IfAbruptCloseIterators on the
// result, as it does on the value read and on opening each iterator. The
// engine re-examines enumerability by peeking at the property table (and,
// for an exotic receiver, at its computed-property answer) — which does run
// a Proxy's `getOwnPropertyDescriptor` trap — but that one step stood
// outside the close-on-abrupt guard its neighbours had, so a throwing trap
// propagated with the opened iterators never closed: their `return` methods
// never ran. Measured on the base (`6a524ddb`): the first check below throws
// the trap's RangeError with an empty close log; the standard closes the
// opened iterators in reverse order, swallows their own failures against
// the pending throw, and rethrows the original. test262 at the pinned
// corpus: `built-ins/Iterator/zipKeyed` + `zip` 81/82, the one failure this
// mechanism. Node v22.22.3 has no `Iterator.zipKeyed` to differ against.
TEST(zipkeyed_closes_iterators_when_a_descriptor_read_throws) {
    TestPage page;
    using namespace litebird;
    JsValue result = page.js.eval(R"JS(
(function () {
    var failures = [], checks = 0;
    function check(name, fn) {
        checks++;
        try { if (fn() !== true) failures.push(name + ': wrong result'); }
        catch (e) { failures.push(name + ': unexpected ' + (e && e.name)); }
    }
    function closable(log, tag, boom) {
        return {
            next: function () { log.push('next ' + tag); return { done: true, value: undefined }; },
            return: function () {
                log.push('close ' + tag);
                if (boom) throw boom;
            },
        };
    }

    check('an abrupt descriptor read closes opened iterators backwards and rethrows', function () {
        var log = [], boom = new RangeError('boom-third');
        var iterables = new Proxy(
            { first: closable(log, 'first', new Error('close-boom')), second: closable(log, 'second') },
            {
                ownKeys: function (t) { return Reflect.ownKeys(t).concat('third'); },
                getOwnPropertyDescriptor: function (t, k) {
                    if (k === 'third') throw boom;
                    var d = Reflect.getOwnPropertyDescriptor(t, k);
                    if (d) return d;
                    return { value: undefined, writable: true, enumerable: true, configurable: true };
                },
                get: function (t, k) { return t[k]; },
            });
        var caught;
        try { Iterator.zipKeyed(iterables); } catch (e) { caught = e; }
        return caught === boom && log.join(';') === 'close second;close first';
    });
    check('an abrupt descriptor read on the first key closes nothing and rethrows', function () {
        var boom = new RangeError('boom-first');
        var iterables = new Proxy({}, {
            ownKeys: function () { return ['only']; },
            getOwnPropertyDescriptor: function () { throw boom; },
        });
        var caught;
        try { Iterator.zipKeyed(iterables); } catch (e) { caught = e; }
        return caught === boom;
    });
    check('an abrupt value read still closes what was opened', function () {
        var log = [], boom = new RangeError('boom-get');
        var iterables = new Proxy(
            { first: closable(log, 'first') },
            {
                ownKeys: function (t) { return Reflect.ownKeys(t).concat('second'); },
                getOwnPropertyDescriptor: function (t, k) {
                    return Reflect.getOwnPropertyDescriptor(t, k) ||
                        { value: undefined, writable: true, enumerable: true, configurable: true };
                },
                get: function (t, k) {
                    if (k === 'second') throw boom;
                    return t[k];
                },
            });
        var caught;
        try { Iterator.zipKeyed(iterables); } catch (e) { caught = e; }
        return caught === boom && log.join(';') === 'close first';
    });
    check('an abrupt iterator opening still closes what was opened', function () {
        var log = [], caught;
        try { Iterator.zipKeyed({ first: closable(log, 'first'), second: 42 }); }
        catch (e) { caught = e; }
        return caught instanceof TypeError && log.join(';') === 'close first';
    });
    check('ordinary zipKeyed still pairs values by key', function () {
        var zipped = Iterator.zipKeyed({
            a: [1, 2][Symbol.iterator](),
            b: ['x', 'y'][Symbol.iterator](),
        });
        var one = zipped.next(), two = zipped.next(), three = zipped.next();
        return one.done === false && one.value.a === 1 && one.value.b === 'x' &&
            two.done === false && two.value.a === 2 && two.value.b === 'y' &&
            three.done === true;
    });
    return failures.length ? failures.join('; ') : 'ok ' + checks;
})();
    )JS");

    assert(result.type == JsType::String);
    const std::string answer = result.string_val.str();
    if (answer.rfind("ok ", 0) != 0) std::fprintf(stderr, "%s\n", answer.c_str());
    assert(answer.rfind("ok ", 0) == 0);
}
