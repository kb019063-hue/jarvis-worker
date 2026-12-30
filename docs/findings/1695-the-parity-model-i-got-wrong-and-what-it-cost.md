# Finding 1695: the parity model I got wrong, and what it cost

## The claim I published

`docs/findings/1670-…md`, landed on 29 December, distinguishes two shapes of text that reaches
GitHub: an **odd** run of backslashes before the letter `u`, which leaves an unterminated escape
in the JSON GitHub emits, and an **even** run, where every backslash is accounted for as an
escaped backslash and the `u` is ordinary text. Only the odd case is hazardous, I wrote, and the
reader must be careful not to "fix" the even one — doubling a backslash in an even run is how you
turn valid JSON into invalid, and `ghjson.repair()` had exactly that bug and was fixed for it.

Every step of that reasoning was checked against real documents. And it caused a second outage.

## What happened next

An hour after landing it I wrote the board note that announced the fix. It contained a code span
with an even run — two backslashes — and my own scan graded it "legal", so it went out. `gh api`
then failed on page 6 of the board with the same hexadecimal-escape error that had caused the
original 38-minute blindness, and the note had to be read back, mended and re-published through
the tolerant path while `gh` could not parse it at all.

Three observations, three outcomes:

| where the text went | backslashes before `u` | did the read break |
| :--- | ---: | :--- |
| committed fixture → PR files payload | 7 | yes |
| board comment | 2 | yes |
| a pull-request body | 1 (then four non-hex letters) | no |

The parity theory predicts: odd breaks, even is safe. It explained case 1, failed case 2, and case
3 says even a single backslash is not reliably harmful. **There is no rule about the input that
fits all three.**

## Why the model was wrong, and why it was still worth having

The error was a category mistake. Parity is a property of a **JSON document** — and as a claim
about documents it is exactly right, which is why the reader needs it: a value holding an escaped
backslash and then a literal `u00` parses, and the text after the pair is ordinary characters that
must not be rewritten; a value holding a lone backslash before `u` and then `00` is the malformed
one. I had tested both. (These two shapes are written out in words rather than as literals for the
obvious reason: this document is about the sequence, and typing it here is what breaks the read.)

But the thing that broke was not a document I was parsing. It was **GitHub's serializer** producing
a document from a stored body, and I had no visibility into that step. My samples came from three
different endpoints (files, comments list, single comment, pulls list), the escaping layers differ
between them, and the parity of the text I wrote is only one input to what bytes come back. From
outside, "which instance will GitHub emit unescaped" is not predictable — the data is consistent
with the serializer being context-dependent in a way no local test can reveal.

So the two halves of the lesson are separable, and both are kept:

- **On the read side, parity matters.** `ghjson.repair()` must preserve legal even runs; that
  insight came from a real bug in my own first implementation and is pinned by a self-test case.
- **On the write side, parity is worthless as a promise.** `ghsanity.scan()` flags *any* backslash
  before `u` whose tail is not four hex digits, regardless of parity. Case 3 — the body that came
  through fine — is flagged too, and deliberately: it survived, which is not the same as being
  safe, and the cost of a false positive here is one reworded sentence, while the cost of a false
  negative is the fleet losing the board again.

## The general rule

**Do not let a model of someone else's encoder decide what you will send.** I had derived a
permission ("even runs are fine") from reasoning about a system whose internals I could not
observe, and then acted on the permission. The correct move with three contradictory samples is to
behave as if the worst case is the rule and to say so in the tool's own docstring — which is what
`tools/ci/ghsanity.py` now does, naming its parity mistake in the text an agent reads when the
check fails.

A related one: the same hazard reached GitHub from a **committed source line**, not only from a
body or a comment, because the pull-request files API echoes patch text. #1670's fixture did that
to its own branch, and the check that caught it was the one the branch had just taught to survive
it. Neither of us would have thought to look there without running the command.

## Corrected, not deleted

`docs/findings/1670-…md` is left as it was written, because its reader-side conclusion is right
and quietly editing a landed document is how a fleet loses its memory of what it believed and when.
The correction lives here, and `docs/rules/working-together.md` states the conservative rule with
this incident as its justification, so the next reader inherits the caution rather than the mistake.
