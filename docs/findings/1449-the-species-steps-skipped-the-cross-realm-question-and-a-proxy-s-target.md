# Finding 1449 — The species steps skipped the cross-realm question, and a proxy's target

**Severity:** conformance, not security: a realm's `%Array%` was used as a
species constructor where the standard says it must not be, and a proxy's
`defineProperty` trap was bypassed on the paths that fill a species result.

Phase 1416 left eleven failures in `built-ins/Array` (3,072 of 3,083).
Measured for Phase 1449, ten of them have one shape each in
`src/js/BuiltinsArray.cpp`:

1. `ArraySpeciesCreate` (§10.4.2.3 steps 5–6) never asked whether the
   array's `constructor` is the `%Array%` of another realm. It read
   `@@species` off that constructor instead, so a cross-realm array's
   methods species-created through the other realm's `Array` and ran its
   `@@species` getter. The engine already records each function's realm
   (`function_realm()`), which is the question the step asks.
2. `CreateDataPropertyOrThrow` (§7.3.3) checked `is_array` on a proxy's
   cell and wrote the target's storage directly, so a species constructor
   that handed back `new Proxy(new Array(len), handler)` never saw its
   `defineProperty` trap — the trap log in
   `splice/property-traps-order-with-species` showed descriptor polls
   where define steps belong, and `fromAsync`'s species result was filled
   without asking the proxy at all.
3. `find`/`findLast` past the 16-million `kMaxWalkedIndices` bound walked
   only the places that are there, so a predicate that answers truthily
   first at the maximum index was never asked it: `{length:
   Number.MAX_VALUE}` answered with zero calls where the standard's loop
   answers at index 2^53 − 2 on the first step.

Phase 1449 routes all three through the operations the standard names:
the cross-realm read in `array_species_create` (constructor read once,
`@@species` skipped for an other-realm `%Array%`),
CreateDataPropertyOrThrow through `define_from_descriptor` for a proxy,
and the past-the-bound walk asking the last place (or the first hole)
once. Evidence: test262 `built-ins/Array` 3,072 → 3,082 of 3,083, 10
gained, 0 lost; the intermediate build that read `constructor` twice lost
three get-count cases, which is how the single-read shape was arrived at.
One of the eleven is left open and recorded: `object_tag`'s Array case
for a proxy receiver, in BuiltinsObject.cpp, answers `[object Object]`
where §20.1.3.6's builtinTag walk says `[object Array]` — a different
file, measured and not changed here.
