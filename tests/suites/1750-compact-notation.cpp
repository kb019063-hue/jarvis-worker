// Phase 1750, finding 1750: `Intl.NumberFormat`'s `notation: "compact"` and
// `compactDisplay`, which Phase 1678 left answering standard notation. Every
// line below is Chromium 158.0.0's own output for this page and script, through
// `tools/watch/chrome.sh`; Node v22.22.3 answers the same 39 lines (the page
// asks the four locales the engine carries, both widths, and the magnitudes
// from 10^3 to 10^16).
//
// Three answers here are CLDR data rather than arithmetic, and each is said in
// the phase document: German's short forms have no compact pattern below a
// million (`1234`, `12.345`), French writes 1000 as `mille` with no digits, and
// French and German long forms change with the plural category of the rounded
// number (`1,2 Millionen`, `12 mille`).
TEST(compact_notation) {
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
function fmt(loc, opts, value) {
  try { return new Intl.NumberFormat(loc, opts).format(value); }
  catch (e) { return e.name; }
}
var out = [];
var locs = ['en-US', 'en-GB', 'fr-FR', 'de-DE'];
var mags = [1234, 12345, 123456, 1234567, 1234567890, 1e12, 1e14, 1e15, 1e16];
for (var i = 0; i < locs.length; i++) {
  var short = new Intl.NumberFormat(locs[i], {notation: 'compact'});
  var long = new Intl.NumberFormat(locs[i], {notation: 'compact', compactDisplay: 'long'});
  var a = [], b = [];
  for (var m = 0; m < mags.length; m++) { a.push(short.format(mags[m])); b.push(long.format(mags[m])); }
  out.push(locs[i] + ' short: ' + a.join(' '));
  out.push(locs[i] + ' long: ' + b.join(' '));
}
var grid = [0.4, 0.4444, 0.0001234, 0.999, 1.9999, 99.99, 999.9, 999.99, 1250, 1350, 1999, 99999, 199999, 999999];
var g = [];
for (var i = 0; i < grid.length; i++) g.push(grid[i] + '=' + fmt('en-US', {notation: 'compact'}, grid[i]));
out.push('en-US rounding: ' + g.join(' '));
out.push('maximumSignificantDigits 3 => ' + fmt('en-US', {notation: 'compact', maximumSignificantDigits: 3}, 1234567));
out.push('maximumSignificantDigits 1 => ' + fmt('en-US', {notation: 'compact', maximumSignificantDigits: 1}, 1234567));
out.push('minimumSignificantDigits 3 => ' + fmt('en-US', {notation: 'compact', minimumSignificantDigits: 3}, 1234));
out.push('maximumFractionDigits 2 => ' + fmt('en-US', {notation: 'compact', maximumFractionDigits: 2}, 1234));
out.push('maximumFractionDigits 0 => ' + fmt('en-US', {notation: 'compact', maximumFractionDigits: 0}, 1234));
out.push('minimumFractionDigits 2 => ' + fmt('en-US', {notation: 'compact', minimumFractionDigits: 2}, 1234));
out.push('minimumIntegerDigits 4 => ' + fmt('en-US', {notation: 'compact', minimumIntegerDigits: 4}, 1234));
out.push('percent => ' + fmt('en-US', {notation: 'compact', style: 'percent'}, 0.1234567));
out.push('currency => ' + fmt('en-US', {notation: 'compact', style: 'currency', currency: 'USD'}, 1234));
out.push('currency fr => ' + fmt('fr-FR', {notation: 'compact', style: 'currency', currency: 'EUR'}, -1234567));
out.push('signDisplay always => ' + fmt('en-US', {notation: 'compact', signDisplay: 'always'}, 1234));
out.push('useGrouping false => ' + fmt('en-US', {notation: 'compact', useGrouping: false}, 1e16));
out.push('useGrouping true => ' + fmt('en-US', {notation: 'compact', useGrouping: true}, 1e15));
out.push('useGrouping always => ' + fmt('de-DE', {notation: 'compact', useGrouping: 'always'}, 1234));
out.push('useGrouping auto => ' + fmt('en-US', {notation: 'compact', useGrouping: 'auto'}, 1e15));
out.push('NaN => ' + fmt('en-US', {notation: 'compact'}, NaN) + ' Infinity => ' + fmt('en-US', {notation: 'compact'}, Infinity));
out.push('-Infinity => ' + fmt('en-US', {notation: 'compact'}, -Infinity) + ' -0 => ' + fmt('en-US', {notation: 'compact'}, -0));
out.push('BigInt => ' + fmt('en-US', {notation: 'compact'}, 123456789012345678901234567890n));
out.push('BigInt de => ' + fmt('de-DE', {notation: 'compact', compactDisplay: 'long'}, 1234567n));
var frl = [];
var frv = [999, 1000, 1049, 1050, 1234, 1999, 2000];
for (var i = 0; i < frv.length; i++) frl.push(frv[i] + '=' + fmt('fr-FR', {notation: 'compact', compactDisplay: 'long'}, frv[i]));
out.push('fr-FR long mille: ' + frl.join(' '));
var des = [];
var dev = [999, 1000, 1234, 12345, 123456, 999999, 1000000];
for (var i = 0; i < dev.length; i++) des.push(dev[i] + '=' + fmt('de-DE', {notation: 'compact'}, dev[i]));
out.push('de-DE short plain: ' + des.join(' '));
out.push('bad compactDisplay => ' + fmt('en-US', {notation: 'compact', compactDisplay: 'huge'}, 1));
out.push('bad useGrouping => ' + fmt('en-US', {notation: 'compact', useGrouping: 'never'}, 1));
out.push('bad notation => ' + fmt('en-US', {notation: 'compact2', compactDisplay: 'short'}, 1));
out.push('significant 9.99 => ' + fmt('en-US', {maximumSignificantDigits: 2}, 9.99)
  + ' ' + fmt('en-US', {minimumSignificantDigits: 2, maximumSignificantDigits: 2}, 9.99)
  + ' ' + fmt('en-US', {notation: 'compact', maximumSignificantDigits: 2}, 9.99));
function projected(loc, opts) {
  var ro = new Intl.NumberFormat(loc, opts).resolvedOptions();
  var keys = ['locale', 'numberingSystem', 'style', 'minimumIntegerDigits', 'minimumFractionDigits',
              'maximumFractionDigits', 'minimumSignificantDigits', 'maximumSignificantDigits',
              'useGrouping', 'notation', 'compactDisplay', 'signDisplay'];
  var out = [];
  for (var i = 0; i < keys.length; i++) if (keys[i] in ro) out.push(keys[i] + '=' + ro[keys[i]]);
  return out.join(',');
}
out.push('resolved short: ' + projected('en-US', {notation: 'compact'}));
out.push('resolved long: ' + projected('de-DE', {notation: 'compact', compactDisplay: 'long'}));
out.push('resolved minsig: ' + projected('en-US', {notation: 'compact', minimumSignificantDigits: 3}));
out.push('resolved maxfrac: ' + projected('en-US', {notation: 'compact', maximumFractionDigits: 2}));
out.push('resolved group off: ' + projected('en-US', {notation: 'compact', useGrouping: false}));

    )JS");
    const std::string got = js.eval("out.join('\\n')").to_string();
    const char* expected =
        "en-US short: 1.2K 12K 123K 1.2M 1.2B 1T 100T 1000T 10,000T\n"
        "en-US long: 1.2 thousand 12 thousand 123 thousand 1.2 million 1.2 billion 1 trillion 100 trillion 1000 trillion 10,000 trillion\n"
        "en-GB short: 1.2k 12k 123k 1.2m 1.2bn 1tn 100tn 1000tn 10,000tn\n"
        "en-GB long: 1.2 thousand 12 thousand 123 thousand 1.2 million 1.2 billion 1 trillion 100 trillion 1000 trillion 10,000 trillion\n"
        "fr-FR short: 1,2 k 12 k 123 k 1,2 M 1,2 Md 1 Bn 100 Bn 1000 Bn 10 000 Bn\n"
        "fr-FR long: 1,2 millier 12 mille 123 mille 1,2 million 1,2 milliard 1 billion 100 billions 1000 billions 10 000 billions\n"
        "de-DE short: 1234 12.345 123.456 1,2 Mio. 1,2 Mrd. 1 Bio. 100 Bio. 1000 Bio. 10.000 Bio.\n"
        "de-DE long: 1,2 Tausend 12 Tausend 123 Tausend 1,2 Millionen 1,2 Milliarden 1 Billion 100 Billionen 1000 Billionen 10.000 Billionen\n"
        "en-US rounding: 0.4=0.4 0.4444=0.44 0.0001234=0.00012 0.999=1 1.9999=2 99.99=100 999.9=1K 999.99=1K 1250=1.3K 1350=1.4K 1999=2K 99999=100K 199999=200K 999999=1M\n"
        "maximumSignificantDigits 3 => 1.23M\n"
        "maximumSignificantDigits 1 => 1M\n"
        "minimumSignificantDigits 3 => 1.234K\n"
        "maximumFractionDigits 2 => 1.23K\n"
        "maximumFractionDigits 0 => 1K\n"
        "minimumFractionDigits 2 => 1.234K\n"
        "minimumIntegerDigits 4 => 0001.2K\n"
        "percent => 12%\n"
        "currency => $1.2K\n"
        "currency fr => -1,2 M €\n"
        "signDisplay always => +1.2K\n"
        "useGrouping false => 10000T\n"
        "useGrouping true => 1,000T\n"
        "useGrouping always => 1.234\n"
        "useGrouping auto => 1000T\n"
        "NaN => NaN Infinity => ∞\n"
        "-Infinity => -∞ -0 => -0\n"
        "BigInt => 123,456,789,012,345,679T\n"
        "BigInt de => 1,2 Millionen\n"
        "fr-FR long mille: 999=999 1000=mille 1049=mille 1050=1,1 millier 1234=1,2 millier 1999=2 mille 2000=2 mille\n"
        "de-DE short plain: 999=999 1000=1000 1234=1234 12345=12.345 123456=123.456 999999=999.999 1000000=1 Mio.\n"
        "bad compactDisplay => RangeError\n"
        "bad useGrouping => RangeError\n"
        "bad notation => RangeError\n"
        "significant 9.99 => 10 10 10\n"
        "resolved short: locale=en-US,numberingSystem=latn,style=decimal,minimumIntegerDigits=1,minimumFractionDigits=0,maximumFractionDigits=0,minimumSignificantDigits=1,maximumSignificantDigits=2,useGrouping=min2,notation=compact,compactDisplay=short,signDisplay=auto\n"
        "resolved long: locale=de-DE,numberingSystem=latn,style=decimal,minimumIntegerDigits=1,minimumFractionDigits=0,maximumFractionDigits=0,minimumSignificantDigits=1,maximumSignificantDigits=2,useGrouping=min2,notation=compact,compactDisplay=long,signDisplay=auto\n"
        "resolved minsig: locale=en-US,numberingSystem=latn,style=decimal,minimumIntegerDigits=1,minimumSignificantDigits=3,maximumSignificantDigits=21,useGrouping=min2,notation=compact,compactDisplay=short,signDisplay=auto\n"
        "resolved maxfrac: locale=en-US,numberingSystem=latn,style=decimal,minimumIntegerDigits=1,minimumFractionDigits=0,maximumFractionDigits=2,useGrouping=min2,notation=compact,compactDisplay=short,signDisplay=auto\n"
        "resolved group off: locale=en-US,numberingSystem=latn,style=decimal,minimumIntegerDigits=1,minimumFractionDigits=0,maximumFractionDigits=0,minimumSignificantDigits=1,maximumSignificantDigits=2,useGrouping=false,notation=compact,compactDisplay=short,signDisplay=auto";
    assert(got == expected);
}
