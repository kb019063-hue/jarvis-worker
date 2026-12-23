// Phase 1321, finding 1321: `Intl.DateTimeFormat` is a name a script knows only
// because phase 1311 made `Intl` exist; before it, every date a page formatted
// with the browser's own formatter was a TypeError, and every date it printed
// was one the page had assembled by hand from `getFullYear` and a month table.
//
// The oracle is Node v22.22.3 and its CLDR data. Each expected string in the
// matrix below was read out of it, character for character, over three dates
// (a Friday in January, a Thursday afternoon in July, a Thursday evening in
// December) in four locales under four `dateStyle`s, four `timeStyle`s, three
// joined forms and each locale's own default, plus a second matrix of every
// `dateStyle` against every `timeStyle` in all four locales. Every case names
// `timeZone: 'UTC'` so the answer does not depend on the machine's clock
// offset; the local zone is exercised separately at the end.
//
// What the suite holds, and what it deliberately does not: the four date
// patterns and the four time patterns in `en-US`, `en-GB`, `fr-FR` and `de-DE`,
// the two joins, the default numeric pattern, `formatToParts`, the shape of
// `resolvedOptions`, `supportedLocalesOf`, the detached `format` getter and the
// errors this phase raises. Component options (`year`, `month`, `weekday`, ...)
// are refused on purpose, with a `RangeError` that names them, until the phase
// that carries them; `hour12` is refused when it disagrees with the locale's
// clock; zones other than `UTC` and the process zone are refused. All three are
// open in `docs/tasks/1311-the-rest-of-intl.md`.
TEST(intl_datetimeformat_answers_the_four_locale_patterns) {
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

            // ---- what Node v22.22.3 prints, one row per (locale, options, date)
            const rows = [["en-US",{"dateStyle":"full","timeZone":"UTC"},1767323045000,"Friday, January 2, 2026"],
            ["en-US",{"dateStyle":"full","timeZone":"UTC"},1783609445000,"Thursday, July 9, 2026"],
            ["en-US",{"dateStyle":"full","timeZone":"UTC"},1798761599000,"Thursday, December 31, 2026"],
            ["en-US",{"timeStyle":"full","timeZone":"UTC"},1767323045000,"3:04:05 AM Coordinated Universal Time"],
            ["en-US",{"timeStyle":"full","timeZone":"UTC"},1783609445000,"3:04:05 PM Coordinated Universal Time"],
            ["en-US",{"timeStyle":"full","timeZone":"UTC"},1798761599000,"11:59:59 PM Coordinated Universal Time"],
            ["en-US",{"dateStyle":"long","timeZone":"UTC"},1767323045000,"January 2, 2026"],
            ["en-US",{"dateStyle":"long","timeZone":"UTC"},1783609445000,"July 9, 2026"],
            ["en-US",{"dateStyle":"long","timeZone":"UTC"},1798761599000,"December 31, 2026"],
            ["en-US",{"timeStyle":"long","timeZone":"UTC"},1767323045000,"3:04:05 AM UTC"],
            ["en-US",{"timeStyle":"long","timeZone":"UTC"},1783609445000,"3:04:05 PM UTC"],
            ["en-US",{"timeStyle":"long","timeZone":"UTC"},1798761599000,"11:59:59 PM UTC"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},1767323045000,"Jan 2, 2026"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},1783609445000,"Jul 9, 2026"],
            ["en-US",{"dateStyle":"medium","timeZone":"UTC"},1798761599000,"Dec 31, 2026"],
            ["en-US",{"timeStyle":"medium","timeZone":"UTC"},1767323045000,"3:04:05 AM"],
            ["en-US",{"timeStyle":"medium","timeZone":"UTC"},1783609445000,"3:04:05 PM"],
            ["en-US",{"timeStyle":"medium","timeZone":"UTC"},1798761599000,"11:59:59 PM"],
            ["en-US",{"dateStyle":"short","timeZone":"UTC"},1767323045000,"1/2/26"],
            ["en-US",{"dateStyle":"short","timeZone":"UTC"},1783609445000,"7/9/26"],
            ["en-US",{"dateStyle":"short","timeZone":"UTC"},1798761599000,"12/31/26"],
            ["en-US",{"timeStyle":"short","timeZone":"UTC"},1767323045000,"3:04 AM"],
            ["en-US",{"timeStyle":"short","timeZone":"UTC"},1783609445000,"3:04 PM"],
            ["en-US",{"timeStyle":"short","timeZone":"UTC"},1798761599000,"11:59 PM"],
            ["en-US",{"dateStyle":"medium","timeStyle":"short","timeZone":"UTC"},1767323045000,"Jan 2, 2026, 3:04 AM"],
            ["en-US",{"dateStyle":"medium","timeStyle":"short","timeZone":"UTC"},1783609445000,"Jul 9, 2026, 3:04 PM"],
            ["en-US",{"dateStyle":"medium","timeStyle":"short","timeZone":"UTC"},1798761599000,"Dec 31, 2026, 11:59 PM"],
            ["en-US",{"dateStyle":"full","timeStyle":"long","timeZone":"UTC"},1767323045000,"Friday, January 2, 2026 at 3:04:05 AM UTC"],
            ["en-US",{"dateStyle":"full","timeStyle":"long","timeZone":"UTC"},1783609445000,"Thursday, July 9, 2026 at 3:04:05 PM UTC"],
            ["en-US",{"dateStyle":"full","timeStyle":"long","timeZone":"UTC"},1798761599000,"Thursday, December 31, 2026 at 11:59:59 PM UTC"],
            ["en-US",{"dateStyle":"short","timeStyle":"short","timeZone":"UTC"},1767323045000,"1/2/26, 3:04 AM"],
            ["en-US",{"dateStyle":"short","timeStyle":"short","timeZone":"UTC"},1783609445000,"7/9/26, 3:04 PM"],
            ["en-US",{"dateStyle":"short","timeStyle":"short","timeZone":"UTC"},1798761599000,"12/31/26, 11:59 PM"],
            ["en-US",{"timeZone":"UTC"},1767323045000,"1/2/2026"],
            ["en-US",{"timeZone":"UTC"},1783609445000,"7/9/2026"],
            ["en-US",{"timeZone":"UTC"},1798761599000,"12/31/2026"],
            ["en-GB",{"dateStyle":"full","timeZone":"UTC"},1767323045000,"Friday, 2 January 2026"],
            ["en-GB",{"dateStyle":"full","timeZone":"UTC"},1783609445000,"Thursday, 9 July 2026"],
            ["en-GB",{"dateStyle":"full","timeZone":"UTC"},1798761599000,"Thursday, 31 December 2026"],
            ["en-GB",{"timeStyle":"full","timeZone":"UTC"},1767323045000,"03:04:05 Coordinated Universal Time"],
            ["en-GB",{"timeStyle":"full","timeZone":"UTC"},1783609445000,"15:04:05 Coordinated Universal Time"],
            ["en-GB",{"timeStyle":"full","timeZone":"UTC"},1798761599000,"23:59:59 Coordinated Universal Time"],
            ["en-GB",{"dateStyle":"long","timeZone":"UTC"},1767323045000,"2 January 2026"],
            ["en-GB",{"dateStyle":"long","timeZone":"UTC"},1783609445000,"9 July 2026"],
            ["en-GB",{"dateStyle":"long","timeZone":"UTC"},1798761599000,"31 December 2026"],
            ["en-GB",{"timeStyle":"long","timeZone":"UTC"},1767323045000,"03:04:05 UTC"],
            ["en-GB",{"timeStyle":"long","timeZone":"UTC"},1783609445000,"15:04:05 UTC"],
            ["en-GB",{"timeStyle":"long","timeZone":"UTC"},1798761599000,"23:59:59 UTC"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},1767323045000,"2 Jan 2026"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},1783609445000,"9 Jul 2026"],
            ["en-GB",{"dateStyle":"medium","timeZone":"UTC"},1798761599000,"31 Dec 2026"],
            ["en-GB",{"timeStyle":"medium","timeZone":"UTC"},1767323045000,"03:04:05"],
            ["en-GB",{"timeStyle":"medium","timeZone":"UTC"},1783609445000,"15:04:05"],
            ["en-GB",{"timeStyle":"medium","timeZone":"UTC"},1798761599000,"23:59:59"],
            ["en-GB",{"dateStyle":"short","timeZone":"UTC"},1767323045000,"02/01/2026"],
            ["en-GB",{"dateStyle":"short","timeZone":"UTC"},1783609445000,"09/07/2026"],
            ["en-GB",{"dateStyle":"short","timeZone":"UTC"},1798761599000,"31/12/2026"],
            ["en-GB",{"timeStyle":"short","timeZone":"UTC"},1767323045000,"03:04"],
            ["en-GB",{"timeStyle":"short","timeZone":"UTC"},1783609445000,"15:04"],
            ["en-GB",{"timeStyle":"short","timeZone":"UTC"},1798761599000,"23:59"],
            ["en-GB",{"dateStyle":"medium","timeStyle":"short","timeZone":"UTC"},1767323045000,"2 Jan 2026, 03:04"],
            ["en-GB",{"dateStyle":"medium","timeStyle":"short","timeZone":"UTC"},1783609445000,"9 Jul 2026, 15:04"],
            ["en-GB",{"dateStyle":"medium","timeStyle":"short","timeZone":"UTC"},1798761599000,"31 Dec 2026, 23:59"],
            ["en-GB",{"dateStyle":"full","timeStyle":"long","timeZone":"UTC"},1767323045000,"Friday, 2 January 2026 at 03:04:05 UTC"],
            ["en-GB",{"dateStyle":"full","timeStyle":"long","timeZone":"UTC"},1783609445000,"Thursday, 9 July 2026 at 15:04:05 UTC"],
            ["en-GB",{"dateStyle":"full","timeStyle":"long","timeZone":"UTC"},1798761599000,"Thursday, 31 December 2026 at 23:59:59 UTC"],
            ["en-GB",{"dateStyle":"short","timeStyle":"short","timeZone":"UTC"},1767323045000,"02/01/2026, 03:04"],
            ["en-GB",{"dateStyle":"short","timeStyle":"short","timeZone":"UTC"},1783609445000,"09/07/2026, 15:04"],
            ["en-GB",{"dateStyle":"short","timeStyle":"short","timeZone":"UTC"},1798761599000,"31/12/2026, 23:59"],
            ["en-GB",{"timeZone":"UTC"},1767323045000,"02/01/2026"],
            ["en-GB",{"timeZone":"UTC"},1783609445000,"09/07/2026"],
            ["en-GB",{"timeZone":"UTC"},1798761599000,"31/12/2026"],
            ["fr-FR",{"dateStyle":"full","timeZone":"UTC"},1767323045000,"vendredi 2 janvier 2026"],
            ["fr-FR",{"dateStyle":"full","timeZone":"UTC"},1783609445000,"jeudi 9 juillet 2026"],
            ["fr-FR",{"dateStyle":"full","timeZone":"UTC"},1798761599000,"jeudi 31 d\u00e9cembre 2026"],
            ["fr-FR",{"timeStyle":"full","timeZone":"UTC"},1767323045000,"03:04:05 temps universel coordonn\u00e9"],
            ["fr-FR",{"timeStyle":"full","timeZone":"UTC"},1783609445000,"15:04:05 temps universel coordonn\u00e9"],
            ["fr-FR",{"timeStyle":"full","timeZone":"UTC"},1798761599000,"23:59:59 temps universel coordonn\u00e9"],
            ["fr-FR",{"dateStyle":"long","timeZone":"UTC"},1767323045000,"2 janvier 2026"],
            ["fr-FR",{"dateStyle":"long","timeZone":"UTC"},1783609445000,"9 juillet 2026"],
            ["fr-FR",{"dateStyle":"long","timeZone":"UTC"},1798761599000,"31 d\u00e9cembre 2026"],
            ["fr-FR",{"timeStyle":"long","timeZone":"UTC"},1767323045000,"03:04:05 UTC"],
            ["fr-FR",{"timeStyle":"long","timeZone":"UTC"},1783609445000,"15:04:05 UTC"],
            ["fr-FR",{"timeStyle":"long","timeZone":"UTC"},1798761599000,"23:59:59 UTC"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},1767323045000,"2 janv. 2026"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},1783609445000,"9 juil. 2026"],
            ["fr-FR",{"dateStyle":"medium","timeZone":"UTC"},1798761599000,"31 d\u00e9c. 2026"],
            ["fr-FR",{"timeStyle":"medium","timeZone":"UTC"},1767323045000,"03:04:05"],
            ["fr-FR",{"timeStyle":"medium","timeZone":"UTC"},1783609445000,"15:04:05"],
            ["fr-FR",{"timeStyle":"medium","timeZone":"UTC"},1798761599000,"23:59:59"],
            ["fr-FR",{"dateStyle":"short","timeZone":"UTC"},1767323045000,"02/01/2026"],
            ["fr-FR",{"dateStyle":"short","timeZone":"UTC"},1783609445000,"09/07/2026"],
            ["fr-FR",{"dateStyle":"short","timeZone":"UTC"},1798761599000,"31/12/2026"],
            ["fr-FR",{"timeStyle":"short","timeZone":"UTC"},1767323045000,"03:04"],
            ["fr-FR",{"timeStyle":"short","timeZone":"UTC"},1783609445000,"15:04"],
            ["fr-FR",{"timeStyle":"short","timeZone":"UTC"},1798761599000,"23:59"],
            ["fr-FR",{"dateStyle":"medium","timeStyle":"short","timeZone":"UTC"},1767323045000,"2 janv. 2026, 03:04"],
            ["fr-FR",{"dateStyle":"medium","timeStyle":"short","timeZone":"UTC"},1783609445000,"9 juil. 2026, 15:04"],
            ["fr-FR",{"dateStyle":"medium","timeStyle":"short","timeZone":"UTC"},1798761599000,"31 d\u00e9c. 2026, 23:59"],
            ["fr-FR",{"dateStyle":"full","timeStyle":"long","timeZone":"UTC"},1767323045000,"vendredi 2 janvier 2026 \u00e0 03:04:05 UTC"],
            ["fr-FR",{"dateStyle":"full","timeStyle":"long","timeZone":"UTC"},1783609445000,"jeudi 9 juillet 2026 \u00e0 15:04:05 UTC"],
            ["fr-FR",{"dateStyle":"full","timeStyle":"long","timeZone":"UTC"},1798761599000,"jeudi 31 d\u00e9cembre 2026 \u00e0 23:59:59 UTC"],
            ["fr-FR",{"dateStyle":"short","timeStyle":"short","timeZone":"UTC"},1767323045000,"02/01/2026 03:04"],
            ["fr-FR",{"dateStyle":"short","timeStyle":"short","timeZone":"UTC"},1783609445000,"09/07/2026 15:04"],
            ["fr-FR",{"dateStyle":"short","timeStyle":"short","timeZone":"UTC"},1798761599000,"31/12/2026 23:59"],
            ["fr-FR",{"timeZone":"UTC"},1767323045000,"02/01/2026"],
            ["fr-FR",{"timeZone":"UTC"},1783609445000,"09/07/2026"],
            ["fr-FR",{"timeZone":"UTC"},1798761599000,"31/12/2026"],
            ["de-DE",{"dateStyle":"full","timeZone":"UTC"},1767323045000,"Freitag, 2. Januar 2026"],
            ["de-DE",{"dateStyle":"full","timeZone":"UTC"},1783609445000,"Donnerstag, 9. Juli 2026"],
            ["de-DE",{"dateStyle":"full","timeZone":"UTC"},1798761599000,"Donnerstag, 31. Dezember 2026"],
            ["de-DE",{"timeStyle":"full","timeZone":"UTC"},1767323045000,"03:04:05 Koordinierte Weltzeit"],
            ["de-DE",{"timeStyle":"full","timeZone":"UTC"},1783609445000,"15:04:05 Koordinierte Weltzeit"],
            ["de-DE",{"timeStyle":"full","timeZone":"UTC"},1798761599000,"23:59:59 Koordinierte Weltzeit"],
            ["de-DE",{"dateStyle":"long","timeZone":"UTC"},1767323045000,"2. Januar 2026"],
            ["de-DE",{"dateStyle":"long","timeZone":"UTC"},1783609445000,"9. Juli 2026"],
            ["de-DE",{"dateStyle":"long","timeZone":"UTC"},1798761599000,"31. Dezember 2026"],
            ["de-DE",{"timeStyle":"long","timeZone":"UTC"},1767323045000,"03:04:05 UTC"],
            ["de-DE",{"timeStyle":"long","timeZone":"UTC"},1783609445000,"15:04:05 UTC"],
            ["de-DE",{"timeStyle":"long","timeZone":"UTC"},1798761599000,"23:59:59 UTC"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},1767323045000,"02.01.2026"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},1783609445000,"09.07.2026"],
            ["de-DE",{"dateStyle":"medium","timeZone":"UTC"},1798761599000,"31.12.2026"],
            ["de-DE",{"timeStyle":"medium","timeZone":"UTC"},1767323045000,"03:04:05"],
            ["de-DE",{"timeStyle":"medium","timeZone":"UTC"},1783609445000,"15:04:05"],
            ["de-DE",{"timeStyle":"medium","timeZone":"UTC"},1798761599000,"23:59:59"],
            ["de-DE",{"dateStyle":"short","timeZone":"UTC"},1767323045000,"02.01.26"],
            ["de-DE",{"dateStyle":"short","timeZone":"UTC"},1783609445000,"09.07.26"],
            ["de-DE",{"dateStyle":"short","timeZone":"UTC"},1798761599000,"31.12.26"],
            ["de-DE",{"timeStyle":"short","timeZone":"UTC"},1767323045000,"03:04"],
            ["de-DE",{"timeStyle":"short","timeZone":"UTC"},1783609445000,"15:04"],
            ["de-DE",{"timeStyle":"short","timeZone":"UTC"},1798761599000,"23:59"],
            ["de-DE",{"dateStyle":"medium","timeStyle":"short","timeZone":"UTC"},1767323045000,"02.01.2026, 03:04"],
            ["de-DE",{"dateStyle":"medium","timeStyle":"short","timeZone":"UTC"},1783609445000,"09.07.2026, 15:04"],
            ["de-DE",{"dateStyle":"medium","timeStyle":"short","timeZone":"UTC"},1798761599000,"31.12.2026, 23:59"],
            ["de-DE",{"dateStyle":"full","timeStyle":"long","timeZone":"UTC"},1767323045000,"Freitag, 2. Januar 2026 um 03:04:05 UTC"],
            ["de-DE",{"dateStyle":"full","timeStyle":"long","timeZone":"UTC"},1783609445000,"Donnerstag, 9. Juli 2026 um 15:04:05 UTC"],
            ["de-DE",{"dateStyle":"full","timeStyle":"long","timeZone":"UTC"},1798761599000,"Donnerstag, 31. Dezember 2026 um 23:59:59 UTC"],
            ["de-DE",{"dateStyle":"short","timeStyle":"short","timeZone":"UTC"},1767323045000,"02.01.26, 03:04"],
            ["de-DE",{"dateStyle":"short","timeStyle":"short","timeZone":"UTC"},1783609445000,"09.07.26, 15:04"],
            ["de-DE",{"dateStyle":"short","timeStyle":"short","timeZone":"UTC"},1798761599000,"31.12.26, 23:59"],
            ["de-DE",{"timeZone":"UTC"},1767323045000,"2.1.2026"],
            ["de-DE",{"timeZone":"UTC"},1783609445000,"9.7.2026"],
            ["de-DE",{"timeZone":"UTC"},1798761599000,"31.12.2026"]];
            for (const row of rows) {
                const opts = row[1];
                const styled = (opts.dateStyle ? 'date ' + opts.dateStyle : '')
                             + (opts.timeStyle ? (opts.dateStyle ? ' + ' : '') + 'time ' + opts.timeStyle : '');
                const what = row[0] + ' ' + (styled || 'default') + ' @ ' + new Date(row[2]).toISOString().slice(0, 10);
                eq(what, new Intl.DateTimeFormat(row[0], opts).format(row[2]), row[3]);
            }

            // ---- every date width joined to every time width ----------------
            // The join is not one string per locale: it belongs to the date
            // width (` at ` / ` à ` / ` um ` after a long date, `, ` after a
            // medium one) and a French short date breaks the pattern with a
            // bare space. Measured, all sixteen per locale, not inferred.
            const joins = [["en-US","full","full","Friday, January 2, 2026 at 3:04:05 AM Coordinated Universal Time"],
            ["en-US","full","long","Friday, January 2, 2026 at 3:04:05 AM UTC"],
            ["en-US","full","medium","Friday, January 2, 2026 at 3:04:05 AM"],
            ["en-US","full","short","Friday, January 2, 2026 at 3:04 AM"],
            ["en-US","long","full","January 2, 2026 at 3:04:05 AM Coordinated Universal Time"],
            ["en-US","long","long","January 2, 2026 at 3:04:05 AM UTC"],
            ["en-US","long","medium","January 2, 2026 at 3:04:05 AM"],
            ["en-US","long","short","January 2, 2026 at 3:04 AM"],
            ["en-US","medium","full","Jan 2, 2026, 3:04:05 AM Coordinated Universal Time"],
            ["en-US","medium","long","Jan 2, 2026, 3:04:05 AM UTC"],
            ["en-US","medium","medium","Jan 2, 2026, 3:04:05 AM"],
            ["en-US","medium","short","Jan 2, 2026, 3:04 AM"],
            ["en-US","short","full","1/2/26, 3:04:05 AM Coordinated Universal Time"],
            ["en-US","short","long","1/2/26, 3:04:05 AM UTC"],
            ["en-US","short","medium","1/2/26, 3:04:05 AM"],
            ["en-US","short","short","1/2/26, 3:04 AM"],
            ["en-GB","full","full","Friday, 2 January 2026 at 03:04:05 Coordinated Universal Time"],
            ["en-GB","full","long","Friday, 2 January 2026 at 03:04:05 UTC"],
            ["en-GB","full","medium","Friday, 2 January 2026 at 03:04:05"],
            ["en-GB","full","short","Friday, 2 January 2026 at 03:04"],
            ["en-GB","long","full","2 January 2026 at 03:04:05 Coordinated Universal Time"],
            ["en-GB","long","long","2 January 2026 at 03:04:05 UTC"],
            ["en-GB","long","medium","2 January 2026 at 03:04:05"],
            ["en-GB","long","short","2 January 2026 at 03:04"],
            ["en-GB","medium","full","2 Jan 2026, 03:04:05 Coordinated Universal Time"],
            ["en-GB","medium","long","2 Jan 2026, 03:04:05 UTC"],
            ["en-GB","medium","medium","2 Jan 2026, 03:04:05"],
            ["en-GB","medium","short","2 Jan 2026, 03:04"],
            ["en-GB","short","full","02/01/2026, 03:04:05 Coordinated Universal Time"],
            ["en-GB","short","long","02/01/2026, 03:04:05 UTC"],
            ["en-GB","short","medium","02/01/2026, 03:04:05"],
            ["en-GB","short","short","02/01/2026, 03:04"],
            ["fr-FR","full","full","vendredi 2 janvier 2026 \u00e0 03:04:05 temps universel coordonn\u00e9"],
            ["fr-FR","full","long","vendredi 2 janvier 2026 \u00e0 03:04:05 UTC"],
            ["fr-FR","full","medium","vendredi 2 janvier 2026 \u00e0 03:04:05"],
            ["fr-FR","full","short","vendredi 2 janvier 2026 \u00e0 03:04"],
            ["fr-FR","long","full","2 janvier 2026 \u00e0 03:04:05 temps universel coordonn\u00e9"],
            ["fr-FR","long","long","2 janvier 2026 \u00e0 03:04:05 UTC"],
            ["fr-FR","long","medium","2 janvier 2026 \u00e0 03:04:05"],
            ["fr-FR","long","short","2 janvier 2026 \u00e0 03:04"],
            ["fr-FR","medium","full","2 janv. 2026, 03:04:05 temps universel coordonn\u00e9"],
            ["fr-FR","medium","long","2 janv. 2026, 03:04:05 UTC"],
            ["fr-FR","medium","medium","2 janv. 2026, 03:04:05"],
            ["fr-FR","medium","short","2 janv. 2026, 03:04"],
            ["fr-FR","short","full","02/01/2026 03:04:05 temps universel coordonn\u00e9"],
            ["fr-FR","short","long","02/01/2026 03:04:05 UTC"],
            ["fr-FR","short","medium","02/01/2026 03:04:05"],
            ["fr-FR","short","short","02/01/2026 03:04"],
            ["de-DE","full","full","Freitag, 2. Januar 2026 um 03:04:05 Koordinierte Weltzeit"],
            ["de-DE","full","long","Freitag, 2. Januar 2026 um 03:04:05 UTC"],
            ["de-DE","full","medium","Freitag, 2. Januar 2026 um 03:04:05"],
            ["de-DE","full","short","Freitag, 2. Januar 2026 um 03:04"],
            ["de-DE","long","full","2. Januar 2026 um 03:04:05 Koordinierte Weltzeit"],
            ["de-DE","long","long","2. Januar 2026 um 03:04:05 UTC"],
            ["de-DE","long","medium","2. Januar 2026 um 03:04:05"],
            ["de-DE","long","short","2. Januar 2026 um 03:04"],
            ["de-DE","medium","full","02.01.2026, 03:04:05 Koordinierte Weltzeit"],
            ["de-DE","medium","long","02.01.2026, 03:04:05 UTC"],
            ["de-DE","medium","medium","02.01.2026, 03:04:05"],
            ["de-DE","medium","short","02.01.2026, 03:04"],
            ["de-DE","short","full","02.01.26, 03:04:05 Koordinierte Weltzeit"],
            ["de-DE","short","long","02.01.26, 03:04:05 UTC"],
            ["de-DE","short","medium","02.01.26, 03:04:05"],
            ["de-DE","short","short","02.01.26, 03:04"]];
            for (const [loc, ds, ts, want] of joins) {
                eq(loc + ' ' + ds + '+' + ts,
                   new Intl.DateTimeFormat(loc, { dateStyle: ds, timeStyle: ts, timeZone: 'UTC' })
                       .format(Date.UTC(2026, 0, 2, 3, 4, 5)), want);
            }

            // ---- the object itself -----------------------------------------
            eq('DateTimeFormat is a function', typeof Intl.DateTimeFormat, 'function');
            eq('callable without new', typeof Intl.DateTimeFormat('en-US', { timeZone: 'UTC' }).format, 'function');
            eq('prototype tag', Object.prototype.toString.call(new Intl.DateTimeFormat('en-US', { timeZone: 'UTC' })),
               '[object Intl.DateTimeFormat]');
            eq('format is an accessor',
               typeof Object.getOwnPropertyDescriptor(Intl.DateTimeFormat.prototype, 'format').get, 'function');

            // The getter binds the state: the function it hands back keeps
            // answering after it has been detached from the formatter.
            const style = { dateStyle: 'long', timeZone: 'UTC' };
            const bound = new Intl.DateTimeFormat('en-US', style).format;
            eq('detached format', bound(Date.UTC(2026, 0, 2, 3, 4, 5)), 'January 2, 2026');
            eq('detached format again', bound(Date.UTC(2026, 11, 31)), 'December 31, 2026');

            // ---- formatToParts ---------------------------------------------
            const parts = new Intl.DateTimeFormat('en-US',
                { dateStyle: 'long', timeStyle: 'short', timeZone: 'UTC' }).formatToParts(Date.UTC(2026, 0, 2, 3, 4, 5));
            eq('parts length', parts.length, 11);
            eq('parts', parts.map((p) => p.type + '=' + p.value).join('|'),
               'month=January|literal= |day=2|literal=, |year=2026|literal= at |hour=3|literal=:|minute=04|literal= |dayPeriod=AM');
            const dateParts = new Intl.DateTimeFormat('en-US',
                { dateStyle: 'full', timeZone: 'UTC' }).formatToParts(Date.UTC(2026, 6, 9));
            eq('date parts', dateParts.map((p) => p.type + '=' + p.value).join('|'),
               'weekday=Thursday|literal=, |month=July|literal= |day=9|literal=, |year=2026');
            const timeParts = new Intl.DateTimeFormat('en-GB',
                { timeStyle: 'medium', timeZone: 'UTC' }).formatToParts(Date.UTC(2026, 0, 2, 3, 4, 5));
            eq('time parts', timeParts.map((p) => p.type + '=' + p.value).join('|'),
               'hour=03|literal=:|minute=04|literal=:|second=05');
            eq('parts join back to format',
               parts.map((p) => p.value).join(''),
               new Intl.DateTimeFormat('en-US', { dateStyle: 'long', timeStyle: 'short', timeZone: 'UTC' })
                   .format(Date.UTC(2026, 0, 2, 3, 4, 5)));

            // ---- resolvedOptions -------------------------------------------
            const resolved = new Intl.DateTimeFormat('fr-FR', { dateStyle: 'medium', timeStyle: 'short', timeZone: 'UTC' })
                .resolvedOptions();
            eq('resolved locale', resolved.locale, 'fr-FR');
            eq('resolved calendar', resolved.calendar, 'gregory');
            eq('resolved numberingSystem', resolved.numberingSystem, 'latn');
            eq('resolved timeZone', resolved.timeZone, 'UTC');
            eq('resolved dateStyle', resolved.dateStyle, 'medium');
            eq('resolved timeStyle', resolved.timeStyle, 'short');
            eq('resolved has no year', resolved.year, undefined);
            const plain = new Intl.DateTimeFormat('en-GB').resolvedOptions();
            eq('default year', plain.year, 'numeric');
            eq('default month width', plain.month, '2-digit');
            eq('default day width', plain.day, '2-digit');
            eq('default dateStyle', plain.dateStyle, undefined);
            eq('unsupported locale falls back',
               new Intl.DateTimeFormat('xx-YY').resolvedOptions().locale, 'en-US');

            // ---- supportedLocalesOf ----------------------------------------
            eq('supported', Intl.DateTimeFormat.supportedLocalesOf(['en-US', 'xx-YY', 'fr-FR']).join(','),
               'en-US,fr-FR');
            eq('supported none', Intl.DateTimeFormat.supportedLocalesOf('zz').length, 0);

            // ---- the errors this phase raises ------------------------------
            eq('bad timeZone', kind(RangeError,
               () => new Intl.DateTimeFormat('en-US', { timeZone: 'Mars/Base' })), true);
            eq('bad dateStyle', kind(RangeError,
               () => new Intl.DateTimeFormat('en-US', { dateStyle: 'huge' })), true);
            eq('bad timeStyle', kind(RangeError,
               () => new Intl.DateTimeFormat('en-US', { timeStyle: 'tiny' })), true);
            eq('NaN', kind(RangeError, () => new Intl.DateTimeFormat('en-US').format(NaN)), true);
            eq('Infinity', kind(RangeError, () => new Intl.DateTimeFormat('en-US').format(Infinity)), true);
            // A component option answers its own pattern since phase 1364, and
            // is still refused where it mixes with a `dateStyle`, which is
            // what Node throws on too.
            eq('component option answers its own pattern',
               new Intl.DateTimeFormat('en-US', { year: 'numeric', timeZone: 'UTC' })
                   .format(Date.UTC(2026, 0, 2)), '2026');
            eq('component with a dateStyle is refused', kind(RangeError,
               () => new Intl.DateTimeFormat('en-US', { dateStyle: 'short', weekday: 'long' })), true);
            // `hour12` picks the clock for a component time since phase 1364;
            // against a `timeStyle`, whose pattern is one fixed string, it is
            // still refused (a Node formatter would answer `15:04`).
            eq('hour12 against the locale clock with a timeStyle', kind(RangeError,
               () => new Intl.DateTimeFormat('en-US', { timeStyle: 'short', hour12: false })), true);
            eq('hour12 picks the clock for a component time',
               new Intl.DateTimeFormat('en-US', { hour: 'numeric', minute: 'numeric', hour12: false, timeZone: 'UTC' })
                   .format(Date.UTC(2026, 0, 2, 15, 4)), '15:04');
            eq('hour12 with the locale clock',
               new Intl.DateTimeFormat('en-US', { timeStyle: 'short', hour12: true, timeZone: 'UTC' })
                   .format(Date.UTC(2026, 0, 2, 15, 4)), '3:04 PM');
            eq('hour12 off in a 24-hour locale',
               new Intl.DateTimeFormat('en-GB', { timeStyle: 'short', hour12: false, timeZone: 'UTC' })
                   .format(Date.UTC(2026, 0, 2, 15, 4)), '15:04');
            eq('format on a stranger', kind(TypeError, () => Object.getOwnPropertyDescriptor(
               Intl.DateTimeFormat.prototype, 'format').get.call({})), true);

            // ---- the process zone ------------------------------------------
            // With no `timeZone` the formatter reads the process zone, which
            // is what `resolvedOptions` must name back.
            const local = new Intl.DateTimeFormat('en-US', { dateStyle: 'long' });
            eq('local zone named', typeof local.resolvedOptions().timeZone, 'string');
            eq('local zone is not empty', local.resolvedOptions().timeZone.length > 0, true);
            eq('local formats a Date', typeof local.format(new Date(Date.UTC(2026, 0, 2))), 'string');

            // ---- the shapes a page reads back -------------------------------
            // `Array.isArray` and `JSON.stringify` read `is_array`, not the
            // prototype: an object wearing `Array.prototype` answers
            // `{"0":...,"length":...}` and no page expects that.
            eq('formatToParts is an array', Array.isArray(parts), true);
            eq('formatToParts stringifies as an array', JSON.stringify(parts).charAt(0), '[');
            eq('DateTimeFormat.supportedLocalesOf is an array',
               Array.isArray(Intl.DateTimeFormat.supportedLocalesOf(['en-US'])), true);
            eq('NumberFormat.supportedLocalesOf is an array',
               Array.isArray(Intl.NumberFormat.supportedLocalesOf(['en-US'])), true);
            eq('getCanonicalLocales is an array', Array.isArray(Intl.getCanonicalLocales(['en-US'])), true);

            // ---- no date at all means now ----------------------------------
            // ECMA-402 substitutes `Date.now()`; the `NaN` of `undefined` is a
            // `RangeError` no browser raises.
            const live = new Intl.DateTimeFormat('en-US', { timeStyle: 'medium', timeZone: 'UTC' });
            eq('format() is a time', /^\d{1,2}:\d{2}:\d{2} (AM|PM)$/.test(live.format()), true);
            eq('format(undefined) is a time', /^\d{1,2}:\d{2}:\d{2} (AM|PM)$/.test(live.format(undefined)), true);
            eq('formatToParts() is an array', Array.isArray(live.formatToParts()), true);
            eq('formatToParts(undefined) joins to format',
               live.formatToParts(undefined).map((p) => p.value).join(''), live.format());

            // ---- resolvedOptions names the clock ---------------------------
            const twelve = new Intl.DateTimeFormat('en-US', { timeStyle: 'short', timeZone: 'UTC' }).resolvedOptions();
            eq('hourCycle of a twelve-hour locale', twelve.hourCycle, 'h12');
            eq('hour12 of a twelve-hour locale', twelve.hour12, true);
            const twentyFour = new Intl.DateTimeFormat('en-GB', { timeStyle: 'short', timeZone: 'UTC' }).resolvedOptions();
            eq('hourCycle of a twenty-four-hour locale', twentyFour.hourCycle, 'h23');
            eq('hour12 of a twenty-four-hour locale', twentyFour.hour12, false);
            eq('a date-only formatter names no hour12',
               new Intl.DateTimeFormat('en-US', { timeZone: 'UTC' }).resolvedOptions().hour12, undefined);

            if (failures.length) return 'FAIL ' + failures.join(' | ');
            return 'ok';
        })()
    )JS";

    const std::string result = js.eval(script).to_string();
    if (result != "ok") {
        std::cerr << "Intl.DateTimeFormat suite: " << result << "\n";
    }
    assert(result == "ok");
}
