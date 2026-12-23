// Phase 1354, finding 1354: the three answers phase 1321's trial against
// Chromium 158 left open — a month name, the year a date prints before year 1,
// and the millisecond at each end of a `Date`'s range.
//
// The oracle is Node v22.22.3 (ICU with CLDR data), as it was for 1321. Each
// expected string was read out of it over: the smallest and largest time a
// `Date` holds (±8,640,000,000,000,000 ms — year 275760 and year -271821), year
// 0, year -1, year -44, year ±100,000, and the sixteen `dateStyle`/default
// answers in all four locales, plus every month's short name in every locale
// (which is where `en-GB`'s `Sept` sits) and the two-digit year on both sides
// of zero.
//
// The rule the year rows pin: a browser's calendar has no year 0, so year 0
// prints `1`, year -1 prints `2`, and the smallest date a `Date` can hold
// prints `271822` — no era, in any of these styles. `yy` truncates *that*
// number, so -100000 prints `1/2/01` and 275760 prints `9/13/60`, where the
// numeric default keeps every digit (`9/13/275760`).
//
// The bounds: one millisecond past either end is not a time, and the standard
// (`TimeClip`) says `RangeError`, as Chromium answers. This phase's engine
// accepted it and printed year 275760 shifted by a day.
TEST(intl_datetimeformat_answers_bce_years_and_the_clip_bounds) {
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
            const MIN = -8640000000000000;
            const MAX = 8640000000000000;

            // ---- what Node v22.22.3 prints, one row per (locale, options, time)
            const rows = [["en-US",{"dateStyle":"full","timeZone":"UTC"},-8640000000000000,"Tuesday, April 20, 271822"],
            ["en-US",{"dateStyle":"full","timeZone":"UTC"},8640000000000000,"Saturday, September 13, 275760"],
            ["en-US",{"dateStyle":"full","timeZone":"UTC"},-62167219200000,"Saturday, January 1, 1"],
            ["en-US",{"dateStyle":"full","timeZone":"UTC"},-62198668800000,"Saturday, January 2, 2"],
            ["en-US",{"dateStyle":"full","timeZone":"UTC"},-3217862332800000,"Sunday, January 2, 100001"],
            ["en-US",{"dateStyle":"long","timeZone":"UTC"},-8640000000000000,"April 20, 271822"],
            ["en-US",{"dateStyle":"long","timeZone":"UTC"},8640000000000000,"September 13, 275760"],
            ["en-US",{"dateStyle":"long","timeZone":"UTC"},-62167219200000,"January 1, 1"],
            ["en-US",{"dateStyle":"long","timeZone":"UTC"},-62198668800000,"January 2, 2"],
            ["en-US",{"dateStyle":"long","timeZone":"UTC"},-3217862332800000,"January 2, 100001"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},-8640000000000000,"Apr 20, 271822"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},8640000000000000,"Sep 13, 275760"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},-62167219200000,"Jan 1, 1"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},-62198668800000,"Jan 2, 2"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},-3217862332800000,"Jan 2, 100001"],
            ["en-US",{"dateStyle":"short","timeZone":"UTC"},-8640000000000000,"4/20/22"],
            ["en-US",{"dateStyle":"short","timeZone":"UTC"},8640000000000000,"9/13/60"],
            ["en-US",{"dateStyle":"short","timeZone":"UTC"},-62167219200000,"1/1/01"],
            ["en-US",{"dateStyle":"short","timeZone":"UTC"},-62198668800000,"1/2/02"],
            ["en-US",{"dateStyle":"short","timeZone":"UTC"},-3217862332800000,"1/2/01"],
            ["en-US",{"timeZone":"UTC"},-8640000000000000,"4/20/271822"],
            ["en-US",{"timeZone":"UTC"},8640000000000000,"9/13/275760"],
            ["en-US",{"timeZone":"UTC"},-62167219200000,"1/1/1"],
            ["en-US",{"timeZone":"UTC"},-62198668800000,"1/2/2"],
            ["en-US",{"timeZone":"UTC"},-3217862332800000,"1/2/100001"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},1767312000000,"Jan 2, 2026"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},1769990400000,"Feb 2, 2026"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},1772409600000,"Mar 2, 2026"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},1775088000000,"Apr 2, 2026"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},1777680000000,"May 2, 2026"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},1780358400000,"Jun 2, 2026"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},1782950400000,"Jul 2, 2026"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},1785628800000,"Aug 2, 2026"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},1788307200000,"Sep 2, 2026"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},1790899200000,"Oct 2, 2026"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},1793577600000,"Nov 2, 2026"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},1796169600000,"Dec 2, 2026"],
            ["en-GB",{"dateStyle":"full","timeZone":"UTC"},-8640000000000000,"Tuesday, 20 April 271822"],
            ["en-GB",{"dateStyle":"full","timeZone":"UTC"},8640000000000000,"Saturday, 13 September 275760"],
            ["en-GB",{"dateStyle":"full","timeZone":"UTC"},-62167219200000,"Saturday, 1 January 1"],
            ["en-GB",{"dateStyle":"full","timeZone":"UTC"},-62198668800000,"Saturday, 2 January 2"],
            ["en-GB",{"dateStyle":"full","timeZone":"UTC"},-3217862332800000,"Sunday, 2 January 100001"],
            ["en-GB",{"dateStyle":"long","timeZone":"UTC"},-8640000000000000,"20 April 271822"],
            ["en-GB",{"dateStyle":"long","timeZone":"UTC"},8640000000000000,"13 September 275760"],
            ["en-GB",{"dateStyle":"long","timeZone":"UTC"},-62167219200000,"1 January 1"],
            ["en-GB",{"dateStyle":"long","timeZone":"UTC"},-62198668800000,"2 January 2"],
            ["en-GB",{"dateStyle":"long","timeZone":"UTC"},-3217862332800000,"2 January 100001"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},-8640000000000000,"20 Apr 271822"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},8640000000000000,"13 Sept 275760"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},-62167219200000,"1 Jan 1"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},-62198668800000,"2 Jan 2"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},-3217862332800000,"2 Jan 100001"],
            ["en-GB",{"dateStyle":"short","timeZone":"UTC"},-8640000000000000,"20/04/271822"],
            ["en-GB",{"dateStyle":"short","timeZone":"UTC"},8640000000000000,"13/09/275760"],
            ["en-GB",{"dateStyle":"short","timeZone":"UTC"},-62167219200000,"01/01/1"],
            ["en-GB",{"dateStyle":"short","timeZone":"UTC"},-62198668800000,"02/01/2"],
            ["en-GB",{"dateStyle":"short","timeZone":"UTC"},-3217862332800000,"02/01/100001"],
            ["en-GB",{"timeZone":"UTC"},-8640000000000000,"20/04/271822"],
            ["en-GB",{"timeZone":"UTC"},8640000000000000,"13/09/275760"],
            ["en-GB",{"timeZone":"UTC"},-62167219200000,"01/01/1"],
            ["en-GB",{"timeZone":"UTC"},-62198668800000,"02/01/2"],
            ["en-GB",{"timeZone":"UTC"},-3217862332800000,"02/01/100001"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},1767312000000,"2 Jan 2026"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},1769990400000,"2 Feb 2026"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},1772409600000,"2 Mar 2026"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},1775088000000,"2 Apr 2026"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},1777680000000,"2 May 2026"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},1780358400000,"2 Jun 2026"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},1782950400000,"2 Jul 2026"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},1785628800000,"2 Aug 2026"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},1788307200000,"2 Sept 2026"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},1790899200000,"2 Oct 2026"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},1793577600000,"2 Nov 2026"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},1796169600000,"2 Dec 2026"],
            ["fr-FR",{"dateStyle":"full","timeZone":"UTC"},-8640000000000000,"mardi 20 avril 271822"],
            ["fr-FR",{"dateStyle":"full","timeZone":"UTC"},8640000000000000,"samedi 13 septembre 275760"],
            ["fr-FR",{"dateStyle":"full","timeZone":"UTC"},-62167219200000,"samedi 1 janvier 1"],
            ["fr-FR",{"dateStyle":"full","timeZone":"UTC"},-62198668800000,"samedi 2 janvier 2"],
            ["fr-FR",{"dateStyle":"full","timeZone":"UTC"},-3217862332800000,"dimanche 2 janvier 100001"],
            ["fr-FR",{"dateStyle":"long","timeZone":"UTC"},-8640000000000000,"20 avril 271822"],
            ["fr-FR",{"dateStyle":"long","timeZone":"UTC"},8640000000000000,"13 septembre 275760"],
            ["fr-FR",{"dateStyle":"long","timeZone":"UTC"},-62167219200000,"1 janvier 1"],
            ["fr-FR",{"dateStyle":"long","timeZone":"UTC"},-62198668800000,"2 janvier 2"],
            ["fr-FR",{"dateStyle":"long","timeZone":"UTC"},-3217862332800000,"2 janvier 100001"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},-8640000000000000,"20 avr. 271822"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},8640000000000000,"13 sept. 275760"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},-62167219200000,"1 janv. 1"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},-62198668800000,"2 janv. 2"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},-3217862332800000,"2 janv. 100001"],
            ["fr-FR",{"dateStyle":"short","timeZone":"UTC"},-8640000000000000,"20/04/271822"],
            ["fr-FR",{"dateStyle":"short","timeZone":"UTC"},8640000000000000,"13/09/275760"],
            ["fr-FR",{"dateStyle":"short","timeZone":"UTC"},-62167219200000,"01/01/1"],
            ["fr-FR",{"dateStyle":"short","timeZone":"UTC"},-62198668800000,"02/01/2"],
            ["fr-FR",{"dateStyle":"short","timeZone":"UTC"},-3217862332800000,"02/01/100001"],
            ["fr-FR",{"timeZone":"UTC"},-8640000000000000,"20/04/271822"],
            ["fr-FR",{"timeZone":"UTC"},8640000000000000,"13/09/275760"],
            ["fr-FR",{"timeZone":"UTC"},-62167219200000,"01/01/1"],
            ["fr-FR",{"timeZone":"UTC"},-62198668800000,"02/01/2"],
            ["fr-FR",{"timeZone":"UTC"},-3217862332800000,"02/01/100001"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},1767312000000,"2 janv. 2026"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},1769990400000,"2 f\u00e9vr. 2026"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},1772409600000,"2 mars 2026"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},1775088000000,"2 avr. 2026"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},1777680000000,"2 mai 2026"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},1780358400000,"2 juin 2026"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},1782950400000,"2 juil. 2026"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},1785628800000,"2 ao\u00fbt 2026"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},1788307200000,"2 sept. 2026"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},1790899200000,"2 oct. 2026"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},1793577600000,"2 nov. 2026"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},1796169600000,"2 d\u00e9c. 2026"],
            ["de-DE",{"dateStyle":"full","timeZone":"UTC"},-8640000000000000,"Dienstag, 20. April 271822"],
            ["de-DE",{"dateStyle":"full","timeZone":"UTC"},8640000000000000,"Samstag, 13. September 275760"],
            ["de-DE",{"dateStyle":"full","timeZone":"UTC"},-62167219200000,"Samstag, 1. Januar 1"],
            ["de-DE",{"dateStyle":"full","timeZone":"UTC"},-62198668800000,"Samstag, 2. Januar 2"],
            ["de-DE",{"dateStyle":"full","timeZone":"UTC"},-3217862332800000,"Sonntag, 2. Januar 100001"],
            ["de-DE",{"dateStyle":"long","timeZone":"UTC"},-8640000000000000,"20. April 271822"],
            ["de-DE",{"dateStyle":"long","timeZone":"UTC"},8640000000000000,"13. September 275760"],
            ["de-DE",{"dateStyle":"long","timeZone":"UTC"},-62167219200000,"1. Januar 1"],
            ["de-DE",{"dateStyle":"long","timeZone":"UTC"},-62198668800000,"2. Januar 2"],
            ["de-DE",{"dateStyle":"long","timeZone":"UTC"},-3217862332800000,"2. Januar 100001"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},-8640000000000000,"20.04.271822"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},8640000000000000,"13.09.275760"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},-62167219200000,"01.01.1"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},-62198668800000,"02.01.2"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},-3217862332800000,"02.01.100001"],
            ["de-DE",{"dateStyle":"short","timeZone":"UTC"},-8640000000000000,"20.04.22"],
            ["de-DE",{"dateStyle":"short","timeZone":"UTC"},8640000000000000,"13.09.60"],
            ["de-DE",{"dateStyle":"short","timeZone":"UTC"},-62167219200000,"01.01.01"],
            ["de-DE",{"dateStyle":"short","timeZone":"UTC"},-62198668800000,"02.01.02"],
            ["de-DE",{"dateStyle":"short","timeZone":"UTC"},-3217862332800000,"02.01.01"],
            ["de-DE",{"timeZone":"UTC"},-8640000000000000,"20.4.271822"],
            ["de-DE",{"timeZone":"UTC"},8640000000000000,"13.9.275760"],
            ["de-DE",{"timeZone":"UTC"},-62167219200000,"1.1.1"],
            ["de-DE",{"timeZone":"UTC"},-62198668800000,"2.1.2"],
            ["de-DE",{"timeZone":"UTC"},-3217862332800000,"2.1.100001"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},1767312000000,"02.01.2026"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},1769990400000,"02.02.2026"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},1772409600000,"02.03.2026"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},1775088000000,"02.04.2026"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},1777680000000,"02.05.2026"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},1780358400000,"02.06.2026"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},1782950400000,"02.07.2026"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},1785628800000,"02.08.2026"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},1788307200000,"02.09.2026"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},1790899200000,"02.10.2026"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},1793577600000,"02.11.2026"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},1796169600000,"02.12.2026"],
            ["en-US",{"dateStyle":"short","timeZone":"UTC"},-58285612800000,"1/2/23"],
            ["en-US",{"dateStyle":"short","timeZone":"UTC"},-30641673600000,"1/2/99"],
            ["en-US",{"dateStyle":"short","timeZone":"UTC"},327403468800000,"1/2/45"],
            ["en-US",{"dateStyle":"short","timeZone":"UTC"},3093496531200000,"1/2/99"],
            ["en-US",{"dateStyle":"short","timeZone":"UTC"},3093528067200000,"1/2/00"],
            ["en-US",{"dateStyle":"short","timeZone":"UTC"},-63555667200000,"1/2/45"]];

            for (const row of rows) {
                const opts = row[1];
                const style = opts.dateStyle || 'default';
                const what = row[0] + ' ' + style + ' @ ' + row[2];
                eq(what, new Intl.DateTimeFormat(row[0], opts).format(row[2]), row[3]);
            }

            // ---- the ends of the range are times; a millisecond past is not ---
            const ends = new Intl.DateTimeFormat('en-US', { dateStyle: 'long', timeZone: 'UTC' });
            eq('the smallest time formats', ends.format(MIN), 'April 20, 271822');
            eq('the largest time formats', ends.format(MAX), 'September 13, 275760');
            eq('a Date object at the smallest time', ends.format(new Date(MIN)), ends.format(MIN));
            eq('a Date object at the largest time', ends.format(new Date(MAX)), ends.format(MAX));
            eq('one past the smallest', kind(RangeError, () => ends.format(MIN - 1)), true);
            eq('one past the largest', kind(RangeError, () => ends.format(MAX + 1)), true);
            eq('one past the smallest, in parts',
               kind(RangeError, () => ends.formatToParts(MIN - 1)), true);
            eq('one past the largest, in parts',
               kind(RangeError, () => ends.formatToParts(MAX + 1)), true);
            eq('NaN', kind(RangeError, () => ends.format(NaN)), true);
            eq('Infinity', kind(RangeError, () => ends.format(Infinity)), true);

            // ---- the year itself is a proleptic one, and `yy` truncates it ---
            eq('year parts at year -1',
               new Intl.DateTimeFormat('en-US', { dateStyle: 'long', timeZone: 'UTC' })
                   .formatToParts(-62198668800000).filter((p) => p.type === 'year')[0].value, '2');
            eq('year parts at the smallest time',
               new Intl.DateTimeFormat('en-US', { dateStyle: 'long', timeZone: 'UTC' })
                   .formatToParts(MIN).filter((p) => p.type === 'year')[0].value, '271822');
            eq('no era is printed',
               new Intl.DateTimeFormat('en-US', { dateStyle: 'full', timeZone: 'UTC' })
                   .formatToParts(MIN).filter((p) => p.type === 'era').length, 0);
            eq('a two-digit year before 100 keeps its zero',
               new Intl.DateTimeFormat('en-US', { dateStyle: 'short', timeZone: 'UTC' })
                   .format(Date.UTC(5, 0, 2)), '1/2/05');

            if (failures.length) return 'FAIL ' + failures.join(' | ');
            return 'ok';
        })()
    )JS";

    const std::string result = js.eval(script).to_string();
    if (result != "ok") {
        std::cerr << "Intl.DateTimeFormat bounds suite: " << result << "\n";
    }
    assert(result == "ok");
}
