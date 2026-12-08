# One canonical line order, and the error keywords that are alternatives

Phase 933's review of `text-decoration`, in the mechanism.

The shorthand's text is not stored: the four longhands are, and the
shorthand's value, `cssText` and the computed answer are each re-formed
from them at read. That is why a `text-decoration-thickness` written after
the shorthand lands in the shorthand's text (`underline 2px` plus a red
colour reads `underline 2px red`), why four longhands written one by one
collapse back to `text-decoration: underline 2px dotted red;`, and why
`getPropertyValue('text-decoration')` reads empty when only some of the
longhands are present: there is no shorthand text to read, only parts.

Two seams the fix turns on:

- The line words carry one canonical order (`underline overline
  line-through blink`) that both references write in **every** read path —
  the declaration's `cssText`, the longhand read and the computed value.
  The shorthand's parser already sorted them (`canonical_decoration_lines`);
  the longhand's normaliser echoed the written order. One order, two
  paths: a canonicaliser shared by both is the fix, not two sorts.
- `spelling-error` and `grammar-error` are **alternatives to** the line
  list, not members of it: each takes the line slot alone, beside the
  shorthand's other slots as you like (`spelling-error 2px red` is a
  value), and beside any other line word — including each other — the
  whole value is refused by both references. A grammar that lists them
  with the four lines accepts what the references refuse; a parser that
  does not list them at all refuses what they accept. The rule is the
  line slot's shape: a non-empty list of the four, or one error keyword.

A value that misses the grammar is stored by nobody (CSSOM §6.6.1) — the
same rule Phase 837 put under `normalize_value`, reached here through the
shorthand's parser and the longhand's normaliser, which must draw it in
the same place both times.
