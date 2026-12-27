# The messages were the engine's own words

**Finding 1436.** `validationMessage` answered five sentences of the engine's
own invention — `Please enter a value of the right kind.`, `The value is too
small.`, `The value is too large.`, `The value is not one of the allowed
steps.`, and one generic line for every `type=email` failure — where Chromium
158 answers forty-odd browser-owned strings, prints a bound in its own number
text, localises a date, and quotes the token that was wrong. Row 945's open
list said "the other messages match Chromium"; they matched on the three cases
Phase 1336 probed and on nothing else. Resolved by
`docs/phases/1436-validationmessage-answers-the-sentence-chromium-writes.md`.

## How it was measured

Two probes in `probe1436/` (deleted before the last push; the numbers below are
what they printed), each a page of controls and a script that sets `value` and
prints `id \t flags \t JSON(validationMessage)`:

- **Probe 1** — 3,926 controls, the row's own families: `vm` (each control
  shape), `custom`, `pattern`, `url`, `email`, `multi`, `min`, `max`, `step`,
  `prio` (two flags at once), and `tbound-*`/`tstep-*` for `date`, `time`,
  `month`, `week` and `datetime-local`.
- **Probe 2** — 1,516 controls: crossing `min`/`max` per type, both ends of
  every default bound, 51 punycode labels each in five shapes, sub-second and
  scaled steps, 700 random `step`/`min` pairs, 500 random bounds.

Chromium through `tools/watch/chrome.sh` (158.0.0), the engine through
`./build/litebird --run-script`. Final: **probe 1 3,715 identical / 211
validity-only / 0 wording; probe 2 1,344 / 170 / 2.** Before the rewrite the
same probes differed in wording on 147 rows of probe 1.

## The sentences (Chromium 158, en-US, `blink_strings.grd`)

`valueMissing`: file `Please select a file.`; file+multiple `Please select one
or more files.`; checkbox `Please check this box if you want to proceed.`;
radio `Please select one of these options.`; select `Please select an item in
the list.`; else `Please fill out this field.`

`typeMismatch`: url `Please enter a URL.`; number `Please enter a number.`;
datetime-local `Please enter a valid value. The field is incomplete or has an
invalid date.`; multiple email `Please enter a comma separated list of email
addresses.`; a single email — `EmailInputType::TypeMismatchText`, in this
order, on the token of the first failing address:

| case | text |
| --- | --- |
| empty token | `Please enter a non-empty email address.` |
| no `@` | `Please include an '@' in the email address. '<t>' is missing an '@'.` |
| empty local part | `Please enter a part followed by '@'. '<t>' is incomplete.` |
| empty domain | `Please enter a part following '@'. '<t>' is incomplete.` |
| bad character before `@` | `A part followed by '@' should not contain the symbol '<c>'.` |
| bad character after `@` | `A part following '@' should not contain the symbol '<c>'.` |
| empty label | `'.' is used at a wrong position in '<domain>'.` |
| anything else | `Please enter an email address.` |

`patternMismatch`: `Please match the requested format.` `rangeUnderflow`:
`Value must be greater than or equal to <min>.` `rangeOverflow`: `Value must be
less than or equal to <max>.` `stepMismatch`: `Please enter a valid value. The
two nearest valid values are <a> and <b>.`, or `… The nearest valid value is
<a>.` when the neighbour is unusable. A crossed range: `Minimum value (<min>)
must be less than the maximum value (<max>).` for a numeric type, `Minimum date
(<min>) must come before Maximum date (<max>).` for the date family, and for a
`time` — where Chromium does build a reversed range — `Value must be between
<min> and <max>.` A bound equal to the value it is compared with on the other
side (`min == max`) says `Value must be <v>.`

The checks run in one order (`InputType::ValidationMessage`): badInput →
valueMissing → typeMismatch → patternMismatch → tooLong → tooShort → stop when
the type is not steppable or the value is NaN → reversed range → `min == max` →
underflow → overflow → stepMismatch. `customError` wins over all of them.

