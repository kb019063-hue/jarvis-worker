# Finding 1082 — an absent tail index stopped a sealed length

Sealed arrays could not reduce their length even where only holes lay above
the new end. A failed shrink also left the old length, instead of stopping
just after its last non-configurable own index. The two length-write paths now
find that boundary for dense and mapped indices and correctly apply the
partial result; reflective failure returns false and bit cleanup does not
walk a sparse array's logical length.

The focused suite `make -j2 suite SUITE=tests/suites/1082-sealed-array-length.cpp`
passes. A 2,000-answer Chromium/Node trial goes from 271 differences to zero,
none lost; three further independent trials also lose none. See
[phase 1082](../phases/1082-sealed-array-length.md). Other array-method and
sparse-length behaviour remains open.
