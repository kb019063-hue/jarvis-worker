# Finding 1094 — three refusals that named the wrong thing, or nothing

Found measuring `delete` against Node v22.22.3 while doing 1073, and fixed in
Phase 1094. Lander's trial of 1073 named the families this leaves:
`Cannot define property 5, object is not extensible` (24 lines) and the
delete-of-`[object ...]` family (8+6+5); the `delete` operator's own naming
was already right, so only the array helpers were in that family. All three have the same root: a refusal sentence that names an
object was written where the name was close at hand but not the same rule.

## 1. A string primitive's characters were not refused

`delete 'ab'[0]` under `'use strict'` answered `true` here; V8 throws
`Cannot delete property '0' of [object String]`. §10.4.3 gives a String
object's characters `configurable: false`, and a *primitive* string reads
through the same descriptors — `Object.getOwnPropertyDescriptor('ab','0')`
is `{value: 'a', writable: false, enumerable: true, configurable: false}` in
both engines. The write half of the engine knew: `is_wrapped_string_index`
refuses `'ab'[0] = 'x'` and refuses the same thing for a wrapper. The delete
half asked a cell, and a primitive has none, so it reached the bottom of
`JsValue::delete_property` and returned `true`.

**How it was found.** Not by a page — by a probe pair that asks the same
question of a primitive and of its wrapper. The two answered differently,
and the standard says they cannot.

## 2. An array helper's delete named "object"

`Object.seal([1,2]).pop()` threw `Cannot delete property '1' of object`; V8
says `… of [object Array]`. `DeletePropertyOrThrow` (`BuiltinsArray.cpp`) is
one function and it hard-coded the word. The fault is invisible in the
operator: `delete a[1]` under `'use strict'` already said `[object Array]`,
because `JsEval.cpp` had its own naming function. Two roads, one name — and
only one of them was right. This is the cost of a second implementation of a
rule: the bug is not that either is wrong, it is that they can differ.

## 3. "past a read only length" is not a sentence any engine says

`Object.defineProperty(a, '5', …)` on an array with a read-only `length`
said `Cannot define property past a read only length`. Chromium, Firefox and
Node all say `Cannot define property 5, object is not extensible`: it is the
non-extensible sentence, and it names the index. The old text described the
*rule* ("past a read only length") rather than the *failure*, which is the
tell — a sentence written from the code rather than from the browser.

## The lesson

1073's fix was right and incomplete in a way that is easy to repeat: it
unified the sentences of `[[Set]]` and left `[[Delete]]` alone, because
`[[Delete]]` already "had a rule". A second implementation of a naming rule
is a latent disagreement, not a convenience. When a phase says it has made
one rule, grep for the older copy before believing it.
