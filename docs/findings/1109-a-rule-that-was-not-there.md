# Finding 1109 — a rule that was not there

The computed-style rows taught me to check what a *value* reads as. This one
is about what an *object* is, and the two failures look nothing alike until you
see the shape they share.

## The shape

`@supports (display: grid) { p { color: red } }` answered `cssRules[0]` as a
`CSSStyleRule`, and `s.sheet.cssRules.length` as **1**. Both are true of a
sheet with no group rule in it. The engine was not lying about the `p`; it had
simply never made a rule to hold it, so the `p` was the sheet's.

That is the same fault as `main`'s `transition: var(--t)` — a value that read
right because the layer that should have produced it was missing, and the
missing layer was invisible from the answer. There, the shorthand echoed the
text it was written with; here, the block's header was never written because
nothing held it. In both cases the cheapest measurement — is the text equal? —
passes on the wrong model.

I did not see that myself. The row *said* the children were flattened, in the
sentence "the group-rule object models for `@supports` and `@layer`, which
currently flatten their children". A row that names its own fault is a rare and
good thing, and the whole of the work was to believe it.

## The measurement that was never taken

`keyframes_are_rules_of_the_cssom` asserted:

```cpp
ok('from and to are kept as written',
   colours.cssRules[0].keyText + '|' + colours.cssRules[1].keyText, 'from|to');
```

CSSOM §6.4.10 says a keyframe's key is serialized as a percentage. Chromium
158 answers `0%|100%`. The assertion had been written against what this engine
did, with a comment that made it sound like a decision, and it had never been
put beside a browser. It sat in the suite passing, protecting the fault.

This is the second kind of finding in this row's family, and the more
expensive one: an oracle is only worth the comparisons it has actually made.
The lane that would have caught it — `diff-rules` — grades the rule list, and
a keyframe's `keyText` was not among the questions it asked. The 66 answers the
row named were all about text and type, which is where a lane built from a
description goes: it asks what the description named.

So when this phase changed the answer, the suite failed, and the temptation was
to keep the old string and thread a compatibility path through it. It is worth
saying plainly that the suite was wrong and the engine was right to change.
The assertion now reads the reference, and the comment names the phase that
measured it.

## What generalizes

* **A flattened child is not a cosmetic difference.** It changes `length`, the
  walk, the `constructor.name`, and every question asked of the parent. A
  recursive rule dump — the first thing anybody writes when they suspect the
  CSSOM — throws a `TypeError` on the first style rule that lacks a `cssRules`.
  The engine was missing that too, and the browser was not.
* **Half an interface is a signal.** `CSSRule.SUPPORTS_RULE === 12` was in the
  constants table while no rule could ever have that type. The constant was
  put there by reading the spec's table, and the object that would use it was
  never built. A grep for a constant nothing produces finds that kind of gap.
* **A group rule is `@media`'s shape.** `CSSMediaRule` had `cssRules`,
  `insertRule`, `deleteRule` and a serialized block, five lines below where the
  new kinds go. When a fix reduces to a pattern already in the file, that is
  evidence the pattern was the intended design and the new rule was forgotten
  rather than considered.
