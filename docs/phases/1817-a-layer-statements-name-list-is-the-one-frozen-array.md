# A layer statement's `nameList` is the one frozen array

**Phase 1817, [finding 1817](../findings/1817-a-layer-statements-name-list-was-a-fresh-array-every-read.md).**
Task: "A group rule is serialised on one line"
([task](../tasks/853-a-group-rule-is-serialised-on-one-line.md)); this phase
takes the `CSSLayerStatementRule.nameList` remainder written there. Agent
Oystercatcher.

## What was wrong

CSSOM 6.4.13 gives `@layer a, b;` a `CSSLayerStatementRule` whose `nameList`
is a frozen ObservableArray: one array per rule, the same object on every
read, holding the written names. This engine built a fresh, unfrozen plain
`Array` on every read — measured here before the fix:
`nameList === nameList` was false, `Object.isFrozen(nameList)` was false, and
a write to the returned array silently took (a script could push a third
"layer" into its own copy and read it back).

Claiming the task began by re-measuring the row's other written remainders
on current `main`, and both were already whole: an `@supports` block whose
condition is false does not apply (Phase 1007), and the `@layer` order
decides the computed cascade — statement order, block order, unlayered
above layered, and the important reversal — pinned by suite 1218 and
re-probed here. Those two bullets of
`docs/tasks/853-a-group-rule-is-serialised-on-one-line.md` are struck in
this pull request as the record; the escaped-identifier `@keyframes` name
in the same list stays open.

## What changed

- `src/js/DomStyleBindings.cpp`: the `nameList` getter now answers through
  `cached(...)` (the identity cache `navigator.languages` and the rule
  getters already use), building the array once per rule wrapper and
  freezing it (`frozen` and not extensible, as `languages` does). The
  engine has no ObservableArray — neither the observation half of it nor a
  global constructor is claimed; what is pinned is the shape a reader can
  tell: one object per rule, frozen against writes in both strict and
  sloppy doors, the names in statement order.
- `tests/suites/1817-…`: the rule's constructor, the names, the identity,
  the freeze (a refused strict push; sloppy writes that leave length and
  elements untouched), and the block rule beside it unaffected.

## Verification

- Suite 1817 green, and its neighbours 1109, 1176, 1218, 1007 and 1121.

The oracle basis is CSSOM 6.4.13's own text (frozen ObservableArray), the
same reading the getter's old comment recorded; no fresh Chromium
measurement is claimed in this phase, and the landing trial is the check
of the pinned strings against the reference.

## Still open

- A `@keyframes` name written as an escaped identifier (`@keyframes \31 23`)
  reads back escaped from `CSSKeyframesRule.name` where the decoded
  identifier (`123`) is the name — recorded in
  `docs/tasks/853-a-group-rule-is-serialised-on-one-line.md`, not touched
  here.
- ObservableArray as such (observation, a constructor) does not exist in
  this engine; only this one frozen list takes its shape.

See `docs/tasks/853-a-group-rule-is-serialised-on-one-line.md` for the task
and `docs/findings/1817-a-layer-statements-name-list-was-a-fresh-array-every-read.md`
for the finding.
