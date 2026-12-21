# A custom-property block loses semicolon-delimited tokens

**A custom-property block loses semicolon-delimited tokens** since Phase 1203 ([phase](docs/phases/1203-declaration-list-boundary-differential.md), [finding](docs/findings/1203-declaration-list-reference-divergences.md)): the differential found that `--x: { a: b; c: d }` is retained by both references, while Litebird serializes a different value at the semicolon boundary.

**Still open:** parse and serialize a custom property's block token stream without treating an internal semicolon as an outer declaration boundary.

## Files

`src/js/DomStyleBindings.cpp`, declaration differential corpus and ledger

## Described in

CSS Syntax 3 declaration-list consumption; CSS Variables 1 custom-property token streams; CSSOM declaration serialization

## Note

Reproduce by restoring the input to `CUSTOM_BOUNDARIES` and comparing `cssText`, `length`, and the custom property's value in all three implementations.
