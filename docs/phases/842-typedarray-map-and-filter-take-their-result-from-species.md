# `%TypedArray%.prototype.map` and `filter` take their result from `@@species`

**Phase 842, finding 842.** `map` (§23.2.3.20) and `filter` (§23.2.3.11) make
their result with TypedArraySpeciesCreate (§23.2.4.1): the receiver's
SpeciesConstructor, with the intrinsic of the receiver's element type as the
default, then the construction and checks that `from` makes. The engine copied
the values into a view with the receiver's prototype, so `@@species` was never
read:

```
class S extends Uint8Array {}     // both engines: S, by prototype
a.constructor = {}; a.constructor[Symbol.species] = getter
a.map(f)                          // Node: the getter runs once; engine: never
a.constructor[Symbol.species] = Float64Array
a.map(x => x + 0.5)               // Node: Float64Array; engine: Int8Array
```

Only the subclass case happened to work, by accident, because the prototype was
the receiver's. The 32 `map` and `filter` cases this phase gains are the ones that
failed on it.

## The change

`src/js/TypedArray.cpp`:

- The realm now records each of the nine concrete constructors (`ctor_cells`),
  so the default for an element type is known.
- `typed_array_species_create` is `SpeciesConstructor(O, default)` (the engine's
  `species_constructor`) followed by the create-and-check of `from`.
- `map` validates, reads the length, checks the callback, makes the result
  with the length, then for each index reads the element, calls the mapper, and
  stores the value into the result as it is produced (§23.2.3.20 steps 7 to 9).
- `filter` collects the kept values as before, then makes the result with the
  count of them and stores them (§23.2.3.11).

## What it measures

| Scope | Before | After |
|---|---|---|
| `built-ins/TypedArray/prototype/map` | 28 of 85 | 43 of 85 |
| `built-ins/TypedArray/prototype/filter` | 26 of 87 | 43 of 87 |
| `built-ins/TypedArray` | 739 of 1,453 | 771 of 1,453 |
| whole suite (`built-ins language annexB`) | 37,958 | 37,990 |

A per-test diff against a base binary built from the committed `TypedArray.cpp`
on the same tree shows **32 gained and 0 lost**: 15 in `map` and 17 in `filter`.

Most of what remains in those two directories is BigInt, `$262`, and
SharedArrayBuffer, which are out of scope. `slice` and `subarray` also take
their result from the species constructor by the standard, and they fail the
same way; they are a later phase, because their arguments differ.

## Checked against Node

Seventeen probes, covering the default and subclass results, the species
getter's call count and order, a species of another element type, a species
that returns a non-view or a short view, an undefined species, a non-object or
non-constructor species, and a mapper that shrinks the result's buffer. Output
identical to Node v22.

The suite is `tests/suites/842-typedarray-map-and-filter-take-their-result-from-species.cpp`.
