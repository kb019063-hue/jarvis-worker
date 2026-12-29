# `Date.prototype.toTemporalInstant` did not exist

**The method was absent, so the Temporal.Instant it returns could not be
made at all.** Eight test262 files under
`built-ins/Date/prototype/toTemporalInstant/` — the method's shape, its
this-value errors and the returned Instant's `epochNanoseconds` — all
failed, measured 29 December 2026 at the pinned commit `2e58f87d8350`
(`built-ins/Date` stood at 602 of 610 in a wide built-ins run; the files
are outside the graded set, which stood at 15,669 of 15,686 and stands
there still).

Fixed in Phase 1633 by installing the method with the Date builtins,
together with the slice of Temporal it returns: the `Temporal`
namespace, a branded `Temporal.Instant` (constructor range-checked to
the Date range in nanoseconds, `epochNanoseconds` accessor over an
engine slot, `@@toStringTag`). An invalid date is a RangeError
(NumberToBigInt); a non-Date — `Date.prototype` included — is a
TypeError (RequireInternalSlot). `built-ins/Date` is now 610 of 610.
The rest of Temporal does not exist yet (finding 1633).
[phase](../phases/1633-date-prototype-totemporalinstant-returns-a-temporal-instant.md),
[finding](../findings/1633-a-slot-is-the-brand.md).

## Files

`src/js/BuiltinsDate.cpp` (the method, the Temporal namespace and
Instant),
`tests/suites/1633-date-prototype-totemporalinstant-returns-a-temporal-instant.cpp`.

## Described in

The Temporal proposal's Date integration, as pinned in test262
`built-ins/Date/prototype/toTemporalInstant/` at the pinned commit
`2e58f87d8350`.
