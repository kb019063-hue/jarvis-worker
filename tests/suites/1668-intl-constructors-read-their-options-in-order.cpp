// Phase 1668, finding 1668: the built Intl constructors did not read
// their options in the standard's sequence.
//
// ECMA-402 opens each of InitializeNumberFormat, CreateDateTimeFormat,
// InitializePluralRules, InitializeRelativeTimeFormat and
// InitializeSegmenter with GetOptionsObject (the `localeMatcher` read) and
// then reads every remaining option with GetOption in a fixed order,
// propagating abrupt completions at the step that owns them. Measured on
// the base (`21b231cea`): NumberFormat read seven options and stopped
// (`numberingSystem`, the currency/unit options, `notation`, the
// significant-digit and rounding options and `compactDisplay` were never
// read, so `{maximumSignificantDigits: null}` was silently accepted);
// PluralRules, RelativeTimeFormat and Segmenter never read `localeMatcher`
// at all (RelativeTimeFormat read `style` first); DateTimeFormat read
// `hour12` where `calendar` and `numberingSystem` belong. The checks below
// pin the read sequences with recording getters, the propagation points
// with throwing getters, and the validations the reads now perform; the
// ordinary formatting answers are the controls. Red on the base, green
// here. At the pinned corpus the twelve files naming this mechanism moved
// from fail to pass, with ten more validation files behind them
// (intl402 excluding Temporal: 587 -> 609 pass, differential 22 gained,
// 0 lost).
TEST(intl_constructors_read_their_options_in_order) {
    TestPage page;
    using namespace litebird;
    JsValue result = page.js.eval(R"JS(
(function () {
    var failures = [], checks = 0;
    function check(name, fn) {
        checks++;
        try { if (fn() !== true) failures.push(name + ': wrong result'); }
        catch (e) { failures.push(name + ': unexpected ' + (e && e.name)); }
    }
    function recorder(keys) {
        var reads = [], opts = {};
        keys.forEach(function (k) {
            Object.defineProperty(opts, k, {
                get: function () { reads.push(k); return undefined; },
                enumerable: true, configurable: true,
            });
        });
        return { opts: opts, reads: reads };
    }
    function throwsRange(fn) {
        try { fn(); return false; } catch (e) { return e instanceof RangeError; }
    }

    check('NumberFormat reads its twenty-one options in the standard order', function () {
        var keys = ['localeMatcher', 'numberingSystem', 'style', 'currency', 'currencyDisplay',
                    'currencySign', 'unit', 'unitDisplay', 'notation', 'minimumIntegerDigits',
                    'minimumFractionDigits', 'maximumFractionDigits', 'minimumSignificantDigits',
                    'maximumSignificantDigits', 'roundingIncrement', 'roundingMode',
                    'roundingPriority', 'trailingZeroDisplay', 'compactDisplay', 'useGrouping',
                    'signDisplay'];
        var rec = recorder(keys);
        new Intl.NumberFormat('en', rec.opts);
        return rec.reads.join(',') === keys.join(',');
    });
    check('PluralRules reads its thirteen options in the standard order', function () {
        var keys = ['localeMatcher', 'type', 'notation', 'compactDisplay', 'minimumIntegerDigits',
                    'minimumFractionDigits', 'maximumFractionDigits', 'minimumSignificantDigits',
                    'maximumSignificantDigits', 'roundingIncrement', 'roundingMode',
                    'roundingPriority', 'trailingZeroDisplay'];
        var rec = recorder(keys);
        new Intl.PluralRules('en', rec.opts);
        return rec.reads.join(',') === keys.join(',');
    });
    check('DateTimeFormat reads calendar and numberingSystem between localeMatcher and hour12', function () {
        var rec = recorder(['localeMatcher', 'calendar', 'numberingSystem', 'hour12']);
        new Intl.DateTimeFormat('en', rec.opts);
        return rec.reads.join(',') === 'localeMatcher,calendar,numberingSystem,hour12';
    });
    check('RelativeTimeFormat reads localeMatcher and numberingSystem before style', function () {
        var caps = [], boom = new Error('ns-boom'), caught;
        var opts = {
            get localeMatcher() { caps.push('localeMatcher'); },
            get numberingSystem() { caps.push('numberingSystem'); throw boom; },
            get style() { caps.push('style'); },
        };
        try { new Intl.RelativeTimeFormat('en', opts); } catch (e) { caught = e; }
        return caught === boom && caps.join(',') === 'localeMatcher,numberingSystem';
    });
    check('Segmenter reads localeMatcher before granularity', function () {
        var caps = [], boom = new Error('gr-boom'), caught;
        var opts = {
            get localeMatcher() { caps.push('localeMatcher'); },
            get granularity() { caps.push('granularity'); throw boom; },
        };
        try { new Intl.Segmenter('en', opts); } catch (e) { caught = e; }
        return caught === boom && caps.join(',') === 'localeMatcher,granularity';
    });
    check('a throwing localeMatcher getter propagates from every built constructor', function () {
        var boom = new Error('lm-boom'), seen = [];
        function evil() {
            var o = {};
            Object.defineProperty(o, 'localeMatcher', { get: function () { throw boom; } });
            return o;
        }
        [function () { return new Intl.PluralRules('en', evil()); },
         function () { return new Intl.RelativeTimeFormat('en', evil()); },
         function () { return new Intl.Segmenter('en', evil()); },
         function () { return new Intl.NumberFormat('en', evil()); },
         function () { return new Intl.DateTimeFormat('en', evil()); }].forEach(function (fn) {
            try { fn(); seen.push('none'); } catch (e) { seen.push(e === boom ? 'boom' : 'other'); }
        });
        return seen.join(',') === 'boom,boom,boom,boom,boom';
    });
    check('out-of-range significant digits throw RangeError', function () {
        return throwsRange(function () { new Intl.NumberFormat('en', {maximumSignificantDigits: null}); }) &&
            throwsRange(function () { new Intl.NumberFormat('en', {minimumSignificantDigits: 0}); }) &&
            throwsRange(function () { new Intl.NumberFormat('en', {maximumSignificantDigits: 22}); }) &&
            throwsRange(function () { new Intl.NumberFormat('en', {maximumSignificantDigits: -Infinity}); });
    });
    check('malformed numbering systems throw RangeError', function () {
        return throwsRange(function () { new Intl.NumberFormat('en', {numberingSystem: ''}); }) &&
            throwsRange(function () { new Intl.NumberFormat('en', {numberingSystem: 'latn-ca'}); }) &&
            throwsRange(function () { new Intl.DateTimeFormat('en', {numberingSystem: ''}); }) &&
            throwsRange(function () { new Intl.RelativeTimeFormat('en', {numberingSystem: 'ab'}); }) &&
            !throwsRange(function () { new Intl.NumberFormat('en', {numberingSystem: 'arab'}); }) &&
            !throwsRange(function () { new Intl.NumberFormat('en', {numberingSystem: 'latn-gregory'}); });
    });
    check('invalid rounding and trailing-zero values throw RangeError', function () {
        return throwsRange(function () { new Intl.NumberFormat('en', {roundingMode: 'HalfExpand'}); }) &&
            throwsRange(function () { new Intl.NumberFormat('en', {roundingMode: 3}); }) &&
            throwsRange(function () { new Intl.NumberFormat('en', {roundingPriority: 'bogus'}); }) &&
            throwsRange(function () { new Intl.NumberFormat('en', {trailingZeroDisplay: 'Auto'}); }) &&
            throwsRange(function () { new Intl.NumberFormat('en', {notation: 'bogus'}); }) &&
            throwsRange(function () { new Intl.NumberFormat('en', {compactDisplay: 'bogus'}); }) &&
            !throwsRange(function () { new Intl.NumberFormat('en', {notation: 'scientific'}); });
    });
    check('invalid localeMatcher values throw RangeError', function () {
        return throwsRange(function () { new Intl.PluralRules('en', {localeMatcher: 'bogus'}); }) &&
            throwsRange(function () { new Intl.RelativeTimeFormat('en', {localeMatcher: null}); }) &&
            throwsRange(function () { new Intl.Segmenter('en', {localeMatcher: 3}); });
    });
    check('ordinary formatting is unchanged', function () {
        return new Intl.NumberFormat('en-US', {minimumFractionDigits: 2, maximumFractionDigits: 2}).format(1234.5) === '1,234.50' &&
            new Intl.PluralRules('en').select(1) === 'one' &&
            new Intl.RelativeTimeFormat('en').resolvedOptions().style === 'long' &&
            new Intl.RelativeTimeFormat('en').format(-5, 'day') === '5 days ago' &&
            new Intl.Segmenter('en', {granularity: 'word'}).resolvedOptions().granularity === 'word' &&
            new Intl.DateTimeFormat('en', {timeZone: 'UTC'}).format(new Date(0)) === '1/1/1970';
    });
    return failures.length ? failures.join('; ') : 'ok ' + checks;
})();
    )JS");

    assert(result.type == JsType::String);
    const std::string answer = result.string_val.str();
    if (answer.rfind("ok ", 0) != 0) std::fprintf(stderr, "%s\n", answer.c_str());
    assert(answer.rfind("ok ", 0) == 0);
}
