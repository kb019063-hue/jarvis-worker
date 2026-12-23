# Finding 1345: the dash setter kept a captured context

## Wrong

`setLineDash` was a legacy own closure per context: it set its captured
context whatever the receiver, checked neither brand nor arity, silently
ignored non-array iterables (Set, typed arrays, generators) and coerced
Symbol/BigInt instead of throwing, read true arrays through the engine
iterator instead of Blink's direct length/index reads, and stored finite
overflow as infinity. Phase 1139 moved `getLineDash` to the prototypes and
left this setter, its sequence conversion and its overflow admission open.

## Change

[Phase 1345](../phases/1345-both-contexts-set-line-dashes.md) puts one shared
receiver-checked `setLineDash` on both context prototypes. Brand then arity
are checked before conversion; the argument converts as Blink's
`sequence<unrestricted double>` converter: true arrays by direct length/index
reads with length re-read per item, other objects by the manual iterator
protocol with no `return()` close ever. Items take ToNumber with the number
hint; conversion errors carry the operation realm's traced TypeError
prototype, authored exceptions propagate, and every failure retains the
previous dash. Validation at double level silently abandons non-finite or
negative lists; accepted values narrow to float saturating at FLT_MAX. Unlike
the path operations, there is no document-lifetime rejection.

## Evidence

`PYTHONPATH=build/python python3 tests/canvas/check_1345.py --main MAIN_BINARY
--candidate build/litebird` reports 270 readings, 192 mended, 0 LOST and 0
wrong. Phase 1139's page mends its two `numeric 11` overflow readings and
keeps only `off snapshot survives reset` wrong. The C++ suite is
`make -j2 suite SUITE=tests/suites/1345-both-contexts-set-line-dashes.cpp`.

## Open

`lineDashOffset` semantics, the missing offscreen `reset`, and other canvas
members remain open, so the
[task](../tasks/the-canvas-interfaces-keep-their-members-on-the-object.md)
stays open.
