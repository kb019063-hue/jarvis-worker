// Phase 1384, finding 1384: `Intl.ListFormat` (ECMA-402 §14) over the four
// locale tables this engine carries (`en-US`, `en-GB`, `fr-FR`, `de-DE`).
//
// The oracle is Node v22.22.3 (ICU with CLDR data). Every pattern across all
// four locales × three types (`conjunction`, `disjunction`, `unit`) × three
// styles (`long`, `short`, `narrow`), including `en-US` `&` short conjunction
// and Oxford comma vs `en-GB` without one, `de-DE` `unit` keeping `, ` for a
// pair and ` und ` at the end of three or more, and `formatToParts` dropping
// empty elements and merging adjacent literals, was read directly from Node.
TEST(intl_listformat_formats_the_four_locales_and_three_types) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    const std::string script = R"JS(
        (function () {
            const failures = [];
            const eq = (what, got, want) => {
                if (got !== want) {
                    failures.push(what + ': got ' + JSON.stringify(got) + ' want ' + JSON.stringify(want));
                }
            };
            const kind = (Ctor, fn) => {
                try { fn(); return false; } catch (e) { return e instanceof Ctor; }
            };

            // ---- descriptors & prototype shape ----------------------------
            eq('typeof ListFormat', typeof Intl.ListFormat, 'function');
            eq('Intl.ListFormat.length', Intl.ListFormat.length, 0);
            eq('Intl.ListFormat.name', Intl.ListFormat.name, 'ListFormat');
            eq('Intl.ListFormat non-enumerable',
               Object.prototype.propertyIsEnumerable.call(Intl, 'ListFormat'), false);

            const protoDesc = Object.getOwnPropertyDescriptor(Intl.ListFormat, 'prototype');
            eq('prototype non-writable', protoDesc.writable, false);
            eq('prototype non-enum', protoDesc.enumerable, false);
            eq('prototype non-config', protoDesc.configurable, false);

            const tagDesc = Object.getOwnPropertyDescriptor(Intl.ListFormat.prototype, Symbol.toStringTag);
            eq('toStringTag value', tagDesc.value, 'Intl.ListFormat');
            eq('toStringTag attrs', `${tagDesc.writable},${tagDesc.enumerable},${tagDesc.configurable}`,
               'false,false,true');

            const ctorDesc = Object.getOwnPropertyDescriptor(Intl.ListFormat.prototype, 'constructor');
            eq('constructor ref', ctorDesc.value, Intl.ListFormat);
            eq('constructor attrs', `${ctorDesc.writable},${ctorDesc.enumerable},${ctorDesc.configurable}`,
               'true,false,true');

            for (const [name, len] of [['format', 1], ['formatToParts', 1], ['resolvedOptions', 0]]) {
                const d = Object.getOwnPropertyDescriptor(Intl.ListFormat.prototype, name);
                eq(name + ' fn', typeof d.value, 'function');
                eq(name + ' len', d.value.length, len);
                eq(name + ' attrs', `${d.writable},${d.enumerable},${d.configurable}`, 'true,false,true');
            }
            const suppDesc = Object.getOwnPropertyDescriptor(Intl.ListFormat, 'supportedLocalesOf');
            eq('supportedLocalesOf len', suppDesc.value.length, 1);
            eq('supportedLocalesOf attrs',
               `${suppDesc.writable},${suppDesc.enumerable},${suppDesc.configurable}`, 'true,false,true');

            // ---- requires 'new', order & subclassing ------------------------
            eq('call without new throws', kind(TypeError, () => Intl.ListFormat()), true);
            eq('default toString', Object.prototype.toString.call(new Intl.ListFormat()),
               '[object Intl.ListFormat]');

            const order = [];
            const customProto = Object.create(Intl.ListFormat.prototype);
            const Ctor = (function () {}).bind();
            Object.defineProperty(Ctor, 'prototype', {
                get() { order.push('newTarget.prototype'); return customProto; }
            });
            const probed = Reflect.construct(Intl.ListFormat, [
                { get length() { order.push('locales.length'); return 0; } },
                {
                    get localeMatcher() { order.push('localeMatcher'); return 'lookup'; },
                    get type() { order.push('type'); return 'unit'; },
                    get style() { order.push('style'); return 'short'; }
                }
            ], Ctor);
            eq('ctor order', order.join(','),
               'newTarget.prototype,locales.length,localeMatcher,type,style');
            eq('Reflect.construct prototype', Object.getPrototypeOf(probed), customProto);

            class MyListFormat extends Intl.ListFormat {}
            const sub = new MyListFormat('en-GB', { type: 'disjunction' });
            eq('subclass instanceof', sub instanceof MyListFormat && sub instanceof Intl.ListFormat, true);
            eq('subclass format', sub.format(['a', 'b', 'c']), 'a, b or c');

            // Cross-realm fallback when newTarget.prototype is not an object.
            const host = document.documentElement || document.appendChild(document.createElement('html'));
            const other = host.appendChild(document.createElement('iframe')).contentWindow;
            const otherNt = new other.Function();
            otherNt.prototype = undefined;
            const cross = Reflect.construct(Intl.ListFormat, [], otherNt);
            eq('cross-realm fallback', Object.getPrototypeOf(cross), other.Intl.ListFormat.prototype);

            // ---- locales & options validation -------------------------------
            eq('default resolvedOptions', JSON.stringify(new Intl.ListFormat().resolvedOptions()),
               '{"locale":"en-US","type":"conjunction","style":"long"}');
            eq('en-GB-u-nu-latn', new Intl.ListFormat('en-GB-u-nu-latn').resolvedOptions().locale, 'en-GB');
            // Phase 1677: a bare language is answered as itself, as Node does.
            eq('fr -> fr', new Intl.ListFormat('fr').resolvedOptions().locale, 'fr');
            eq('fr-CA -> fr-CA', new Intl.ListFormat('fr-CA').resolvedOptions().locale, 'fr-CA');
            eq('de -> de', new Intl.ListFormat('de').resolvedOptions().locale, 'de');
            eq('xx-YY -> en-US', new Intl.ListFormat('xx-YY').resolvedOptions().locale, 'en-US');
            eq('sparse locales', new Intl.ListFormat([, 'en-GB']).resolvedOptions().locale, 'en-GB');
            eq('array-like locales', new Intl.ListFormat({ length: 2, 1: 'fr-FR' }).resolvedOptions().locale, 'fr-FR');
            eq('primitive symbol locales', new Intl.ListFormat(Symbol('x')).resolvedOptions().locale, 'en-US');
            eq('primitive number locales', new Intl.ListFormat(42).resolvedOptions().locale, 'en-US');
            eq('en-x-a valid', new Intl.ListFormat('en-x-a').resolvedOptions().locale, 'en');
            eq('en-u-ca-gregory valid', new Intl.ListFormat('en-u-ca-gregory').resolvedOptions().locale, 'en');

            eq('null locales', kind(TypeError, () => new Intl.ListFormat(null)), true);
            eq('number element', kind(TypeError, () => new Intl.ListFormat([42])), true);
            eq('null element', kind(TypeError, () => new Intl.ListFormat([null])), true);
            eq('symbol element', kind(TypeError, () => new Intl.ListFormat([Symbol()])), true);
            eq('dangling -u', kind(RangeError, () => new Intl.ListFormat('en-u')), true);
            eq('empty -u before -x', kind(RangeError, () => new Intl.ListFormat('en-u-x-a')), true);
            eq('dangling tkey', kind(RangeError, () => new Intl.ListFormat('en-t-t0')), true);
            eq('null options', kind(TypeError, () => new Intl.ListFormat('en-US', null)), true);
            eq('primitive options', kind(TypeError, () => new Intl.ListFormat('en-US', 'long')), true);
            eq('bad localeMatcher', kind(RangeError, () => new Intl.ListFormat('en-US', { localeMatcher: 'bad' })), true);
            eq('bad type', kind(RangeError, () => new Intl.ListFormat('en-US', { type: 'bad' })), true);
            eq('bad style', kind(RangeError, () => new Intl.ListFormat('en-US', { style: 'bad' })), true);

            // ---- all 36 locale x type x style patterns ----------------------
            const expected = {
                'en-US|conjunction|long':   ['A and B', 'A, B, and C', 'A, B, C, and D'],
                'en-US|conjunction|short':  ['A & B', 'A, B, & C', 'A, B, C, & D'],
                'en-US|conjunction|narrow': ['A, B', 'A, B, C', 'A, B, C, D'],
                'en-US|disjunction|long':   ['A or B', 'A, B, or C', 'A, B, C, or D'],
                'en-US|disjunction|short':  ['A or B', 'A, B, or C', 'A, B, C, or D'],
                'en-US|disjunction|narrow': ['A or B', 'A, B, or C', 'A, B, C, or D'],
                'en-US|unit|long':          ['A, B', 'A, B, C', 'A, B, C, D'],
                'en-US|unit|short':         ['A, B', 'A, B, C', 'A, B, C, D'],
                'en-US|unit|narrow':        ['A B', 'A B C', 'A B C D'],

                'en-GB|conjunction|long':   ['A and B', 'A, B and C', 'A, B, C and D'],
                'en-GB|conjunction|short':  ['A and B', 'A, B and C', 'A, B, C and D'],
                'en-GB|conjunction|narrow': ['A, B', 'A, B, C', 'A, B, C, D'],
                'en-GB|disjunction|long':   ['A or B', 'A, B or C', 'A, B, C or D'],
                'en-GB|disjunction|short':  ['A or B', 'A, B or C', 'A, B, C or D'],
                'en-GB|disjunction|narrow': ['A or B', 'A, B or C', 'A, B, C or D'],
                'en-GB|unit|long':          ['A, B', 'A, B, C', 'A, B, C, D'],
                'en-GB|unit|short':         ['A, B', 'A, B, C', 'A, B, C, D'],
                'en-GB|unit|narrow':        ['A B', 'A B C', 'A B C D'],

                'fr-FR|conjunction|long':   ['A et B', 'A, B et C', 'A, B, C et D'],
                'fr-FR|conjunction|short':  ['A et B', 'A, B et C', 'A, B, C et D'],
                'fr-FR|conjunction|narrow': ['A, B', 'A, B, C', 'A, B, C, D'],
                'fr-FR|disjunction|long':   ['A ou B', 'A, B ou C', 'A, B, C ou D'],
                'fr-FR|disjunction|short':  ['A ou B', 'A, B ou C', 'A, B, C ou D'],
                'fr-FR|disjunction|narrow': ['A ou B', 'A, B ou C', 'A, B, C ou D'],
                'fr-FR|unit|long':          ['A et B', 'A, B et C', 'A, B, C et D'],
                'fr-FR|unit|short':         ['A et B', 'A, B et C', 'A, B, C et D'],
                'fr-FR|unit|narrow':        ['A B', 'A B C', 'A B C D'],

                'de-DE|conjunction|long':   ['A und B', 'A, B und C', 'A, B, C und D'],
                'de-DE|conjunction|short':  ['A und B', 'A, B und C', 'A, B, C und D'],
                'de-DE|conjunction|narrow': ['A und B', 'A, B und C', 'A, B, C und D'],
                'de-DE|disjunction|long':   ['A oder B', 'A, B oder C', 'A, B, C oder D'],
                'de-DE|disjunction|short':  ['A oder B', 'A, B oder C', 'A, B, C oder D'],
                'de-DE|disjunction|narrow': ['A oder B', 'A, B oder C', 'A, B, C oder D'],
                'de-DE|unit|long':          ['A, B', 'A, B und C', 'A, B, C und D'],
                'de-DE|unit|short':         ['A, B', 'A, B und C', 'A, B, C und D'],
                'de-DE|unit|narrow':        ['A, B', 'A, B und C', 'A, B, C und D'],
            };

            for (const loc of ['en-US', 'en-GB', 'fr-FR', 'de-DE']) {
                for (const type of ['conjunction', 'disjunction', 'unit']) {
                    for (const style of ['long', 'short', 'narrow']) {
                        const key = `${loc}|${type}|${style}`;
                        const lf = new Intl.ListFormat(loc, { type, style });
                        const ro = lf.resolvedOptions();
                        eq(key + ' ro', `${ro.locale}|${ro.type}|${ro.style}`, key);
                        eq(key + ' 0', lf.format([]), '');
                        eq(key + ' 1', lf.format(['A']), 'A');
                        const [p2, p3, p4] = expected[key];
                        eq(key + ' 2', lf.format(['A', 'B']), p2);
                        eq(key + ' 3', lf.format(['A', 'B', 'C']), p3);
                        eq(key + ' 4', lf.format(['A', 'B', 'C', 'D']), p4);
                    }
                }
            }

            // Placeholder literals inside element strings are never re-substituted.
            const en = new Intl.ListFormat('en-US');
            eq('placeholder safety', en.format(['{1}', '{0}', 'C']), '{1}, {0}, and C');

            // ---- formatToParts ----------------------------------------------
            eq('parts empty', JSON.stringify(en.formatToParts([])), '[]');
            eq('parts one', JSON.stringify(en.formatToParts(['A'])), '[{"type":"element","value":"A"}]');
            eq('parts three', JSON.stringify(en.formatToParts(['A', 'B', 'C'])),
               '[{"type":"element","value":"A"},{"type":"literal","value":", "},' +
               '{"type":"element","value":"B"},{"type":"literal","value":", and "},' +
               '{"type":"element","value":"C"}]');
            eq('parts skip empty + merge literals',
               JSON.stringify(en.formatToParts(['', 'B', ''])),
               '[{"type":"literal","value":", "},{"type":"element","value":"B"},{"type":"literal","value":", and "}]');
            eq('parts skip middle empty + merge literals',
               JSON.stringify(en.formatToParts(['A', '', 'C'])),
               '[{"type":"element","value":"A"},{"type":"literal","value":", , and "},{"type":"element","value":"C"}]');
            eq('parts two empties', JSON.stringify(en.formatToParts(['', ''])),
               '[{"type":"literal","value":" and "}]');
            eq('parts is Array', Array.isArray(en.formatToParts(['A', 'B'])), true);

            // ---- iterables, iterator close & brand checks -------------------
            eq('format undefined', en.format(), '');
            eq('format string', en.format('abc'), 'a, b, and c');
            eq('format Set', en.format(new Set(['x', 'y', 'z'])), 'x, y, and z');
            function* gen() { yield 'p'; yield 'q'; }
            eq('format generator', en.format(gen()), 'p and q');
            eq('format null throws', kind(TypeError, () => en.format(null)), true);
            eq('format number throws', kind(TypeError, () => en.format(42)), true);
            eq('format sparse array throws', kind(TypeError, () => en.format(['a', , 'c'])), true);

            let closedOnBadValue = false;
            const badValueIter = {
                [Symbol.iterator]() {
                    return {
                        next() { return { value: 99, done: false }; },
                        return() { closedOnBadValue = true; return { done: true }; }
                    };
                }
            };
            eq('non-string item throws', kind(TypeError, () => en.format(badValueIter)), true);
            eq('non-string item closes iterator', closedOnBadValue, true);

            let closedOnNextThrow = false;
            const throwNextIter = {
                [Symbol.iterator]() {
                    return {
                        next() { throw new RangeError('next failed'); },
                        return() { closedOnNextThrow = true; return { done: true }; }
                    };
                }
            };
            eq('next throw propagates', kind(RangeError, () => en.format(throwNextIter)), true);
            eq('next throw skips return()', closedOnNextThrow, false);

            const unbound = en.format;
            eq('unbound format throws', kind(TypeError, () => unbound([])), true);
            eq('proto format throws', kind(TypeError, () => Intl.ListFormat.prototype.format([])), true);
            eq('proto formatToParts throws',
               kind(TypeError, () => Intl.ListFormat.prototype.formatToParts([])), true);
            eq('proto resolvedOptions throws',
               kind(TypeError, () => Intl.ListFormat.prototype.resolvedOptions()), true);
            eq('NumberFormat receiver throws',
               kind(TypeError, () => Intl.ListFormat.prototype.format.call(new Intl.NumberFormat(), [])), true);

            // ---- supportedLocalesOf -----------------------------------------
            eq('supportedLocalesOf',
               Intl.ListFormat.supportedLocalesOf(['en', 'en-GB-u-nu-latn', 'fr-FR', 'de-AT', 'xx-YY', 'en-gb']).join(','),
               'en,en-GB-u-nu-latn,fr-FR,de-AT,en-GB');
            eq('supported none', Intl.ListFormat.supportedLocalesOf('zz').length, 0);
            eq('supported null options',
               kind(TypeError, () => Intl.ListFormat.supportedLocalesOf(['en-US'], null)), true);
            eq('supported bad matcher',
               kind(RangeError, () => Intl.ListFormat.supportedLocalesOf(['en-US'], { localeMatcher: 'bad' })), true);

            let matcherGets = 0;
            Object.defineProperty(Object.prototype, 'localeMatcher', {
                configurable: true,
                get() { ++matcherGets; return 'best fit'; }
            });
            try {
                Intl.ListFormat.supportedLocalesOf([], 7);
                eq('supported ToObject boxes primitives', matcherGets, 1);
            } finally {
                delete Object.prototype.localeMatcher;
            }

            if (failures.length) return 'FAIL ' + failures.join(' | ');
            return 'ok';
        })()
    )JS";

    const std::string result = js.eval(script).to_string();
    if (result != "ok") {
        std::cerr << "Intl.ListFormat suite: " << result << "\n";
    }
    assert(result == "ok");
}
