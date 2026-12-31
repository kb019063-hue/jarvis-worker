// Phase 1730, finding 1730: Japanese RelativeTimeFormat patterns, spacing and
// auto words as measured in Node v22.22.3.
TEST(intl_relativetimeformat_formats_japanese) {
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
        const unitWords = ['秒', '分', '時間', '日', '週間', 'か月', '四半期', '年'];
        const now = ['今', '1 分以内', '1 時間以内', '今日', '今週', '今月', '今四半期', '今年'];
        const pastWords = ['', '', '', '昨日', '先週', '先月', '前四半期', '昨年'];
        const futureWords = ['', '', '', '明日', '来週', '来月', '翌四半期', '来年'];
        function rtf(locale, style, numeric) { return new Intl.RelativeTimeFormat(locale, {style: style, numeric: numeric}); }
        function parts(r, value, unit) { return JSON.stringify(r.formatToParts(value, unit)); }

        eq('ja options', JSON.stringify(new Intl.RelativeTimeFormat('ja').resolvedOptions()),
            '{"locale":"ja","style":"long","numeric":"always","numberingSystem":"latn"}');
        eq('ja-JP options', JSON.stringify(rtf('ja-JP', 'narrow', 'auto').resolvedOptions()),
            '{"locale":"ja-JP","style":"narrow","numeric":"auto","numberingSystem":"latn"}');
        eq('canonical tag', new Intl.RelativeTimeFormat('JA-jp').resolvedOptions().locale, 'ja-JP');
        eq('first Japanese tag', new Intl.RelativeTimeFormat(['ja', 'en']).resolvedOptions().locale, 'ja');
        eq('first regional Japanese tag', new Intl.RelativeTimeFormat(['ja-JP', 'en']).resolvedOptions().locale, 'ja-JP');
        eq('later Japanese tag', new Intl.RelativeTimeFormat(['en-US', 'ja-JP']).resolvedOptions().locale, 'en-US');
        throws('unsupported Chinese remains bounded', RangeError, function () { new Intl.RelativeTimeFormat('zh'); });
        throws('invalid unit', RangeError, function () { rtf('ja', 'long', 'always').format(1, 'fortnight'); });
        throws('nonfinite value', RangeError, function () { rtf('ja', 'long', 'always').format(Infinity, 'day'); });
        eq('plural unit alias', rtf('ja', 'long', 'always').format(2, 'days'), '2 日後');
        eq('quarter unit alias', rtf('ja', 'long', 'always').format(2, 'quarters'), '2 四半期後');
        eq('ToNumber', rtf('ja', 'long', 'always').format('3', 'day'), '3 日後');

        for (let i = 0; i < units.length; i++) {
            const unit = units[i], word = unitWords[i];
            const long = rtf('ja', 'long', 'always');
            eq(unit + ' long future', long.format(1, unit), '1 ' + word + '後');
            eq(unit + ' long past', long.format(-2, unit), '2 ' + word + '前');
            eq(unit + ' long zero', long.format(0, unit), '0 ' + word + '後');
            eq(unit + ' long negative zero', long.format(-0, unit), '0 ' + word + '前');
            eq(unit + ' long decimal', long.format(1.5, unit), '1.5 ' + word + '後');
            eq(unit + ' long grouped', long.format(1234.5, unit), '1,234.5 ' + word + '後');
            const short = rtf('ja', 'short', 'always');
            eq(unit + ' short future', short.format(1, unit), '1 ' + word + '後');
            eq(unit + ' short past', short.format(-2, unit), '2 ' + word + '前');
            const narrow = rtf('ja', 'narrow', 'always');
            eq(unit + ' narrow future', narrow.format(1, unit), '1' + word + '後');
            eq(unit + ' narrow past', narrow.format(-2, unit), '2' + word + '前');
            eq(unit + ' narrow negative zero', narrow.format(-0, unit), '0' + word + '前');
            for (const style of ['long', 'short', 'narrow']) {
                const auto = rtf('ja', style, 'auto');
                eq(unit + ' ' + style + ' current', auto.format(0, unit), now[i]);
                if (i >= 3) {
                    eq(unit + ' ' + style + ' past word', auto.format(-1, unit), pastWords[i]);
                    eq(unit + ' ' + style + ' future word', auto.format(1, unit), futureWords[i]);
                }
                if (i === 3) {
                    eq(unit + ' ' + style + ' two is a word', auto.format(2, unit), '明後日');
                    eq(unit + ' ' + style + ' minus two is a word', auto.format(-2, unit), '一昨日');
                } else if (i >= 4) {
                    eq(unit + ' ' + style + ' two stays numeric', auto.format(2, unit),
                       (style === 'narrow' ? '2' + word : '2 ' + word) + '後');
                    eq(unit + ' ' + style + ' minus two stays numeric', auto.format(-2, unit),
                       (style === 'narrow' ? '2' + word : '2 ' + word) + '前');
                }
                eq(unit + ' ' + style + ' ja-JP agrees', rtf('ja-JP', style, 'always').format(2, unit),
                   rtf('ja', style, 'always').format(2, unit));
            }
        }
        const auto = rtf('ja', 'long', 'auto');
        eq('day before yesterday', auto.format(-2, 'day'), '一昨日');
        eq('day after tomorrow', auto.format(2, 'day'), '明後日');
        eq('minute past stays numeric', auto.format(-1, 'minute'), '1 分前');
        eq('minute future stays numeric', auto.format(1, 'minute'), '1 分後');
        eq('hour future stays numeric', auto.format(1, 'hour'), '1 時間後');
        eq('second past stays numeric', auto.format(-1, 'second'), '1 秒前');
        eq('minute within keeps space narrow', rtf('ja', 'narrow', 'auto').format(0, 'minute'), '1 分以内');
        eq('hour within keeps space narrow', rtf('ja', 'narrow', 'auto').format(0, 'hour'), '1 時間以内');
        eq('narrow now', rtf('ja', 'narrow', 'auto').format(0, 'second'), '今');
        eq('narrow negative zero day', rtf('ja', 'narrow', 'auto').format(-0, 'day'), '今日');
        eq('rounded auto zero', auto.format(0.0025, 'day'), '今日');
        eq('rounded auto one', auto.format(0.995, 'day'), '明日');
        eq('rounded auto not two', auto.format(2.005, 'day'), '2.005 日後');
        eq('rounded auto minute within', auto.format(0.0025, 'minute'), '1 分以内');
        eq('rounded auto hour within', auto.format(-0.0004, 'hour'), '1 時間以内');
        eq('rounded numeric half even', rtf('ja', 'long', 'always').format(1.9995, 'second'), '2 秒後');
        eq('rounded numeric 0.0025', rtf('ja', 'long', 'always').format(0.0025, 'second'), '0.002 秒後');
        eq('rounded numeric 1.0005', rtf('ja', 'long', 'always').format(1.0005, 'second'), '1 秒後');
        eq('numeric 0.995 keeps digits', rtf('ja', 'long', 'always').format(0.995, 'second'), '0.995 秒後');
        eq('grouping past', rtf('ja', 'long', 'always').format(-1234567.25, 'second'), '1,234,567.25 秒前');
        eq('18-digit boundary', rtf('ja', 'long', 'always').format(1e18 + 128, 'second'),
           '1,000,000,000,000,000,100 秒後');
        eq('large narrow', rtf('ja', 'narrow', 'always').format(1e21, 'year'), '1,000,000,000,000,000,000,000年後');

        eq('long grouped parts', parts(rtf('ja', 'long', 'always'), -1234.5, 'second'),
            '[{"type":"integer","value":"1","unit":"second"},{"type":"group","value":",","unit":"second"},{"type":"integer","value":"234","unit":"second"},{"type":"decimal","value":".","unit":"second"},{"type":"fraction","value":"5","unit":"second"},{"type":"literal","value":" 秒前"}]');
        eq('narrow parts', parts(rtf('ja-JP', 'narrow', 'always'), 1, 'day'),
            '[{"type":"integer","value":"1","unit":"day"},{"type":"literal","value":"日後"}]');
        eq('narrow negative zero parts', parts(rtf('ja', 'narrow', 'always'), -0, 'day'),
            '[{"type":"integer","value":"0","unit":"day"},{"type":"literal","value":"日前"}]');
        eq('auto word parts', parts(auto, -1, 'day'), '[{"type":"literal","value":"昨日"}]');
        eq('auto within parts', parts(rtf('ja', 'narrow', 'auto'), 0, 'minute'),
            '[{"type":"literal","value":"1 分以内"}]');
        eq('auto now parts', parts(auto, 0, 'second'), '[{"type":"literal","value":"今"}]');
        eq('English control', rtf('en-US', 'long', 'auto').format(-1, 'day'), 'yesterday');
        eq('German control', rtf('de-DE', 'short', 'auto').format(-1, 'day'), 'gestern');
        eq('French control', rtf('fr-FR', 'long', 'auto').format(-1, 'day'), 'hier');
        return failures.length ? failures.join(' | ') : 'ok';
    })())JS").to_string();
    if (result != "ok") std::cerr << "Japanese RelativeTimeFormat: " << result << "\n";
    assert(result == "ok");
}
