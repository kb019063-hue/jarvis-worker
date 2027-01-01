# Date month normalization avoids an unsafe cast since Phase 594

**Date month normalization avoids an unsafe cast since Phase 594** ([phase](docs/phases/594-date-month-overflow.md), [finding](docs/findings/594-date-month-overflow.md)): check normalized year before conversion and calculate a bounded modulo instead of subtracting huge rounded products.

## Files

`src/js/BuiltinsDate.cpp`, `tests/suites/594-date-month-overflow.cpp`, `tools/conformance/verify_date_month_overflow.py`

## Described in

Date arithmetic left open by Phase 584; [`docs/phases/1332-a-very-large-negative-month-keeps-its-balanced-year.md`](../phases/1332-a-very-large-negative-month-keeps-its-balanced-year.md), [`docs/phases/1343-the-year-a-date-may-name-ends-at-a-million-not-four-hundred-thousand.md`](../phases/1343-the-year-a-date-may-name-ends-at-a-million-not-four-hundred-thousand.md), [`docs/findings/1343-four-hundred-thousand-was-not-the-boundary.md`](../findings/1343-four-hundred-thousand-was-not-the-boundary.md), `tests/suites/1343-the-year-a-date-may-name-ends-at-a-million.cpp`

## Note

Closed for the unsafe cast and sampled large-month remainder loss: integer oracle **38/50 → 50/50**, targeted sanitizer passes, Date test262 **599/610 unchanged**. Closed for the large negative quotient rounding in Phase 1332 (measured empty; oracle **196/196** on both binaries, Date test262 **602/610** paired, 0 gained and 0 lost). The existing year cutoff remains open.
