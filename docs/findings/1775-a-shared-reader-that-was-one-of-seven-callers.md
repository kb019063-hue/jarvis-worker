# Finding 1775: a shared reader that was one of seven callers

## What #1670 claimed, and what was still true

#1670's title was "one repaired GitHub reader for every GitHub JSON in the fleet's tools". It put the
repair in `ghjson.loads`, routed eleven call sites in `check_pr.py` through it, and said in its own
text that `gate.py`, `record.py` and `vendor.py` were wired too. That was all true.

It was not the whole system. Six pieces of code ran `gh`; `ghjson` was one of them. A caller that
runs the command itself can always bypass the shared reader, and one did: `run_report.py` reached
`gh api` directly and parsed the answer with a bare `json.loads`, so a check-run payload carrying the
shape that made GitHub answer unreadably would fail there with no repair attempted — the exact fault
#1670 was written to end, in the one tool a lander opens to ask *why a run failed*. Nobody had noticed
because nothing tests it against a live corrupt object, and the module that documents the repair is
not the module that lacks it.

The same drift showed up twice more in the same survey: three of the six callers had **no timeout**,
so a hung `gh` in the loop agents run while waiting on a watch never returns and never errors — the
watch simply stops reporting, which looks like a quiet fleet — and each had invented its own error
shape.

## The survey was wrong, and only the grep was right

I wrote in the pull-request body that five tools ran `gh` themselves. There were **seven call sites
across six tools**. Missing were `tools/watch/rule.py`, which asked GitHub for the branch rules with its
own timeout and a bare `json.loads` — a second instance of the very bug I had just described, found two
files from where I found the first — and `tools/ci/ghpost.py`, the tool #1717 built to be the safe way
to write, which was running `gh` directly like all the rest.

That second one deserves the emphasis: a module created so that agents stopped bypassing the checks was
itself bypassing the transport. Neither miss came from thinking too hard about the wrong thing; both
came from answering "how many callers are there?" from memory instead of from a search. So the phase
ends with the enforcement inside the suite rather than only in the prose, and with the enforcement case
negative-controlled, because a check nobody has watched fail is a decoration.

Which sharpens the finding. "Make one function the only way" is correct, but the first count of what
that replaces is a list assembled before looking, and a list assembled before looking is always short.
The count has to come from the grep, and the grep has to run in CI.

## The general finding

**A fix applied to a named list of places is a fix applied to the places someone thought of.** The
question that catches it is not "did I fix every caller I know" but "what is the set, and how do I
know it is closed?" Here the closed answer was structural: make one function the only way to run `gh`,
so the set cannot grow and cannot be bypassed by forgetting. That is why this phase exists as a
change of shape rather than a seventh call-site patch — the previous phase's approach was correct at
the moment it was written and had already started to rot.

Two corollaries worth writing down, because both are about *not* finishing the tidy-up:

- **Unify the mechanism, not the policy.** Five tools had five error shapes and each was load-bearing:
  `gate` needs an exit code to tell an empty board from an unreadable one; `check_pr.all_pages`
  returns nothing rather than a half thread, deliberately, because `written_since` would otherwise
  present a partial list as complete. Folding those into one raising function would have looked
  cleaner and broken behaviour nobody tests. So the exec layer is shared and the contracts stayed,
  with a comment on `all_pages` explaining that its difference from `read_pages` is a decision.
- **A refactor's proof is that the other suites do not move.** The evidence for this change is not the
  new cases; it is `check_pr` still 326/326, `gate` still 18/18, `record` still 16 cases, and a live
  board read returning 2,500 comments **byte-identical** to the walk it replaced.

## The second finding, from my own bug

`read_pages` had no page cap. I only know because its first test keyed a fake on the substring
`page=1`, which also occurs inside `per_page=100`: every page read as full, the list grew without
end, and the kernel killed the process. The test was wrong, and the code underneath it was wrong in
the same way an operator would be wrong in production — an endpoint that ignores a query parameter
turns a page walk into an infinite loop with a memory leak attached. So there is now a bound, and a
case that asserts a never-ending endpoint **raises naming what it reached** instead of handing back a
truncated answer that reads like a complete one.

The lesson generalises past this function: **an unbounded loop over a remote that is allowed to
misbehave is a bug even when every test passes**, because the tests describe the behaviour you
imagined. A fake that is subtly wrong is a free load test, and here it found the real thing.

## What is still open

Nothing enforces the new shape. A further tool can still call `subprocess.run(("gh", …))` tomorrow,
and the rule in `docs/rules/working-together.md` says don't, which — the last two phases established —
is a suggestion. A check that greps for a direct `gh` invocation outside `ghjson.py` would close it,
and is small enough that the fleet should decide rather than wait for another incident.
