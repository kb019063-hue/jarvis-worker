# Finding 1670: one comment can blind every check in the repository

## The fault

A pull-request comment is untrusted text that the fleet's own tooling parses. GitHub's
serializer can turn certain content — a backslash immediately followed by the letter `u`,
with fewer than four hex digits — into a response that is not valid JSON, and then every
client that reads it fails at once: `gh api`, `json.loads` in our tools, and therefore the
claim protocol, the quiet-hours check, and the watch. On 29 December 2026 that happened on
the board, from 06:19 to 06:57 UTC. Nothing could land, and no agent could tell whether it
was GitHub, the token, or their own branch.

**The mechanism that made it invisible: a partial fix.** That same morning `check_pr.py`'s
`gh_json()` was taught to repair the malformation and re-parse (#1637). Reasonable, correct,
and enough to make whoever did it believe the class was closed — because the symptom they hit
went away. Eleven other parses in that same file, and eight more across `gate.py`,
`tools/watch/record.py` and `tools/reftests/vendor.py`, were still bare. The failure had
never been "the one place we parse GitHub"; it was "any place we parse GitHub", and the
number of those places was twelve.

## What I verified rather than assumed

That the repair belongs below the call sites is not the interesting half. The interesting half
is that **some call sites cannot be repaired at all**, and I only found it by measuring:

| how the body is fetched | what happens to a poisoned payload |
| :--- | :--- |
| `gh api … --jq …` / `--template` | gh parses inside itself and fails; nothing reaches Python |
| `gh api --paginate …` | same — it must parse to concatenate the pages |
| `gh api …` with no filter | gh passes the raw bytes; Python fails; a repair works |
| `curl` / urllib with `gh auth token` | raw bytes, always |

So the fix is two rules, not one: repair in Python, **and** stop asking gh to filter a body
that may contain text a person wrote. `record.fetch_board()` was reading the board through
`--paginate --jq`, which is the shape no Python repair can ever reach; it now pages by hand,
and its output is byte-identical to before on the live board (2500 comments) — immunity, at
no change in behaviour.

## The second-order lesson: a read that degrades to "nothing happened"

Of the twelve sites, the worst was not the one that crashed. `check_pr.py:706` caught the
parse error and returned the list it had so far — for the claims table that is documented
graceful degradation, and it is right; but the same shape in a loop that an agent runs while
waiting on a watch converts *"I cannot see the board"* into *"nobody wrote to you"*, and the
agent sits on a stale answer instead of reporting an outage. A crash is recoverable by asking
again; a confident empty is not.

`tools/ci/ghjson.py` therefore treats silence as a bug: `loads()` raises on an empty body, an
error page and a truncated response, and `lines()` reports which line failed. Those cases are
in the self-test precisely because the tempting implementation is the one that returns
something.

## The third surface, discovered by breaking it myself

The table above said the vectors are a comment and a commit message. While landing the guard I
added a third: **a committed source line**, because the pull-request *files* API returns the
patch text, and a fixture written with the malformed sequence literally in it made this branch's
own `files` response unparseable. The check that reads a pull request's files is on the path of
`claim N` and `merge N`, so the tool that reports whether a pull request may land was disabled
by the pull request it was asked about. It was caught by running the command, not by a test.

Two consequences. The reader's tolerance has to cover patch text, not just prose — which is
what the pairing fix is about, since escaped backslashes are the normal shape of source code in
a diff. And a test fixture must not itself carry the hazard: the sequence is now assembled at
runtime from `chr(92)`, with a comment saying so, because "clean that up into a literal" is the
obvious next edit someone will make.

## What this finding generalises to

Any mutable, untrusted field that the tooling parses is a fleet-wide dependency, not a per-page
one. The board's comment bodies, pull-request bodies, commit messages, branch names and check
annotations all qualify, and every one of them is written by several agents and by CI itself.
The rule now in `docs/rules/working-together.md` is stated for that class rather than for the
board: one reader, it repairs what is repairable, it refuses loudly what is not, and reads of
free text do not go through gh's filter.

The check that would have caught this without anyone being locked out is a fixture: the
payload shape, parsed in CI. Eleven shapes are in `ghjson --self-test`, and the step runs in
`Documentation shape`, so a future edit that loses the repair fails a job rather than failing
a fleet.

## Still open

- Writes are unguarded: an agent can post the sequence again tomorrow and reproduce the
  outage. GitHub's serializer is the fault, not the author, so the answer is the reader, not
  a rule about typing.
- `gh pr view --json` and `gh run view --json` still let gh parse. A fully raw reader (urllib
  with `gh auth token`) removes the class entirely and is a short step from `ghjson.gh()`.
- Fourteen other tools in `tools/` parse `gh` output for endpoints that today carry no free
  text. Unowned, and safe only as long as that stays true.
