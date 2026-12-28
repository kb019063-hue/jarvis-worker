// Phase 1364, finding 1364: the component options a `DateTimeFormat` takes one
// at a time — `weekday`, `era`, `year`, `month`, `day`, `hour`, `minute`,
// `second` and `timeZoneName` — which phase 1321 refused with a `RangeError`
// and left to `dateStyle`/`timeStyle`.
//
// The oracle is Node v22.22.3 (ICU with CLDR data), as it was for 1321 and
// 1354. Two sweeps: 152 (locale, option set) rows over the four locales this
// engine has patterns for, each pinning both the string and the object
// `resolvedOptions` answers; and 144 rows over six times — a morning and an
// afternoon, year -1000, year 0, the smallest time a `Date` holds, and the last
// second of 2026 — for the era forms and for a full date and time.
//
// What the rows pin:
//
//   * each field set has its own pattern per locale, and a wider width never
//     narrows a run: `en-GB` asked for a numeric year, month and day prints
//     `02/01/2026` and answers `month: "2-digit"`, because that is the pattern
//     it chose;
//   * the month is numeric or a name, and a name changes the join between a
//     date and a time: `January 2, 2026 at 3:04 AM` against `1/2/2026, 3:04 AM`,
//     and a French numeric date joins with a bare space;
//   * `hour12` picks the clock rather than being refused: `en-GB` with
//     `hour12: true` prints `3:04 am`, and `en-US` with `hour12: false` `03:04`;
//   * German keeps stand-alone short names apart from the ones a date prints
//     (`Jan` alone, `2. Jan. 2026` inside a date), and its era is the one field
//     set ICU pads (`02.01.2026 n. Chr.` where `2.1.2026` has no era);
//   * every invalid width is a `RangeError`, and so is `dateStyle` beside a
//     date component or `timeStyle` beside a time one.
//
// Four options are still refused by name, because a pattern this engine has no
// data for would be a guess: `dayPeriod`, `fractionalSecondDigits`, `hourCycle`
// and the generic and offset `timeZoneName` spellings. The rows below assert
// the `RangeError` and that its message names the option.
TEST(intl_datetimeformat_answers_component_options) {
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
            const SKIP = { locale: 1, calendar: 1, numberingSystem: 1, timeZone: 1 };
            const T = Date.UTC(2026, 0, 2, 3, 4, 5);
            const resolvedText = (f) => {
                const r = f.resolvedOptions();
                const out = [];
                for (const key in r) {
                    if (Object.prototype.hasOwnProperty.call(r, key) && !SKIP[key]) out.push(key + '=' + r[key]);
                }
                return out.join(',');
            };

        // ---- what Node v22.22.3 prints, one row per (locale, options)
        const rows = [
            ["en-US", "{\"year\":\"numeric\"}", "2026", "year=numeric"],
            ["en-US", "{\"month\":\"numeric\"}", "1", "month=numeric"],
            ["en-US", "{\"month\":\"2-digit\"}", "01", "month=2-digit"],
            ["en-US", "{\"month\":\"long\"}", "January", "month=long"],
            ["en-US", "{\"month\":\"short\"}", "Jan", "month=short"],
            ["en-US", "{\"month\":\"narrow\"}", "J", "month=narrow"],
            ["en-US", "{\"day\":\"numeric\"}", "2", "day=numeric"],
            ["en-US", "{\"weekday\":\"long\"}", "Friday", "weekday=long"],
            ["en-US", "{\"weekday\":\"short\"}", "Fri", "weekday=short"],
            ["en-US", "{\"weekday\":\"narrow\"}", "F", "weekday=narrow"],
            ["en-US", "{\"era\":\"short\",\"year\":\"numeric\"}", "2026 AD", "era=short,year=numeric"],
            ["en-US", "{\"era\":\"long\",\"year\":\"numeric\"}", "2026 Anno Domini", "era=long,year=numeric"],
            ["en-US", "{\"year\":\"2-digit\",\"month\":\"long\"}", "January 26", "year=2-digit,month=long"],
            ["en-US", "{\"year\":\"numeric\",\"month\":\"numeric\"}", "1/2026", "year=numeric,month=numeric"],
            ["en-US", "{\"year\":\"numeric\",\"month\":\"long\"}", "January 2026", "year=numeric,month=long"],
            ["en-US", "{\"month\":\"numeric\",\"day\":\"numeric\"}", "1/2", "month=numeric,day=numeric"],
            ["en-US", "{\"month\":\"long\",\"day\":\"numeric\"}", "January 2", "month=long,day=numeric"],
            ["en-US", "{\"year\":\"numeric\",\"month\":\"numeric\",\"day\":\"numeric\"}", "1/2/2026", "year=numeric,month=numeric,day=numeric"],
            ["en-US", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\"}", "January 2, 2026", "year=numeric,month=long,day=numeric"],
            ["en-US", "{\"weekday\":\"long\",\"year\":\"numeric\",\"month\":\"numeric\",\"day\":\"numeric\"}", "Friday, 1/2/2026", "weekday=long,year=numeric,month=numeric,day=numeric"],
            ["en-US", "{\"weekday\":\"short\",\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\"}", "Fri, January 2, 2026", "weekday=short,year=numeric,month=long,day=numeric"],
            ["en-US", "{\"era\":\"short\",\"year\":\"numeric\",\"month\":\"numeric\",\"day\":\"numeric\"}", "1/2/2026 AD", "era=short,year=numeric,month=numeric,day=numeric"],
            ["en-US", "{\"hour\":\"numeric\"}", "3 AM", "hourCycle=h12,hour12=true,hour=numeric"],
            ["en-US", "{\"hour\":\"2-digit\"}", "03 AM", "hourCycle=h12,hour12=true,hour=2-digit"],
            ["en-US", "{\"hour\":\"numeric\",\"minute\":\"numeric\"}", "3:04 AM", "hourCycle=h12,hour12=true,hour=numeric,minute=2-digit"],
            ["en-US", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\"}", "3:04:05 AM", "hourCycle=h12,hour12=true,hour=numeric,minute=2-digit,second=2-digit"],
            ["en-US", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"timeZoneName\":\"short\"}", "3:04 AM UTC", "hourCycle=h12,hour12=true,hour=numeric,minute=2-digit,timeZoneName=short"],
            ["en-US", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"timeZoneName\":\"long\"}", "3:04 AM Coordinated Universal Time", "hourCycle=h12,hour12=true,hour=numeric,minute=2-digit,timeZoneName=long"],
            ["en-US", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"hour12\":true}", "3:04 AM", "hourCycle=h12,hour12=true,hour=numeric,minute=2-digit"],
            ["en-US", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"hour12\":false}", "03:04", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit"],
            ["en-US", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"hour12\":false,\"timeZoneName\":\"short\"}", "03:04 UTC", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit,timeZoneName=short"],
            ["en-US", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"hour12\":true,\"timeZoneName\":\"short\"}", "3:04 AM UTC", "hourCycle=h12,hour12=true,hour=numeric,minute=2-digit,timeZoneName=short"],
            ["en-US", "{\"minute\":\"numeric\"}", "4", "minute=numeric"],
            ["en-US", "{\"second\":\"numeric\"}", "5", "second=numeric"],
            ["en-US", "{\"timeZoneName\":\"short\"}", "1/2/2026, UTC", "year=numeric,month=numeric,day=numeric,timeZoneName=short"],
            ["en-US", "{\"year\":\"numeric\",\"month\":\"numeric\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\"}", "1/2/2026, 3:04 AM", "hourCycle=h12,hour12=true,year=numeric,month=numeric,day=numeric,hour=numeric,minute=2-digit"],
            ["en-US", "{\"weekday\":\"long\",\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\"}", "Friday, January 2, 2026 at 3:04 AM", "hourCycle=h12,hour12=true,weekday=long,year=numeric,month=long,day=numeric,hour=numeric,minute=2-digit"],
            ["en-US", "{\"year\":\"numeric\",\"month\":\"long\",\"hour\":\"numeric\",\"minute\":\"numeric\"}", "January 2026 at 3:04 AM", "hourCycle=h12,hour12=true,year=numeric,month=long,hour=numeric,minute=2-digit"],
            ["en-GB", "{\"year\":\"numeric\"}", "2026", "year=numeric"],
            ["en-GB", "{\"month\":\"numeric\"}", "1", "month=numeric"],
            ["en-GB", "{\"month\":\"2-digit\"}", "01", "month=2-digit"],
            ["en-GB", "{\"month\":\"long\"}", "January", "month=long"],
            ["en-GB", "{\"month\":\"short\"}", "Jan", "month=short"],
            ["en-GB", "{\"month\":\"narrow\"}", "J", "month=narrow"],
            ["en-GB", "{\"day\":\"numeric\"}", "2", "day=numeric"],
            ["en-GB", "{\"weekday\":\"long\"}", "Friday", "weekday=long"],
            ["en-GB", "{\"weekday\":\"short\"}", "Fri", "weekday=short"],
            ["en-GB", "{\"weekday\":\"narrow\"}", "F", "weekday=narrow"],
            ["en-GB", "{\"era\":\"short\",\"year\":\"numeric\"}", "2026 AD", "era=short,year=numeric"],
            ["en-GB", "{\"era\":\"long\",\"year\":\"numeric\"}", "2026 Anno Domini", "era=long,year=numeric"],
            ["en-GB", "{\"year\":\"2-digit\",\"month\":\"long\"}", "January 26", "year=2-digit,month=long"],
            ["en-GB", "{\"year\":\"numeric\",\"month\":\"numeric\"}", "01/2026", "year=numeric,month=2-digit"],
            ["en-GB", "{\"year\":\"numeric\",\"month\":\"long\"}", "January 2026", "year=numeric,month=long"],
            ["en-GB", "{\"month\":\"numeric\",\"day\":\"numeric\"}", "02/01", "month=2-digit,day=2-digit"],
            ["en-GB", "{\"month\":\"long\",\"day\":\"numeric\"}", "2 January", "month=long,day=numeric"],
            ["en-GB", "{\"year\":\"numeric\",\"month\":\"numeric\",\"day\":\"numeric\"}", "02/01/2026", "year=numeric,month=2-digit,day=2-digit"],
            ["en-GB", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\"}", "2 January 2026", "year=numeric,month=long,day=numeric"],
            ["en-GB", "{\"weekday\":\"long\",\"year\":\"numeric\",\"month\":\"numeric\",\"day\":\"numeric\"}", "Friday, 02/01/2026", "weekday=long,year=numeric,month=2-digit,day=2-digit"],
            ["en-GB", "{\"weekday\":\"short\",\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\"}", "Fri, 2 January 2026", "weekday=short,year=numeric,month=long,day=numeric"],
            ["en-GB", "{\"era\":\"short\",\"year\":\"numeric\",\"month\":\"numeric\",\"day\":\"numeric\"}", "02/01/2026 AD", "era=short,year=numeric,month=2-digit,day=2-digit"],
            ["en-GB", "{\"hour\":\"numeric\"}", "03", "hourCycle=h23,hour12=false,hour=2-digit"],
            ["en-GB", "{\"hour\":\"2-digit\"}", "03", "hourCycle=h23,hour12=false,hour=2-digit"],
            ["en-GB", "{\"hour\":\"numeric\",\"minute\":\"numeric\"}", "03:04", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit"],
            ["en-GB", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\"}", "03:04:05", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit,second=2-digit"],
            ["en-GB", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"timeZoneName\":\"short\"}", "03:04 UTC", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit,timeZoneName=short"],
            ["en-GB", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"timeZoneName\":\"long\"}", "03:04 Coordinated Universal Time", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit,timeZoneName=long"],
            ["en-GB", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"hour12\":true}", "3:04 am", "hourCycle=h12,hour12=true,hour=numeric,minute=2-digit"],
            ["en-GB", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"hour12\":false}", "03:04", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit"],
            ["en-GB", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"hour12\":false,\"timeZoneName\":\"short\"}", "03:04 UTC", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit,timeZoneName=short"],
            ["en-GB", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"hour12\":true,\"timeZoneName\":\"short\"}", "3:04 am UTC", "hourCycle=h12,hour12=true,hour=numeric,minute=2-digit,timeZoneName=short"],
            ["en-GB", "{\"minute\":\"numeric\"}", "4", "minute=numeric"],
            ["en-GB", "{\"second\":\"numeric\"}", "5", "second=numeric"],
            ["en-GB", "{\"timeZoneName\":\"short\"}", "02/01/2026, UTC", "year=numeric,month=2-digit,day=2-digit,timeZoneName=short"],
            ["en-GB", "{\"year\":\"numeric\",\"month\":\"numeric\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\"}", "02/01/2026, 03:04", "hourCycle=h23,hour12=false,year=numeric,month=2-digit,day=2-digit,hour=2-digit,minute=2-digit"],
            ["en-GB", "{\"weekday\":\"long\",\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\"}", "Friday, 2 January 2026 at 03:04", "hourCycle=h23,hour12=false,weekday=long,year=numeric,month=long,day=numeric,hour=2-digit,minute=2-digit"],
            ["en-GB", "{\"year\":\"numeric\",\"month\":\"long\",\"hour\":\"numeric\",\"minute\":\"numeric\"}", "January 2026 at 03:04", "hourCycle=h23,hour12=false,year=numeric,month=long,hour=2-digit,minute=2-digit"],
            ["fr-FR", "{\"year\":\"numeric\"}", "2026", "year=numeric"],
            ["fr-FR", "{\"month\":\"numeric\"}", "1", "month=numeric"],
            ["fr-FR", "{\"month\":\"2-digit\"}", "01", "month=2-digit"],
            ["fr-FR", "{\"month\":\"long\"}", "janvier", "month=long"],
            ["fr-FR", "{\"month\":\"short\"}", "janv.", "month=short"],
            ["fr-FR", "{\"month\":\"narrow\"}", "J", "month=narrow"],
            ["fr-FR", "{\"day\":\"numeric\"}", "2", "day=numeric"],
            ["fr-FR", "{\"weekday\":\"long\"}", "vendredi", "weekday=long"],
            ["fr-FR", "{\"weekday\":\"short\"}", "ven.", "weekday=short"],
            ["fr-FR", "{\"weekday\":\"narrow\"}", "V", "weekday=narrow"],
            ["fr-FR", "{\"era\":\"short\",\"year\":\"numeric\"}", "2026 ap. J.-C.", "era=short,year=numeric"],
            ["fr-FR", "{\"era\":\"long\",\"year\":\"numeric\"}", "2026 après Jésus-Christ", "era=long,year=numeric"],
            ["fr-FR", "{\"year\":\"2-digit\",\"month\":\"long\"}", "janvier 26", "year=2-digit,month=long"],
            ["fr-FR", "{\"year\":\"numeric\",\"month\":\"numeric\"}", "01/2026", "year=numeric,month=2-digit"],
            ["fr-FR", "{\"year\":\"numeric\",\"month\":\"long\"}", "janvier 2026", "year=numeric,month=long"],
            ["fr-FR", "{\"month\":\"numeric\",\"day\":\"numeric\"}", "02/01", "month=2-digit,day=2-digit"],
            ["fr-FR", "{\"month\":\"long\",\"day\":\"numeric\"}", "2 janvier", "month=long,day=numeric"],
            ["fr-FR", "{\"year\":\"numeric\",\"month\":\"numeric\",\"day\":\"numeric\"}", "02/01/2026", "year=numeric,month=2-digit,day=2-digit"],
            ["fr-FR", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\"}", "2 janvier 2026", "year=numeric,month=long,day=numeric"],
            ["fr-FR", "{\"weekday\":\"long\",\"year\":\"numeric\",\"month\":\"numeric\",\"day\":\"numeric\"}", "vendredi 02/01/2026", "weekday=long,year=numeric,month=2-digit,day=2-digit"],
            ["fr-FR", "{\"weekday\":\"short\",\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\"}", "ven. 2 janvier 2026", "weekday=short,year=numeric,month=long,day=numeric"],
            ["fr-FR", "{\"era\":\"short\",\"year\":\"numeric\",\"month\":\"numeric\",\"day\":\"numeric\"}", "02/01/2026 ap. J.-C.", "era=short,year=numeric,month=2-digit,day=2-digit"],
            ["fr-FR", "{\"hour\":\"numeric\"}", "03 h", "hourCycle=h23,hour12=false,hour=2-digit"],
            ["fr-FR", "{\"hour\":\"2-digit\"}", "03 h", "hourCycle=h23,hour12=false,hour=2-digit"],
            ["fr-FR", "{\"hour\":\"numeric\",\"minute\":\"numeric\"}", "03:04", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit"],
            ["fr-FR", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\"}", "03:04:05", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit,second=2-digit"],
            ["fr-FR", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"timeZoneName\":\"short\"}", "03:04 UTC", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit,timeZoneName=short"],
            ["fr-FR", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"timeZoneName\":\"long\"}", "03:04 temps universel coordonné", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit,timeZoneName=long"],
            ["fr-FR", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"hour12\":true}", "3:04 AM", "hourCycle=h12,hour12=true,hour=numeric,minute=2-digit"],
            ["fr-FR", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"hour12\":false}", "03:04", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit"],
            ["fr-FR", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"hour12\":false,\"timeZoneName\":\"short\"}", "03:04 UTC", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit,timeZoneName=short"],
            ["fr-FR", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"hour12\":true,\"timeZoneName\":\"short\"}", "3:04 AM UTC", "hourCycle=h12,hour12=true,hour=numeric,minute=2-digit,timeZoneName=short"],
            ["fr-FR", "{\"minute\":\"numeric\"}", "4", "minute=numeric"],
            ["fr-FR", "{\"second\":\"numeric\"}", "5", "second=numeric"],
            ["fr-FR", "{\"timeZoneName\":\"short\"}", "02/01/2026 UTC", "year=numeric,month=2-digit,day=2-digit,timeZoneName=short"],
            ["fr-FR", "{\"year\":\"numeric\",\"month\":\"numeric\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\"}", "02/01/2026 03:04", "hourCycle=h23,hour12=false,year=numeric,month=2-digit,day=2-digit,hour=2-digit,minute=2-digit"],
            ["fr-FR", "{\"weekday\":\"long\",\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\"}", "vendredi 2 janvier 2026 à 03:04", "hourCycle=h23,hour12=false,weekday=long,year=numeric,month=long,day=numeric,hour=2-digit,minute=2-digit"],
            ["fr-FR", "{\"year\":\"numeric\",\"month\":\"long\",\"hour\":\"numeric\",\"minute\":\"numeric\"}", "janvier 2026 à 03:04", "hourCycle=h23,hour12=false,year=numeric,month=long,hour=2-digit,minute=2-digit"],
            ["de-DE", "{\"year\":\"numeric\"}", "2026", "year=numeric"],
            ["de-DE", "{\"month\":\"numeric\"}", "1", "month=numeric"],
            ["de-DE", "{\"month\":\"2-digit\"}", "01", "month=2-digit"],
            ["de-DE", "{\"month\":\"long\"}", "Januar", "month=long"],
            ["de-DE", "{\"month\":\"short\"}", "Jan", "month=short"],
            ["de-DE", "{\"month\":\"narrow\"}", "J", "month=narrow"],
            ["de-DE", "{\"day\":\"numeric\"}", "2", "day=numeric"],
            ["de-DE", "{\"weekday\":\"long\"}", "Freitag", "weekday=long"],
            ["de-DE", "{\"weekday\":\"short\"}", "Fr", "weekday=short"],
            ["de-DE", "{\"weekday\":\"narrow\"}", "F", "weekday=narrow"],
            ["de-DE", "{\"era\":\"short\",\"year\":\"numeric\"}", "2026 n. Chr.", "era=short,year=numeric"],
            ["de-DE", "{\"era\":\"long\",\"year\":\"numeric\"}", "2026 n. Chr.", "era=long,year=numeric"],
            ["de-DE", "{\"year\":\"2-digit\",\"month\":\"long\"}", "Januar 26", "year=2-digit,month=long"],
            ["de-DE", "{\"year\":\"numeric\",\"month\":\"numeric\"}", "1/2026", "year=numeric,month=numeric"],
            ["de-DE", "{\"year\":\"numeric\",\"month\":\"long\"}", "Januar 2026", "year=numeric,month=long"],
            ["de-DE", "{\"month\":\"numeric\",\"day\":\"numeric\"}", "2.1.", "month=numeric,day=numeric"],
            ["de-DE", "{\"month\":\"long\",\"day\":\"numeric\"}", "2. Januar", "month=long,day=numeric"],
            ["de-DE", "{\"year\":\"numeric\",\"month\":\"numeric\",\"day\":\"numeric\"}", "2.1.2026", "year=numeric,month=numeric,day=numeric"],
            ["de-DE", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\"}", "2. Januar 2026", "year=numeric,month=long,day=numeric"],
            ["de-DE", "{\"weekday\":\"long\",\"year\":\"numeric\",\"month\":\"numeric\",\"day\":\"numeric\"}", "Freitag, 2.1.2026", "weekday=long,year=numeric,month=numeric,day=numeric"],
            ["de-DE", "{\"weekday\":\"short\",\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\"}", "Fr., 2. Januar 2026", "weekday=short,year=numeric,month=long,day=numeric"],
            ["de-DE", "{\"era\":\"short\",\"year\":\"numeric\",\"month\":\"numeric\",\"day\":\"numeric\"}", "02.01.2026 n. Chr.", "era=short,year=numeric,month=2-digit,day=2-digit"],
            ["de-DE", "{\"hour\":\"numeric\"}", "03 Uhr", "hourCycle=h23,hour12=false,hour=2-digit"],
            ["de-DE", "{\"hour\":\"2-digit\"}", "03 Uhr", "hourCycle=h23,hour12=false,hour=2-digit"],
            ["de-DE", "{\"hour\":\"numeric\",\"minute\":\"numeric\"}", "03:04", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit"],
            ["de-DE", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\"}", "03:04:05", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit,second=2-digit"],
            ["de-DE", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"timeZoneName\":\"short\"}", "03:04 UTC", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit,timeZoneName=short"],
            ["de-DE", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"timeZoneName\":\"long\"}", "03:04 Koordinierte Weltzeit", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit,timeZoneName=long"],
            ["de-DE", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"hour12\":true}", "3:04 AM", "hourCycle=h12,hour12=true,hour=numeric,minute=2-digit"],
            ["de-DE", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"hour12\":false}", "03:04", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit"],
            ["de-DE", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"hour12\":false,\"timeZoneName\":\"short\"}", "03:04 UTC", "hourCycle=h23,hour12=false,hour=2-digit,minute=2-digit,timeZoneName=short"],
            ["de-DE", "{\"hour\":\"numeric\",\"minute\":\"numeric\",\"hour12\":true,\"timeZoneName\":\"short\"}", "3:04 AM UTC", "hourCycle=h12,hour12=true,hour=numeric,minute=2-digit,timeZoneName=short"],
            ["de-DE", "{\"minute\":\"numeric\"}", "4", "minute=numeric"],
            ["de-DE", "{\"second\":\"numeric\"}", "5", "second=numeric"],
            ["de-DE", "{\"timeZoneName\":\"short\"}", "2.1.2026, UTC", "year=numeric,month=numeric,day=numeric,timeZoneName=short"],
            ["de-DE", "{\"year\":\"numeric\",\"month\":\"numeric\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\"}", "2.1.2026, 03:04", "hourCycle=h23,hour12=false,year=numeric,month=numeric,day=numeric,hour=2-digit,minute=2-digit"],
            ["de-DE", "{\"weekday\":\"long\",\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\"}", "Freitag, 2. Januar 2026 um 03:04", "hourCycle=h23,hour12=false,weekday=long,year=numeric,month=long,day=numeric,hour=2-digit,minute=2-digit"],
            ["de-DE", "{\"year\":\"numeric\",\"month\":\"long\",\"hour\":\"numeric\",\"minute\":\"numeric\"}", "Januar 2026 um 03:04", "hourCycle=h23,hour12=false,year=numeric,month=long,hour=2-digit,minute=2-digit"],
        ];
        const TIMES = [Date.UTC(2026, 0, 2, 3, 4, 5), Date.UTC(2026, 0, 2, 15, 4, 5), Date.UTC(-1000, 5, 15, 12, 0, 0), Date.UTC(0, 0, 1, 0, 0, 0), Date.UTC(-271821, 3, 20, 0, 0, 0), Date.UTC(2026, 11, 31, 23, 59, 59)];
        const sweep = [
            ["en-US", "{\"era\":\"short\"}", 0, "1/2/2026 AD"],
            ["en-US", "{\"era\":\"short\"}", 1, "1/2/2026 AD"],
            ["en-US", "{\"era\":\"short\"}", 2, "6/15/1001 BC"],
            ["en-US", "{\"era\":\"short\"}", 3, "1/1/1900 AD"],
            ["en-US", "{\"era\":\"short\"}", 4, "4/20/271822 BC"],
            ["en-US", "{\"era\":\"short\"}", 5, "12/31/2026 AD"],
            ["en-US", "{\"era\":\"long\"}", 0, "1/2/2026 Anno Domini"],
            ["en-US", "{\"era\":\"long\"}", 1, "1/2/2026 Anno Domini"],
            ["en-US", "{\"era\":\"long\"}", 2, "6/15/1001 Before Christ"],
            ["en-US", "{\"era\":\"long\"}", 3, "1/1/1900 Anno Domini"],
            ["en-US", "{\"era\":\"long\"}", 4, "4/20/271822 Before Christ"],
            ["en-US", "{\"era\":\"long\"}", 5, "12/31/2026 Anno Domini"],
            ["en-US", "{\"era\":\"short\",\"year\":\"numeric\"}", 0, "2026 AD"],
            ["en-US", "{\"era\":\"short\",\"year\":\"numeric\"}", 1, "2026 AD"],
            ["en-US", "{\"era\":\"short\",\"year\":\"numeric\"}", 2, "1001 BC"],
            ["en-US", "{\"era\":\"short\",\"year\":\"numeric\"}", 3, "1900 AD"],
            ["en-US", "{\"era\":\"short\",\"year\":\"numeric\"}", 4, "271822 BC"],
            ["en-US", "{\"era\":\"short\",\"year\":\"numeric\"}", 5, "2026 AD"],
            ["en-US", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 0, "2026 A"],
            ["en-US", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 1, "2026 A"],
            ["en-US", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 2, "1001 B"],
            ["en-US", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 3, "1900 A"],
            ["en-US", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 4, "271822 B"],
            ["en-US", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 5, "2026 A"],
            ["en-US", "{\"year\":\"2-digit\"}", 0, "26"],
            ["en-US", "{\"year\":\"2-digit\"}", 1, "26"],
            ["en-US", "{\"year\":\"2-digit\"}", 2, "01"],
            ["en-US", "{\"year\":\"2-digit\"}", 3, "00"],
            ["en-US", "{\"year\":\"2-digit\"}", 4, "22"],
            ["en-US", "{\"year\":\"2-digit\"}", 5, "26"],
            ["en-US", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 0, "January 2, 2026 at 3:04:05 AM UTC"],
            ["en-US", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 1, "January 2, 2026 at 3:04:05 PM UTC"],
            ["en-US", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 2, "June 15, 1001 at 12:00:00 PM UTC"],
            ["en-US", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 3, "January 1, 1900 at 12:00:00 AM UTC"],
            ["en-US", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 4, "April 20, 271822 at 12:00:00 AM UTC"],
            ["en-US", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 5, "December 31, 2026 at 11:59:59 PM UTC"],
            ["en-GB", "{\"era\":\"short\"}", 0, "02/01/2026 AD"],
            ["en-GB", "{\"era\":\"short\"}", 1, "02/01/2026 AD"],
            ["en-GB", "{\"era\":\"short\"}", 2, "15/06/1001 BC"],
            ["en-GB", "{\"era\":\"short\"}", 3, "01/01/1900 AD"],
            ["en-GB", "{\"era\":\"short\"}", 4, "20/04/271822 BC"],
            ["en-GB", "{\"era\":\"short\"}", 5, "31/12/2026 AD"],
            ["en-GB", "{\"era\":\"long\"}", 0, "02/01/2026 Anno Domini"],
            ["en-GB", "{\"era\":\"long\"}", 1, "02/01/2026 Anno Domini"],
            ["en-GB", "{\"era\":\"long\"}", 2, "15/06/1001 Before Christ"],
            ["en-GB", "{\"era\":\"long\"}", 3, "01/01/1900 Anno Domini"],
            ["en-GB", "{\"era\":\"long\"}", 4, "20/04/271822 Before Christ"],
            ["en-GB", "{\"era\":\"long\"}", 5, "31/12/2026 Anno Domini"],
            ["en-GB", "{\"era\":\"short\",\"year\":\"numeric\"}", 0, "2026 AD"],
            ["en-GB", "{\"era\":\"short\",\"year\":\"numeric\"}", 1, "2026 AD"],
            ["en-GB", "{\"era\":\"short\",\"year\":\"numeric\"}", 2, "1001 BC"],
            ["en-GB", "{\"era\":\"short\",\"year\":\"numeric\"}", 3, "1900 AD"],
            ["en-GB", "{\"era\":\"short\",\"year\":\"numeric\"}", 4, "271822 BC"],
            ["en-GB", "{\"era\":\"short\",\"year\":\"numeric\"}", 5, "2026 AD"],
            ["en-GB", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 0, "2026 A"],
            ["en-GB", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 1, "2026 A"],
            ["en-GB", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 2, "1001 B"],
            ["en-GB", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 3, "1900 A"],
            ["en-GB", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 4, "271822 B"],
            ["en-GB", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 5, "2026 A"],
            ["en-GB", "{\"year\":\"2-digit\"}", 0, "26"],
            ["en-GB", "{\"year\":\"2-digit\"}", 1, "26"],
            ["en-GB", "{\"year\":\"2-digit\"}", 2, "01"],
            ["en-GB", "{\"year\":\"2-digit\"}", 3, "00"],
            ["en-GB", "{\"year\":\"2-digit\"}", 4, "22"],
            ["en-GB", "{\"year\":\"2-digit\"}", 5, "26"],
            ["en-GB", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 0, "2 January 2026 at 3:04:05 UTC"],
            ["en-GB", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 1, "2 January 2026 at 15:04:05 UTC"],
            ["en-GB", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 2, "15 June 1001 at 12:00:00 UTC"],
            ["en-GB", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 3, "1 January 1900 at 0:00:00 UTC"],
            ["en-GB", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 4, "20 April 271822 at 0:00:00 UTC"],
            ["en-GB", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 5, "31 December 2026 at 23:59:59 UTC"],
            ["fr-FR", "{\"era\":\"short\"}", 0, "02/01/2026 ap. J.-C."],
            ["fr-FR", "{\"era\":\"short\"}", 1, "02/01/2026 ap. J.-C."],
            ["fr-FR", "{\"era\":\"short\"}", 2, "15/06/1001 av. J.-C."],
            ["fr-FR", "{\"era\":\"short\"}", 3, "01/01/1900 ap. J.-C."],
            ["fr-FR", "{\"era\":\"short\"}", 4, "20/04/271822 av. J.-C."],
            ["fr-FR", "{\"era\":\"short\"}", 5, "31/12/2026 ap. J.-C."],
            ["fr-FR", "{\"era\":\"long\"}", 0, "02/01/2026 après Jésus-Christ"],
            ["fr-FR", "{\"era\":\"long\"}", 1, "02/01/2026 après Jésus-Christ"],
            ["fr-FR", "{\"era\":\"long\"}", 2, "15/06/1001 avant Jésus-Christ"],
            ["fr-FR", "{\"era\":\"long\"}", 3, "01/01/1900 après Jésus-Christ"],
            ["fr-FR", "{\"era\":\"long\"}", 4, "20/04/271822 avant Jésus-Christ"],
            ["fr-FR", "{\"era\":\"long\"}", 5, "31/12/2026 après Jésus-Christ"],
            ["fr-FR", "{\"era\":\"short\",\"year\":\"numeric\"}", 0, "2026 ap. J.-C."],
            ["fr-FR", "{\"era\":\"short\",\"year\":\"numeric\"}", 1, "2026 ap. J.-C."],
            ["fr-FR", "{\"era\":\"short\",\"year\":\"numeric\"}", 2, "1001 av. J.-C."],
            ["fr-FR", "{\"era\":\"short\",\"year\":\"numeric\"}", 3, "1900 ap. J.-C."],
            ["fr-FR", "{\"era\":\"short\",\"year\":\"numeric\"}", 4, "271822 av. J.-C."],
            ["fr-FR", "{\"era\":\"short\",\"year\":\"numeric\"}", 5, "2026 ap. J.-C."],
            ["fr-FR", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 0, "2026 ap. J.-C."],
            ["fr-FR", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 1, "2026 ap. J.-C."],
            ["fr-FR", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 2, "1001 av. J.-C."],
            ["fr-FR", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 3, "1900 ap. J.-C."],
            ["fr-FR", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 4, "271822 av. J.-C."],
            ["fr-FR", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 5, "2026 ap. J.-C."],
            ["fr-FR", "{\"year\":\"2-digit\"}", 0, "26"],
            ["fr-FR", "{\"year\":\"2-digit\"}", 1, "26"],
            ["fr-FR", "{\"year\":\"2-digit\"}", 2, "01"],
            ["fr-FR", "{\"year\":\"2-digit\"}", 3, "00"],
            ["fr-FR", "{\"year\":\"2-digit\"}", 4, "22"],
            ["fr-FR", "{\"year\":\"2-digit\"}", 5, "26"],
            ["fr-FR", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 0, "2 janvier 2026 à 3:04:05 UTC"],
            ["fr-FR", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 1, "2 janvier 2026 à 15:04:05 UTC"],
            ["fr-FR", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 2, "15 juin 1001 à 12:00:00 UTC"],
            ["fr-FR", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 3, "1 janvier 1900 à 0:00:00 UTC"],
            ["fr-FR", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 4, "20 avril 271822 à 0:00:00 UTC"],
            ["fr-FR", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 5, "31 décembre 2026 à 23:59:59 UTC"],
            ["de-DE", "{\"era\":\"short\"}", 0, "02.01.2026 n. Chr."],
            ["de-DE", "{\"era\":\"short\"}", 1, "02.01.2026 n. Chr."],
            ["de-DE", "{\"era\":\"short\"}", 2, "15.06.1001 v. Chr."],
            ["de-DE", "{\"era\":\"short\"}", 3, "01.01.1900 n. Chr."],
            ["de-DE", "{\"era\":\"short\"}", 4, "20.04.271822 v. Chr."],
            ["de-DE", "{\"era\":\"short\"}", 5, "31.12.2026 n. Chr."],
            ["de-DE", "{\"era\":\"long\"}", 0, "02.01.2026 n. Chr."],
            ["de-DE", "{\"era\":\"long\"}", 1, "02.01.2026 n. Chr."],
            ["de-DE", "{\"era\":\"long\"}", 2, "15.06.1001 v. Chr."],
            ["de-DE", "{\"era\":\"long\"}", 3, "01.01.1900 n. Chr."],
            ["de-DE", "{\"era\":\"long\"}", 4, "20.04.271822 v. Chr."],
            ["de-DE", "{\"era\":\"long\"}", 5, "31.12.2026 n. Chr."],
            ["de-DE", "{\"era\":\"short\",\"year\":\"numeric\"}", 0, "2026 n. Chr."],
            ["de-DE", "{\"era\":\"short\",\"year\":\"numeric\"}", 1, "2026 n. Chr."],
            ["de-DE", "{\"era\":\"short\",\"year\":\"numeric\"}", 2, "1001 v. Chr."],
            ["de-DE", "{\"era\":\"short\",\"year\":\"numeric\"}", 3, "1900 n. Chr."],
            ["de-DE", "{\"era\":\"short\",\"year\":\"numeric\"}", 4, "271822 v. Chr."],
            ["de-DE", "{\"era\":\"short\",\"year\":\"numeric\"}", 5, "2026 n. Chr."],
            ["de-DE", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 0, "2026 n. Chr."],
            ["de-DE", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 1, "2026 n. Chr."],
            ["de-DE", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 2, "1001 v. Chr."],
            ["de-DE", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 3, "1900 n. Chr."],
            ["de-DE", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 4, "271822 v. Chr."],
            ["de-DE", "{\"era\":\"narrow\",\"year\":\"numeric\"}", 5, "2026 n. Chr."],
            ["de-DE", "{\"year\":\"2-digit\"}", 0, "26"],
            ["de-DE", "{\"year\":\"2-digit\"}", 1, "26"],
            ["de-DE", "{\"year\":\"2-digit\"}", 2, "01"],
            ["de-DE", "{\"year\":\"2-digit\"}", 3, "00"],
            ["de-DE", "{\"year\":\"2-digit\"}", 4, "22"],
            ["de-DE", "{\"year\":\"2-digit\"}", 5, "26"],
            ["de-DE", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 0, "2. Januar 2026 um 3:04:05 UTC"],
            ["de-DE", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 1, "2. Januar 2026 um 15:04:05 UTC"],
            ["de-DE", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 2, "15. Juni 1001 um 12:00:00 UTC"],
            ["de-DE", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 3, "1. Januar 1900 um 0:00:00 UTC"],
            ["de-DE", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 4, "20. April 271822 um 0:00:00 UTC"],
            ["de-DE", "{\"year\":\"numeric\",\"month\":\"long\",\"day\":\"numeric\",\"hour\":\"numeric\",\"minute\":\"numeric\",\"second\":\"numeric\",\"timeZoneName\":\"short\"}", 5, "31. Dezember 2026 um 23:59:59 UTC"],
        ];

        for (let i = 0; i < rows.length; i++) {
            const locale = rows[i][0];
            const optsText = rows[i][1];
            const opts = JSON.parse(optsText);
            opts.timeZone = 'UTC';
            const f = new Intl.DateTimeFormat(locale, opts);
            eq(locale + ' ' + optsText, f.format(T), rows[i][2]);
            eq(locale + ' resolved ' + optsText, resolvedText(f), rows[i][3]);
        }

        for (let i = 0; i < sweep.length; i++) {
            const locale = sweep[i][0];
            const opts = JSON.parse(sweep[i][1]);
            opts.timeZone = 'UTC';
            eq(locale + ' at ' + sweep[i][2] + ' ' + sweep[i][1],
               new Intl.DateTimeFormat(locale, opts).format(TIMES[sweep[i][2]]), sweep[i][3]);
        }

        // ---- a width outside the set the spec allows is a RangeError ---------
        const widths = [['weekday', 'tiny'], ['weekday', 'numeric'], ['era', 'wide'], ['year', 'narrow'],
                        ['year', 'short'], ['month', 'huge'], ['day', 'long'], ['hour', 'short'],
                        ['minute', 'long'], ['second', 'wide'], ['timeZoneName', 'tiny']];
        for (let i = 0; i < widths.length; i++) {
            const options = {};
            options[widths[i][0]] = widths[i][1];
            eq('invalid ' + widths[i][0] + ': ' + widths[i][1],
               kind(RangeError, () => new Intl.DateTimeFormat('en-US', options)), true);
        }

        // ---- the style options and the components do not mix -----------------
        eq('dateStyle with a date component',
           kind(RangeError, () => new Intl.DateTimeFormat('en-US', { dateStyle: 'short', weekday: 'long' })), true);
        eq('dateStyle with a numeric field',
           kind(RangeError, () => new Intl.DateTimeFormat('en-US', { dateStyle: 'short', year: 'numeric' })), true);
        eq('timeStyle with a time component',
           kind(RangeError, () => new Intl.DateTimeFormat('en-US', { timeStyle: 'short', hour: 'numeric' })), true);
        eq('timeStyle beside a date component is not refused',
           new Intl.DateTimeFormat('en-US', { timeStyle: 'short', year: 'numeric', timeZone: 'UTC' }).format(T),
           '2026, 3:04 AM');
        eq('dateStyle beside a time component is not refused',
           new Intl.DateTimeFormat('en-US', { dateStyle: 'short', hour: 'numeric', timeZone: 'UTC' }).format(T),
           '1/2/26, 3 AM');

        // ---- the four options still refused, each by name --------------------
        const refused = [['dayPeriod', 'long'], ['fractionalSecondDigits', 2], ['hourCycle', 'h23'],
                         ['timeZoneName', 'shortOffset'], ['timeZoneName', 'longGeneric']];
        for (let i = 0; i < refused.length; i++) {
            const options = {};
            options[refused[i][0]] = refused[i][1];
            let message = '';
            let range = false;
            try { new Intl.DateTimeFormat('en-US', options); } catch (e) { range = e instanceof RangeError; message = e.message; }
            eq('refused ' + refused[i][0] + ': ' + refused[i][1] + ' is a RangeError', range, true);
            eq('refused ' + refused[i][0] + ': ' + refused[i][1] + ' names the option',
               message.indexOf(refused[i][0]) >= 0, true);
        }

        // ---- the parts of a full date and time, in the order they are printed
        const parts = new Intl.DateTimeFormat('en-US', {
            weekday: 'long', era: 'short', year: 'numeric', month: 'long', day: 'numeric',
            hour: 'numeric', minute: 'numeric', second: 'numeric', timeZoneName: 'short', timeZone: 'UTC'
        }).formatToParts(T);
        const types = [];
        for (let i = 0; i < parts.length; i++) types.push(parts[i].type);
        eq('parts of a full date and time', types.join(' '),
           'weekday literal month literal day literal year literal era literal hour literal minute literal second literal dayPeriod literal timeZoneName');
        eq('and what they spell', parts.map((p) => p.value).join(''), 'Friday, January 2, 2026 AD at 3:04:05 AM UTC');

        // ---- what 1321 answered is still answered ----------------------------
        eq('dateStyle is untouched',
           new Intl.DateTimeFormat('en-US', { dateStyle: 'full', timeZone: 'UTC' }).format(T),
           'Friday, January 2, 2026');
        eq('no options at all is still the numeric default',
           new Intl.DateTimeFormat('en-GB', { timeZone: 'UTC' }).format(T), '02/01/2026');

        if (failures.length) return 'FAIL ' + failures.join(' | ');
        return 'ok';
    })()
    )JS";

    const std::string result = js.eval(script).to_string();
    if (result != "ok") {
        std::cerr << "Intl.DateTimeFormat component options suite: " << result << "\n";
    }
    assert(result == "ok");
}
