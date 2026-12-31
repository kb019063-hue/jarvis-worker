# Date.prototype.toTemporalInstant returns a Temporal.Instant

**Phase 1633, finding 1633.** `Date.prototype.toTemporalInstant` did not
exist, and neither did anything under `Temporal`, so the eight test262
files in `built-ins/Date/prototype/toTemporalInstant/` failed for want
of both a method and its result. This change installs the method in
`install_date_builtins` (`src/js/BuiltinsDate.cpp`) together with the
slice of Temporal it returns — the honest minimum, nothing claimed
beyond it:

- The method is an ordinary plain method (length 0, writable,
  configurable, non-enumerable, not a constructor). Its body is the
  spec's two steps: RequireInternalSlot(`[[DateValue]]`) — which is
  `time_slot`'s TypeError, and `Date.prototype` itself fails it here
  because this engine's `Date.prototype` carries no time slot, as
  test262's non-date file expects — then NumberToBigInt of the
  millisecond value, whose NaN case is the RangeError an invalid date
  gets. The scaling to nanoseconds is done in BigInt (the integral
  double's decimal digits × 10^6), so both ends of the Date range,
  ±8.64e15 ms, come out exact past 2^53.
- `Temporal` is a null-prototype namespace object with `Instant`
  (writable, non-enumerable, configurable) and `@@toStringTag`
  `"Temporal"`, created per realm by the Date installer. `Instant` is a
  constructor (length 1) requiring `new` and a BigInt argument,
  range-checked to ±8.64e21 ns — the Date range in nanoseconds — and
  honouring `new.target`'s `prototype`. Its prototype carries the
  `constructor` back-reference, the get-only `epochNanoseconds`
  accessor (enumerable: false, configurable: true) and `@@toStringTag`
  `"Temporal.Instant"`.
- The brand is an engine slot, `%temporal_instant_ns`, written by the
  constructor and by the method, read by the accessor; its absence is
  what the accessor refuses. No new value class was needed for the
  first slice (finding 1633).

Installed with the Date builtins rather than in the per-realm installer
list in `JsIntrinsics::install` (`src/js/JsOps.cpp`), which other open
pull requests hold: Date is the first feature to reach Temporal, and
`install_date_builtins` already runs per realm, so each realm gets its
own `Temporal`/`Instant` pair. The rest of Temporal — `PlainDate`,
`Duration`, calendars, the `from`/`since`/`round` methods — does not
exist yet and is not claimed to.

Measured on base `5a58280` at the pinned commit `2e58f87d8350`:
`built-ins/Date` 602 of 610 → **610 of 610** (the eight
`toTemporalInstant` files gained, none lost); the graded set is
unchanged at 15,669 of 15,686, the eight files being outside it.
Suite `1633-date-prototype-totemporalinstant-returns-a-temporal-instant`
pins the method's shape, the exact extremes, the this-value errors and
the constructor's/refusing getter's behaviour.
