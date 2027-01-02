// Phase 1795, finding 1795: `Intl.NumberFormat.prototype.formatToParts`,
// which Phase 1311 left open ("`formatToParts` exists on `DateTimeFormat`
// since phase 1321 and on `NumberFormat` not yet"). Every line below is
// Chromium 158.0.0's own output for this page and script, read through
// `tools/watch/chrome.sh`; Node v22.22.3 answers the same 77 lines but one,
// `en scientific currency`, which is the deviation Phase 1678 wrote down
// (Chromium drops a currency's own fraction digits under an exponential
// notation, Node keeps them) and the engine follows the browser there.
//
// The parts are printed as `type:value`, with every byte outside ASCII
// written as a backslash, a `u` and four hex digits, so that the no-break space before a French `%`, the
// narrow no-break space between French thousands and the plain space a
// compact pattern writes are all visible in the expected text below.
TEST(number_format_format_to_parts) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        function OUT(s) { console.log(s); }
        const out = [];
        function esc(s) {
          var r = '';
          for (var i = 0; i < s.length; i++) {
            var c = s.charCodeAt(i);
            if (c < 128) r += s[i];
            else r += String.fromCharCode(92) + 'u' + ('000' + c.toString(16).toUpperCase()).slice(-4);
          }
          return r;
        }
        function parts(nf, v) {
          var ps = nf.formatToParts(v), bits = [];
          for (var i = 0; i < ps.length; i++) bits.push(ps[i].type + ':' + esc(ps[i].value));
          return bits.join(' ');
        }
        function F(label, loc, opts, v) {
          try { out.push(label + ' => ' + parts(new Intl.NumberFormat(loc, opts), v)); }
          catch (e) { out.push(label + ' => ' + e.name); }
        }
        F('en 1234.5678', 'en-US', undefined, 1234.5678);
        F('en 1234567.891', 'en-US', undefined, 1234567.891);
        F('en no grouping', 'en-US', {useGrouping: false}, 1234567);
        F('en grouping always', 'en-US', {useGrouping: 'always'}, 1234);
        F('en grouping min2', 'en-US', {useGrouping: 'min2'}, 1234);
        F('en minimumIntegerDigits 5', 'en-US', {minimumIntegerDigits: 5}, 12.5);
        F('en -1234.5', 'en-US', undefined, -1234.5);
        F('en -0', 'en-US', undefined, -0);
        F('en signDisplay always', 'en-US', {signDisplay: 'always'}, 42);
        F('en signDisplay exceptZero 0', 'en-US', {signDisplay: 'exceptZero'}, 0);
        F('en signDisplay negative -0', 'en-US', {signDisplay: 'negative'}, -0);
        F('en NaN', 'en-US', undefined, NaN);
        F('en Infinity', 'en-US', undefined, Infinity);
        F('en -Infinity', 'en-US', undefined, -Infinity);
        F('en always Infinity', 'en-US', {signDisplay: 'always'}, Infinity);
        F('en always NaN', 'en-US', {signDisplay: 'always'}, NaN);
        F('en percent', 'en-US', {style: 'percent'}, 0.123);
        F('fr percent', 'fr-FR', {style: 'percent'}, 0.123);
        F('de percent mfd', 'de-DE', {style: 'percent', maximumFractionDigits: 2}, 0.1234);
        F('en currency', 'en-US', {style: 'currency', currency: 'USD'}, -1234.5);
        F('en currency code', 'en-US', {style: 'currency', currency: 'USD', currencyDisplay: 'code'}, 1234.5);
        F('fr currency', 'fr-FR', {style: 'currency', currency: 'EUR'}, 1234.5);
        F('de currency', 'de-DE', {style: 'currency', currency: 'EUR'}, -1234.5);
        F('de 1234567.891', 'de-DE', undefined, 1234567.891);
        F('fr 1234567.891', 'fr-FR', undefined, 1234567.891);
        F('en maximumSignificantDigits 3', 'en-US', {maximumSignificantDigits: 3}, 1234.5678);
        F('en maximumFractionDigits 0', 'en-US', {maximumFractionDigits: 0}, 1234.5);
        F('en BigInt', 'en-US', undefined, 12345678901234567890n);
        F('en no argument', 'en-US', undefined, undefined);
        F('en string', 'en-US', undefined, '1234.5');
        F('en compact 1234', 'en-US', {notation: 'compact'}, 1234);
        F('en compact 1234567', 'en-US', {notation: 'compact'}, 1234567);
        F('en compact 1e16', 'en-US', {notation: 'compact'}, 1e16);
        F('en compact long', 'en-US', {notation: 'compact', compactDisplay: 'long'}, 1200000);
        F('en compact no grouping', 'en-US', {notation: 'compact', useGrouping: false}, 1e16);
        F('en compact grouping always', 'en-US', {notation: 'compact', useGrouping: 'always'}, 1e16);
        F('de compact currency code', 'de-DE', {notation: 'compact', style: 'currency', currency: 'EUR', currencyDisplay: 'code'}, 1200000);
        F('fr compact long 1e12', 'fr-FR', {notation: 'compact', compactDisplay: 'long'}, 1e12);
        F('en compact 999.9', 'en-US', {notation: 'compact'}, 999.9);
        F('en grouping min2 12345', 'en-US', {useGrouping: 'min2'}, 12345);
        F('en maximumFractionDigits 2 of 1.005', 'en-US', {maximumFractionDigits: 2}, 1.005);
        F('en minimumSignificantDigits 5', 'en-US', {minimumSignificantDigits: 5}, 1.5);
        F('en engineering BigInt', 'en-US', {notation: 'engineering'}, 123456789012345678901234567890n);
        F('en compact minimumIntegerDigits 5', 'en-US', {notation: 'compact', minimumIntegerDigits: 5}, 1200000);
        F('en compact maximumSignificantDigits 3', 'en-US', {notation: 'compact', maximumSignificantDigits: 3}, 1234567);
        F('en compact maximumFractionDigits 0', 'en-US', {notation: 'compact', maximumFractionDigits: 0}, 1234);
        F('en compact currency', 'en-US', {notation: 'compact', style: 'currency', currency: 'USD'}, 1234);
        F('en compact percent', 'en-US', {notation: 'compact', style: 'percent'}, 0.01234);
        F('fr compact percent', 'fr-FR', {notation: 'compact', style: 'percent'}, 0.01234);
        F('fr compact currency', 'fr-FR', {notation: 'compact', style: 'currency', currency: 'EUR'}, -1234567);
        F('fr compact 1.2e6', 'fr-FR', {notation: 'compact'}, 1200000);
        F('fr compact long 1.2e6', 'fr-FR', {notation: 'compact', compactDisplay: 'long'}, 1200000);
        F('fr compact long 2000', 'fr-FR', {notation: 'compact', compactDisplay: 'long'}, 2000);
        F('fr compact long 1000', 'fr-FR', {notation: 'compact', compactDisplay: 'long'}, 1000);
        F('fr compact long 1050', 'fr-FR', {notation: 'compact', compactDisplay: 'long'}, 1050);
        F('de compact 1234', 'de-DE', {notation: 'compact'}, 1234);
        F('de compact 1234567', 'de-DE', {notation: 'compact'}, 1234567);
        F('de compact long', 'de-DE', {notation: 'compact', compactDisplay: 'long'}, 1200000);
        F('en-GB compact', 'en-GB', {notation: 'compact'}, 1234567);
        F('en compact BigInt', 'en-US', {notation: 'compact'}, 123456789012345678901234567890n);
        F('en scientific', 'en-US', {notation: 'scientific'}, 123456);
        F('en scientific negative exponent', 'en-US', {notation: 'scientific'}, 0.000123);
        F('en scientific zero', 'en-US', {notation: 'scientific'}, 0);
        F('en scientific huge', 'en-US', {notation: 'scientific'}, 1.7976931348623157e308);
        F('en engineering', 'en-US', {notation: 'engineering'}, 123456);
        F('en engineering tiny', 'en-US', {notation: 'engineering'}, 0.000123);
        F('fr scientific', 'fr-FR', {notation: 'scientific'}, 123456);
        F('en scientific percent', 'en-US', {notation: 'scientific', style: 'percent'}, 0.123);
        F('en scientific currency', 'en-US', {notation: 'scientific', style: 'currency', currency: 'USD'}, -123456);
        F('en scientific BigInt', 'en-US', {notation: 'scientific'}, 123456789012345678901234567890n);
        var joined = new Intl.NumberFormat('fr-FR', {style: 'currency', currency: 'EUR'});
        var pp = joined.formatToParts(-1234.5), js = '';
        for (var i = 0; i < pp.length; i++) js += pp[i].value;
        out.push('parts join to format => ' + (js === joined.format(-1234.5)));
        out.push('length => ' + new Intl.NumberFormat('en-US').formatToParts.length);
        out.push('named => ' + new Intl.NumberFormat('en-US').formatToParts.name);
        out.push('descriptor => ' + [undefined].map(function () {
          var d = Object.getOwnPropertyDescriptor(Intl.NumberFormat.prototype, 'formatToParts');
          return [d.enumerable, d.writable, d.configurable, typeof d.value].join(',');
        })[0]);
        try { Intl.NumberFormat.prototype.formatToParts.call({}, 1); } catch (e) { out.push('call on {} => ' + e.name); }
        try { Intl.NumberFormat.prototype.formatToParts.call(new Intl.DateTimeFormat('en-US'), 1); } catch (e) { out.push('call on DateTimeFormat => ' + e.name); }
        try { new Intl.NumberFormat('en-US').formatToParts(Symbol('x')); } catch (e) { out.push('symbol => ' + e.name); }
        for (var r of out) OUT(r);
    )JS");
    const std::string got = js.eval("out.join('\\n')").to_string();
    const char* expected =
        "en 1234.5678 => integer:1 group:, integer:234 decimal:. fraction:568\n"
        "en 1234567.891 => integer:1 group:, integer:234 group:, integer:567 decimal:. fraction:891\n"
        "en no grouping => integer:1234567\n"
        "en grouping always => integer:1 group:, integer:234\n"
        "en grouping min2 => integer:1234\n"
        "en minimumIntegerDigits 5 => integer:00 group:, integer:012 decimal:. fraction:5\n"
        "en -1234.5 => minusSign:- integer:1 group:, integer:234 decimal:. fraction:5\n"
        "en -0 => minusSign:- integer:0\n"
        "en signDisplay always => plusSign:+ integer:42\n"
        "en signDisplay exceptZero 0 => integer:0\n"
        "en signDisplay negative -0 => integer:0\n"
        "en NaN => nan:NaN\n"
        "en Infinity => infinity:\\u221E\n"
        "en -Infinity => minusSign:- infinity:\\u221E\n"
        "en always Infinity => plusSign:+ infinity:\\u221E\n"
        "en always NaN => plusSign:+ nan:NaN\n"
        "en percent => integer:12 percentSign:%\n"
        "fr percent => integer:12 literal:\\u00A0 percentSign:%\n"
        "de percent mfd => integer:12 decimal:, fraction:34 literal:\\u00A0 percentSign:%\n"
        "en currency => minusSign:- currency:$ integer:1 group:, integer:234 decimal:. fraction:50\n"
        "en currency code => currency:USD literal:\\u00A0 integer:1 group:, integer:234 decimal:. fraction:50\n"
        "fr currency => integer:1 group:\\u202F integer:234 decimal:, fraction:50 literal:\\u00A0 currency:\\u20AC\n"
        "de currency => minusSign:- integer:1 group:. integer:234 decimal:, fraction:50 literal:\\u00A0 currency:\\u20AC\n"
        "de 1234567.891 => integer:1 group:. integer:234 group:. integer:567 decimal:, fraction:891\n"
        "fr 1234567.891 => integer:1 group:\\u202F integer:234 group:\\u202F integer:567 decimal:, fraction:891\n"
        "en maximumSignificantDigits 3 => integer:1 group:, integer:230\n"
        "en maximumFractionDigits 0 => integer:1 group:, integer:235\n"
        "en BigInt => integer:12 group:, integer:345 group:, integer:678 group:, integer:901 group:, integer:234 group:, integer:567 group:, integer:890\n"
        "en no argument => nan:NaN\n"
        "en string => integer:1 group:, integer:234 decimal:. fraction:5\n"
        "en compact 1234 => integer:1 decimal:. fraction:2 compact:K\n"
        "en compact 1234567 => integer:1 decimal:. fraction:2 compact:M\n"
        "en compact 1e16 => integer:10 group:, integer:000 compact:T\n"
        "en compact long => integer:1 decimal:. fraction:2 literal:  compact:million\n"
        "en compact no grouping => integer:10000 compact:T\n"
        "en compact grouping always => integer:10 group:, integer:000 compact:T\n"
        "de compact currency code => integer:1 decimal:, fraction:2 literal:\\u00A0 compact:Mio. literal:\\u00A0 currency:EUR\n"
        "fr compact long 1e12 => integer:1 literal:  compact:billion\n"
        "en compact 999.9 => integer:1 compact:K\n"
        "en grouping min2 12345 => integer:12 group:, integer:345\n"
        "en maximumFractionDigits 2 of 1.005 => integer:1 decimal:. fraction:01\n"
        "en minimumSignificantDigits 5 => integer:1 decimal:. fraction:5000\n"
        "en engineering BigInt => integer:123 decimal:. fraction:457 exponentSeparator:E exponentInteger:27\n"
        "en compact minimumIntegerDigits 5 => integer:00 group:, integer:001 decimal:. fraction:2 compact:M\n"
        "en compact maximumSignificantDigits 3 => integer:1 decimal:. fraction:23 compact:M\n"
        "en compact maximumFractionDigits 0 => integer:1 compact:K\n"
        "en compact currency => currency:$ integer:1 decimal:. fraction:2 compact:K\n"
        "en compact percent => integer:1 decimal:. fraction:2 unit:%\n"
        "fr compact percent => integer:1 decimal:, fraction:2 literal:  unit:%\n"
        "fr compact currency => minusSign:- integer:1 decimal:, fraction:2 literal:\\u00A0 compact:M literal:\\u00A0 currency:\\u20AC\n"
        "fr compact 1.2e6 => integer:1 decimal:, fraction:2 literal:\\u00A0 compact:M\n"
        "fr compact long 1.2e6 => integer:1 decimal:, fraction:2 literal:  compact:million\n"
        "fr compact long 2000 => integer:2 literal:  compact:mille\n"
        "fr compact long 1000 => compact:mille\n"
        "fr compact long 1050 => integer:1 decimal:, fraction:1 literal:  compact:millier\n"
        "de compact 1234 => integer:1234\n"
        "de compact 1234567 => integer:1 decimal:, fraction:2 literal:\\u00A0 compact:Mio.\n"
        "de compact long => integer:1 decimal:, fraction:2 literal:  compact:Millionen\n"
        "en-GB compact => integer:1 decimal:. fraction:2 compact:m\n"
        "en compact BigInt => integer:123 group:, integer:456 group:, integer:789 group:, integer:012 group:, integer:345 group:, integer:679 compact:T\n"
        "en scientific => integer:1 decimal:. fraction:235 exponentSeparator:E exponentInteger:5\n"
        "en scientific negative exponent => integer:1 decimal:. fraction:23 exponentSeparator:E exponentMinusSign:- exponentInteger:4\n"
        "en scientific zero => integer:0 exponentSeparator:E exponentInteger:0\n"
        "en scientific huge => integer:1 decimal:. fraction:798 exponentSeparator:E exponentInteger:308\n"
        "en engineering => integer:123 decimal:. fraction:456 exponentSeparator:E exponentInteger:3\n"
        "en engineering tiny => integer:123 exponentSeparator:E exponentMinusSign:- exponentInteger:6\n"
        "fr scientific => integer:1 decimal:, fraction:235 exponentSeparator:E exponentInteger:5\n"
        "en scientific percent => integer:1 exponentSeparator:E exponentInteger:1 percentSign:%\n"
        "en scientific currency => minusSign:- currency:$ integer:1 decimal:. fraction:235 exponentSeparator:E exponentInteger:5\n"
        "en scientific BigInt => integer:1 decimal:. fraction:235 exponentSeparator:E exponentInteger:29\n"
        "parts join to format => true\n"
        "length => 1\n"
        "named => formatToParts\n"
        "descriptor => false,true,true,function\n"
        "call on {} => TypeError\n"
        "call on DateTimeFormat => TypeError\n"
        "symbol => TypeError";
    assert(got == expected);
}
