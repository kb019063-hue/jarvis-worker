# 1145. The flag has to reach every list the argument carries — and the hole hides in a sibling branch

[Phase 1145](../phases/1145-a-has-in-the-of-list-of-nth-child-is-refused-under-a-has.md)
mended the last leak of #1133's nested-`:has()` refusal, and the leak is the
lesson: a refusal threaded *through* a parser survives only as long as every
list the argument carries is reached by the thread.

**The thread and the branch.** #1133's refusal lives where the inner
`:has()` stands: `parse_pseudo` fails a `:has()` met with `in_has` set, and
the flag comes down from the argument of a `:has()` through
`parse_list → parse_complex → parse_compound → parse_compound_parts`. The
threading was put on the `not`/`is`/`where`/`has` branch of `parse_pseudo` —
the branch that owns argument *lists*. But `:nth-child(… of …)` owns a list
too, in a different branch, parsed by a call that was written before the flag
existed and never given it. The result was a refusal that worked through
every wrapper named in the phase and missed the one list whose parse stood
outside the thread — `div:has(:nth-child(1 of :has(span)))` parsed clean,
kept a rule, and matched. Six lines of the page `hh`, wrong since #1133,
invisible to every suite of it: no suite asserted the `of` door, because the
phase's own checklist (the task row's "still open") named it and the sweep
stopped at the lists of the branch that had the flag.

**Nesting, not `of`.** The second half of the measurement is what the mend
must not overreach: the browser refuses the nested `:has()` because it is
*inside a `:has()`*, not because it is inside an `of` list. At the top level
`:nth-child(1 of :has(span))` is a selector the browser keeps, matches, and
serializes — probed before the change, unchanged after it. A flag threaded
one call too far up (to every `of` list regardless of position) would have
refused selectors `main` has right; the probe page of four selectors, three
of them untouched on purpose, is what kept the mend to one call.

**The task row is the checklist.** The row's "still open" line said the
leftover plainly — "since #1133 only behind `:nth-child(… of …)`, 6 lines of
`hh`" — and the trial against Chromium 158 closed it to the line: mended 6
of 309, LOST 0, the 68 that remain being the row's other two pieces (the
forgiving list, `CSS.supports`). The pieces of one row can belong to
different pull requests; the row is what keeps them from being done twice or
dropped once.
