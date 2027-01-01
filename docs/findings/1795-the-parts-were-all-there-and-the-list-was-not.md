# Finding 1795 — the parts were all there, and the list was not

## What was asked

`docs/tasks/1311-the-rest-of-intl.md`, in the sentence about what `NumberFormat`
still lacks: "`formatToParts` exists on `DateTimeFormat` since phase 1321 and on
`NumberFormat` not yet." The engine wrote every character of every part already,
in `format()`, and had no way of saying which character was which: a page read
`nf.formatToParts is not a function`, and the spellings a page needs — the
minus sign as its own part, the currency as `currency` and not as text, the `K`
of `1.2K` as `compact` — were out of reach.

## What the oracle said

Chromium 158.0.0, 1 January 2027, through `tools/watch/chrome.sh`, and Node
v22.22.3 on the same script, line for line:

    new Intl.NumberFormat('en-US').formatToParts(1234.5678)
        integer:1 group:, integer:234 decimal:. fraction:568
    fr-FR, {style:'percent'}, 0.123
        integer:12 literal:U+00A0 percentSign:%
    {notation:'compact'}, 1234
        integer:1 decimal:. fraction:2 compact:K
    {notation:'compact',compactDisplay:'long'}, de-DE, 1.2e6
        integer:1 decimal:, fraction:2 literal:U+0020 compact:Millionen
    fr-FR, {notation:'compact',compactDisplay:'long'}, 1000
        compact:mille
    {notation:'scientific'}, 0.000123
        integer:1 decimal:. fraction:23 exponentSeparator:E exponentMinusSign:- exponentInteger:4

## What the oracle found

- **The parts are not a different formatting, they are the formatting with its
  seams named.** Every part's text is the text `format()` writes, in order, so
  the two cannot be allowed to drift: the engine now builds the parts and
  `format()` joins them, and the suite asserts on every row that the join equals
  `format()`'s own answer.
- **Grouping is a part, and the only part allowed to repeat.** `10,000T` is
  `integer:10`, `group:,`, `integer:000`, `compact:T`, and a
  `minimumIntegerDigits` of five pads inside the first group rather than before
  it (`integer:00`, `group:,`, `integer:012`). `useGrouping:false` leaves one
  `integer` part and no `group` at all.
- **A compact pattern's separator is its own literal.** The space in
  `1.2 million`, the `U+00A0` in `1,2 M` and the `U+00A0` in `1,2 Mio.` are
  `literal` parts, and only the word after them is `compact`. French's `mille`
  is a `compact` part with no digits before it, because the pattern is that word
  alone.
- **A compact percent sign is typed `unit`.** Both references answer
  `{notation:'compact',style:'percent'}` with `unit:%` and a plain space before
  it, in a locale that writes `percentSign:%` after a no-break space in every
  other style. It is ICU typing the character from the compact pattern it built,
  and the standard's table has no `unit` there; the two references agree, so the
  engine agrees with them, and only under `compact`.
- **The exponent is three parts, not one.** `exponentSeparator` carries the
  `E`, `exponentMinusSign` the minus when the exponent is negative, and
  `exponentInteger` the digits with no sign of their own — which is why `sci 0`
  is `integer:0 exponentSeparator:E exponentInteger:0`.
- **`nan` and `infinity` are parts, and the sign comes from `signDisplay` as it
  does for a finite number**: `-Infinity` is `minusSign:- infinity:∞`, and
  `{signDisplay:'always'}` of `NaN` is `plusSign:+ nan:NaN`.
- **The method, not an accessor.** ECMA-402 makes `formatToParts` a normal
  method with `length` 1; Chromium and Node both describe it
  `writable:true, enumerable:false, configurable:true` and throw `TypeError` on
  a receiver that is not a `NumberFormat`. The engine's `format` is a getter
  returning a bound function and its `formatToParts` is a method, which is what
  both references describe.
- **One line on which the references differ, and it is not this phase's.**
  `{notation:'scientific',style:'currency'}` of `-123456` writes the fraction
  `235` in Chromium and `23` in Node: the browser drops a currency's own
  fraction digits under an exponential notation. Phase 1678 wrote that down and
  the engine follows the browser; the suite's expected text is the browser's,
  and that is the only line of its 77 on which Node differs.

## What it means for the task

The bullet is answered, and the shape it left is `formatRange` and
`formatRangeToParts`, which are still absent from the prototype.

A fuzz of 2,538 lines (423 values, 400 of them drawn from a fixed seed, each
against six option sets drawn the same way over the four locales) found 356
lines the engine answers differently, and every one of them is a defect that was
there before this phase: 189 are a compact form under `style:'currency'` with
`compactDisplay:'long'`, where ICU's currency pattern writes the short word
(`1234 €`, where the engine writes `1,2 Tausend €`); 111 are a digit option
named without its pair, which both references accept and the engine refuses
(`{style:'currency', maximumFractionDigits:0}` is `€1,234`, `{style:'percent',
minimumFractionDigits:2}` is `12.34%`, `{minimumFractionDigits:5}` of `1.5` is
`1.50000`); 54 are `style:'percent'`, nearly all the `double` scaling Phase 1750
named; and 2 are a compact value that rounds to zero under
`signDisplay:'negative'`, where the engine keeps a minus both references drop.
All four are named in `docs/tasks/1311-the-rest-of-intl.md` and not fixed here,
because none of them is on a line this phase wrote: `formatToParts` is no worse
than the `format()` it reads, and the fuzz's remaining lines are that function's
own answers.
