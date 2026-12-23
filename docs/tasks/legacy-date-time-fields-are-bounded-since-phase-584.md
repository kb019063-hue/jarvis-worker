# Legacy Date time fields are bounded since Phase 584

**Legacy Date time fields are bounded since Phase 584** ([phase](docs/phases/584-date-legacy-overflow.md), [finding](docs/findings/584-date-legacy-overflow.md)): minute, second and GMT-offset digit accumulation no longer overflows signed integers on long input; oversized values are rejected while leading zeroes remain valid.

## Files

`src/js/BuiltinsDate.cpp`, `tests/suites/584-date-legacy-overflow.cpp`, `tools/conformance/verify_date_legacy_overflow.py`

## Described in

Legacy Date parsing left open by Phase 574

## Note

Closed for these accumulators: policy checks **30/78 → 78/78**, three baseline UBSan overflows eliminated; pinned Date test262 **598/610 unchanged**. Other legacy parsing remains open.
