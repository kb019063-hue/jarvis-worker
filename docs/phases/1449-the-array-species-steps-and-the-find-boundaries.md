# Phase 1449: the array species steps and the find boundaries

Follow-through of the failures Phase 1416 left in `built-ins/Array`
([finding 1449](../findings/1449-the-species-steps-skipped-the-cross-realm-question-and-a-proxy-s-target.md)),
under the array row since Phase 129
([task](../tasks/an-array-method-no-longer-copies-its-receiver-since-phase.md)).

Measured against test262 at the claim commit (`625bc86c4660`): **3,072 of
3,083** in `built-ins/Array` passed, 11 failing. The eleven were five
cross-realm species cases (`create-proto-from-ctor-realm-array` in `concat`,
`filter`, `map`, `slice` and `splice`), `fromAsync/this-constructor-operations`,
`splice/property-traps-order-with-species`, `findLast` and `findLastIndex`
`maximum-index`, `splice/create-species-length-exceeding-integer-limit`, and
`toString/non-callable-join-string-tag`. After this phase: **3,082 of 3,083**,
10 gained, 0 lost. The one that remains is the `toString` case, whose first
assertion already held on the before-binary; what it still disagrees on is
measured below and left open with its reason.

## What was wrong

**ArraySpeciesCreate never asked the cross-realm question.** §10.4.2.3 steps
5–6: read `C = Get(originalArray, "constructor")`, and where `C` is a
constructor whose realm differs from the current realm *and* `C` is that
other realm's `%Array%`, `C` becomes `undefined` — the species constructor is
then this realm's `%Array%`, and the other realm's `@@species` is never
read. `array_species_create` asked `species_constructor(original,
array_intrinsic())` instead, which reads `@@species` off whatever
`constructor` was named; the `SameValue` against this realm's `%Array%`
never fires for an other-realm `Array`, so the species constructor ran and
its getter counted. Each of the five cases installs a counting
`@@species` getter on both realms' `Array` and asserts the count stayed 0.

**CreateDataPropertyOrThrow read a proxy's target.** §7.3.3's
CreateDataProperty is `O.[[DefineOwnProperty]](P, desc)` — through the
defineProperty trap for a proxy. `create_data_property_or_throw` checked
`cell->is_array` on the proxy's own cell (a proxy of an array *is* an array
cell here, whose `object_val` is the proxy's cell), wrote the element into
the target's storage, and substituted the target's slot for the trap. Two
things followed: in `splice/property-traps-order-with-species` the trap log
shows `getOwnPropertyDescriptor` polls where the standard names
`defineProperty` steps, and in `fromAsync/this-constructor-operations` the
species result's places were written straight into the proxy target instead
of through its traps — so the `set`/`defineProperty` log the test compares
stayed empty.

**`findLast` past the bound never asked the last place.** Past
`kMaxWalkedIndices` (16 million) `make_find` walks only the places that are
there, in the standard's order, and a predicate that answers truthily first
— which from the end is at index 2^53 − 2 — is never asked the places.
`{length: Number.MAX_VALUE}` has no places, so the predicate was asked
nothing and `maximum-index.js` failed at "predicate invoked once" before the
index was looked at. The fix asks the one place the loop can reach first,
after the places that are there: the last index, whose holes all read
`undefined`, so a predicate answering there answers at the last index
exactly as the loop would reach it; it does not walk the 2^53 holes in
between, and a predicate that answers at no place that is there is asked
once more, there. From the start the first hole is asked once, after the
places before it — the first index the loop would reach that the walk does
not name — and nothing after it.

Two more of the eleven were measured and are not this phase's to change:

- **`splice/create-species-length-exceeding-integer-limit`** hangs on the
  before-binary (20 s, no output, killed). The test itself stops the loop
  with a thrown `StopSplice` on the third define — the slowness is the
  spec-shaped loop over a 2^53 length, not a wrong answer, and Node answers
  it in well under a second because the same loop there is three rounds of
  trap calls. It is the `find` bound's family: length-linear work, waiting
  on VM speed, as the row already says. (With this phase's proxy routing
  the define goes through `define_from_descriptor`'s proxy path; the hang
  measured before remains whatever the route.)
