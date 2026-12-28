# Phase 1478: form validity flags are judged in Decimal

Follow-through of Phase 1436, which replaced the validation sentences with
Chromium's and started computing the stepped neighbours in Decimal, under
the forms row since Phase 945
([task](../tasks/945-a-forms-state-its-validity-and-its-data.md),
[finding 1478](../findings/1478-validity-was-judged-in-double-and-the-literals-were-refused.md)).

## What was wrong

Phase 1436 measured 5,442 controls against Chromium 158: 5,059 identical,
381 differing **in validity flags only**, 2 in wording. It fixed the
wording and recorded the flags as a separate lane. Two families, both in
`src/dom/FormState.cpp`:

- **The flags were judged in `double`.** `validity()` read the value, min,
  max and step as doubles and tested `|steps − round(steps)|` against a
  relative tolerance. At the edges the double has already lost the digit:
  `1e-324` against a step of `1e-323` is a tenth of a step in Decimal and
  exactly 0 in double (the value underflows to 0), so the control Chromium
  reports `stepMismatch` reported valid.
- **The number grammar refused literals Chromium accepts.** `parse_number`
  required fraction digits after a point, so `39.e0`, `1.e-5` and
  `4.E+198` — all measured accepted by Chromium 158 in Phase 1436 — were
  rejected: the value sanitised to empty, a minimum written `39.e0` never
  bounded anything, and the control reported valid with `valueAsNumber`
  NaN. A form could submit where the browser blocks it.

Measured on the before-binary (the claim commit on `35280b9`, `--run-js`
probes): `39.e0` → value `""`, NaN; `1.e-5` → `""`; `4.E+198` with
`max=1e198` → `""`, no overflow; `min=39.e0`, value 38 → no underflow;
`1e-324` step `1e-323` → no mismatch. Controls `0.3`/`0.1`, `1.05`/`0.07`,
`step=any` and a snapped `range` agreed then and agree now.

## The fix

All in `src/dom/FormState.cpp`:

- `parse_number` accepts a point with no fraction digits after it where
  digits came before (`39.e0`, `39.`), as Chromium's number grammar does;
  a point still demands a digit on one side, so `.` and `-` are still no
  number. The Decimal parser the messages use already read these shapes.
- `validity()` judges `number` and `range` controls in Decimal, through
  `number_validity_in_decimal`: underflow and overflow against the literal
  min/max, and step mismatch by whether `(value − base) / step` — computed
  in Decimal — is a whole number. The range is `number_step_range`, the
  same builder the validation sentence words its bounds from, so the flags
  and the sentence cannot disagree about which min, max, base or step won.
  `step=any` never mismatches; an unparsable step falls back to the
  default step of 1, as it did in double.
- The date/time family keeps the double path: its values are counts of
  days and milliseconds a double holds exactly, and its answers are
  unchanged (probed: a `date` underflow and a `time` step mismatch answer
  identically before and after).

## Evidence

- Suite `1478-form-validity-flags-are-judged-in-decimal.cpp`: red with
  `FormState.cpp` restored to the before state (the assertion fails on the
  named cases), green here. It carries the four literal families, the
  `1e-324` quotient, and the controls above.
- `make diff-forms`: 200 cases, 4,830 graded answers, 159 excluded,
  **0 disagreements** — the lane does not ask these edges, which is why
  they needed their own suite.
- `make test`: **1,272 engine suites + 114 cross-origin checks**, all
  passing.

## Still open

- The rest of the row's open list stands: the `formdata` event in the lane
  itself (jsdom fires none) and jsdom's `willValidate` on a readonly
  checkbox, which no question asks yet.
- The other 381-control families Phase 1436 counted — crossed ranges and
  the random step/min pairs — are judged by the same Decimal path now;
  any residue is in the bounds the builder gates on the double range
  (`number_text_of_literal` refuses a bound past ±DBL_MAX), recorded there
  rather than changed here.
