# Finding 1633 — a slot is the brand, and a new namespace rides with its first consumer

**Finding 1633, Phase 1633.** `Date.prototype.toTemporalInstant` needed
a `Temporal` namespace and a branded `Temporal.Instant`, and two
extant shapes made that cheap. First, the brand: an engine slot
(`%temporal_instant_ns`) written by the constructor and by the method
and read by the prototype's accessor, whose absence the accessor
refuses — the same RequireInternalSlot shape `time_slot` already gives
Date's own methods. No new value class or exotic had to be invented for
the first slice, and the constructor, the method and the accessor agree
on what an Instant is because they all consult the one slot. Later
Temporal types (a `PlainDate`, a `Duration`) can follow the same shape:
their slots are their brands, their prototypes' methods refuse by the
same absence.

Second, the address: the slice was installed inside
`install_date_builtins` rather than by adding a `Temporal` installer to
the per-realm list in `JsIntrinsics::install` (`src/js/JsOps.cpp`) —
a file open pull requests hold, so touching it would collide. The Date
installer already runs once per realm, so anything it creates is
naturally per-realm: each realm's `Temporal.Instant.prototype` is its
own, and an Instant made through one realm keeps that realm's
prototype. A new spec area's first consumer is a legitimate home for
its minimal slice until a second consumer argues for a line of its own
in the central list.

Two smaller facts worth keeping. The nanosecond scaling is done in
BigInt — decimal digits of the integral double times 10^6 — because
±8.64e15 ms is past 2^53 and a double product would round the last
digits of `epochNanoseconds` at the extremes test262 checks. And
`js_define_getter` keys the property by the whole name it is given, so
passing `"get epochNanoseconds"` puts the accessor under that literal
key with the function still named `epochNanoseconds`; the named-getter
pattern `BuiltinsCollections` uses (a native named `"get X"` installed
as an accessor entry under `X`) is the way to get both the property
and the function's name right.

Measured on base `5a58280`: `built-ins/Date` 602 of 610 → 610 of 610
(the eight `toTemporalInstant` files), graded set unchanged at 15,669
of 15,686.
