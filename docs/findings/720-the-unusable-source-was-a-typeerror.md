# Finding 720 — The unusable source was a TypeError

**Severity:** every one of drawImage's four no-bitmap answers threw the
same exception as a wrong argument, and none of them was one. An `<img>`
whose fetch failed, an element with no `src`, bytes that do not decode, an
`ImageBitmap` that `close()` detached — §4.12.5.1 orders each of them
"return, without drawing anything", and the binding threw `TypeError`
instead. The exception was also a lie about the canvas: a page catching it
would reasonably conclude the *call* was wrong, when the standard's answer
is that the *picture* is not there yet.

**Found while taking the row at its word.** Row 53's "Still open" said a
draw before layout got a `TypeError` "rather than an on-demand fetch", so
the probe asked exactly that: a served PNG, a draw before any layout build.
The draw painted the picture — the on-demand fetch has been in the tree
longer than the row's text — and the TypeError showed up one case over, on
an `<img>` whose URL was a 404. One boolean (`draw_source_from` answered
only "can draw / cannot") was carrying three answers the standard
distinguishes, and every caller inferred the wrong one for the silent
cases: `drawImage` threw, and `createPattern` answered `null` for both
kinds of failure — which the standard agrees with, but only one of.

**The fix is the three-way answer.** `NotASource` throws; `Unusable`
returns without drawing and without the origin-clean step, because the
step is about pixels that were drawn and none were; `Ready` draws. The
subtlety the boolean hid is that the silent case is not a smaller
exception: it is a different *contract*. A thrown `TypeError` says the
program has a bug; the standard's return says the page may ask again later
and get pixels — which, in this engine, it will, because the same call
fetches on demand. That is why the closed bitmap is `Unusable` rather than
`NotASource` even though `close()` makes it impossible to ever draw: the
argument was the right kind of thing, and §4.12.5.1 says what that earns.

**What was deliberately not touched:** `createPattern`'s observable
behavior (its `null` for a not-an-image source predates this and the
standard's own wording for it is a separate question), the canvas-source
branches (a canvas always has a bitmap), and the row's other remaining
item, `OffscreenCanvas` transfer.
