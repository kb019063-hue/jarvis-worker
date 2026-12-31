// Phase 1678, finding 1678: `Intl.NumberFormat`'s `notation` (`scientific` and
// `engineering`) and its two significant-digit options, which Phase 1311 read
// and answered as if they had not been given. Every line below is Chromium
// 158.0.0's own output for this page and script, through `tools/watch/chrome.sh`
// (Node v22.22.3 agrees on every one but the currency under an exponential
// notation, where the browser is the reference and the phase follows it).
// `compact` notation, `formatToParts`, `unit` and `currencySign` are still open
// and are not asked here.
TEST(notation_and_significant_digits) {
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
function fmt(loc, opts, value) {
  try { return new Intl.NumberFormat(loc, opts).format(value); }
  catch (e) { return e.name + ': ' + e.message; }
}
var cases = [
  ['en-US', {notation: 'scientific'}, 12345],
  ['en-US', {notation: 'scientific'}, 0.000123],
  ['en-US', {notation: 'scientific'}, 1],
  ['en-US', {notation: 'scientific'}, 0],
  ['en-US', {notation: 'scientific'}, -1234.5],
  ['en-US', {notation: 'scientific'}, -0],
  ['en-US', {notation: 'scientific'}, 0.5],
  ['en-US', {notation: 'scientific'}, 1e21],
  ['en-US', {notation: 'engineering'}, 12345],
  ['en-US', {notation: 'engineering'}, 0.000123],
  ['en-US', {notation: 'engineering'}, 123],
  ['en-US', {notation: 'engineering'}, 1e21],
  ['en-US', {notation: 'engineering'}, 0],
  ['en-US', {notation: 'engineering'}, 1e-21 * 1e21],
  ['en-US', {notation: 'scientific', maximumFractionDigits: 2}, 12345],
  ['en-US', {notation: 'scientific', minimumFractionDigits: 2}, 12345],
  ['en-US', {notation: 'scientific', minimumFractionDigits: 2}, 1.2],
  ['en-US', {notation: 'scientific', maximumFractionDigits: 0}, 9.9],
  ['en-US', {notation: 'engineering', maximumFractionDigits: 0}, 999.9],
  ['en-US', {notation: 'engineering', maximumFractionDigits: 0}, 12345],
  ['en-US', {notation: 'engineering', maximumFractionDigits: 2}, 0.000123456],
  ['en-US', {notation: 'scientific', style: 'percent'}, 0.0123],
  ['en-US', {notation: 'scientific', style: 'currency', currency: 'EUR'}, 12345],
  ['de-DE', {notation: 'scientific'}, 12345],
  ['fr-FR', {notation: 'scientific'}, 12345],
  ['de-DE', {notation: 'engineering'}, 0.000123],
  ['en-US', {notation: 'scientific', useGrouping: false}, 0.000123],
  ['en-US', {notation: 'scientific'}, 123456789012345680000],
  ['en-US', {notation: 'scientific'}, Infinity],
  ['en-US', {notation: 'scientific'}, NaN],
  ['en-US', {maximumSignificantDigits: 3}, 12345.678],
  ['en-US', {maximumSignificantDigits: 2}, 0.0012345],
  ['en-US', {maximumSignificantDigits: 3}, 0],
  ['en-US', {maximumSignificantDigits: 3}, -12345.678],
  ['en-US', {minimumSignificantDigits: 3, maximumSignificantDigits: 3}, 1],
  ['en-US', {minimumSignificantDigits: 2}, 1],
  ['en-US', {minimumSignificantDigits: 1, maximumSignificantDigits: 1}, 9.99],
  ['en-US', {maximumSignificantDigits: 3}, 999.9],
  ['en-US', {maximumSignificantDigits: 3}, 0.000123456],
  ['en-US', {maximumSignificantDigits: 3}, 0.999999],
  ['en-US', {maximumSignificantDigits: 3, style: 'percent'}, 0.123456],
  ['en-US', {style: 'percent', maximumSignificantDigits: 2}, 0.12345],
  ['en-US', {style: 'currency', currency: 'USD', maximumSignificantDigits: 2}, 1234.5],
  ['de-DE', {maximumSignificantDigits: 4}, 12345.678],
  ['en-US', {maximumSignificantDigits: 3, minimumIntegerDigits: 4}, 12.345],
  ['en-US', {minimumSignificantDigits: 3, maximumSignificantDigits: 3}, 0],
  ['en-US', {minimumSignificantDigits: 0}, 1],
  ['en-US', {maximumSignificantDigits: 22}, 1],
  ['en-US', {minimumSignificantDigits: 5, maximumSignificantDigits: 3}, 1],
  ['en-US', {maximumSignificantDigits: 2}, 1234567890123],
  ['en-US', {maximumSignificantDigits: 3}, -0.00012345],
  ['en-US', {maximumSignificantDigits: 3}, 0.0000001],
  ['en-US', {minimumSignificantDigits: 3, maximumSignificantDigits: 3}, 0.0000001],
  ['en-US', {minimumSignificantDigits: 5}, 0.0000001],
  ['en-US', {minimumSignificantDigits: 4, maximumSignificantDigits: 4}, 0.0012],
  ['en-US', {minimumSignificantDigits: 5, maximumSignificantDigits: 5}, 1.5],
  ['en-US', {maximumSignificantDigits: 3}, 0.0000001999],
  ['en-US', {minimumSignificantDigits: 2, maximumSignificantDigits: 3}, 0.0000001],
  ['en-US', {maximumSignificantDigits: 1}, 0.00000019],
  ['en-US', {maximumSignificantDigits: 2}, 0.00000019],
  ['en-US', {minimumSignificantDigits: 4, maximumSignificantDigits: 4}, 9.999],
  ['en-US', {minimumSignificantDigits: 4, maximumSignificantDigits: 4}, 99.99],
  ['en-US', {maximumSignificantDigits: 3}, 1e-7],
  ['en-US', {notation: 'scientific', maximumSignificantDigits: 3}, 12345],
  ['en-US', {notation: 'scientific', minimumSignificantDigits: 4, maximumSignificantDigits: 4}, 123456],
  ['en-US', {notation: 'engineering', maximumSignificantDigits: 3}, 123456],
  ['en-US', {notation: 'scientific', style: 'currency', currency: 'EUR'}, 12345],
  ['en-US', {notation: 'engineering', style: 'currency', currency: 'EUR'}, 12345],
  ['en-US', {notation: 'scientific', style: 'currency', currency: 'EUR', maximumFractionDigits: 1}, 12345],
  ['en-US', {notation: 'scientific', style: 'percent'}, 0.1234]
];
var out = [];
cases.forEach(function (c) {
  out.push(JSON.stringify(c[1]) + ' ' + c[2] + ' => ' + fmt(c[0], c[1], c[2]));
});
function keys(opts) {
  // The four rounding keys of the 2023 options are not reported here yet
  // (docs/tasks/1311-the-rest-of-intl.md); the rest is Chromium's own order.
  return Object.keys(new Intl.NumberFormat('en-US', opts).resolvedOptions())
    .filter(function (k) { return k.indexOf('rounding') !== 0 && k !== 'trailingZeroDisplay'; })
    .join(',');
}
out.push('keys default: ' + keys({}));
out.push('keys sci: ' + keys({notation: 'scientific'}));
out.push('keys sig: ' + keys({maximumSignificantDigits: 3}));
function resolved(opts) {
  return JSON.stringify(new Intl.NumberFormat('en-US', opts).resolvedOptions()).replace(
    /,"(roundingIncrement|roundingMode|roundingPriority|trailingZeroDisplay)":[^,}]*/g, '');
}
out.push('resolved sci: ' + resolved({notation: 'scientific'}));
out.push('resolved sig: ' + resolved({minimumSignificantDigits: 2}));
    )JS");
    const std::string got = js.eval("out.join('\\n')").to_string();
    const std::string expected =
        "{\"notation\":\"scientific\"} 12345 => 1.235E4\n"
        "{\"notation\":\"scientific\"} 0.000123 => 1.23E-4\n"
        "{\"notation\":\"scientific\"} 1 => 1E0\n"
        "{\"notation\":\"scientific\"} 0 => 0E0\n"
        "{\"notation\":\"scientific\"} -1234.5 => -1.235E3\n"
        "{\"notation\":\"scientific\"} 0 => -0E0\n"
        "{\"notation\":\"scientific\"} 0.5 => 5E-1\n"
        "{\"notation\":\"scientific\"} 1e+21 => 1E21\n"
        "{\"notation\":\"engineering\"} 12345 => 12.345E3\n"
        "{\"notation\":\"engineering\"} 0.000123 => 123E-6\n"
        "{\"notation\":\"engineering\"} 123 => 123E0\n"
        "{\"notation\":\"engineering\"} 1e+21 => 1E21\n"
        "{\"notation\":\"engineering\"} 0 => 0E0\n"
        "{\"notation\":\"engineering\"} 0.9999999999999999 => 1E0\n"
        "{\"notation\":\"scientific\",\"maximumFractionDigits\":2} 12345 => 1.23E4\n"
        "{\"notation\":\"scientific\",\"minimumFractionDigits\":2} 12345 => 1.235E4\n"
        "{\"notation\":\"scientific\",\"minimumFractionDigits\":2} 1.2 => 1.20E0\n"
        "{\"notation\":\"scientific\",\"maximumFractionDigits\":0} 9.9 => 1E1\n"
        "{\"notation\":\"engineering\",\"maximumFractionDigits\":0} 999.9 => 1E3\n"
        "{\"notation\":\"engineering\",\"maximumFractionDigits\":0} 12345 => 12E3\n"
        "{\"notation\":\"engineering\",\"maximumFractionDigits\":2} 0.000123456 => 123.46E-6\n"
        "{\"notation\":\"scientific\",\"style\":\"percent\"} 0.0123 => 1E0%\n"
        "{\"notation\":\"scientific\",\"style\":\"currency\",\"currency\":\"EUR\"} 12345 => €1.235E4\n"
        "{\"notation\":\"scientific\"} 12345 => 1,235E4\n"
        "{\"notation\":\"scientific\"} 12345 => 1,235E4\n"
        "{\"notation\":\"engineering\"} 0.000123 => 123E-6\n"
        "{\"notation\":\"scientific\",\"useGrouping\":false} 0.000123 => 1.23E-4\n"
        "{\"notation\":\"scientific\"} 123456789012345680000 => 1.235E20\n"
        "{\"notation\":\"scientific\"} Infinity => ∞\n"
        "{\"notation\":\"scientific\"} NaN => NaN\n"
        "{\"maximumSignificantDigits\":3} 12345.678 => 12,300\n"
        "{\"maximumSignificantDigits\":2} 0.0012345 => 0.0012\n"
        "{\"maximumSignificantDigits\":3} 0 => 0\n"
        "{\"maximumSignificantDigits\":3} -12345.678 => -12,300\n"
        "{\"minimumSignificantDigits\":3,\"maximumSignificantDigits\":3} 1 => 1.00\n"
        "{\"minimumSignificantDigits\":2} 1 => 1.0\n"
        "{\"minimumSignificantDigits\":1,\"maximumSignificantDigits\":1} 9.99 => 10\n"
        "{\"maximumSignificantDigits\":3} 999.9 => 1,000\n"
        "{\"maximumSignificantDigits\":3} 0.000123456 => 0.000123\n"
        "{\"maximumSignificantDigits\":3} 0.999999 => 1\n"
        "{\"maximumSignificantDigits\":3,\"style\":\"percent\"} 0.123456 => 12.3%\n"
        "{\"style\":\"percent\",\"maximumSignificantDigits\":2} 0.12345 => 12%\n"
        "{\"style\":\"currency\",\"currency\":\"USD\",\"maximumSignificantDigits\":2} 1234.5 => $1,200\n"
        "{\"maximumSignificantDigits\":4} 12345.678 => 12.350\n"
        "{\"maximumSignificantDigits\":3,\"minimumIntegerDigits\":4} 12.345 => 0,012.3\n"
        "{\"minimumSignificantDigits\":3,\"maximumSignificantDigits\":3} 0 => 0.00\n"
        "{\"minimumSignificantDigits\":0} 1 => RangeError: minimumSignificantDigits value is out of range.\n"
        "{\"maximumSignificantDigits\":22} 1 => RangeError: maximumSignificantDigits value is out of range.\n"
        "{\"minimumSignificantDigits\":5,\"maximumSignificantDigits\":3} 1 => RangeError: maximumSignificantDigits value is out of range.\n"
        "{\"maximumSignificantDigits\":2} 1234567890123 => 1,200,000,000,000\n"
        "{\"maximumSignificantDigits\":3} -0.00012345 => -0.000123\n"
        "{\"maximumSignificantDigits\":3} 1e-7 => 0.0000001\n"
        "{\"minimumSignificantDigits\":3,\"maximumSignificantDigits\":3} 1e-7 => 0.000000100\n"
        "{\"minimumSignificantDigits\":5} 1e-7 => 0.00000010000\n"
        "{\"minimumSignificantDigits\":4,\"maximumSignificantDigits\":4} 0.0012 => 0.001200\n"
        "{\"minimumSignificantDigits\":5,\"maximumSignificantDigits\":5} 1.5 => 1.5000\n"
        "{\"maximumSignificantDigits\":3} 1.999e-7 => 0.0000002\n"
        "{\"minimumSignificantDigits\":2,\"maximumSignificantDigits\":3} 1e-7 => 0.00000010\n"
        "{\"maximumSignificantDigits\":1} 1.9e-7 => 0.0000002\n"
        "{\"maximumSignificantDigits\":2} 1.9e-7 => 0.00000019\n"
        "{\"minimumSignificantDigits\":4,\"maximumSignificantDigits\":4} 9.999 => 9.999\n"
        "{\"minimumSignificantDigits\":4,\"maximumSignificantDigits\":4} 99.99 => 99.99\n"
        "{\"maximumSignificantDigits\":3} 1e-7 => 0.0000001\n"
        "{\"notation\":\"scientific\",\"maximumSignificantDigits\":3} 12345 => 1.23E4\n"
        "{\"notation\":\"scientific\",\"minimumSignificantDigits\":4,\"maximumSignificantDigits\":4} 123456 => 1.235E5\n"
        "{\"notation\":\"engineering\",\"maximumSignificantDigits\":3} 123456 => 123E3\n"
        "{\"notation\":\"scientific\",\"style\":\"currency\",\"currency\":\"EUR\"} 12345 => €1.235E4\n"
        "{\"notation\":\"engineering\",\"style\":\"currency\",\"currency\":\"EUR\"} 12345 => €12.345E3\n"
        "{\"notation\":\"scientific\",\"style\":\"currency\",\"currency\":\"EUR\",\"maximumFractionDigits\":1} 12345 => €1.2E4\n"
        "{\"notation\":\"scientific\",\"style\":\"percent\"} 0.1234 => 1E1%\n"
        "keys default: locale,numberingSystem,style,minimumIntegerDigits,minimumFractionDigits,maximumFractionDigits,useGrouping,notation,signDisplay\n"
        "keys sci: locale,numberingSystem,style,minimumIntegerDigits,minimumFractionDigits,maximumFractionDigits,useGrouping,notation,signDisplay\n"
        "keys sig: locale,numberingSystem,style,minimumIntegerDigits,minimumSignificantDigits,maximumSignificantDigits,useGrouping,notation,signDisplay\n"
        "resolved sci: {\"locale\":\"en-US\",\"numberingSystem\":\"latn\",\"style\":\"decimal\",\"minimumIntegerDigits\":1,\"minimumFractionDigits\":0,\"maximumFractionDigits\":3,\"useGrouping\":\"auto\",\"notation\":\"scientific\",\"signDisplay\":\"auto\"}\n"
        "resolved sig: {\"locale\":\"en-US\",\"numberingSystem\":\"latn\",\"style\":\"decimal\",\"minimumIntegerDigits\":1,\"minimumSignificantDigits\":2,\"maximumSignificantDigits\":21,\"useGrouping\":\"auto\",\"notation\":\"standard\",\"signDisplay\":\"auto\"}";
    assert(got == expected);
}
