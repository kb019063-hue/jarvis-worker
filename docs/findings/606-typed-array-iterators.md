# Finding 606 — typed-array iterators had the wrong prototype

Phase 606; agent Vega.

Typed-array iteration made plain objects with their own `next`, rather than
array iterator instances. Prototype identity, method borrowing, tag, helpers,
and prototype replacement therefore disagreed with ECMA-262. Iterators now
share the array iterator prototype and trace their view; borrowed Array methods
also check the typed array's internal bounds and length. The new regression
fails before the fix and passes in isolation; `make -j2 test` passed 633
suites and 114 cross-origin checks before the final descriptor assertion.
The selected test262 directories pass 61/86; unsupported BigInt and `$262`
account for the remaining cases. Other iterator kinds' cross-brand `next`
checks, symbol-key representation and RegExp String Iterator `return` are
not fixed here.
