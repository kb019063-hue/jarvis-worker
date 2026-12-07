# Closed at the end is not closed with the arguments

`parse_func_call` refused every function whose text did not end in `)`. That
one line is where Phase 847's 44 open-function answers died, and it is a
useful shape to keep in view: **a consumer that refuses unbalanced text is
not the same consumer that mis-parses balanced text**, so a diagnosis that
says "the tokeniser does not close functions" has to name the file the answer
actually travels through. The task row named `CssParser.cpp`; the
style-attribute path never enters `CssParser`, and the refusal was in
`Color.cpp`. The row's Files column is a hypothesis; the lane's answers are
the evidence.

Three things this phase measured that the row asked for before claiming:

**The other ends of a list already agreed.** `width: calc(` is dropped by
all three implementations, `background: url(` becomes `url("")` in all three.
The corpus's five malformed texts are not one shape after all: only the color
functions were refused here and accepted there. A fix that closed *every*
function at EOF would have moved answers that were right.

**Closed is not the same as valid.** `color: min(`, `color: var(` and
`color: clamp(` arrive at the same consumer now, and all three references
still refuse them as colors — a function name that is not a color function
with an argument list that is not color arguments is dropped whether or not
the parenthesis balances. The fix widens the *shape* accepted, not the
*vocabulary*: everything after the `(` becomes the argument list, and the
argument parser still says no.

**Closing was the half the serialiser did not need.** The task's note warned
that a fix which only closes the function may move an answer without making
it right, because the references write `rgb(1, 2, 3)` with spaces. The
canonical writer already existed; `rgb(1,2,3` and `rgb(1, 2, 3)` are the same
`CssColor` once they parse. When an engine has a canonical serialiser, the
parse and the print are separate defects, and only one of them was here.

The general line: refuse at the boundary you can defend (a `)` that closes
early with junk after it is still junk), accept at the boundary the spec
closes (EOF), and let the value parser be the one that decides what the
arguments mean.
