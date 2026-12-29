// Phase 1391, finding 1391: `Intl.PluralRules`, which this engine did not have.
// The engine had `Intl.NumberFormat`, `Intl.DateTimeFormat` and
// `Intl.ListFormat`; a page asking which plural category a number is in — the
// question every `1 item` / `2 items` line asks — got a `TypeError` about an
// undefined constructor.
//
// The oracle is Node v22.22.3 (ICU with CLDR data), as it was for 1311, 1321,
// 1354, 1360 and 1364. 280 rows over the four locales, both types and
// thirty-five numbers each — zero, one and its neighbours, the teens that are
// English ordinals' exceptions, a million and its multiples, fractions,
// negatives, `NaN`, both infinities — plus 58 rows for the plural ranges, and
// the option rows below. Every expected string is that oracle's.
//
// What the rows pin:
//
//   * English and German cardinals are `one` for a bare 1 and `other` for
//     everything else; French is `one` for a zero integer part too (`0.5` is
//     `one`) and `many` for a whole million;
//   * English ordinals are `one`/`two`/`few` by the last digit, except the
//     teens 11, 12 and 13, and French ordinals are `one` for a bare 1 only;
//   * a fraction digit moves a category: `{minimumFractionDigits: 1}` makes
//     `select(1)` `other`, because the number it is asked about is `1.0`;
//   * a range is its own question: English answers `other` for every pair,
//     French `one` only for (`one`, `one`), German `one` for any left end
//     beside a `one` right end.
//
// The divergence this phase names and does not paper over: ICU keeps 18
// significant digits, and past that answers from an approximation —
// `select(1e18)` is `one` in `fr-FR` there and `many` by CLDR's own rule. This
// engine evaluates the standard's operands, so the rows below stop at 10^17,
// where the two agree, and the three cases past it are asserted against CLDR
// with the reason written beside them.
//
// The six rounding options of the number format (`roundingIncrement`,
// `roundingMode`, `roundingPriority`, `trailingZeroDisplay` and the two
// significant-digit limits) are refused by name rather than read and dropped,
// as `Intl.DateTimeFormat`'s unimplemented components are.
TEST(intl_pluralrules_answers_a_numbers_category) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    const std::string script = R"JS(
        (function () {
            const failures = [];
            const eq = (what, got, want) => {
                if (got !== want) failures.push(what + ': got ' + JSON.stringify(got) + ' want ' + JSON.stringify(want));
            };
            const kind = (Ctor, fn) => {
                try { fn(); return false; } catch (e) { return e instanceof Ctor; }
            };

        // ---- what Node v22.22.3 answers, one row per (locale, type, number)
        const rows = [
            ["en-US", "cardinal", "0", "other"],
            ["en-US", "cardinal", "1", "one"],
            ["en-US", "cardinal", "2", "other"],
            ["en-US", "cardinal", "3", "other"],
            ["en-US", "cardinal", "4", "other"],
            ["en-US", "cardinal", "5", "other"],
            ["en-US", "cardinal", "10", "other"],
            ["en-US", "cardinal", "11", "other"],
            ["en-US", "cardinal", "12", "other"],
            ["en-US", "cardinal", "13", "other"],
            ["en-US", "cardinal", "14", "other"],
            ["en-US", "cardinal", "20", "other"],
            ["en-US", "cardinal", "21", "other"],
            ["en-US", "cardinal", "22", "other"],
            ["en-US", "cardinal", "23", "other"],
            ["en-US", "cardinal", "100", "other"],
            ["en-US", "cardinal", "101", "other"],
            ["en-US", "cardinal", "102", "other"],
            ["en-US", "cardinal", "103", "other"],
            ["en-US", "cardinal", "111", "other"],
            ["en-US", "cardinal", "1000000", "other"],
            ["en-US", "cardinal", "2000000", "other"],
            ["en-US", "cardinal", "1000001", "other"],
            ["en-US", "cardinal", "1.5", "other"],
            ["en-US", "cardinal", "2.5", "other"],
            ["en-US", "cardinal", "0.5", "other"],
            ["en-US", "cardinal", "0", "other"],
            ["en-US", "cardinal", "-1", "one"],
            ["en-US", "cardinal", "-2", "other"],
            ["en-US", "cardinal", "NaN", "other"],
            ["en-US", "cardinal", "Infinity", "other"],
            ["en-US", "cardinal", "-Infinity", "other"],
            ["en-US", "cardinal", "0.1", "other"],
            ["en-US", "cardinal", "1", "one"],
            ["en-US", "cardinal", "999999", "other"],
            ["en-US", "ordinal", "0", "other"],
            ["en-US", "ordinal", "1", "one"],
            ["en-US", "ordinal", "2", "two"],
            ["en-US", "ordinal", "3", "few"],
            ["en-US", "ordinal", "4", "other"],
            ["en-US", "ordinal", "5", "other"],
            ["en-US", "ordinal", "10", "other"],
            ["en-US", "ordinal", "11", "other"],
            ["en-US", "ordinal", "12", "other"],
            ["en-US", "ordinal", "13", "other"],
            ["en-US", "ordinal", "14", "other"],
            ["en-US", "ordinal", "20", "other"],
            ["en-US", "ordinal", "21", "one"],
            ["en-US", "ordinal", "22", "two"],
            ["en-US", "ordinal", "23", "few"],
            ["en-US", "ordinal", "100", "other"],
            ["en-US", "ordinal", "101", "one"],
            ["en-US", "ordinal", "102", "two"],
            ["en-US", "ordinal", "103", "few"],
            ["en-US", "ordinal", "111", "other"],
            ["en-US", "ordinal", "1000000", "other"],
            ["en-US", "ordinal", "2000000", "other"],
            ["en-US", "ordinal", "1000001", "one"],
            ["en-US", "ordinal", "1.5", "other"],
            ["en-US", "ordinal", "2.5", "other"],
            ["en-US", "ordinal", "0.5", "other"],
            ["en-US", "ordinal", "0", "other"],
            ["en-US", "ordinal", "-1", "one"],
            ["en-US", "ordinal", "-2", "two"],
            ["en-US", "ordinal", "NaN", "other"],
            ["en-US", "ordinal", "Infinity", "other"],
            ["en-US", "ordinal", "-Infinity", "other"],
            ["en-US", "ordinal", "0.1", "other"],
            ["en-US", "ordinal", "1", "one"],
            ["en-US", "ordinal", "999999", "other"],
            ["en-GB", "cardinal", "0", "other"],
            ["en-GB", "cardinal", "1", "one"],
            ["en-GB", "cardinal", "2", "other"],
            ["en-GB", "cardinal", "3", "other"],
            ["en-GB", "cardinal", "4", "other"],
            ["en-GB", "cardinal", "5", "other"],
            ["en-GB", "cardinal", "10", "other"],
            ["en-GB", "cardinal", "11", "other"],
            ["en-GB", "cardinal", "12", "other"],
            ["en-GB", "cardinal", "13", "other"],
            ["en-GB", "cardinal", "14", "other"],
            ["en-GB", "cardinal", "20", "other"],
            ["en-GB", "cardinal", "21", "other"],
            ["en-GB", "cardinal", "22", "other"],
            ["en-GB", "cardinal", "23", "other"],
            ["en-GB", "cardinal", "100", "other"],
            ["en-GB", "cardinal", "101", "other"],
            ["en-GB", "cardinal", "102", "other"],
            ["en-GB", "cardinal", "103", "other"],
            ["en-GB", "cardinal", "111", "other"],
            ["en-GB", "cardinal", "1000000", "other"],
            ["en-GB", "cardinal", "2000000", "other"],
            ["en-GB", "cardinal", "1000001", "other"],
            ["en-GB", "cardinal", "1.5", "other"],
            ["en-GB", "cardinal", "2.5", "other"],
            ["en-GB", "cardinal", "0.5", "other"],
            ["en-GB", "cardinal", "0", "other"],
            ["en-GB", "cardinal", "-1", "one"],
            ["en-GB", "cardinal", "-2", "other"],
            ["en-GB", "cardinal", "NaN", "other"],
            ["en-GB", "cardinal", "Infinity", "other"],
            ["en-GB", "cardinal", "-Infinity", "other"],
            ["en-GB", "cardinal", "0.1", "other"],
            ["en-GB", "cardinal", "1", "one"],
            ["en-GB", "cardinal", "999999", "other"],
            ["en-GB", "ordinal", "0", "other"],
            ["en-GB", "ordinal", "1", "one"],
            ["en-GB", "ordinal", "2", "two"],
            ["en-GB", "ordinal", "3", "few"],
            ["en-GB", "ordinal", "4", "other"],
            ["en-GB", "ordinal", "5", "other"],
            ["en-GB", "ordinal", "10", "other"],
            ["en-GB", "ordinal", "11", "other"],
            ["en-GB", "ordinal", "12", "other"],
            ["en-GB", "ordinal", "13", "other"],
            ["en-GB", "ordinal", "14", "other"],
            ["en-GB", "ordinal", "20", "other"],
            ["en-GB", "ordinal", "21", "one"],
            ["en-GB", "ordinal", "22", "two"],
            ["en-GB", "ordinal", "23", "few"],
            ["en-GB", "ordinal", "100", "other"],
            ["en-GB", "ordinal", "101", "one"],
            ["en-GB", "ordinal", "102", "two"],
            ["en-GB", "ordinal", "103", "few"],
            ["en-GB", "ordinal", "111", "other"],
            ["en-GB", "ordinal", "1000000", "other"],
            ["en-GB", "ordinal", "2000000", "other"],
            ["en-GB", "ordinal", "1000001", "one"],
            ["en-GB", "ordinal", "1.5", "other"],
            ["en-GB", "ordinal", "2.5", "other"],
            ["en-GB", "ordinal", "0.5", "other"],
            ["en-GB", "ordinal", "0", "other"],
            ["en-GB", "ordinal", "-1", "one"],
            ["en-GB", "ordinal", "-2", "two"],
            ["en-GB", "ordinal", "NaN", "other"],
            ["en-GB", "ordinal", "Infinity", "other"],
            ["en-GB", "ordinal", "-Infinity", "other"],
            ["en-GB", "ordinal", "0.1", "other"],
            ["en-GB", "ordinal", "1", "one"],
            ["en-GB", "ordinal", "999999", "other"],
            ["fr-FR", "cardinal", "0", "one"],
            ["fr-FR", "cardinal", "1", "one"],
            ["fr-FR", "cardinal", "2", "other"],
            ["fr-FR", "cardinal", "3", "other"],
            ["fr-FR", "cardinal", "4", "other"],
            ["fr-FR", "cardinal", "5", "other"],
            ["fr-FR", "cardinal", "10", "other"],
            ["fr-FR", "cardinal", "11", "other"],
            ["fr-FR", "cardinal", "12", "other"],
            ["fr-FR", "cardinal", "13", "other"],
            ["fr-FR", "cardinal", "14", "other"],
            ["fr-FR", "cardinal", "20", "other"],
            ["fr-FR", "cardinal", "21", "other"],
            ["fr-FR", "cardinal", "22", "other"],
            ["fr-FR", "cardinal", "23", "other"],
            ["fr-FR", "cardinal", "100", "other"],
            ["fr-FR", "cardinal", "101", "other"],
            ["fr-FR", "cardinal", "102", "other"],
            ["fr-FR", "cardinal", "103", "other"],
            ["fr-FR", "cardinal", "111", "other"],
            ["fr-FR", "cardinal", "1000000", "many"],
            ["fr-FR", "cardinal", "2000000", "many"],
            ["fr-FR", "cardinal", "1000001", "other"],
            ["fr-FR", "cardinal", "1.5", "one"],
            ["fr-FR", "cardinal", "2.5", "other"],
            ["fr-FR", "cardinal", "0.5", "one"],
            ["fr-FR", "cardinal", "0", "one"],
            ["fr-FR", "cardinal", "-1", "one"],
            ["fr-FR", "cardinal", "-2", "other"],
            ["fr-FR", "cardinal", "NaN", "other"],
            ["fr-FR", "cardinal", "Infinity", "other"],
            ["fr-FR", "cardinal", "-Infinity", "other"],
            ["fr-FR", "cardinal", "0.1", "one"],
            ["fr-FR", "cardinal", "1", "one"],
            ["fr-FR", "cardinal", "999999", "other"],
            ["fr-FR", "ordinal", "0", "other"],
            ["fr-FR", "ordinal", "1", "one"],
            ["fr-FR", "ordinal", "2", "other"],
            ["fr-FR", "ordinal", "3", "other"],
            ["fr-FR", "ordinal", "4", "other"],
            ["fr-FR", "ordinal", "5", "other"],
            ["fr-FR", "ordinal", "10", "other"],
            ["fr-FR", "ordinal", "11", "other"],
            ["fr-FR", "ordinal", "12", "other"],
            ["fr-FR", "ordinal", "13", "other"],
            ["fr-FR", "ordinal", "14", "other"],
            ["fr-FR", "ordinal", "20", "other"],
            ["fr-FR", "ordinal", "21", "other"],
            ["fr-FR", "ordinal", "22", "other"],
            ["fr-FR", "ordinal", "23", "other"],
            ["fr-FR", "ordinal", "100", "other"],
            ["fr-FR", "ordinal", "101", "other"],
            ["fr-FR", "ordinal", "102", "other"],
            ["fr-FR", "ordinal", "103", "other"],
            ["fr-FR", "ordinal", "111", "other"],
            ["fr-FR", "ordinal", "1000000", "other"],
            ["fr-FR", "ordinal", "2000000", "other"],
            ["fr-FR", "ordinal", "1000001", "other"],
            ["fr-FR", "ordinal", "1.5", "other"],
            ["fr-FR", "ordinal", "2.5", "other"],
            ["fr-FR", "ordinal", "0.5", "other"],
            ["fr-FR", "ordinal", "0", "other"],
            ["fr-FR", "ordinal", "-1", "one"],
            ["fr-FR", "ordinal", "-2", "other"],
            ["fr-FR", "ordinal", "NaN", "other"],
            ["fr-FR", "ordinal", "Infinity", "other"],
            ["fr-FR", "ordinal", "-Infinity", "other"],
            ["fr-FR", "ordinal", "0.1", "other"],
            ["fr-FR", "ordinal", "1", "one"],
            ["fr-FR", "ordinal", "999999", "other"],
            ["de-DE", "cardinal", "0", "other"],
            ["de-DE", "cardinal", "1", "one"],
            ["de-DE", "cardinal", "2", "other"],
            ["de-DE", "cardinal", "3", "other"],
            ["de-DE", "cardinal", "4", "other"],
            ["de-DE", "cardinal", "5", "other"],
            ["de-DE", "cardinal", "10", "other"],
            ["de-DE", "cardinal", "11", "other"],
            ["de-DE", "cardinal", "12", "other"],
            ["de-DE", "cardinal", "13", "other"],
            ["de-DE", "cardinal", "14", "other"],
            ["de-DE", "cardinal", "20", "other"],
            ["de-DE", "cardinal", "21", "other"],
            ["de-DE", "cardinal", "22", "other"],
            ["de-DE", "cardinal", "23", "other"],
            ["de-DE", "cardinal", "100", "other"],
            ["de-DE", "cardinal", "101", "other"],
            ["de-DE", "cardinal", "102", "other"],
            ["de-DE", "cardinal", "103", "other"],
            ["de-DE", "cardinal", "111", "other"],
            ["de-DE", "cardinal", "1000000", "other"],
            ["de-DE", "cardinal", "2000000", "other"],
            ["de-DE", "cardinal", "1000001", "other"],
            ["de-DE", "cardinal", "1.5", "other"],
            ["de-DE", "cardinal", "2.5", "other"],
            ["de-DE", "cardinal", "0.5", "other"],
            ["de-DE", "cardinal", "0", "other"],
            ["de-DE", "cardinal", "-1", "one"],
            ["de-DE", "cardinal", "-2", "other"],
            ["de-DE", "cardinal", "NaN", "other"],
            ["de-DE", "cardinal", "Infinity", "other"],
            ["de-DE", "cardinal", "-Infinity", "other"],
            ["de-DE", "cardinal", "0.1", "other"],
            ["de-DE", "cardinal", "1", "one"],
            ["de-DE", "cardinal", "999999", "other"],
            ["de-DE", "ordinal", "0", "other"],
            ["de-DE", "ordinal", "1", "other"],
            ["de-DE", "ordinal", "2", "other"],
            ["de-DE", "ordinal", "3", "other"],
            ["de-DE", "ordinal", "4", "other"],
            ["de-DE", "ordinal", "5", "other"],
            ["de-DE", "ordinal", "10", "other"],
            ["de-DE", "ordinal", "11", "other"],
            ["de-DE", "ordinal", "12", "other"],
            ["de-DE", "ordinal", "13", "other"],
            ["de-DE", "ordinal", "14", "other"],
            ["de-DE", "ordinal", "20", "other"],
            ["de-DE", "ordinal", "21", "other"],
            ["de-DE", "ordinal", "22", "other"],
            ["de-DE", "ordinal", "23", "other"],
            ["de-DE", "ordinal", "100", "other"],
            ["de-DE", "ordinal", "101", "other"],
            ["de-DE", "ordinal", "102", "other"],
            ["de-DE", "ordinal", "103", "other"],
            ["de-DE", "ordinal", "111", "other"],
            ["de-DE", "ordinal", "1000000", "other"],
            ["de-DE", "ordinal", "2000000", "other"],
            ["de-DE", "ordinal", "1000001", "other"],
            ["de-DE", "ordinal", "1.5", "other"],
            ["de-DE", "ordinal", "2.5", "other"],
            ["de-DE", "ordinal", "0.5", "other"],
            ["de-DE", "ordinal", "0", "other"],
            ["de-DE", "ordinal", "-1", "other"],
            ["de-DE", "ordinal", "-2", "other"],
            ["de-DE", "ordinal", "NaN", "other"],
            ["de-DE", "ordinal", "Infinity", "other"],
            ["de-DE", "ordinal", "-Infinity", "other"],
            ["de-DE", "ordinal", "0.1", "other"],
            ["de-DE", "ordinal", "1", "other"],
            ["de-DE", "ordinal", "999999", "other"],
        ];
        // ---- the representative numbers of each category, for the range rows
        const reps = { "en-US": { cardinal: { one: 1, other: 2 }, ordinal: { one: 1, two: 2, few: 3, other: 4 } },
                       "en-GB": { cardinal: { one: 1, other: 2 }, ordinal: { one: 1, two: 2, few: 3, other: 4 } },
                       "fr-FR": { cardinal: { one: 1, many: 1000000, other: 2 }, ordinal: { one: 1, other: 2 } },
                       "de-DE": { cardinal: { one: 1, other: 2 }, ordinal: { other: 2 } } };
        const ranges = [
            ["en-US", "cardinal", "one", "one", "other"],
            ["en-US", "cardinal", "one", "other", "other"],
            ["en-US", "cardinal", "other", "one", "other"],
            ["en-US", "cardinal", "other", "other", "other"],
            ["en-US", "ordinal", "one", "one", "other"],
            ["en-US", "ordinal", "one", "two", "other"],
            ["en-US", "ordinal", "one", "few", "other"],
            ["en-US", "ordinal", "one", "other", "other"],
            ["en-US", "ordinal", "two", "one", "other"],
            ["en-US", "ordinal", "two", "two", "other"],
            ["en-US", "ordinal", "two", "few", "other"],
            ["en-US", "ordinal", "two", "other", "other"],
            ["en-US", "ordinal", "few", "one", "other"],
            ["en-US", "ordinal", "few", "two", "other"],
            ["en-US", "ordinal", "few", "few", "other"],
            ["en-US", "ordinal", "few", "other", "other"],
            ["en-US", "ordinal", "other", "one", "other"],
            ["en-US", "ordinal", "other", "two", "other"],
            ["en-US", "ordinal", "other", "few", "other"],
            ["en-US", "ordinal", "other", "other", "other"],
            ["en-GB", "cardinal", "one", "one", "other"],
            ["en-GB", "cardinal", "one", "other", "other"],
            ["en-GB", "cardinal", "other", "one", "other"],
            ["en-GB", "cardinal", "other", "other", "other"],
            ["en-GB", "ordinal", "one", "one", "other"],
            ["en-GB", "ordinal", "one", "two", "other"],
            ["en-GB", "ordinal", "one", "few", "other"],
            ["en-GB", "ordinal", "one", "other", "other"],
            ["en-GB", "ordinal", "two", "one", "other"],
            ["en-GB", "ordinal", "two", "two", "other"],
            ["en-GB", "ordinal", "two", "few", "other"],
            ["en-GB", "ordinal", "two", "other", "other"],
            ["en-GB", "ordinal", "few", "one", "other"],
            ["en-GB", "ordinal", "few", "two", "other"],
            ["en-GB", "ordinal", "few", "few", "other"],
            ["en-GB", "ordinal", "few", "other", "other"],
            ["en-GB", "ordinal", "other", "one", "other"],
            ["en-GB", "ordinal", "other", "two", "other"],
            ["en-GB", "ordinal", "other", "few", "other"],
            ["en-GB", "ordinal", "other", "other", "other"],
            ["fr-FR", "cardinal", "one", "one", "one"],
            ["fr-FR", "cardinal", "one", "many", "other"],
            ["fr-FR", "cardinal", "one", "other", "other"],
            ["fr-FR", "cardinal", "many", "one", "other"],
            ["fr-FR", "cardinal", "many", "many", "other"],
            ["fr-FR", "cardinal", "many", "other", "other"],
            ["fr-FR", "cardinal", "other", "one", "other"],
            ["fr-FR", "cardinal", "other", "many", "other"],
            ["fr-FR", "cardinal", "other", "other", "other"],
            ["fr-FR", "ordinal", "one", "one", "one"],
            ["fr-FR", "ordinal", "one", "other", "other"],
            ["fr-FR", "ordinal", "other", "one", "other"],
            ["fr-FR", "ordinal", "other", "other", "other"],
            ["de-DE", "cardinal", "one", "one", "other"],
            ["de-DE", "cardinal", "one", "other", "other"],
            ["de-DE", "cardinal", "other", "one", "one"],
            ["de-DE", "cardinal", "other", "other", "other"],
            ["de-DE", "ordinal", "other", "other", "other"],
        ];

        for (let i = 0; i < rows.length; i++) {
            const locale = rows[i][0];
            const options = { type: rows[i][1] };
            const number = Number(rows[i][2]);
            eq(locale + ' ' + rows[i][1] + ' ' + rows[i][2],
               new Intl.PluralRules(locale, options).select(number), rows[i][3]);
        }

        for (let i = 0; i < ranges.length; i++) {
            const locale = ranges[i][0];
            const type = ranges[i][1];
            const table = reps[locale][type];
            const rules = new Intl.PluralRules(locale, { type: type });
            eq(locale + ' ' + type + ' range ' + ranges[i][2] + '..' + ranges[i][3],
               rules.selectRange(table[ranges[i][2]], table[ranges[i][3]]), ranges[i][4]);
        }

        // ---- past 10^18 this engine follows CLDR, where ICU approximates ----
        // ICU answers `one` for a French 10^18 and for 1.5e18 it answers
        // `many`; CLDR's operands give `many` and `many`. Named in the phase
        // document, asserted here so the choice is visible rather than a gap.
        eq('fr 1e18 is many by CLDR', new Intl.PluralRules('fr-FR').select(1e18), 'many');
        eq('fr 1.5e18 is many by CLDR', new Intl.PluralRules('fr-FR').select(1.5e18), 'many');
        eq('en 1e21 is other', new Intl.PluralRules('en-US').select(1e21), 'other');

        // ---- the option rows -------------------------------------------------
        const optionRows = [
            [{ maximumFractionDigits: 0 }, [1.5, 0.5, 2.5], ['other', 'one', 'other']],
            [{ minimumFractionDigits: 1 }, [1, 1.5], ['other', 'other']],
            [{ minimumFractionDigits: 2 }, [1], ['other']],
            [{ minimumIntegerDigits: 3 }, [1, 2], ['one', 'other']],
            [{ minimumFractionDigits: 5 }, [1], ['other']],
            [{ minimumFractionDigits: 5 }, [1000000], ['other']]
        ];
        for (let i = 0; i < optionRows.length; i++) {
            const rules = new Intl.PluralRules('en-US', optionRows[i][0]);
            for (let j = 0; j < optionRows[i][1].length; j++) {
                eq('option ' + JSON.stringify(optionRows[i][0]) + ' of ' + optionRows[i][1][j],
                   rules.select(optionRows[i][1][j]), optionRows[i][2][j]);
            }
        }
        const widened = new Intl.PluralRules('en-US', { minimumFractionDigits: 5 }).resolvedOptions();
        eq('a minimum widens the maximum', widened.maximumFractionDigits, 5);
        eq('a minimum is read back', widened.minimumFractionDigits, 5);

        // ---- resolvedOptions, key by key, in the order it defines -----------
        const resolved = new Intl.PluralRules('fr-FR', { type: 'ordinal' }).resolvedOptions();
        const keys = [];
        for (const key in resolved) {
            if (Object.prototype.hasOwnProperty.call(resolved, key)) keys.push(key);
        }
        eq('resolvedOptions keys', keys.join(','),
           'locale,type,minimumIntegerDigits,minimumFractionDigits,maximumFractionDigits,pluralCategories,roundingIncrement,roundingMode,roundingPriority,trailingZeroDisplay');
        eq('the locale is its language', resolved.locale, 'fr');
        eq('the type is read back', resolved.type, 'ordinal');
        eq('the categories are the set a locale can answer',
           resolved.pluralCategories.slice().sort().join(','), 'one,other');
        eq('rounding is the default', resolved.roundingIncrement + ' ' + resolved.roundingMode + ' ' +
           resolved.roundingPriority + ' ' + resolved.trailingZeroDisplay, '1 halfExpand auto auto');
        eq('a cardinal French locale knows many',
           new Intl.PluralRules('fr-FR').resolvedOptions().pluralCategories.slice().sort().join(','), 'many,one,other');
        eq('an English ordinal knows four',
           new Intl.PluralRules('en-GB', { type: 'ordinal' }).resolvedOptions().pluralCategories.slice().sort().join(','),
           'few,one,other,two');
        eq('German ordinals know one', new Intl.PluralRules('de-DE', { type: 'ordinal' })
           .resolvedOptions().pluralCategories.join(','), 'other');
        eq('the default locale is kept whole', new Intl.PluralRules().resolvedOptions().locale, 'en-US');
        eq('an empty list is the default locale', new Intl.PluralRules([]).resolvedOptions().locale, 'en-US');
        eq('a named locale answers its language', new Intl.PluralRules('en-GB').resolvedOptions().locale, 'en');

        // ---- the shape of the object ----------------------------------------
        eq('the constructor needs new', kind(TypeError, () => Intl.PluralRules('en-US')), true);
        eq('the tag', Object.prototype.toString.call(new Intl.PluralRules('en-US')), '[object Intl.PluralRules]');
        eq('@@toStringTag', Intl.PluralRules.prototype[Symbol.toStringTag], 'Intl.PluralRules');
        eq('select has one argument', Intl.PluralRules.prototype.select.length, 1);
        eq('selectRange has two', Intl.PluralRules.prototype.selectRange.length, 2);
        eq('select on a stranger', kind(TypeError, () => Intl.PluralRules.prototype.select.call({}, 1)), true);
        eq('selectRange on a stranger', kind(TypeError, () => Intl.PluralRules.prototype.selectRange.call({}, 1, 2)), true);
        eq('a Symbol is not a number', kind(TypeError, () => new Intl.PluralRules('en-US').select(Symbol())), true);
        eq('a numeric string is a number', new Intl.PluralRules('en-US').select('1'), 'one');
        eq('so is an object with valueOf', new Intl.PluralRules('en-US').select({ valueOf: () => 2 }), 'other');
        eq('supportedLocalesOf keeps ours', JSON.stringify(Intl.PluralRules.supportedLocalesOf(['fr-FR', 'ja-JP', 'en-GB'])),
           '["fr-FR","en-GB"]');

        // ---- what a range refuses -------------------------------------------
        eq('a NaN start', kind(RangeError, () => new Intl.PluralRules('en-US').selectRange(NaN, 1)), true);
        eq('a NaN end', kind(RangeError, () => new Intl.PluralRules('en-US').selectRange(1, NaN)), true);
        eq('an end that was not given', kind(TypeError, () => new Intl.PluralRules('en-US').selectRange(1)), true);
        eq('an infinity is a number, not an error',
           new Intl.PluralRules('en-US').selectRange(1, Infinity), 'other');

        // ---- the options this phase refuses, each by name --------------------
        const refused = [['roundingIncrement', 5], ['roundingMode', 'down'], ['roundingPriority', 'lessPrecision'],
                         ['trailingZeroDisplay', 'stripIfInteger'], ['minimumSignificantDigits', 1],
                         ['maximumSignificantDigits', 3]];
        for (let i = 0; i < refused.length; i++) {
            const options = {};
            options[refused[i][0]] = refused[i][1];
            let message = '';
            let range = false;
            try { new Intl.PluralRules('en-US', options); }
            catch (e) { range = e instanceof RangeError; message = e.message; }
            eq('refused ' + refused[i][0], range, true);
            eq('refused ' + refused[i][0] + ' is named', message.indexOf(refused[i][0]) >= 0, true);
        }

        // ---- and the bounds the standard puts on the digit options -----------
        eq('minimumIntegerDigits 0', kind(RangeError, () => new Intl.PluralRules('en-US', { minimumIntegerDigits: 0 })), true);
        eq('minimumIntegerDigits 22', kind(RangeError, () => new Intl.PluralRules('en-US', { minimumIntegerDigits: 22 })), true);
        eq('maximumFractionDigits 101', kind(RangeError, () => new Intl.PluralRules('en-US', { maximumFractionDigits: 101 })), true);
        eq('a minimum above the maximum',
           kind(RangeError, () => new Intl.PluralRules('en-US', { minimumFractionDigits: 5, maximumFractionDigits: 2 })), true);
        eq('an unknown type', kind(RangeError, () => new Intl.PluralRules('en-US', { type: 'huge' })), true);

        if (failures.length) return 'FAIL ' + failures.join(' | ');
        return 'ok';
    })()
    )JS";

    const std::string result = js.eval(script).to_string();
    if (result != "ok") {
        std::cerr << "Intl.PluralRules suite: " << result << "\n";
    }
    assert(result == "ok");
}
