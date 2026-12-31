# Finding 1750 — the compact notation was standard notation under another name

## What was asked

`docs/tasks/1311-the-rest-of-intl.md`, "Still open", the notation item's second
half: "**`compact` notation is read and answers standard notation** (its three
widths are CLDR patterns per locale, which this engine does not carry)". Phase
1678 had answered `scientific` and `engineering` and written that line, so the
defect was known and named, and the naming was right: what was missing was not a
rule of arithmetic but data.

## What the oracle said

Chromium 158.0.0, 10 December 2026, through `tools/watch/chrome.sh`, and Node
v22.22.3 on the same script, line for line:

    {notation:'compact'}.format(12345)                       12K          engine 12,345
    {notation:'compact',compactDisplay:'long'}.format(1.2e6) 1.2 million  engine 1,200,000
    {notation:'compact'}, en-GB, 1234567890                  1.2bn        engine 1,234,567,890
    {notation:'compact'}, fr-FR, 1234567                     1,2 Md       engine 1 234 567
    {notation:'compact'}, de-DE, 1234                        1234         engine 1234
    {notation:'compact'}, de-DE long, 1.2e6                  1,2 Millionen engine 1.200.000
    {notation:'compact'}, fr-FR long, 1000                   mille        engine 1 000
    {notation:'compact'}.format(1e16)                        10,000T      engine 10,000,000,000,000,000

## What the oracle found

- **The number is divided first, then rounded, then named.** The pattern for a
  magnitude carries its own power of ten in the digits it writes: `00K` is a
  divisor of 10^3 with two integer digits, so `12345` is `12.345` and rounds to
  `12K`. A carry that the rounding makes asks for the next magnitude's pattern
  (`999999` is `1M`), except at the last pattern, where it stands (`1e15` is
  `1000T`).
- **Two roundings, and the finer one wins.** A compact formatter with no digit
  option reads `roundingPriority: "morePrecision"` in `resolvedOptions()`, with
  `maximumFractionDigits: 0` and `maximumSignificantDigits: 2` reported side by
  side: the fraction rounding keeps `123456` at `123K` where two significant
  digits would answer `120K`, and the significant rounding keeps `1234` at
  `1.2K` where no fraction digit would answer `1K`. Below 1000 the same rule
  answers the plain decimal with no fraction digits (`0.4`, `99.99` is `100`),
  and a value that rounds up to 1000 enters the compact form there (`999.9` is
  `1K`).
- **A pattern with no text after its digits is CLDR saying there is no compact
  form.** German's short forms below a million are exactly that, and the answer
  is the plain number, grouped: `1234`, `12.345`, `123.456`. The same reading
  holds above the last pattern, where English reuses `000T` for 15 digits and
  writes `1000T`.
- **The grouping is `min2`.** `1000T` and `10,000T` are one rule: a four digit
  number is written without a separator, five digits and more carry them. That
  is CLDR's `minimumGroupingDigits: 1`, and it is not the locale's own rule:
  German's plain `1000` is `1.000`.
- **Three patterns for one magnitude in French.** `1000` is `mille`, with no
  digits at all; `1049` is `mille` too, because the rounded number is 1; `1050`
  is `1,1 millier`, the `one` category; `1999` is `2 mille`, the `other`. German
  long forms switch the same way (`1,2 Millionen`, `1 Million`), and English
  never does (`1.2 million`, `1 million`).
- **One line of `main` was a crash, not an answer.** `{maximumSignificantDigits:
  2}.format(9.99)` threw `basic_string::_M_create` out of `precision_split`,
  where no script can catch it, because the carry at the last significant digit
  left the digit string one longer than the integer has places and the length
  subtraction wrapped. Chromium answers `10`. The same line is now in the suite
  together with the compact form of it.

## What a fuzz of the rest of the range found

3,300 lines, 400 values spread over the exponent range and the eight formatters
of the phase, run through `./build/litebird --run-script` and Node v22.22.3:
all but five agree, and the five are two defects of `main`'s, neither of them in
the compact path. `style: "percent"` scales by 100 as a `double`, so `1e308` is
`∞%` where the browser writes the digits (the same line without any notation is
`inf%` too). And French's plural rule puts a whole million at 10^18 in `many`
where the browser puts it in `one`, which `Intl.PluralRules` answers on its own
and the French long form above 10^14 shows as `billions` against `billion`.
Both are in `docs/tasks/1311-the-rest-of-intl.md`.
