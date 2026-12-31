// Phase 1311, finding 1311: `Intl` is not a name a script knows, so every
// `Intl.NumberFormat` call was a TypeError and no number a page printed in a
// place with separators was the number the browser prints.
//
// The oracle is Node v22.22.3, whose `Intl` is CLDR: each expected string below
// was read out of it, character for character — including the four gaps a
// terminal does not show (`U+00A0` before a currency code and before a French
// or German `%`, `U+202F` between French thousands, `U+00A0` before a French
// euro). The raw bytes are written as escapes so an editor cannot swallow them.
//
// What the suite holds, and what it deliberately does not: the four patterns
// this phase carries, the three styles, the fraction and integer digits,
// grouping on and off, the sign, NaN/Infinity and `-0`, the four errors the
// standard names, and the shape of `resolvedOptions`. Notation, significant
// digits, `signDisplay`, `formatToParts`, `DateTimeFormat` and the rest of
// `Intl` are open in `docs/tasks/1311-the-rest-of-intl.md`.
TEST(intl_numberformat_answers_the_four_locale_patterns) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    const std::string script = R"JS(
        (function () {
            const nbsp = '\u00A0';
            const narrow = '\u202F';
            const failures = [];
            const eq = (what, got, want) => {
                if (got !== want) failures.push(what + ': got ' + JSON.stringify(got) + ' want ' + JSON.stringify(want));
            };
            const kind = (Ctor, fn) => {
                try { fn(); return false; } catch (e) { return e instanceof Ctor; }
            };

            // ---- the object itself -----------------------------------------
            eq('Intl is an object', typeof Intl, 'object');
            eq('Intl tag', Object.prototype.toString.call(Intl), '[object Intl]');
            eq('NumberFormat is a function', typeof Intl.NumberFormat, 'function');
            eq('NumberFormat callable without new', typeof Intl.NumberFormat('en-US').format, 'function');
            eq('prototype tag', Object.prototype.toString.call(new Intl.NumberFormat('en-US')),
               '[object Intl.NumberFormat]');
            eq('constructor', new Intl.NumberFormat('en-US').constructor, Intl.NumberFormat);

            // ---- getCanonicalLocales ---------------------------------------
            eq('EN-us', Intl.getCanonicalLocales('EN-us')[0], 'en-US');
            eq('two tags', Intl.getCanonicalLocales(['en-us', 'FR-fr']).join(','), 'en-US,fr-FR');
            eq('script and region', Intl.getCanonicalLocales('zh-hant-tw')[0], 'zh-Hant-TW');
            eq('duplicates collapse', Intl.getCanonicalLocales(['en-US', 'en-us']).length, 1);
            eq('empty list', Intl.getCanonicalLocales([]).length, 0);
            eq('undefined', Intl.getCanonicalLocales(undefined).length, 0);
            eq('bad tag throws', kind(RangeError, () => Intl.getCanonicalLocales('en_US')), true);
            eq('too-short language throws', kind(RangeError, () => Intl.getCanonicalLocales('e')), true);

            // ---- decimal, the default style --------------------------------
            eq('en 0', new Intl.NumberFormat('en-US').format(0), '0');
            eq('en 1234.5', new Intl.NumberFormat('en-US').format(1234.5), '1,234.5');
            eq('en 1234567.891', new Intl.NumberFormat('en-US').format(1234567.891), '1,234,567.891');
            eq('en -0.5', new Intl.NumberFormat('en-US').format(-0.5), '-0.5');
            eq('en -0', new Intl.NumberFormat('en-US').format(-0), '-0');
            eq('en 1/3', new Intl.NumberFormat('en-US').format(1 / 3), '0.333');
            eq('en 999.999', new Intl.NumberFormat('en-US').format(999.999), '999.999');
            eq('en NaN', new Intl.NumberFormat('en-US').format(NaN), 'NaN');
            eq('en Infinity', new Intl.NumberFormat('en-US').format(Infinity), '\u221E');
            eq('en -Infinity', new Intl.NumberFormat('en-US').format(-Infinity), '-\u221E');
            eq('en 1e21', new Intl.NumberFormat('en-US').format(1e21),
               '1,000,000,000,000,000,000,000');
            eq('en string argument', new Intl.NumberFormat('en-US').format('1234.5'), '1,234.5');
            eq('no grouping', new Intl.NumberFormat('en-US', { useGrouping: false }).format(1234567.891),
               '1234567.891');
            eq('four integer digits', new Intl.NumberFormat('en-US', { minimumIntegerDigits: 4 }).format(12),
               '0,012');

            // ---- the four locale patterns ----------------------------------
            eq('fr 1234567.891', new Intl.NumberFormat('fr-FR').format(1234567.891),
               '1' + narrow + '234' + narrow + '567,891');
            eq('fr -0.5', new Intl.NumberFormat('fr-FR').format(-0.5), '-0,5');
            eq('de 1234567.891', new Intl.NumberFormat('de-DE').format(1234567.891), '1.234.567,891');
            eq('en-GB 1234.5', new Intl.NumberFormat('en-GB').format(1234.5), '1,234.5');
            // Phase 1677: a language is a tag of its own, as Node answers it.
            eq('fr language default', new Intl.NumberFormat('fr').resolvedOptions().locale, 'fr');
            eq('fr-CA keeps its tag', new Intl.NumberFormat('fr-CA').resolvedOptions().locale, 'fr-CA');
            eq('de language default', new Intl.NumberFormat('de').resolvedOptions().locale, 'de');
            eq('en language default', new Intl.NumberFormat('en').resolvedOptions().locale, 'en');
            eq('en-ZZ truncates', new Intl.NumberFormat('en-ZZ').resolvedOptions().locale, 'en');
            eq('unknown falls back', new Intl.NumberFormat('xx-YY').resolvedOptions().locale, 'en-US');
            eq('no locale', new Intl.NumberFormat().resolvedOptions().locale, 'en-US');

            // ---- percent ---------------------------------------------------
            eq('en percent', new Intl.NumberFormat('en-US', { style: 'percent' }).format(0.12), '12%');
            eq('en percent rounds', new Intl.NumberFormat('en-US', { style: 'percent' }).format(0.125), '13%');
            eq('en percent 1234.5678', new Intl.NumberFormat('en-US', { style: 'percent' }).format(1234.5678),
               '123,457%');
            eq('fr percent', new Intl.NumberFormat('fr-FR', { style: 'percent' }).format(0.12), '12' + nbsp + '%');
            eq('de percent', new Intl.NumberFormat('de-DE', { style: 'percent' }).format(0.12), '12' + nbsp + '%');

            // ---- currency --------------------------------------------------
            eq('en USD', new Intl.NumberFormat('en-US', { style: 'currency', currency: 'USD' }).format(1234.5),
               '$1,234.50');
            eq('en USD negative',
               new Intl.NumberFormat('en-US', { style: 'currency', currency: 'USD' }).format(-1234.5),
               '-$1,234.50');
            eq('en GBP', new Intl.NumberFormat('en-US', { style: 'currency', currency: 'GBP' }).format(1234.5),
               '\u00A31,234.50');
            eq('en EUR', new Intl.NumberFormat('en-US', { style: 'currency', currency: 'EUR' }).format(1234.5),
               '\u20AC1,234.50');
            eq('en USD code',
               new Intl.NumberFormat('en-US', { style: 'currency', currency: 'USD', currencyDisplay: 'code' })
                   .format(1234.5),
               'USD' + nbsp + '1,234.50');
            eq('en-GB USD is US$',
               new Intl.NumberFormat('en-GB', { style: 'currency', currency: 'USD' }).format(1234.5),
               'US$1,234.50');
            eq('fr EUR', new Intl.NumberFormat('fr-FR', { style: 'currency', currency: 'EUR' }).format(1234.5),
               '1' + narrow + '234,50' + nbsp + '\u20AC');
            eq('fr USD code',
               new Intl.NumberFormat('fr-FR', { style: 'currency', currency: 'USD', currencyDisplay: 'code' })
                   .format(1234.5),
               '1' + narrow + '234,50' + nbsp + 'USD');
            eq('de EUR', new Intl.NumberFormat('de-DE', { style: 'currency', currency: 'EUR' }).format(1234.5),
               '1.234,50' + nbsp + '\u20AC');
            eq('JPY has no minor unit',
               new Intl.NumberFormat('en-US', { style: 'currency', currency: 'JPY' }).format(1234.5),
               '\u00A51,235');
            eq('currency rounds half up',
               new Intl.NumberFormat('en-US', { style: 'currency', currency: 'USD' }).format(0.005),
               '$0.01');

            // ---- fraction digits -------------------------------------------
            eq('two fraction digits',
               new Intl.NumberFormat('en-US', { minimumFractionDigits: 2, maximumFractionDigits: 2 }).format(1),
               '1.00');
            eq('1.005 keeps the decimal it has',
               new Intl.NumberFormat('en-US', { minimumFractionDigits: 2, maximumFractionDigits: 2 }).format(1.005),
               '1.01');
            eq('0.125 rounds away from zero',
               new Intl.NumberFormat('en-US', { minimumFractionDigits: 2, maximumFractionDigits: 2 }).format(0.125),
               '0.13');
            eq('five fraction digits', new Intl.NumberFormat('en-US',
                   { minimumFractionDigits: 5, maximumFractionDigits: 5 }).format(1.5), '1.50000');
            eq('maximumFractionDigits 0 keeps 2.5 at 3',
               new Intl.NumberFormat('en-US', { maximumFractionDigits: 0 }).format(2.5), '3');
            eq('maximumFractionDigits 0 keeps 3.5 at 4',
               new Intl.NumberFormat('en-US', { maximumFractionDigits: 0 }).format(3.5), '4');
            eq('0.4999999 is below the tie',
               new Intl.NumberFormat('en-US', { maximumFractionDigits: 0 }).format(0.4999999), '0');

            // ---- the getter answers a bound function ------------------------
            eq('format is a getter', typeof Object.getOwnPropertyDescriptor(
                   Intl.NumberFormat.prototype, 'format').get, 'function');
            const nf = new Intl.NumberFormat('de-DE');
            eq('format identity differs', nf.format === nf.format, false);
            const detached = nf.format;
            eq('detached format', detached(1234.5), '1.234,5');
            eq('format length', detached.length, 1);

            // ---- resolvedOptions -------------------------------------------
            const resolved = new Intl.NumberFormat('en-US', { style: 'currency', currency: 'usd' })
                .resolvedOptions();
            eq('resolved locale', resolved.locale, 'en-US');
            eq('resolved numbering system', resolved.numberingSystem, 'latn');
            eq('resolved style', resolved.style, 'currency');
            eq('resolved currency is upper-cased', resolved.currency, 'USD');
            eq('resolved currencyDisplay', resolved.currencyDisplay, 'symbol');
            eq('resolved minimumIntegerDigits', resolved.minimumIntegerDigits, 1);
            eq('resolved minimumFractionDigits', resolved.minimumFractionDigits, 2);
            eq('resolved maximumFractionDigits', resolved.maximumFractionDigits, 2);
            eq('resolved useGrouping', new Intl.NumberFormat('en-US').resolvedOptions().useGrouping, 'auto');
            eq('resolved useGrouping off',
               new Intl.NumberFormat('en-US', { useGrouping: false }).resolvedOptions().useGrouping, false);

            // ---- supportedLocalesOf -----------------------------------------
            eq('supported', Intl.NumberFormat.supportedLocalesOf(['en-US', 'xx-YY', 'fr-FR']).join(','),
               'en-US,fr-FR');
            eq('supported none', Intl.NumberFormat.supportedLocalesOf('zz').length, 0);

            // ---- the errors the standard names ------------------------------
            eq('currency style needs a currency',
               kind(TypeError, () => new Intl.NumberFormat('en-US', { style: 'currency' })), true);
            eq('bad style', kind(RangeError, () => new Intl.NumberFormat('en-US', { style: 'scientific' })), true);
            eq('bad currency', kind(RangeError,
               () => new Intl.NumberFormat('en-US', { style: 'currency', currency: 'US' })), true);
            eq('minimum above maximum', kind(RangeError, () => new Intl.NumberFormat('en-US',
               { minimumFractionDigits: 3, maximumFractionDigits: 1 })), true);
            eq('minimumIntegerDigits 0', kind(RangeError,
               () => new Intl.NumberFormat('en-US', { minimumIntegerDigits: 0 })), true);
            eq('format on a stranger',
               kind(TypeError, () => Object.getOwnPropertyDescriptor(
                   Intl.NumberFormat.prototype, 'format').get.call({})), true);

            if (failures.length) return 'FAIL ' + failures.join(' | ');
            return 'ok';
        })()
    )JS";

    const std::string result = js.eval(script).to_string();
    if (result != "ok") {
        std::cerr << "Intl suite: " << result << "\n";
    }
    assert(result == "ok");
}
