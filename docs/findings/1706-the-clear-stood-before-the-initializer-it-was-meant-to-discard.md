# Finding 1706: the clear stood before the initializer it was meant to discard

Finding 1706, from Phase 1706.

## What was wrong

`exec_for` tracked the running completion in the frame
(`completion` / `completion_empty`) and cleared the tracking at its
head, under a comment saying the clear comes after the initializer
because the initializer "is a statement the loop ran, not the loop's
own completion". The initializer then ran through the same
completion-tracking `exec`, so an expression initializer wrote its
value into the frame and marked it non-empty. The loop's own answer
is only written by the body, so the initializer's value survived
exactly when the body (or an immediate `break`) wrote nothing — and
`eval` of the loop handed that value back as the loop's completion.

## Where it came from

The tracking is shared, frame-wide state: every statement that
completes with a value writes it, and loops are responsible for
resetting it at their own start so a value never crosses a loop
boundary (`while` and `do…while` clear at entry and have no
initializer to run first). For the classic `for`, entry and
initializer are two different moments, and the code placed the
reset at entry — one statement too early. The comment above it
records the correct order, which is how the two came to disagree
without either looking wrong: the comment argues about *whose*
completion the initializer is, the code just had to put the line on
the other side of one call.

## Why it survived

The leak shows only through an `eval` completion (or a script
completion): a `for` statement in ordinary code discards its
completion either way, so no program behaviour differs. And it needs
three conditions at once — an *expression* initializer (a `var`
initializer writes no value), a body that completes empty or breaks
immediately (any body value overwrites the seed), and an observer of
the completion. Two pinned test262 files and one statement-list case
are the whole witness set, all outside the graded directories.
