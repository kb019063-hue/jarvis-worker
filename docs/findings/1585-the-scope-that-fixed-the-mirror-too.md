# Finding 1585: The scope that fixed the mirror, and the measurement nobody repeated

Phase 1530 was opened for four test262 tests, all of which called *into* a
frame: the frame's `Function.prototype.apply`, the frame's `[[Construct]]`.
The change it made is one rule in both directions — a call runs in the realm of
the function whose code it is — but only the direction its tests asked for was
ever checked again. The other direction had been measured the day before, on
the unfixed tree, and the number written down was the wrong one.

So a task file said, in the tree, that a page's `JSON.parse` called from a
frame throws the frame's error, and a row of `AGENTS.md` said the same, both
of them stale the moment the scope landed. What made them stale is the same
thing that makes the rule useful: a built-in's steps throw its own realm's
error, and once the call makes the callee's realm current, that is true
wherever the caller stood.

Two smaller lessons, both about tests:

- The suite that held the rule had the mirror check in it once and it was cut,
  because it was written inside `w.eval` and `instanceof` there compares against
  another realm's constructors. A check that cannot be trusted is worth less
  than nothing; a check written where the realm is known — a frame's `Function`
  called from the page — costs a paragraph and holds.
- A check that passes proves nothing on its own. Disabling the one line it is
  supposed to hold and watching it fail costs one rebuild.

Phase [1585](../phases/1585-the-mirror-of-the-call-realm-rule.md) adds the two
checks and the record; the engine needed no change.