## The number text

A bound or a candidate is printed by `blink::Decimal`, not by a `double`:
`min="1e3"` → `1e+3`, `min="1000"` → `1000`, `min="1e-7"` →
`Value must be greater than or equal to 1e-7.`, `min="1234567890123456.78"` →
`1.23456789012346e+15`. `Decimal::ToString`: 15 significant digits when the
exponent is negative (round half-up, drop trailing zeros), plain decimal while
the exponent is at most zero and the adjusted exponent at least −6, scientific
with a trimmed mantissa otherwise; a computed zero prints `0`, not `0.0`.

The step's two candidates are `StepRange`'s: clamp the value into `[min, max]`
(the type's defaults where an attribute is absent — `date`/`week`/
`datetime-local` ±`8640000000000000`, `month` `-23628 … 3285488`, `time`
`0 … 86399999`), round `(value − base) / step` half away from zero, walk one
step off the limit, fall back to the clamped value when the round left the
range, and take the neighbour one step down (or up, when the candidate is
below the value). The neighbour is unusable outside `[min, max]` — which is how
a `time` with `step="86400"` gets one candidate where the engine had two.

## Temporal shape

A temporal bound is serialised in its type's shape and then localised:
`01/09/2020`, `9:00 AM` (U+202F before the meridiem), `February 2020`,
`Week 02, 2020`, `01/02/2020, 9:30 AM`. Seconds appear only when the step is
not a whole number of minutes (`step="90"` → `10:00:00 AM`), milliseconds only
when it is not a whole number of seconds — and a nonzero second or millisecond
of the value itself brings them back (`min="23:59:59.999"` →
`23:59:59.999 PM`). A `week` step is compared in weeks, so `2020-W03` with
`step="1.5"` has neighbours `Week 02, 2020` and `Week 04, 2020`.

A `time` whose `min` is past its `max` is a range that crosses midnight:
Chromium's `validity` reports **valid** and `validationMessage` still answers
the sentence (`Value must be between 10:00 PM and 2:00 AM.`, `Value must be
2:00 AM or earlier.` past the maximum). The engine now words that case too;
the flags stay `valid`, as Chromium's are.

## What is still open

- **The flags.** 381 rows across the two probes disagree on validity, and the
  wording above is only as good as the flag that reached it. Two families: a
  `double` where Chromium has `blink::Decimal` (`123456789012345.6` with
  `step="1"`, the 61 rows at 1e15, `2e-324`, `1.7976931348623158e308`), and
  number literals the engine's `ParseToNumberOrNaN` rejects and Chromium's
  `Decimal::FromString` accepts — a trailing-dot mantissa (`39.e0`, `1.e-5`,
  `4.E+198`, `67.e+235`, `3.E-202`, `3400281957.E+55`, `572101415618.E+44`,
  `391197.e-157`) and `1e-324`, `1e-325`. `min="0.1e-7"` and `1e-324` keep a
  step mismatch in Chromium that the engine does not have for the same reason.
  A separate lane.
- **Chromium's IDN spoof check.** Chromium shows a reader the Unicode of a
  punycode label only when `SpoofCheckIDNComponent` calls it safe;
  `@xn--80ak6aa92e` — `аррӏе`, `apple` in Cyrillic — stays punycode in Chromium
  and decodes in the engine. Two rows of 1,516, and the only wording
  difference left. Everything else about the decode matches: a label that is
  not punycode, a label over 63 octets, one that ends in a hyphen or carries
  `--`, a domain with an empty label inside it, and an uppercase `XN--` all
  stay as written, while `.xn--tda` prints `.ü` (a leading dot is a root, not
  an empty label).
- **jsdom** is not an oracle for this text (one line,
  `[Constraints not satisfied]`), so row 945's corpus questions stay excluded;
  `tests/suites/1436-validation-messages-answer-what-chromium-writes.cpp`
  holds the answers.
