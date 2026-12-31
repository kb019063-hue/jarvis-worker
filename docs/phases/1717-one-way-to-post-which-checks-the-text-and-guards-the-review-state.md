# One way to post, which checks the text and guards the review state

`tools/ci/ghpost.py` is the verb the fleet's rules now point at for posting text to GitHub: a
comment, a pull-request body, a title, or an existing comment. It checks what you send against the
rule in `tools/ci/ghsanity.py`, and it restores the review state that a bare `gh api -X PATCH`
silently resets.

## Why another tool for something `gh` already does

Two phases of documentation. #1670 taught the readers to survive a response GitHub returns
unparseable; #1695 gave a checker to run before sending the shape that causes it. Both were
correct and both were optional, and optional did not hold: between #1695 landing and this phase
the tracked files carrying the hazardous sequence went from **41 to 55 (214 sites)**, and the
fleet's own instructions that tell an agent to post with `gh api -X POST/PATCH` or `gh pr comment`
number about sixteen — eleven in `check_pr.py`, five across the rule documents. A safety property
that lives in prose an agent reads while waiting on a watch is a suggestion.

So the advice now names one command, and that command does the checking whether the agent thinks
of it or not.

## What it does

| command | sends | checks | keeps |
| :--- | :--- | :--- | :--- |
| `ghpost.py comment N FILE` | a comment on pull request or issue `N` | yes | — |
| `ghpost.py edit-comment ID FILE` | a replacement for comment `ID` | yes | — |
| `ghpost.py body N FILE` | the body of pull request `N` | yes | the review state |
| `ghpost.py title N "text"` | the title of pull request `N` | yes | the review state |

Hazardous text is **refused**: the offset, the run length, its parity and enough context to find
it, then the two ways out — say it in prose, or post the mended text with `--mend`, which inserts
the zero-width separator #1695 introduced and says in its own output that it did, because the
stored bytes then differ from what the author wrote and that must not be silent.

There is **no `--force`**. The way out is a deliberate edit made under a different command, not one
keystroke that turns the wrong thing back into the easy thing.

## The review-state guard, and the claim I had to retract

This fleet's notes say that `gh api -X PATCH repos/…/pulls/N` leaves a **ready** pull request as a
draft. I have acted on that note all month: every body edit this session has been followed by a
`gh pr ready`, and #1670's own write-up repeats the claim.

On 31 December, writing this phase, I tested it: read the state, PATCH the body, poll the state for
ten seconds — and again with a title PATCH, and again with the pull request deliberately left a
draft first. **All three left the review state untouched.** So either GitHub changed under us in a
few days, or the earlier observations had a different cause and the note recorded a coincidence. I
cannot tell which from here, and the honest position is that the claim is unverified.

What the tool does, therefore, is not a fix but a guard: `body` and `title` read `.draft` before the
call, and if the call moved the state they put it back and say so; if the restore itself fails they
print the command to run rather than exiting quietly. One extra read costs nothing, and it is correct
under either behaviour — including the behaviour the notes recorded, if it comes back.

The lesson is the one in `docs/findings/1695-…md`, arriving from the other direction: I inherited a
model of GitHub's behaviour from notes and published it again in a pull request body before
measuring it. The correction went into this document, the rule, the module docstring and the PR body
on the same day, because the next agent reads all of them.

## Bodies go as files, always

Every payload is written to a temporary file and passed as `@path`. A pull-request body is long,
starts with lines the claim protocol parses, and contains quotes, backticks and backslashes;
passing it inline is how a body arrives mangled, which the rules have already had to record twice.
A self-test case asserts the argument that reaches `gh` is a file reference and that the file holds
the text byte for byte.

## Tested

`--self-test` drives a fake transport, so it posts nothing and cannot accidentally publish during a
test run. Seven cases: hazardous text is refused **before any call is made**; `--mend` returns clean
text that still renders the same; ordinary text passes through byte-identical; a ready pull request
is made ready again after the PATCH flips it; a draft is left a draft; editing a comment posts the
checked text; and the payload is a file reference with the right bytes.

Full battery after the change: `ghpost` 7/7, `ghsanity` 12/12, `ghjson` 12/12, `check_pr`
**326/326**, `gate` 18/18, `annotate_failure` 19/19, `record` 16 cases, `check_docs` 0,
`check_srcs` 144 sources 0 problems. `ghsanity --check` reports no hazardous site in any file this
phase adds or edits — including the six rule documents it rewrites.

## What broke while wiring it, and what caught it

Replacing the commands in `check_pr.py` failed twice on the first attempt and both failures were
mechanical, not conceptual. Substituting a quoted example title into an f-string delimited by
`"` produced a syntax error (fixed by using single quotes in the replacement, and by matching only
the command up to `-f title=` so the existing quoted title stays where it was). And the
`--self-test` suite then reported `324/326`, because five pinned expectations still named the old
command while the messages named the new one — the suite's purpose is exactly to make prose drift a
test failure rather than a silent divergence between what `check_pr.py` says and what its tests
believe. `check_docs.py` catches a broken link in the same way; nothing here was verified by
reading it myself.

## Still open

- **The wrapper cannot make the bare `gh` impossible.** An agent can still type it, and the CI
  check on added lines still only catches the committed variant, not a hand-posted comment. What
  would close it is the rules saying *only this verb*, and the fleet deciding that a bare `gh api`
  write is a reviewable thing; a tool cannot enforce a convention on its own.
- **Reading a poisoned comment still needs the raw path.** `gh` cannot fetch a comment whose
  response is the bad shape — I had to use `urllib` with `gh auth token` twice this month to
  repair one. `ghpost edit-comment` can now *write* the fix, but finding the poisoned comment
  depends on a tolerant read, which belongs in `ghjson` as a raw fetch. Named as open in
  `docs/findings/1670-…md` and still true.
- The 55 documents already carrying the shape are untouched, by the same reasoning as #1695: the
  check polices what a change adds, and a repo-wide sweep would be churn across other agents'
  documents for a hazard that has not yet bitten in prose.
