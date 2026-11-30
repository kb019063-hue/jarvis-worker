# Finding 632 — the shortcut that was assignment

Phase 632. Status: **fixed.**

## 1. Two verbs, one call site

The generic descriptor path had one shortcut for a "plain" array index —
attributes asked for exactly the ones a dense element carries — and that
shortcut called `set_property`. Every other part of `define_parsed_descriptor`
defines; this one line assigned. The difference is invisible until the
receiver is an array whose prototype chain carries a setter for the index
(or until integrity levels are in play), and Phase 617 hit its edge while
fixing JSON's reviver and left the shortcut open rather than claim a general
repair. The fix is the boring one: the shortcut now calls the array's
validated own-index writer, the same function the Array methods and the JSON
path use, with the caller's throwing mode.

## 2. The half the writer could not take

Delegation stopped being boring one case in: the writer refuses *every*
definition on a sealed or frozen element — right for its callers, whose
descriptors ask full-true attributes, and wrong for `defineProperty`, which
per §10.1.6.3 allows a value change on a non-configurable **writable**
element (a sealed array's places are; a frozen array's are not) and the
same-value no-change even when it does not. Node's answers, probed: a sealed
index takes `{value: 6}` and refuses `{configurable: true, …}`; a frozen
index takes `{value: 5}` (SameValue) and refuses `{value: 6}`. So the
integrity-protected half is validated in the shortcut and stored with the
writer's tail's three lines, with a comment naming why it is not in the
writer: the two callers ask different questions about the same element.

The same case exposed a second assumption: the shortcut's `plain_attributes`
derives "keep" from an element's attributes — true, true, true — and a
sealed element's `configurable` is false. An ask of `true` there *looks*
like keep and is a change. Anything that derives one attribute from another
(including from what an element usually carries) inherits every exception.

## 3. What a suite catches that a probe does not

The first cut stored nothing when the descriptor had no `value` — the old
shortcut's behavior, kept deliberately — and the suite's partial-defaults
check caught the writer doing the opposite: a missing field on an existing
element means "keep" (§7.3.7 step 3's defaults apply to *new* properties),
and the writer's unconditional store would have turned
`defineProperty(arr, '0', {enumerable: true})` into a clobber. The probe
that found the rerouting never exercised it; the suite's sixth shape did.
