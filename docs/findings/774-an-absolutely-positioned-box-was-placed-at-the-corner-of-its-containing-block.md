# The corner a fallback reached for, and the number the flow had already computed

**Finding 774.** CSS 2.1 §10.6.4 and §10.3.7 place an absolutely positioned box
that states no offset at its **static position** — where the flow would have put
it. This engine placed it at the top-left of its containing block. The fallback
was not an accident of a missing branch; it was the *initialised value* of the
variable that every other branch overwrites:

```cpp
float y = cb.y + d.margin.top + d.border.top + d.padding.top;
if (bs.has_top)       y = cb.y + ... + inset.top;
else if (bs.has_bottom) y = ...;
// no top, no bottom: y is never assigned, and the corner stands
```

Every box that states an offset gets a correct number. Every box that states
none gets the containing block's corner, and the two are the same point only
when the box is first in its containing block.

**Why the corpus passed.** `tests/reference/corpus/abspos-static.html` is named
for this rule and grades 0 disagreements before and after. Its `#a` is the first
child of `#w`, so the flow cursor when `#a` is reached is 0 and `#w`'s padding
box begins at 0. The page pins the rule at the one place where the rule and the
defect agree. **A corpus page can name a rule and still not test it**, by
arranging every box where the right answer and the wrong answer coincide. The
fix is not a better assertion on the same page; it is the pages where the two
answers differ, and there are four kinds of them: a box after content, a box
whose parent has padding, a box whose parent is not the positioned ancestor, and
a box inside a box that is itself out of the flow.

**The number was already computed and discarded.** `layout_block` walks its
children keeping `y_cursor` and `pending_margin`, and drops out-of-flow children
with a bare `continue`. That `continue` is right for the flow and fatal for the
box: it is the only moment at which the cursor is known *while the box is still
among its siblings*, and the pass that places the box runs later, after the
document body has been placed. Nothing carried the number from the first moment
to the second, so the second moment had nothing to use but a corner.

**Three guesses the reference engine corrected.** Each was the obvious thing to
write and each was wrong:

1. *Store the absolute position.* Wrong. A box inside an absolutely positioned
   box is placed by the same pass that lays out that box's children, so the
   parent moves after the record is made, and an absolute value is stale by the
   parent's whole offset. The record has to be relative to the parent's content
   origin, with the origin read back at placement time.
2. *Use the containing block for the horizontal axis too.* Wrong. A positioned
   parent with `padding-left:25px` has its padding box — the containing block —
   starting at its border edge, while the flow would have put the child 25px in.
   The static position is the parent's **content** edge, and the two differ by
   exactly the padding.
3. *Place the border box on the static position.* Wrong. §10.6.4 names the top
   of the **margin** box; a box with `margin-top:5px;border:4px;padding:6px`
   sits 15px below the cursor, not 9px. And because out-of-flow margins collapse
   with nothing (§8.3.1), a pending bottom margin of 17px and an own top margin
   of 9px **add** to 26px — they do not collapse to 17.

**Measured.** The reference corpus went from 165 graded boxes to 180 with the
absolute-positioning page growing from 4 boxes to 19, and every one of them
agrees with Chromium 158 exactly, with no slack asked for. The whole corpus is
30 pages, 180 boxes, 0 disagree — unchanged from before the fix, which is what
says the change reached nothing it should not have. `make test` is 787 suites
passing. Five reftest pairs moved from disagreeing to agreeing
(`css-backgrounds/background-origin-002`, `-003`, `-004`, `-005`, `-007`) and
none that agreed before has moved; the ledger's rule that a paid debt is deleted
the same day is why those five lines are gone.

**What the fix does not reach, and why that is the right place to stop.** It is
gated on a recorded value, so a box whose parent never ran `layout_block` over
it — a flex or grid container, an inline formatting context — keeps `-1` and
keeps the old behaviour. That is deliberate: a fallback that names a corner is a
guess, and this change only claims the boxes it has a measured answer for. Two
defects the probes found beside it are left named rather than fixed, because
neither is this row's: the user-agent sheet gives `p { margin: 8px 0 }` where
the standard and Chromium give `1em` (which is why the task's own repro is still
15px out, and a plain `<div style="margin-top:16px">` in the same place is
exact), and an absolutely positioned box with `width:auto` is given the whole
containing block instead of shrinking to fit — a defect `left:0` does not hide,
so it is a sizing rule and not a positioning one.

**The rule it leaves.** *A fallback that names a corner is a guess about a place
the flow already knows. When a pass skips a box, it should say where the box
would have been, because the pass that places it runs later and cannot ask
again.*