- **`toString/non-callable-join-string-tag`** fails in the full directory
  run on both binaries, first at the proxy assertion: expected
  `"[object Array]"`, measured `"[object Object]"`. The engine's
  `object_tag` (BuiltinsObject.cpp) asks the proxy cell, which carries no
  array class. §20.1.3.6's builtinTag for an Array, however, is an
  internal-slot question — IsArray walks the proxy to the array target.
  The fix belongs in `object_tag`'s Array case, which is outside this
  phase's file and needs its own probe of how many other tags the same
  walk changes (Error, Date, RegExp, Arguments all have the same shape);
  it is recorded as still open below rather than fixed half-way.

## The fix

All in `src/js/BuiltinsArray.cpp`:

- `array_species_create` reads the array's `constructor` once. Where it is
  the `%Array%` of another realm — `function_realm()` of the constructor
  against `find_global("Array")` of that realm, compared by `SameValue` —
  the species constructor is this realm's `%Array%` and no `@@species` is
  read. Otherwise the single `constructor` read feeds the species read
  exactly as `species_constructor` did, without a second `Get`: the two
  get-count tests (`flat/proxy-access-count`,
  `concat/is-concat-spreadable-get-order`) log every `constructor` get and
  caught the first version of this change reading it twice (an intermediate
  build: 9 gained, 3 lost, all three the doubled read).
- `create_data_property_or_throw` sends a proxy through
  `define_from_descriptor` with a full data descriptor — the ordinary
  `[[DefineOwnProperty]]` — so the trap (and its invariants) answers. A
  falsish trap verdict throws the proxy path's own TypeError, as §7.3.3
  step 3 requires.
- `make_find`'s past-the-bound walk asks the last place (from the end), or
  the first hole after the leading places (from the start), once — the
  places the standard's loop reaches first among the missing ones — and
  otherwise asks nothing new.

## Evidence

- test262 `built-ins/Array`, before vs after on the same run:
  3,072 → 3,082 of 3,083, **10 gained, 0 lost** (the five cross-realm cases,
  `fromAsync/this-constructor-operations`,
  `splice/property-traps-order-with-species`, and both `maximum-index`
  cases; the intermediate double-read build lost the three get-count cases
  and this build does not).
- The suite `1449-the-array-species-steps-and-the-find-boundaries.cpp`
  carries each case in engine terms, including the toString probe's scalar
  non-callable-join cases. The proxy-of-array tag case is not pinned there:
  the landing lot of 06:39 UTC on 27 December (run 52070171230) failed this
  suite deterministically at that pin, because a lot-mate's `object_tag`
  work changes the answer to the standard's `[object Array]`; the same lot
  exposed that the suite's cross-realm block had asked for
  `$262.createRealm()`, which the unit harness does not provide, so it had
  thrown a ReferenceError the eval swallowed and tested nothing. The mend
  (merge of `main` `565df8e`, suite rewritten against it) takes the other
  realm from an iframe, as the test262 runner's own `$262.createRealm`
  makes it, lands a throw in the failures list, and leaves the proxy tag
  to the `object_tag` work recorded below.
- `make test`: 1,246 engine suites + 114 cross-origin checks, all passing.

## Still open

- `toString/non-callable-join-string-tag`: `object_tag`'s Array (and
  perhaps Error/Date/RegExp/Arguments) cases for a proxy receiver need the
  IsArray walk; they live in BuiltinsObject.cpp, outside this phase's file.
- `splice/create-species-length-exceeding-integer-limit`: the spec-shaped
  loop over a 2^53 length; waits on VM speed, as the row records for the
  `find` bound.
- The rest of the row's still-open list stands (the copy-shaped methods'
  linear writes, the iterator objects' cost, `pop` unaudited, and the four
  side defects under the row).
