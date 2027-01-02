# Finding 1814 — re-landing what the revert took back

## What was wrong

Phase 1636 landed unbounded PES spanning at 04:33 UTC on
30 December 2026, inside the watch's 04:13 lot. The lot broke main's
sanitizer run for an unrelated reason (a heap-use-after-free in
suite 1516), so at 12:28 Junco reverted the lot's watch merge
(#1691) whole — and every piece in the lot rode back out, #1636
included. GitHub still shows #1636 MERGED; its merge commit is an
ancestor of main; its code was not in the tree. Finding 1699
recorded the shape of the trap and graded the tree that is: the
oracle carries the refusal main actually makes, with the spanning
grading deferred to the re-land.

The re-land is not a copy, and treating it as one is its own trap.
The base moved under the recovered code in every place the refusal
had been recorded since: suite 1591 and suite 1699 each asserted the
refusal as an expected outcome; the manifest carried a 23-byte
refusal fixture; the verifier's independent PS parser had copied
the engine's refusal sentence into its own error text; the
generator built the refusal fixture; and the media element's PS
branch assumed every payload was one contiguous slice, which a
spanning sample is not. Each of those surfaces had to flip on its
own reasoning — the suites to the sample facts, the fixture to a
spanning stream graded three ways, the independent parser to the
specification's framing (pack boundaries are the segment ends,
§2.5), the element to a named refusal for the one payload shape it
cannot hand over contiguously.

## What the differential taught

- **Recover from the pull-request ref, and audit the diff hunk by
  hunk.** `refs/pull/1636/head` still holds the tree as authored.
  Against today's parser the recovered diff was exactly ten hunks —
  the shared pack-header routine and the segment scan — because the
  spanning had been purely additive and bounded packets were never
  touched. That audit is what makes "port, don't reimplement" safe:
  any hunk that is not spanning would have been base drift wearing
  the recovery's clothes.
- **A deferred grading is a debt only if it is written where the
  next piece must read it.** Phase 1699's phase file named the
  absence and the moment it would be paid ("the spanning grading
  joins the manifest when #1636 re-lands"); that sentence is the
  work order this piece executed. Had it lived only in the revert
  commit's shadow, the refusal fixture would have graded main's
  refusal forever, correctly and uselessly.
- **An independent parser that copies the engine's error sentences
  is not independent.** The verifier's PS parser shared wording
  with `MpegPsContainer.cpp` down to whole sentences, refusal
  included — so when the engine was wrong-by-design (refusing a
  well-formed packet), the "independent" arm agreed by construction.
  The spanning arm now implements the framing from ISO/IEC 13818-1
  §2.4.3.6/§2.5 in its own code; where it and the engine disagree
  next, at least one of them is arguing with the specification
  rather than with a copy of the other.
- **MERGED is a statement about a commit, not about the tree**
  (finding 1699, second verse). A lot that lands as one tree is
  reverted as one tree, and the re-land's duty is to re-verify on
  today's base everything the original verification touched —
  here, the two suites that had grown refusal assertions over the
  wound, and the element's payload-slice assumption the original
  piece never had to confront because the element wiring (#1711)
  landed after it.
