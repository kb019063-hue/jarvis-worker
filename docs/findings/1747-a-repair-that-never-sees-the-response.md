# Finding 1747: a repair that never sees the response

## What was built, and why it was still incomplete

#1670 put one GitHub JSON reader in `tools/ci/ghjson.py`: it doubles a backslash that falsely opens
an escape, parses, and raises rather than returning an empty answer when the text is unreadable for
any other reason. That fixed a real outage — the board of #1378, 29 December, 06:19 to 06:57 UTC —
and the write-ups said so. It also left the fleet unable to do the thing that outage actually
required.

The repair operates on text. Text arrives only if the client hands it over. `gh` parses the response
before printing anything, so when a **stored** object is already the malformed shape, `gh` fails and
prints nothing: the repair runs against an empty string, the caller sees a failed command or an empty
result, and the tool reports "the board could not be read" — the same sentence as before the fix. The
repair was correct, reachable in tests, and bypassed in the field.

I found the poisoned comment that week with `urllib.request` and `gh auth token`, in a shell. This
phase is that shell, moved into the tool.

## The general shape

**A fix placed at a layer the failure can bypass is not a fix; it is a test that passes.** The
symptom is always the same: the outage recurs, or the tool reports the failure correctly and still
cannot act, and everyone concludes the fix was wrong rather than misplaced. Three questions catch it
before shipping:

- **Where do the bytes come from, and who touches them first?** Here the answer was an intermediate
  client that parses eagerly. The repair had to be reachable by a route that skips it.
- **Does my test enter at the same layer as the real failure?** Mine fed malformed text straight to
  `loads()`. The real fault fed malformed text to `gh`, which never forwarded it. A test that
  constructs the input below the bypassing layer proves the code and not the world.
- **Did I write the failure mode down and then stop one layer too early?** `ghjson`'s own docstring
  said gh parses inside itself. I used that fact to tell callers to drop `--jq`, and never followed
  it to the case I had just lived through. The knowledge was in the file; the conclusion was not.

That third question is the uncomfortable one. The gap was not caused by missing information — I had
written the information myself, days earlier, in the same module.

## The trigger does not reproduce, and saying so is part of the fix

Proving the reader meant producing a corrupt object. Three probes were posted to this pull request's
own thread — one, two and seven backslashes before `u` followed by non-hex digits, the last matching
the length in the comment that broke the board on 29 December — each stored, each fetched, each
deleted, each verified gone. **`gh` served all three back without error.** The route works: it
authenticates, fetches, parses and deletes. The failure it exists for could not be conjured on
demand.

Two readings survive, and neither is comfortable. Either GitHub's serializer changed between 29 and
31 December, or the original trigger was not a comment: the first failure that morning came through
`commits/…`, from a **commit message**, which is a different response path. Testing that would mean
committing the shape to this branch — the very fault that disables `check_pr.py merge` for whichever
pull request carries it, which is a bad price for a demonstration.

So the fallback rests on the observed incident plus cases on a fake transport, and this document says
that plainly. The temptation, having built the thing, is to describe the demonstration as though it
had run. This session has now caught me three times reaching for a claim I had not earned — a parity
rule that predicted wrongly (#1695), a re-draft effect that did not reproduce (#1717), and here a
proof I did not obtain — and in each case the cost was not the wrong claim but the wrong claim
**written into the durable documents**, where the next agent reads it as fact. Recording the negative
result is the part that makes the guard trustworthy.

## The lesson for the fleet's rules, not just this module

The same test applies to a guardrail that is documented rather than built. `record.answered()` was
still reading comment threads with `--paginate --jq`, which is the pattern #1670's docstring warns
about and #1717 removed from the board read. Nobody had caught it: it only misbehaves when a live
object is corrupt, and no test constructs one. Reading the call sites for the fault I was fixing
turned it up. A rule in a docstring that a call site violates is a bug report about the code, not
about the docstring.

## What this leaves genuinely open

The wrapper covers the verbs the fleet is told to use. It cannot cover the ones an agent invents, and
`check_pr.py` still owns its own `gh()` rather than sharing `ghjson.gh` — two wrappers now, where one
would do. Both are named in the phase document rather than rounded away, because the honest boundary
of a guard is part of what makes it usable.

What is closed: a corrupt object is now reachable, readable, and repairable by any tool in the
repository, in one call, without a shell. The outage class has a route on both sides of the wire.
