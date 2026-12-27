// Phase 1400, finding 1400: `Number`, `BigInt`, and `Date` `toLocaleString`
// (and `Date.prototype.toLocale{Date,Time}String`) route through `Intl`,
// `Intl.NumberFormat` accepts `BigInt` via `ToNumeric`, and `Array` /
// `%TypedArray%.prototype.toLocaleString` forward `(locales, options)` to each
// element.
//
// Expected strings and error precedence were measured directly in Node v22.22.3
// over the four locale tables this engine carries (`en-US`, `en-GB`, `fr-FR`,
// `de-DE`).
TEST(tolocalestring_routes_through_intl) {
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
            const throwsKind = (what, Ctor, fn) => {
                try {
                    fn();
                    failures.push(what + ': expected ' + Ctor.name + ', returned normally');
                } catch (e) {
                    if (!(e instanceof Ctor)) {
                        failures.push(what + ': expected ' + Ctor.name + ', got ' + (e && e.name) + ': ' + e);
                    }
                }
            };

            const nbsp = '\u00A0';
            const narrow = '\u202F';

            // ---- Method lengths & names (ECMA-402 / ECMA-262) ----------------
            eq('Number.length', Number.prototype.toLocaleString.length, 0);
            eq('BigInt.length', BigInt.prototype.toLocaleString.length, 0);
            eq('Date.length', Date.prototype.toLocaleString.length, 0);
            eq('Date.date.length', Date.prototype.toLocaleDateString.length, 0);
            eq('Date.time.length', Date.prototype.toLocaleTimeString.length, 0);
            eq('Array.length', Array.prototype.toLocaleString.length, 0);
            eq('Int32Array.length', Int32Array.prototype.toLocaleString.length, 0);
            eq('BigInt64Array.length', BigInt64Array.prototype.toLocaleString.length, 0);

            // ---- Number.prototype.toLocaleString -----------------------------
            eq('num en-US', (1234567.891).toLocaleString('en-US'), '1,234,567.891');
            eq('num en-GB cur USD', (1234.5).toLocaleString('en-GB', { style: 'currency', currency: 'USD' }), 'US$1,234.50');
            eq('num fr-FR', (1234567.891).toLocaleString('fr-FR'), `1${narrow}234${narrow}567,891`);
            eq('num de-DE pct', (0.125).toLocaleString('de-DE', { style: 'percent' }), `13${nbsp}%`);
            eq('num de-DE pct frac', (0.125).toLocaleString('de-DE', { style: 'percent', maximumFractionDigits: 1 }), `12,5${nbsp}%`);
            eq('num -0 default', (-0).toLocaleString('en-US'), '-0');
            eq('num -0 negative', (-0).toLocaleString('en-US', { signDisplay: 'negative' }), '0');
            eq('num NaN always', (NaN).toLocaleString('en-US', { signDisplay: 'always' }), '+NaN');
            eq('num -Infinity', (-Infinity).toLocaleString('de-DE'), '-\u221E');
            eq('num boxed -0', (new Number(-0)).toLocaleString('en-US'), '-0');
            eq('num prim opts', (12345).toLocaleString('en-US', 42), '12,345');
            eq('num lookup matcher', (12345).toLocaleString('en-US', { localeMatcher: 'lookup' }), '12,345');
            eq('num sparse locales', (1234.5).toLocaleString([, 'de-DE']), '1.234,5');
            eq('num obj locale', (1234.5).toLocaleString([{ toString() { return 'fr-FR'; } }]), `1${narrow}234,5`);

            throwsKind('num locales null', TypeError, () => (1).toLocaleString(null));
            throwsKind('num options null', TypeError, () => (1).toLocaleString('en-US', null));
            throwsKind('num locale [undef]', TypeError, () => (1).toLocaleString([undefined]));
            throwsKind('num locale [sym]', TypeError, () => (1).toLocaleString([Symbol('en')]));
            throwsKind('num bad localeMatcher', RangeError, () => (1).toLocaleString('en-US', { localeMatcher: 'bad' }));
            throwsKind('num null localeMatcher', RangeError, () => (1).toLocaleString('en-US', { localeMatcher: null }));
            throwsKind('num brand BigInt', TypeError, () => Number.prototype.toLocaleString.call(1n));
            throwsKind('num brand String', TypeError, () => Number.prototype.toLocaleString.call('42'));

            // ---- BigInt.prototype.toLocaleString & Intl.NumberFormat(BigInt) -
            const big = 12344501000000000000000000000000000n;
            eq('big en-US exact', big.toLocaleString('en-US'), '12,344,501,000,000,000,000,000,000,000,000,000');
            eq('big de-DE neg', (-big).toLocaleString('de-DE'), '-12.344.501.000.000.000.000.000.000.000.000.000');
            eq('big fr-FR', big.toLocaleString('fr-FR'),
               `12${narrow}344${narrow}501${narrow}000${narrow}000${narrow}000${narrow}000${narrow}000${narrow}000${narrow}000${narrow}000${narrow}000`);
            eq('big 0n', (0n).toLocaleString('en-US'), '0');
            eq('big -0n', (-0n).toLocaleString('en-US'), '0');
            eq('big pct', (42n).toLocaleString('fr-FR', { style: 'percent', signDisplay: 'always' }), `+4${narrow}200${nbsp}%`);
            eq('big 0n pct', (0n).toLocaleString('en-US', { style: 'percent' }), '0%');
            eq('big cur EUR de-DE', (-1234n).toLocaleString('de-DE', { style: 'currency', currency: 'EUR' }), `-1.234,00${nbsp}\u20AC`);
            eq('big minFrac', (88776655n).toLocaleString('en-US', { minimumFractionDigits: 3 }), '88,776,655.000');
            eq('big minInt', (7n).toLocaleString('en-US', { minimumIntegerDigits: 4, useGrouping: false }), '0007');
            eq('big wrapper', Object(1234567n).toLocaleString('de-DE'), '1.234.567');

            const nfEn = new Intl.NumberFormat('en-US', { style: 'currency', currency: 'USD' });
            eq('NF format BigInt', nfEn.format(12345678901234567890n), '$12,345,678,901,234,567,890.00');
            eq('NF format Symbol.toPrimitive BigInt',
               nfEn.format({ [Symbol.toPrimitive](h) { return h === 'number' ? 42n : 99; } }), '$42.00');
            throwsKind('NF format Symbol', TypeError, () => nfEn.format(Symbol('x')));
            throwsKind('big brand Number', TypeError, () => BigInt.prototype.toLocaleString.call(1));
            throwsKind('big locales null', TypeError, () => (1n).toLocaleString(null));
            throwsKind('big options null', TypeError, () => (1n).toLocaleString('en-US', null));

            // ---- Date.prototype.toLocale{,Date,Time}String -------------------
            const d0 = new Date(Date.UTC(2026, 0, 2, 3, 4, 5));
            const d1 = new Date(Date.UTC(2026, 0, 2, 15, 4, 5));

            eq('date en-US all', d0.toLocaleString('en-US', { timeZone: 'UTC' }), '1/2/2026, 3:04:05 AM');
            eq('date en-US date', d0.toLocaleDateString('en-US', { timeZone: 'UTC' }), '1/2/2026');
            eq('date en-US time', d0.toLocaleTimeString('en-US', { timeZone: 'UTC' }), '3:04:05 AM');

            // 24h locales pad hour (`03:04:05`) when no timeZoneName is present,
            // and drop the leading zero only when both second and timeZoneName are present.
            eq('date en-GB all', d0.toLocaleString('en-GB', { timeZone: 'UTC' }), '02/01/2026, 03:04:05');
            eq('date en-GB date', d0.toLocaleDateString('en-GB', { timeZone: 'UTC' }), '02/01/2026');
            eq('date en-GB time', d0.toLocaleTimeString('en-GB', { timeZone: 'UTC' }), '03:04:05');
            eq('date en-GB pm', d1.toLocaleString('en-GB', { timeZone: 'UTC' }), '02/01/2026, 15:04:05');
            eq('date en-GB tz', d0.toLocaleString('en-GB', { timeZoneName: 'short', timeZone: 'UTC' }), '02/01/2026, 3:04:05 UTC');
            eq('date en-GB comp+tz',
               d0.toLocaleString('en-GB', {
                   year: 'numeric', month: 'long', day: 'numeric',
                   hour: 'numeric', minute: 'numeric', second: 'numeric',
                   timeZoneName: 'short', timeZone: 'UTC'
               }),
               '2 January 2026 at 3:04:05 UTC');

            eq('date fr-FR all', d0.toLocaleString('fr-FR', { timeZone: 'UTC' }), '02/01/2026 03:04:05');
            eq('date fr-FR date', d0.toLocaleDateString('fr-FR', { timeZone: 'UTC' }), '02/01/2026');
            eq('date fr-FR time', d0.toLocaleTimeString('fr-FR', { timeZone: 'UTC' }), '03:04:05');

            eq('date de-DE all', d0.toLocaleString('de-DE', { timeZone: 'UTC' }), '2.1.2026, 03:04:05');
            eq('date de-DE date', d0.toLocaleDateString('de-DE', { timeZone: 'UTC' }), '2.1.2026');
            eq('date de-DE time', d0.toLocaleTimeString('de-DE', { timeZone: 'UTC' }), '03:04:05');

            // ToDateTimeOptions default injection across modes
            eq('dateOnly + hour adds date defaults',
               d0.toLocaleDateString('en-US', { hour: 'numeric', timeZone: 'UTC' }), '1/2/2026, 3 AM');
            eq('timeOnly + year adds time defaults',
               d0.toLocaleTimeString('en-US', { year: 'numeric', timeZone: 'UTC' }), '2026, 3:04:05 AM');
            eq('dateOnly + tzName adds date defaults',
               d0.toLocaleDateString('en-US', { timeZoneName: 'short', timeZone: 'UTC' }), '1/2/2026, UTC');
            eq('timeOnly + tzName adds time defaults',
               d0.toLocaleTimeString('en-US', { timeZoneName: 'short', timeZone: 'UTC' }), '3:04:05 AM UTC');
            eq('dateStyle + timeStyle',
               d0.toLocaleString('en-US', { dateStyle: 'full', timeStyle: 'long', timeZone: 'UTC' }),
               'Friday, January 2, 2026 at 3:04:05 AM UTC');
            eq('dateStyle only',
               d0.toLocaleDateString('de-DE', { dateStyle: 'medium', timeZone: 'UTC' }), '02.01.2026');
            eq('timeStyle only',
               d0.toLocaleTimeString('fr-FR', { timeStyle: 'short', timeZone: 'UTC' }), '03:04');

            // NaN checks time_slot before touching locales/options; non-Date throws first
            eq('NaN date short-circuits', new Date(NaN).toLocaleString(null, { timeStyle: 'short' }), 'Invalid Date');
            eq('NaN dateOnly short-circuits', new Date(NaN).toLocaleDateString('en_US', { timeStyle: 'short' }), 'Invalid Date');
            eq('Infinity timeOnly short-circuits', new Date(Infinity).toLocaleTimeString(null, null), 'Invalid Date');
            throwsKind('Date brand check', TypeError, () => Date.prototype.toLocaleString.call({}));
            throwsKind('dateOnly forbids timeStyle', TypeError, () => d0.toLocaleDateString('en-US', { timeStyle: 'short' }));
            throwsKind('timeOnly forbids dateStyle', TypeError, () => d0.toLocaleTimeString('en-US', { dateStyle: 'short' }));
            throwsKind('locales before options', RangeError, () => d0.toLocaleDateString('en_US', { timeStyle: 'short' }));
            throwsKind('date options null', TypeError, () => d0.toLocaleString('en-US', null));
            throwsKind('date bad formatMatcher', RangeError, () => d0.toLocaleString('en-US', { formatMatcher: 'invalid' }));
            throwsKind('date bad localeMatcher', RangeError, () => d0.toLocaleString('en-US', { localeMatcher: 'invalid' }));

            // Object.prototype isolation, single getter evaluation, and Function options
            Object.prototype.year = '2-digit';
            Object.prototype.useGrouping = false;
            eq('Date undefined opts ignores Object.prototype',
               d0.toLocaleString('en-US', undefined), d0.toLocaleString('en-US'));
            eq('Number undefined opts ignores Object.prototype',
               (12345).toLocaleString('en-US', undefined), '12,345');
            eq('BigInt undefined opts ignores Object.prototype',
               (12345n).toLocaleString('en-US', undefined), '12,345');
            eq('Date {} inherits Object.prototype.year',
               d0.toLocaleDateString('en-US', { timeZone: 'UTC' }), '26');
            delete Object.prototype.year;
            delete Object.prototype.useGrouping;

            const explicitUndef = { year: undefined, timeZone: 'UTC' };
            eq('Date explicit undefined gets default',
               d0.toLocaleDateString('en-US', explicitUndef), '1/2/2026');
            eq('Date explicit undefined caller not mutated', explicitUndef.year, undefined);

            let yearGets = 0;
            const getterOpts = {
                get year() { yearGets++; return 'numeric'; },
                timeZone: 'UTC'
            };
            eq('Date getter result', d0.toLocaleDateString('en-US', getterOpts), '2026');
            eq('Date getter called once', yearGets, 1);

            const fnOpts = function () {};
            fnOpts.timeZone = 'UTC';
            fnOpts.month = 'long';
            eq('Date Function options', d0.toLocaleDateString('en-US', fnOpts), 'January');
            fnOpts.timeZone = 'Mars/Olympus';
            throwsKind('Date Function invalid timeZone', RangeError, () => d0.toLocaleString('en-US', fnOpts));

            // ---- Tainting Intl constructors does not affect toLocale* --------
            const origNF = Intl.NumberFormat;
            const origDTF = Intl.DateTimeFormat;
            Intl.NumberFormat = null;
            Intl.DateTimeFormat = null;
            eq('taint NF Number', (1234).toLocaleString('en-US'), '1,234');
            eq('taint NF BigInt', (1234n).toLocaleString('en-US'), '1,234');
            eq('taint DTF Date', d0.toLocaleDateString('en-US', { timeZone: 'UTC' }), '1/2/2026');
            Intl.NumberFormat = origNF;
            Intl.DateTimeFormat = origDTF;

            // ---- Array & TypedArray 2-arg forwarding and unboxed `this` -------
            eq('Array forwards locales+options',
               [1234.5, , null, undefined, 56789012345678901234n].toLocaleString('de-DE'),
               '1.234,5,,,,56.789.012.345.678.901.234');
            eq('Array forwards to Date',
               [1000, d0].toLocaleString('fr-FR', { timeZone: 'UTC' }),
               `1${narrow}000,02/01/2026 03:04:05`);

            const seenArgs = [];
            const spy = {
                toLocaleString() {
                    seenArgs.push(arguments.length + ':' + String(arguments[0]) + ':' + String(arguments[1]));
                    return 'S';
                }
            };
            [spy].toLocaleString();
            [spy].toLocaleString('fr-FR', { style: 'percent' });
            eq('Array spy args', seenArgs.join('|'), '2:undefined:undefined|2:fr-FR:[object Object]');

            eq('Int32Array forwards',
               new Int32Array([1000, -2000]).toLocaleString('de-DE', { minimumFractionDigits: 1 }),
               '1.000,0,-2.000,0');
            eq('BigInt64Array forwards',
               new BigInt64Array([1000n, -2000n]).toLocaleString('fr-FR', { style: 'currency', currency: 'EUR' }),
               `1${narrow}000,00${nbsp}\u20AC,-2${narrow}000,00${nbsp}\u20AC`);

            const savedNumTLS = Number.prototype.toLocaleString;
            Number.prototype.toLocaleString = function () {
                'use strict';
                return typeof this + ':' + arguments.length + ':' + arguments[0];
            };
            eq('TypedArray unboxed strict this + 2 args',
               new Uint8Array([7]).toLocaleString('en-GB', {}),
               'number:2:en-GB');
            Number.prototype.toLocaleString = savedNumTLS;

            // Shrinking RAB during element.toLocaleString makes remaining index OOB -> ""
            if (typeof ArrayBuffer === 'function') {
                const ab = new ArrayBuffer(16, { maxByteLength: 32 });
                const ta = new Int32Array(ab);
                ta[0] = 10;
                ta[1] = 20;
                let shrunk = false;
                const savedI = Number.prototype.toLocaleString;
                Number.prototype.toLocaleString = function (loc, opt) {
                    if (!shrunk) {
                        shrunk = true;
                        ab.resize(0);
                    }
                    return savedI.call(this, loc, opt);
                };
                eq('TypedArray shrinking RAB OOB', ta.toLocaleString('de-DE'), '10,,,');
                Number.prototype.toLocaleString = savedI;
            }

            // ---- GC safety under user getters --------------------------------
            const gcLoc = {
                length: 2,
                0: {
                    toString() {
                        const tmp = [];
                        for (let i = 0; i < 400; ++i) tmp.push({ i });
                        if (typeof gc === 'function') gc();
                        return 'fr-FR';
                    }
                },
                1: 'de-DE'
            };
            const gcOpts = {
                get timeZone() {
                    if (typeof gc === 'function') gc();
                    return 'UTC';
                },
                get year() {
                    if (typeof gc === 'function') gc();
                    return 'numeric';
                },
                month: 'long'
            };
            eq('GC stress Number', (1234.5).toLocaleString(gcLoc), `1${narrow}234,5`);
            eq('GC stress Date', d0.toLocaleDateString(gcLoc, gcOpts), 'janvier 2026');

            if (failures.length > 0) {
                throw new Error(failures.join('\n'));
            }
            return 'ok';
        })()
    )JS";

    const JsValue result = js.eval(script);
    assert(result.type == JsType::String && result.to_string() == "ok");
}
