# validationMessage answers the sentence Chromium writes

**Phase 1436** works row 945's open list
(`docs/tasks/945-a-forms-state-its-validity-and-its-data.md`): the
`validationMessage` text. Phase 1336 recorded a direct probe and said the
engine matched Chromium on `required`, `pattern` and `customError` and differed
on `type=email`; that was true of the cases it probed and false of the family.
Probed the way a browser words it — every control, every flag, every
`type` — the engine's sentences were its own invention for all of them:
`Please enter a value of the right kind.`, `The value is too small.`,
`The value is too large.`, `The value is not one of the allowed steps.` and one
generic line for every `type=email` failure. `Chromium 158` says none of those
things.

## What was wrong

`validation_message` in `src/dom/FormState.cpp` was seven `if`s over the
flags, one sentence each, fixed text. Three things were missing, and each is a
measurement rather than a rewrite:

1. **The sentences are browser-owned strings, and each one is not one string.**
   `valueMissing` has six texts (file, file+multiple, checkbox, radio, select,
   everything else), `typeMismatch` has one per type and — for `email` — eight
   diagnostics that quote the offending token, the offending character or the
   offending domain. `Please enter a value of the right kind.` is not
   Chromium's sentence for anything.
2. **A bound is printed in Chromium's own number text, not in JavaScript's.**
   `min="1e3"` answers `Value must be greater than or equal to 1e+3.` and
   `min="1000"` answers `… 1000.`: the literal's coefficient and exponent are
   kept and printed in `blink::Decimal`'s shape (15 significant digits when
   the exponent is negative, decimal text only while the exponent is at most
   zero and the value at least 1e-7, scientific otherwise, and no exponent at
   all for a computed zero). The two nearest values of a step are computed in
   that same arithmetic, which is why `step="0.1"` next to `1e-6` says `0 and
   0.1` and not `0.0`.
3. **The validity flags were right and the message was still computed from a
   range the engine never formed.** Chromium clamps the value into
   `[min, max]` — the type's own limits where an attribute is absent — before
   rounding it to the step, and its neighbour is unusable when it falls out of
   that range: a `time` with `step="86400"` has one candidate, not two. A
   `date`/`month`/`week`/`time`/`datetime-local` bound is localised
   (`01/09/2020`, `9:00 AM`, `February 2020`, `Week 02, 2020`), a step that is
   not a whole number of minutes brings seconds back, and a nonzero second or
   millisecond brings them back regardless. A `time` whose `min` is later than
   its `max` is a range that crosses midnight: Chromium reports the value
   **valid** (`validity.valid === true`) and still words a sentence
   (`Value must be between 10:00 PM and 2:00 AM.`, or `… or earlier.` past the
   maximum) — the engine answered the empty string there.

## What changed

- `src/dom/FormState.cpp` — the message block, replaced. It holds
  `blink::Decimal` (`FromString`, `ToString`, align, add, subtract, multiply,
  divide, round/floor/ceil, compare) and the two step-range constructions
  (`NumberStepRange` in decimals, `TemporalStepRange` in the type's own unit —
  milliseconds since the epoch, milliseconds since midnight, months since
  1970); the en-US sentences of `blink_strings.grd`; the email diagnostics of
  `EmailInputType::TypeMismatchText` including the punycode decode Chromium
  shows a reader (`xn--tda` → `ü`); and the temporal localisation of
  `platform_locale.cc`. Which controls are valid is not touched: `validity()`
  is still the only judge, and `validation_message` only words what it found.
  The one exception is the crossing-midnight `time` above, where Chromium
  itself answers a sentence for a control it calls valid.
- `tests/suites/1436-validation-messages-answer-what-chromium-writes.cpp` —
  52 controls built from markup, their `validationMessage` recorded from
  Chromium, one line each: the six `valueMissing` texts, the URL mismatch, ten
  email diagnostics (including two punycode displays and the `multiple`
  split), twelve number bounds and steps, eleven temporal bounds and steps,
  `pattern`, and `customError` keeping its own text.

## How it was verified

Against `build/reference` (Chromium 158.0.0) with two probes in
`probe1436/` (deleted before the last push; recorded below):

- **Probe 1**, 3,926 controls — the row's own families (`vm`, `custom`,
  `pattern`, `url`, `email`, `multi`, `min`, `max`, `step`, `prio`, and
  `tbound-{date,time,month,week,datetime-local}` and
  `tstep-{date,time,month,week,datetime-local}`): **3,715 identical, 211
  differ in validity flags only, 0 differ in wording.** The 211 are the flag
  families the row already knows about (35 `min`, 171 `step`, 1 `tstep-date`,
  4 `tstep-month`: step/base on huge magnitudes, and the literals the engine's
  `ParseToNumberOrNaN` rejects and Chromium's `Decimal::FromString` accepts).
  Before the rewrite the same probe printed 10 + 19 + 1 + 2 + 2 + 98 + 15
  wording differences.
- **Probe 2**, 1,516 controls — crossing ranges, both ends of every default
  bound, 51 punycode labels each in five shapes, sub-second and scaled steps,
  700 random `step`/`min` pairs and 500 random bounds: **1,344 identical, 170
  validity-only, 2 wording** (below).
- `make suite SUITE=tests/suites/1436-validation-messages-answer-what-chromium-writes.cpp`:
  `1 suite(s) passed`. Red first: with `src/dom/FormState.cpp` reverted the
  same run aborts on `want [vm-file=Please select a file.] got [vm-file=Please
  fill out this field.]`; restored, it passes.
- `make -j2 test`: **all 1,238 suites passed**, plus the 114 cross-origin
  checks.
- `python3 tools/ci/check_suites.py`: `ok` (848 suite files).
- `python3 tools/ci/check_docs.py --base origin/main`: `0 failure(s)`.

## What is still open

- **Two rows of 1,516** still word differently: `@xn--80ak6aa92e` and
  `a@xn--80ak6aa92e..b`, where Chromium keeps the punycode and the engine
  decodes it to `аррӏе`. Chromium does not show Unicode for every label that
  decodes — `url_formatter::IDNToUnicodeOneComponent` runs an **IDN spoof
  check** and shows the punycode when the label is a homograph, which this one
  is (it spells `apple` in Cyrillic). The engine has no spoof checker; the
  finding records the case.
- **The validity flags themselves** — a separate lane. The 381 flag differences
  across both probes are the row's known families: `blink::Decimal`'s division
  and `StepRange::StepMismatch`'s `|v − step·round(v/step)|` test where the
  engine's `double` arithmetic has already lost the digit, and the number
  literals `39.e0`, `1.e-5`, `4.E+198`, `1e-324` that the engine's parser
  rejects and Chromium's accepts.
- jsdom is still no oracle for this text (one line,
  `[Constraints not satisfied]`), so the corpus questions of row 945 stay
  excluded and the suite above is the record.
