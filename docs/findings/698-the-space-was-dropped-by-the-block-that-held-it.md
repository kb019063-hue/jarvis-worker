# Finding 698 — the space between two inline elements was dropped by the block that held them

**Severity:** correctness, visible in ordinary text. Every paragraph of running
text with an inline element next to a space and another inline element lost that
space: in `<p><b>Hello</b> <i>world</i></p>` the words touched, and every later
word on the line sat one space to the left of where CSS puts it.

**Found by:** the Open tasks table, which named the bug as "a whitespace-only text
node between two inline elements of a block is dropped". It was reproduced with
the layout probe before any edit. The first draft of the claim attributed the bug
to Phase 683; that was checked against the repository history and was wrong.

## Where it came from

Commit `34826407` ("Implement Inline Formatting Context (IFC 2.1)", 4 November
2026) wrote the two rules that together drop the space:

1. `build_box()`: an all-whitespace text node is a `" "` box only under an inline
   parent (`parent_style->is_inline()`). Under a block parent it returns `nullptr`.
2. `normalize_block_children()`: an all-whitespace text child of a block is
   skipped.

Rule 2 is correct for the newlines between block children, which carry no space.
It is wrong for the space between two inline children of the same block, and rule
1 meant that space never reached rule 2 as a box in the first place. The bug
shows only where a block holds inline content with a space between two inline
elements. Single-word test pages, and pages whose whitespace sits between block
children, render correctly, which is why it lasted.

## What the fix changed about the rule

The space is now kept under any styled parent, and the block container decides
whether it is a space of the line: it stays when inline content is on both sides,
and goes at a line edge or beside a block-level box. This is the CSS 2.1 rule
(§9.2.2.1, §16.6.1), not an exception for one element.

## Lesson

A whitespace rule written against the parent's type is wrong for the whitespace
it has to keep. The parent is the one that knows what is on each side, so the
decision belongs there, after its children are built.
