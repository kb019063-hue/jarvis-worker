// Phase 1802, finding 1802: `Intl.NumberFormat`'s four 2023 rounding options —
// `roundingMode`, `roundingIncrement`, `roundingPriority` and
// `trailingZeroDisplay`. Every line below is Node v22.22.3's own output for this
// script: the nine modes over the fraction digits and over the significant
// digits, both signs and both sides of a tie; the ten increments the standard
// allows, at the units digit and at the hundredths, and the four refusals; the
// finer and the coarser answer of `morePrecision` and `lessPrecision`, ties
// included, under the standard, the compact, the scientific and the engineering
// notations; the strip that takes the zeros off an integer; and the four values
// `resolvedOptions()` reports.
//
// The rounding every number format answered with before this phase is
// `halfExpand`, and the last two lines hold it to that: the default is not the
// option, and a format that names none must not move.
TEST(intl_numberformat_rounds_the_way_its_options_say) {
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(var out = [];
function fmt(opts, v) {
  try { return new Intl.NumberFormat('en-US', opts).format(v); } catch (e) { return e.name; }
}
var modes = ['ceil', 'floor', 'expand', 'trunc', 'halfCeil', 'halfFloor', 'halfExpand', 'halfTrunc', 'halfEven'];
var zeros = [2.5, 3.5, -2.5, -3.5, 1.05, -0.5, 25, 9.99, 0.004, 1234.5];
var ones = [1.25, -1.25, 1.05, 1.15, 9.95, 0.05];
var sigs = [1234.5, 0.012345, -1234.5, 950, 1050];
for (var i = 0; i < modes.length; i++) {
  out.push(modes[i] + ' f0: ' + zeros.map(function (v) { return fmt({maximumFractionDigits: 0, roundingMode: modes[i]}, v); }).join(' '));
  out.push(modes[i] + ' f1: ' + ones.map(function (v) { return fmt({maximumFractionDigits: 1, roundingMode: modes[i]}, v); }).join(' '));
  out.push(modes[i] + ' s2: ' + sigs.map(function (v) { return fmt({maximumSignificantDigits: 2, roundingMode: modes[i]}, v); }).join(' '));
}
var incs = [1, 2, 5, 10, 20, 25, 50, 100, 200, 250, 500, 1000, 2000, 2500, 5000];
for (var j = 0; j < incs.length; j++) {
  out.push('inc ' + incs[j] + ': ' + [123456, 1234, -1234, 2500].map(function (v) {
    return fmt({maximumFractionDigits: 0, roundingIncrement: incs[j]}, v);
  }).join(' '));
}
out.push('inc 25 at 1/100: ' + [1.23, 1.26, 12.5, -12.5].map(function (v) {
  return fmt({maximumFractionDigits: 2, minimumFractionDigits: 2, roundingIncrement: 25}, v);
}).join(' '));
out.push('inc with currency: ' + [1.30, 1.36, 1.10].map(function (v) {
  return fmt({style: 'currency', currency: 'USD', minimumFractionDigits: 2, maximumFractionDigits: 2, roundingIncrement: 25, roundingMode: 'halfEven'}, v);
}).join(' '));
out.push('refused: ' + [
  fmt({maximumFractionDigits: 2, roundingIncrement: 3}, 1),
  fmt({maximumFractionDigits: 2, roundingIncrement: 5001}, 1),
  fmt({maximumFractionDigits: 2, roundingIncrement: 0}, 1),
  fmt({maximumFractionDigits: 2, roundingIncrement: 2.7}, 1),
  fmt({maximumFractionDigits: 2, roundingIncrement: 5}, 1),
  fmt({maximumSignificantDigits: 2, roundingIncrement: 5}, 1),
  fmt({roundingPriority: 'morePrecision', roundingIncrement: 5}, 1),
  fmt({notation: 'compact', roundingIncrement: 5}, 1)
].join(' '));
var both = [1234.5678, 1.2345678, 0.0012345678, 1.5];
out.push('morePrecision: ' + both.map(function (v) { return fmt({roundingPriority: 'morePrecision', maximumFractionDigits: 2, maximumSignificantDigits: 4}, v); }).join(' '));
out.push('lessPrecision: ' + both.map(function (v) { return fmt({roundingPriority: 'lessPrecision', maximumFractionDigits: 2, maximumSignificantDigits: 4}, v); }).join(' '));
out.push('morePrecision f0 s3: ' + both.map(function (v) { return fmt({roundingPriority: 'morePrecision', maximumFractionDigits: 0, maximumSignificantDigits: 3}, v); }).join(' '));
out.push('lessPrecision f0 s3: ' + both.map(function (v) { return fmt({roundingPriority: 'lessPrecision', maximumFractionDigits: 0, maximumSignificantDigits: 3}, v); }).join(' '));
out.push('morePrecision default: ' + both.map(function (v) { return fmt({roundingPriority: 'morePrecision'}, v); }).join(' '));
out.push('lessPrecision default: ' + both.map(function (v) { return fmt({roundingPriority: 'lessPrecision'}, v); }).join(' '));
out.push('morePrecision minf2 s4: ' + [1.5, 1234.5678].map(function (v) { return fmt({roundingPriority: 'morePrecision', minimumFractionDigits: 2, maximumSignificantDigits: 4}, v); }).join(' '));
out.push('lessPrecision tie: ' + [1.5, 1.25, 1234.5].map(function (v) { return fmt({roundingPriority: 'lessPrecision', minimumFractionDigits: 2, maximumSignificantDigits: 4}, v); }).join(' '));
out.push('strip: ' + [1, 1.234, 1.23, 100, 1.5, -3].map(function (v) { return fmt({maximumFractionDigits: 3, trailingZeroDisplay: 'stripIfInteger'}, v); }).join(' '));
out.push('strip minf2: ' + [1, 1.2, 3.456].map(function (v) { return fmt({maximumFractionDigits: 2, minimumFractionDigits: 2, trailingZeroDisplay: 'stripIfInteger'}, v); }).join(' '));
out.push('strip scientific: ' + [1000, 1234].map(function (v) { return fmt({notation: 'scientific', maximumFractionDigits: 2, trailingZeroDisplay: 'stripIfInteger'}, v); }).join(' '));
function resolved(opts) {
  var o = new Intl.NumberFormat('en-US', opts).resolvedOptions();
  return [o.roundingIncrement, o.roundingMode, o.roundingPriority, o.trailingZeroDisplay].join(',');
}
out.push('resolved default: ' + resolved({}));
out.push('resolved asked: ' + resolved({roundingIncrement: 25, roundingMode: 'halfEven', maximumFractionDigits: 2, minimumFractionDigits: 2, trailingZeroDisplay: 'stripIfInteger'}));
out.push('resolved compact: ' + resolved({notation: 'compact'}));
out.push('resolved more: ' + resolved({roundingPriority: 'morePrecision', maximumSignificantDigits: 4}));
out.push('default rounding: ' + [2.5, 3.5, -2.5, 1.005].map(function (v) { return fmt({}, v); }).join(' '));
out.push('default at 2: ' + [1.005, 1.015, 2.675].map(function (v) { return fmt({maximumFractionDigits: 2}, v); }).join(' '));

out.push('scientific morePrecision: ' + [1234.5678, 1.2345678].map(function (v) { return fmt({notation: 'scientific', roundingPriority: 'morePrecision', maximumFractionDigits: 2, maximumSignificantDigits: 4}, v); }).join(' '));
out.push('scientific lessPrecision: ' + [1234.5678, 1.2345678].map(function (v) { return fmt({notation: 'scientific', roundingPriority: 'lessPrecision', maximumFractionDigits: 2, maximumSignificantDigits: 4}, v); }).join(' '));
out.push('engineering morePrecision: ' + [123456, 1.2345].map(function (v) { return fmt({notation: 'engineering', roundingPriority: 'morePrecision', maximumFractionDigits: 1, maximumSignificantDigits: 3}, v); }).join(' '));
out.push('scientific halfEven: ' + [1.005, 2.675].map(function (v) { return fmt({notation: 'scientific', roundingMode: 'halfEven', maximumFractionDigits: 2}, v); }).join(' '));
out.push('scientific strip: ' + [1000, 1234].map(function (v) { return fmt({notation: 'scientific', trailingZeroDisplay: 'stripIfInteger'}, v); }).join(' '));
out.push('compact strip: ' + [1234, 1500].map(function (v) { return fmt({notation: 'compact', trailingZeroDisplay: 'stripIfInteger'}, v); }).join(' '));
    )JS");
    const std::string got = js.eval("out.join('\\n')").to_string();
    const std::string want =
        "ceil f0: 3 4 -2 -3 2 -0 25 10 1 1,235\n"
        "ceil f1: 1.3 -1.2 1.1 1.2 10 0.1\n"
        "ceil s2: 1,300 0.013 -1,200 950 1,100\n"
        "floor f0: 2 3 -3 -4 1 -1 25 9 0 1,234\n"
        "floor f1: 1.2 -1.3 1 1.1 9.9 0\n"
        "floor s2: 1,200 0.012 -1,300 950 1,000\n"
        "expand f0: 3 4 -3 -4 2 -1 25 10 1 1,235\n"
        "expand f1: 1.3 -1.3 1.1 1.2 10 0.1\n"
        "expand s2: 1,300 0.013 -1,300 950 1,100\n"
        "trunc f0: 2 3 -2 -3 1 -0 25 9 0 1,234\n"
        "trunc f1: 1.2 -1.2 1 1.1 9.9 0\n"
        "trunc s2: 1,200 0.012 -1,200 950 1,000\n"
        "halfCeil f0: 3 4 -2 -3 1 -0 25 10 0 1,235\n"
        "halfCeil f1: 1.3 -1.2 1.1 1.2 10 0.1\n"
        "halfCeil s2: 1,200 0.012 -1,200 950 1,100\n"
        "halfFloor f0: 2 3 -3 -4 1 -1 25 10 0 1,234\n"
        "halfFloor f1: 1.2 -1.3 1 1.1 9.9 0\n"
        "halfFloor s2: 1,200 0.012 -1,200 950 1,000\n"
        "halfExpand f0: 3 4 -3 -4 1 -1 25 10 0 1,235\n"
        "halfExpand f1: 1.3 -1.3 1.1 1.2 10 0.1\n"
        "halfExpand s2: 1,200 0.012 -1,200 950 1,100\n"
        "halfTrunc f0: 2 3 -2 -3 1 -0 25 10 0 1,234\n"
        "halfTrunc f1: 1.2 -1.2 1 1.1 9.9 0\n"
        "halfTrunc s2: 1,200 0.012 -1,200 950 1,000\n"
        "halfEven f0: 2 4 -2 -4 1 -0 25 10 0 1,234\n"
        "halfEven f1: 1.2 -1.2 1 1.2 10 0\n"
        "halfEven s2: 1,200 0.012 -1,200 950 1,000\n"
        "inc 1: 123,456 1,234 -1,234 2,500\n"
        "inc 2: 123,456 1,234 -1,234 2,500\n"
        "inc 5: 123,455 1,235 -1,235 2,500\n"
        "inc 10: 123,460 1,230 -1,230 2,500\n"
        "inc 20: 123,460 1,240 -1,240 2,500\n"
        "inc 25: 123,450 1,225 -1,225 2,500\n"
        "inc 50: 123,450 1,250 -1,250 2,500\n"
        "inc 100: 123,500 1,200 -1,200 2,500\n"
        "inc 200: 123,400 1,200 -1,200 2,600\n"
        "inc 250: 123,500 1,250 -1,250 2,500\n"
        "inc 500: 123,500 1,000 -1,000 2,500\n"
        "inc 1000: 123,000 1,000 -1,000 3,000\n"
        "inc 2000: 124,000 2,000 -2,000 2,000\n"
        "inc 2500: 122,500 0 -0 2,500\n"
        "inc 5000: 125,000 0 -0 5,000\n"
        "inc 25 at 1/100: 1.25 1.25 12.50 -12.50\n"
        "inc with currency: $1.25 $1.25 $1.00\n"
        "refused: RangeError RangeError RangeError RangeError RangeError TypeError TypeError TypeError\n"
        "morePrecision: 1,234.57 1.235 0.001235 1.5\n"
        "lessPrecision: 1,235 1.23 0 1.5\n"
        "morePrecision f0 s3: 1,235 1.23 0.00123 1.5\n"
        "lessPrecision f0 s3: 1,230 1 0 2\n"
        "morePrecision default: 1,234.5678 1.2345678 0.0012345678 1.5\n"
        "lessPrecision default: 1,234.568 1.235 0.001 1.5\n"
        "morePrecision minf2 s4: 1.5 1,234.568\n"
        "lessPrecision tie: 1.50 1.25 1,235\n"
        "strip: 1 1.234 1.23 100 1.5 -3\n"
        "strip minf2: 1 1.20 3.46\n"
        "strip scientific: 1E3 1.23E3\n"
        "resolved default: 1,halfExpand,auto,auto\n"
        "resolved asked: 25,halfEven,auto,stripIfInteger\n"
        "resolved compact: 1,halfExpand,morePrecision,auto\n"
        "resolved more: 1,halfExpand,morePrecision,auto\n"
        "default rounding: 2.5 3.5 -2.5 1.005\n"
        "default at 2: 1.01 1.02 2.68\n"
        "scientific morePrecision: 1.235E3 1.235E0\n"
        "scientific lessPrecision: 1.23E3 1.23E0\n"
        "engineering morePrecision: 123.5E3 1.23E0\n"
        "scientific halfEven: 1E0 2.68E0\n"
        "scientific strip: 1E3 1.234E3\n"
        "compact strip: 1.2K 1.5K";
    assert(got == want);
}
