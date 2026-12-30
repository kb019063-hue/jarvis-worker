// Phase 1628, finding 1628: French RelativeTimeFormat patterns, spacing and
// plural operands as measured in Node v22.22.3 and Chromium 158.
TEST(intl_relativetimeformat_formats_french) {
    TestPage page;
    const std::string result = page.js.eval(R"JS((function () {
        const failures = [];
        function eq(name, got, want) {
            if (got !== want) failures.push(name + ': got ' + JSON.stringify(got) + ' want ' + JSON.stringify(want));
        }
        function throws(name, Ctor, f) {
            try { f(); failures.push(name + ': did not throw'); }
            catch (e) { if (!(e instanceof Ctor)) failures.push(name + ': ' + e); }
        }
        const units = ['second', 'minute', 'hour', 'day', 'week', 'month', 'quarter', 'year'];
        const one = ['seconde', 'minute', 'heure', 'jour', 'semaine', 'mois', 'trimestre', 'an'];
        const many = ['secondes', 'minutes', 'heures', 'jours', 'semaines', 'mois', 'trimestres', 'ans'];
        const short = ['s', 'min', 'h', 'j', 'sem.', 'm.', 'trim.', 'a'];
        const past = ['','', '', 'hier', 'la semaine dernière', 'le mois dernier', 'le trimestre dernier', 'l’année dernière'];
        const now = ['maintenant', 'cette minute-ci', 'cette heure-ci', 'aujourd’hui', 'cette semaine', 'ce mois-ci', 'ce trimestre', 'cette année'];
        const future = ['', '', '', 'demain', 'la semaine prochaine', 'le mois prochain', 'le trimestre prochain', 'l’année prochaine'];
        function rtf(locale, style, numeric) { return new Intl.RelativeTimeFormat(locale, {style: style, numeric: numeric}); }
        function parts(r, value, unit) { return JSON.stringify(r.formatToParts(value, unit)); }

        eq('fr options', JSON.stringify(new Intl.RelativeTimeFormat('fr').resolvedOptions()),
            '{"locale":"fr","style":"long","numeric":"always","numberingSystem":"latn"}');
        eq('fr-FR options', JSON.stringify(rtf('fr-FR', 'narrow', 'auto').resolvedOptions()),
            '{"locale":"fr-FR","style":"narrow","numeric":"auto","numberingSystem":"latn"}');
        eq('canonical tag', new Intl.RelativeTimeFormat('FR-fr').resolvedOptions().locale, 'fr-FR');
        eq('first French tag', new Intl.RelativeTimeFormat(['fr', 'en']).resolvedOptions().locale, 'fr');
        eq('first regional French tag', new Intl.RelativeTimeFormat(['fr-FR', 'en']).resolvedOptions().locale, 'fr-FR');
        throws('unsupported Chinese remains bounded', RangeError, function () { new Intl.RelativeTimeFormat('zh'); });
        eq('accepts Japanese', new Intl.RelativeTimeFormat('ja').format(1, 'day'), '1 日後');
        throws('invalid unit', RangeError, function () { rtf('fr', 'long', 'always').format(1, 'fortnight'); });
        throws('nonfinite value', RangeError, function () { rtf('fr', 'long', 'always').format(Infinity, 'day'); });
        eq('plural unit alias', rtf('fr', 'long', 'always').format(2, 'days'), 'dans 2 jours');
        eq('ToNumber', rtf('fr', 'long', 'always').format('3', 'day'), 'dans 3 jours');

        for (let i = 0; i < units.length; i++) {
            const unit = units[i], long = rtf('fr', 'long', 'always');
            eq(unit + ' long one', long.format(1, unit), 'dans 1 ' + one[i]);
            eq(unit + ' long many', long.format(2, unit), 'dans 2 ' + many[i]);
            eq(unit + ' long past', long.format(-2, unit), 'il y a 2 ' + many[i]);
            eq(unit + ' long zero', long.format(0, unit), 'dans 0 ' + one[i]);
            eq(unit + ' long negative zero', long.format(-0, unit), 'il y a 0 ' + one[i]);
            eq(unit + ' long decimal one', long.format(1.5, unit), 'dans 1,5 ' + one[i]);
            eq(unit + ' long decimal many', long.format(2.5, unit), 'dans 2,5 ' + many[i]);
            const shortSep = i < 4 ? '\u00a0' : ' ';
            const shortR = rtf('fr', 'short', 'always');
            eq(unit + ' short future', shortR.format(1, unit), 'dans 1' + shortSep + short[i]);
            eq(unit + ' short past', shortR.format(-2, unit), 'il y a 2' + shortSep + short[i]);
            const narrow = rtf('fr', 'narrow', 'always');
            eq(unit + ' narrow future', narrow.format(1, unit), '+1 ' + short[i]);
            eq(unit + ' narrow past', narrow.format(-2, unit), '-2 ' + short[i]);
            eq(unit + ' narrow negative zero', narrow.format(-0, unit), '-0 ' + short[i]);
            for (const style of ['long', 'short', 'narrow']) {
                const auto = rtf('fr', style, 'auto');
                eq(unit + ' ' + style + ' current', auto.format(0, unit), now[i]);
                if (i >= 3) {
                    eq(unit + ' ' + style + ' past word', auto.format(-1, unit), i === 7 && style !== 'long' ? 'l’an dernier' : past[i]);
                    eq(unit + ' ' + style + ' future word', auto.format(1, unit), i === 7 && style !== 'long' ? 'l’an prochain' : future[i]);
                }
                eq(unit + ' ' + style + ' fr-FR agrees', rtf('fr-FR', style, 'always').format(2, unit), rtf('fr', style, 'always').format(2, unit));
            }
        }
        const auto = rtf('fr', 'long', 'auto');
        eq('day before yesterday', auto.format(-2, 'day'), 'avant-hier');
        eq('day after tomorrow', auto.format(2, 'day'), 'après-demain');
        eq('second before', auto.format(-1, 'second'), 'il y a 1 seconde');
        eq('minute future', auto.format(1, 'minute'), 'dans 1 minute');
        eq('hour future', auto.format(1, 'hour'), 'dans 1 heure');
        eq('week two', auto.format(2, 'week'), 'dans 2 semaines');
        eq('rounded auto zero', auto.format(0.0025, 'day'), 'aujourd’hui');
        eq('rounded auto one', auto.format(0.995, 'day'), 'demain');
        eq('rounded auto not two', auto.format(2.005, 'day'), 'dans 2,005 jours');
        eq('French grouping', rtf('fr', 'long', 'always').format(1234.5, 'second'), 'dans 1\u202f234,5 secondes');
        eq('million plural', rtf('fr', 'long', 'always').format(1e6, 'second'), 'dans 1\u202f000\u202f000 secondes');
        eq('18-digit ICU operand', rtf('fr', 'long', 'always').format(1e18, 'second'), 'dans 1\u202f000\u202f000\u202f000\u202f000\u202f000\u202f000 seconde');
        eq('18-digit nonzero remainder', rtf('fr', 'long', 'always').format(1.1e18, 'second'), 'dans 1\u202f100\u202f000\u202f000\u202f000\u202f000\u202f000 secondes');
        eq('18-digit small remainder', rtf('fr', 'long', 'always').format(1e18 + 128, 'second'), 'dans 1\u202f000\u202f000\u202f000\u202f000\u202f000\u202f100 secondes');
        eq('large one', rtf('fr', 'long', 'always').format(1e21, 'year'), 'dans 1\u202f000\u202f000\u202f000\u202f000\u202f000\u202f000\u202f000 an');

        eq('long grouped past parts', parts(rtf('fr', 'long', 'always'), -1234.5, 'second'),
            '[{"type":"literal","value":"il y a "},{"type":"integer","value":"1","unit":"second"},{"type":"group","value":"\u202f","unit":"second"},{"type":"integer","value":"234","unit":"second"},{"type":"decimal","value":",","unit":"second"},{"type":"fraction","value":"5","unit":"second"},{"type":"literal","value":" secondes"}]');
        eq('short grouped parts', parts(rtf('fr-FR', 'short', 'always'), 1234.5, 'second'),
            '[{"type":"literal","value":"dans "},{"type":"integer","value":"1","unit":"second"},{"type":"group","value":"\u202f","unit":"second"},{"type":"integer","value":"234","unit":"second"},{"type":"decimal","value":",","unit":"second"},{"type":"fraction","value":"5","unit":"second"},{"type":"literal","value":"\u00a0s"}]');
        eq('narrow negative zero parts', parts(rtf('fr', 'narrow', 'always'), -0, 'day'),
            '[{"type":"literal","value":"-"},{"type":"integer","value":"0","unit":"day"},{"type":"literal","value":" j"}]');
        eq('narrow positive parts', parts(rtf('fr', 'narrow', 'always'), 1, 'day'),
            '[{"type":"literal","value":"+"},{"type":"integer","value":"1","unit":"day"},{"type":"literal","value":" j"}]');
        eq('auto word parts', parts(auto, 0, 'day'), '[{"type":"literal","value":"aujourd’hui"}]');
        eq('auto long year parts', parts(auto, -1, 'year'), '[{"type":"literal","value":"l’année dernière"}]');
        eq('auto short year parts', parts(rtf('fr', 'short', 'auto'), -1, 'year'), '[{"type":"literal","value":"l’an dernier"}]');
        eq('English control', rtf('en-US', 'long', 'auto').format(-1, 'day'), 'yesterday');
        eq('German control', rtf('de-DE', 'short', 'auto').format(-1, 'day'), 'gestern');
        return failures.length ? failures.join(' | ') : 'ok';
    })())JS").to_string();
    if (result != "ok") std::cerr << "French RelativeTimeFormat: " << result << "\n";
    assert(result == "ok");
}
