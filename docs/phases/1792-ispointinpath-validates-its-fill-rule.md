# Phase 1792: `isPointInPath` validates its fill rule

`isPointInPath` ignored unrecognised fill rules and objects convertible to a
rule; a retained HTML context even skipped rule conversion altogether after
its document was discarded. Both the explicit `Path2D` and current-path
overloads now convert coordinates in order, convert the optional rule with
JavaScript ToString, and accept only `nonzero` and `evenodd`. Omitted or
`undefined` rules default to `nonzero`. An invalid value throws `TypeError`;
a conversion callback's exception propagates. Rule conversion happens before
checking document disposal and before non-finite geometry is discarded.
`fill` and `clip` are unchanged.

## Independent check

`WATCH_STATE=/tmp/1792-watch TRY_LOT=build/litebird bash tools/watch/try.sh tests/canvas/1792-hit-test-fill-rule`
compared Chromium 158, the saved main binary in `/tmp/1792-watch/pm/litebird`,
and this build: 145 readings, 104 mended, zero LOST, none still different.
The trial covers HTML and offscreen contexts, live and discarded frames,
both overloads, valid/invalid/boxed/object/Symbol rules, thrown conversions,
conversion order, non-finite coordinates and removal inside a rule callback.
`make suite SUITE=tests/suites/1792-hit-test-fill-rule.cpp` pins the answers.

The earlier Phase 1762 trial mends its 16 invalid-rule readings with zero
LOST, leaving 16 error-realm differences. Phase 1724's 85, Phase 1154's 143,
and Phase 1401's 78 readings have zero losses; Phase 1318 retains its three
known differences among 308 readings, zero LOST. Suites 1762, 1724, 1318,
1169, 426, 443, 499, 941 and 1401 pass individually.

## Still open

Conversion-generated error realms, missing required arguments,
shared-prototype/receiver semantics, other canvas APIs' fill-rule validation,
and other retained-object behavior are not repaired by this change.
