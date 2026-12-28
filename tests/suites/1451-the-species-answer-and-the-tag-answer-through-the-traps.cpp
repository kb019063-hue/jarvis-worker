// Phase 1451, finding 1451: the species answer answers — the writes the array
// methods make into what ArraySpeciesCreate handed back, and the tag
// Object.prototype.toString brands, route through the internal methods when
// the answer is a proxy. CreateDataPropertyOrThrow is [[DefineOwnProperty]]:
// the splice fill logs a proxy answer's defineProperty trap and nothing else
// (Node v22.22.3), a falsish trap refuses with the proxy's own sentence, and
// the huge-length walk dies on the trap's throw instead of spinning. The
// builtin tag is IsArray's answer: a proxy of an array is "[object Array]",
// and the question is the unwrapping one.
TEST(the_species_answer_and_the_tag_answer_through_the_traps) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        var failures = [];
        function check(label, fn) {
            try {
                if (fn() !== true) failures.push(label + ': returned non-true');
            } catch (e) {
                failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e));
            }
        }
        function StopSplice() {}

        // The fill: CreateDataPropertyOrThrow is [[DefineOwnProperty]] — the
        // trap alone, in the order the places are read, then the length Set.
        check('splice logs the species answer defineProperty traps in spec order', () => {
            var log = [];
            var a = [0, 1];
            a.constructor = {};
            a.constructor[Symbol.species] = function(len) {
                return new Proxy(new Array(len), new Proxy({}, {
                    get(t, pk, r) { log.push(pk); }
                }));
            };
            var r = a.splice(0);
            var walked = log.join(',');
            // Reading the answer through the proxy adds get lookups of its
            // own; the log the spec pins is the one before any of that.
            return walked === 'defineProperty,defineProperty,set,getOwnPropertyDescriptor,defineProperty' &&
                r.length === 2 && r[0] === 0 && r[1] === 1;
        });
        // The length Set of the species answer walks the receiver: the set
        // trap is asked, then the descriptor consult and the define are the
        // fall-through's, both through the proxy.
        check('the length Set of a proxy answer asks set, then gopd, then define', () => {
            var log = [];
            var a = [0, 1];
            a.constructor = {};
            a.constructor[Symbol.species] = function(len) {
                return new Proxy(new Array(len), {
                    defineProperty(t, pk, d) { log.push('def:' + String(pk)); return Reflect.defineProperty(t, pk, d); },
                    getOwnPropertyDescriptor(t, pk) { log.push('gopd:' + String(pk)); return Reflect.getOwnPropertyDescriptor(t, pk); },
                    set(t, pk, v, r) { log.push('set:' + String(pk)); return Reflect.set(t, pk, v, r); },
                });
            };
            a.splice(0);
            return log.join(',') === 'def:0,def:1,set:length,gopd:length,def:length';
        });
        // A falsish defineProperty trap refuses with the proxy's own sentence.
        check('a falsish defineProperty trap refuses with its own sentence', () => {
            var a = [0];
            a.constructor = {};
            a.constructor[Symbol.species] = function(len) {
                return new Proxy([], { defineProperty() { return false; } });
            };
            try { a.splice(0); return false; } catch (e) {
                return e instanceof TypeError &&
                    e.message === "'defineProperty' on proxy: trap returned falsish for property '0'";
            }
        });
        // The walk dies on the trap's throw: a length past 2**53 never spins.
        check('a huge splice dies on the trap throw, having read only the places', () => {
            var traps = [];
            var targetLength;
            var array = ['no-hole', , 'stop'];
            array.constructor = { [Symbol.species]: function(n) { targetLength = n; return target; } };
            var source = new Proxy(array, {
                get(t, pk, r) { traps.push('sGet:' + String(pk)); if (pk === 'length') return 2 ** 53 + 2; return Reflect.get(t, pk, r); },
                has(t, pk, r) { traps.push('sHas:' + String(pk)); return Reflect.get(t, pk, r); },
            });
            var target = new Proxy([], {
                defineProperty(t, pk, d) {
                    traps.push('tDef:' + String(pk));
                    if (pk === '0' || pk === '1') return Reflect.defineProperty(t, pk, d);
                    throw new StopSplice();
                }
            });
            try { Array.prototype.splice.call(source, 0, 2 ** 53 + 4); return false; } catch (e) {
                if (!(e instanceof StopSplice)) return false;
            }
            return targetLength === 2 ** 53 - 1 &&
                traps.join(',') === 'sGet:length,sGet:constructor,sHas:0,sGet:0,tDef:0,sHas:1,sHas:2,sGet:2,tDef:2' &&
                target[0] === 'no-hole';
        });
        // The falsish refusal is the trap's own sentence even from the
        // or-throw of a *second* place: the walk stops there.
        check('a falsish trap mid-fill stops the walk with its sentence', () => {
            var seen = [];
            var c = [1, 2];
            c.constructor = {};
            c.constructor[Symbol.species] = function(len) {
                return new Proxy([], { defineProperty(t, pk, d) {
                    seen.push('def:' + String(pk));
                    return pk === '0';
                } });
            };
            try { c.splice(0); return false; } catch (e) {
                return e instanceof TypeError &&
                    e.message === "'defineProperty' on proxy: trap returned falsish for property '1'" &&
                    seen.join(',') === 'def:0,def:1';
            }
        });
        // The tag: a proxy of an array is "[object Array]", through
        // Array.prototype.toString's non-callable-join branch and directly.
        check('a proxy of an array is tagged Array', () =>
            Object.prototype.toString.call(new Proxy([1], { get(t, k) { return Reflect.get(t, k); } })) === '[object Array]');
        check('Array.prototype.toString on a proxy whose join is not callable says Array', () => {
            var p = new Proxy([1], {});
            p.join = undefined;   // own, through the proxy
            return Array.prototype.toString.call(p) === '[object Array]';
        });
        check('a proxy of a function and of a Date keep their tags', () =>
            Object.prototype.toString.call(new Proxy(() => {}, {})) === '[object Function]' &&
            Object.prototype.toString.call(new Proxy(new Date, {})) === '[object Object]');
        check('a revoked proxy throws from the tag lookup', () => {
            const handle = Proxy.revocable([1], {});
            handle.revoke();
            try { Object.prototype.toString.call(handle.proxy); return false; }
            catch (e) { return e instanceof TypeError; }
        });
        check('a plain object with a custom tag keeps the tag, and a string tag wins', () =>
            Object.prototype.toString.call({ [Symbol.toStringTag]: 'Foo' }) === '[object Foo]' &&
            Object.prototype.toString.call({ [Symbol.toStringTag]: 'Array' }) === '[object Array]');
        check('a plain array and arguments keep their answers', () =>
            Object.prototype.toString.call([1]) === '[object Array]' &&
            Object.prototype.toString.call((function() { return arguments; })()) === '[object Arguments]');
        // A non-array proxy is not an Array to the question: a proxy of an
        // object with array storage (arguments) is not tagged Array.
        check('a proxy of an arguments object is not tagged Array', () =>
            Object.prototype.toString.call(new Proxy((function() { return arguments; })(), {})) !== '[object Array]');
    )JS");
    const std::string failed = js.eval("failures.join('\\n')").to_string();
    if (!failed.empty()) std::cerr << "1451 failures:\n" << failed << "\n";
    assert(failed.empty());
}
