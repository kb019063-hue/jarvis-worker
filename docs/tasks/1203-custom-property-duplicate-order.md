# A repeated custom property is serialized out of order

**A repeated custom property is serialized out of order** since Phase 1203 ([phase](docs/phases/1203-declaration-list-boundary-differential.md), [finding](docs/findings/1203-declaration-list-reference-divergences.md)): for `--x: red; color: var(--x); --x: blue`, both references serialize `color` before `--x`, while Litebird emits `--x` before `color`.

**Still open:** preserve the CSSOM declaration ordering expected when a later declaration replaces a custom property that appeared before an intervening declaration.

## Files

`src/js/DomStyleBindings.cpp`, declaration differential corpus and ledger

## Described in

CSSOM §6.2 declaration serialization; CSS Variables 1 custom-property declarations

## Note

Reproduce by restoring the input to `CUSTOM_BOUNDARIES` and comparing serialized `cssText` and declaration order across both references and Litebird.
