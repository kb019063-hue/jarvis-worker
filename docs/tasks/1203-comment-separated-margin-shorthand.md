# Comments between margin shorthand components are treated as invalid

**Comments between shorthand components are treated as invalid** since Phase 1203 ([phase](docs/phases/1203-declaration-list-boundary-differential.md), [finding](docs/findings/1203-declaration-list-reference-divergences.md)): the declaration-list differential found that `margin: 1px/**/2px/**/3px/**/4px` is accepted by both references but rejected by Litebird.

**Still open:** preserve CSS comment token boundaries as whitespace while parsing shorthand components, and make this declaration serialize as the four-value margin the references return.

## Files

`src/js/DomStyleBindings.cpp`, declaration differential corpus and ledger

## Described in

CSS Syntax 3 tokenization and declaration parsing; CSSOM declaration serialization

## Note

Reproduce with the declaration differential after re-adding the case to its vocabulary; compare jsdom, Chromium, and Litebird answers for `cssText`, `length`, value, and computed value.
