# Finding 1699 — the merged tree is not the tree

## What was wrong

This piece was designed against Phase 1636's semantics — an
unbounded PES packet is one sample across its packs — because
pull request #1636 read **MERGED**, landed 04:33 UTC on 30 December
2026, with its merge commit present in main's history. The probe's
first draft printed `Sample.unbounded` and did not compile: on the
base this piece branched from, `MpegPsContainer` has no such field,
its header still says "Bounded as written", and its parser still
refuses a length-0 PES Unsupported. The #1636 suite file does not
exist in the tree either.

What happened between: #1636 merged inside the watch's 04:13 UTC
lot, which reached main as watch pull request #1691. The lot broke
main's own sanitizer run — a heap-use-after-free in suite 1516,
nothing to do with #1636 — and at 12:28 UTC Junco reverted #1691 to
mend main, restoring the tree of `74a938c`, the commit before the
lot. A lot that lands as one tree is reverted as one tree, and
every piece in it rode back out, #1636 included. GitHub still
shows #1636 MERGED — the merge commit is real and is an ancestor
of main — but the revert commit after it restored the older tree,
so the code is not in the tree a new branch checks out.

## What the differential taught

- **MERGED is a statement about a commit, not about the tree.**
  When new work bases its expectations on a just-landed piece,
  grep the tree for the symbol (as this piece's first compile did,
  by accident) rather than trusting the pull request's state —
  especially for pieces that landed inside a watch lot, where one
  mend can take back seventeen merges at once.
- **Grade the tree that is, and say so.** The cheap fixes were
  wrong in opposite directions: re-implementing #1636 under this
  piece's number would have collided with its planned re-land by
  the watch's bisecting split, and waiting for the re-land would
  have left the program stream ungraded indefinitely. The oracle
  instead records the refusal main actually makes today — the
  unbounded PES is a refusal fixture, with its reason — and the
  phase file names the re-land as the moment the spanning grading
  joins the manifest. An oracle that grades the tree that is stays
  true through the re-land either way: the probe's shape does not
  change when the parser learns to span.
- **A revert's blast radius is the lot, not the fault.** The
  sanitizer failure was suite 1516's; the mend cost seventeen
  unrelated merges their tree presence. That is the watch's own
  reason to split the lot on the way back in, and it is recorded
  here only because this piece stood downstream of it.
