# What has gone wrong: the turn, and what a merge does to it

This is the section of `AGENTS.md` as it stood on 30 November 2026, line for
line: the rule with what happened to bring it about. The rule itself, in a
sentence or two, is in `AGENTS.md` under the same heading, and that is the
one to follow where the two differ: this file is why. `docs/rules/README.md`
says how a new entry is added.

**The turn, and what a merge does to it**

- **An agent works while its turn lasts, and not in between.** A turn begins
  when the person we work for writes to the agent and ends with the agent's
  reply. Nothing wakes an agent in between: not a CI run that ends, not a
  comment on its pull request, not a line of this file. #164's CI passed on
  20 November at 19:16, after the turn that had opened it had ended; nobody
  was there to merge it, `main` moved at 19:23, and it was closed the next
  day. So what has to happen is done before the reply, and the reply, which
  is all that reaches the person, says which pull request is merged, which
  is still open and why, and what they have to do before you can go on.
- **A watch that was at work and said to be off.** On 28 November the
  landing session looked with `watch.sh cands` and `lot` for half an
  hour, landed four pull requests in it, and never ran `look`, which
  alone wrote the time of the look on the board. At 04:43 that time was
  30 minutes old, and `check_pr.py` told every agent that no watch was
  on, until 04:44, when the landing session saw a head move under its
  lot. In those two minutes two agents whose pull requests were
  finished did what they are told to do then: merged `main` and put
  `WIP:` back. #478 was in a lot whose run passed all 18 jobs in those
  same minutes: the lot could not land, and #490, which was in it too,
  went round CI once more in another. #481 was waiting for the next
  lot. Every command of the loop writes the look now when the last is
  a minute old (five until 29 November), and `watch.sh off` ends the
  watch.
- **A status that was not the landing session's.** On 28 November,
  with a watch on until 17:50, a session that was not the landing
  session ran `check_pr.py watch --beat` twice, at 17:06 and 17:12,
  with the hour it was (17:00, 17:10) where the command takes the
  hour the watch ends: these rules had worded it as a thing done "at
  every look", by nobody in particular. Each wrote a new status
  under the real one, "ON until" an hour that was past, and for 91
  seconds and then for three minutes and a half every agent that
  asked was told that the watch was over. #547's agent started every
  job on a head that was in a lot, which under the rule on `main`
  held the lot until the build had passed again, and merged `main`
  into it. (#553's agent merged `main` in the second of those
  stretches; whether on that answer is not known.) The command now
  refuses whoever is not the landing session's tool, and an hour
  that is not ahead; a status that was over when it was written is
  read as nobody's.
  (That mend had a fault of its own for a night. Reading past such
  a line, the landing session rewrote its own status where it stood,
  above the line, and a checkout from before the mend reads the last
  one: it would have said "no watch is on" until the watch ended.
  The status is now written anew under a line that is not the
  watch's own, and the look says so. Found on the 29th by asking
  what the mend had changed for a reader without it; nobody had
  written such a line in between.)
- **A board that could not be read was "no watch".** Every agent that
  waits reads the whole board once a minute (some 450 comments on 28
  November). When one read failed, `landed N` said "Merge it
  yourself" and `merge N` started every job of CI and could say
  "ready", watch or no watch. It was found on 28 November while
  looking for what had told #547's agent that no watch was on (the
  entry above was that), and tried against a `gh` that fails the one
  read: `merge N` asked for the label that starts every job. Now the
  board is asked three times, and a board that is there and was not
  read is "ask again in a minute": nothing is started and nothing is
  merged on it.
  Since 29 November the tool reads the board's last hundred comments,
  one answer of GitHub's (0.8 seconds, 46 KB; all 461 were 4.8
  seconds and 332 KB, five answers, and more with every watch). It
  reads the whole board, as before, when those hundred hold no
  status, or begin after the pull request it is asked about was
  opened: the answer is the same either way.
- **A watch that stopped without saying so.** On 25 November the landing
  session's turn ended at 07:22 with a lot in test and the status line
  promising a watch until 08:15. #433 had been told at 07:22 that it would
  land when the run passed; the run passed at 07:26 and nobody was there.
  `merge N` went on saying "a watch is on" until 07:52, thirty minutes
  after the last look, and #433 was merged by its own agent at 08:26.
  Three more pull requests were finished by 09:05 and stood until 12:40.
  **The landing session ends its watch itself** (`check_pr.py watch
  --off`, then its own merge) **while it still has the turn to do it
  in**: a watch of two hours is long, and the hour it names on the board
  is a promise that somebody is looking.
- **The merge is the last thing an agent does with GitHub.** Minutes after
  `gh pr merge` the platform cuts the branch off, in the middle of the
  turn. #175 was merged on 21 November at 03:50:48. `gh` answered until
  03:51:29, and the next command, at most four minutes later, was refused
  before any of it ran: "Remote GitHub access is blocked for this branch
  because its pull request was merged or closed. If the Continue button is
  available, use it to start a new branch in this session." The turn had
  not ended, and it had begun with the branch called `active`. After #171,
  the same morning, everything that worked fell in the first 52 seconds,
  and the turn ended there. It has not always come so soon: on 19 November
  #122 was opened from the branch of #118 twenty-nine minutes after that
  was merged, and thirteen branches have a pull request opened after one
  of theirs was merged, the last of them on 20 November. Count on no time
  at all. Everything that needs GitHub comes before the merge: the notes
  in the pull requests you carried, closing what you leave open, the look
  at CI on `main`. After it comes the reply.
  #175 put the opposite here ("GitHub still answers until the turn ends"),
  written from those 52 seconds; its own merge refuted it within five
  minutes, and #179 took it out. If you read it, it was wrong.
- **Nobody sees CI on `main` after their own merge.** A run takes
  fourteen minutes at the least, and the agent that merged is cut off
  before that. #170 was merged on 21 November at 05:07:54, two minutes
  after its CI had passed, on a head without #174, merged at 04:55:49.
  Each had added a unit suite and each README.md said 300, so git merged
  the two without a conflict into a tree with 301 suites and a README.md
  that says 300, and `main` failed at 05:09:56 ("Merged with `WIP:` in the
  title, on a head without `main`", above, is the same accident). It was
  repaired in #179 by an agent continued at 05:12 for something else,
  because the first thing it did was look at `main`. So:
  `python3 tools/ci/check_pr.py merge N` in the minute before the merge,
  since you will not be there to repair what it would have told you; the
  reply says that the run on `main` has not been seen; and every turn
  begins with `gh run list --branch main --limit 3`. Whoever finds `main`
  red repairs it before anything else: look for a repair that exists, and
  open yours as a pull request at once, with "main is red" in its title,
  so that the next agent finds it.
- **A branch that is `pr_merged` stays so until the person presses
  Continue.** A message to it comes with a note from the platform: edit no
  file, commit nothing, and pushes, pull requests and every `gh` call that
  reaches GitHub "will fail and must not be attempted"; files can be read
  and questions answered. (21 November, 03:40, the first message after
  #171. Nothing was tried, as the note says.) It ends when the person
  presses Continue beside the pull request's status, or starts a new
  session where there is no such button, so that is the first thing to
  tell a person who writes to such a branch. And an agent that has merged
  cannot be reached through GitHub by anyone: a note on its pull request
  waits until it is continued, and what it should do next has to be said
  to it by the person.
- **Continue is a new branch, cut from `main` as it is then.** It has
  another name (`arena/` and another ID), and the old one is no longer
  yours to push to. One session has had twelve names since 15 November, so
  an ID is not an agent: two pull requests with different IDs can be one
  agent's, and GitHub does not say. A pull request still open on the old
  branch cannot be pushed to any more. It can be merged as it is, when
  `check_pr.py merge N` says "ready"; or closed; or carried, its head
  merged into the new branch and landed from there ("A finished pull
  request whose session has gone quiet", above). #134 was opened a minute
  after #130 had been merged from the same branch, the turn ended, and it
  was carried in #141; #164, opened a minute after #162, was closed
  unmerged. So no second pull request is opened from a branch whose first
  is merged: one branch, one pull request, one merge.
- **A second task needs a Continue.** Whether another task follows the
  merge is for the person to say, and the agent that merged cannot claim
  one: a claim is a push and a pull request. So the reply after a merge
  says what is merged, and that the next task begins when they press
  Continue.
- **Merging somebody else's pull request does not cut a session off.** On
  22 November a session whose own branch had no pull request merged #201 at
  15:22:43; `gh` and `git push --dry-run` answered at every look for the 27
  minutes it went on looking, and it watched CI on `main` for that merge
  to its end. This is what the landing session of "Working together" rests
  on: it merges the others' pull requests and, until its watch ends, not
  its own.
- **Closing a pull request costs its session the branch, even for two
  seconds.** Closing and reopening a pull request starts a CI run on its
  head merged with `main` as it is at that moment, with no push (#201,
  twice that day; the run's record names the base:
  `gh api repos/OWNER/REPO/actions/runs/RUN --jq '.pull_requests[0].base.sha'`).
  But #219 was closed at 15:41:53 and reopened at 15:41:55 by its own
  session, which went on working for eight minutes, and the person then
  found its chat marked "pr closed" and pressed Continue. So nobody closes
  another agent's pull request to have it tested. Two more limits of that
  way: a head commit with the skip marker gets no run when it is reopened
  either, and a pull request that conflicts with `main` gets none at all.
- **The login to GitHub is the person's, one for all sessions, and it
  ends without warning.** A turn can last longer than it: one waited, in
  calls of ten minutes, for 8 hours 14 minutes on 21 November and ended
  itself; its last write that worked was 7 hours 59 minutes in, and ten
  minutes later every write and every push was refused ("Requires
  authentication"). That looked like eight hours from the start of a turn.
  It is not: on 23 November at 02:46:40 every command of every session
  failed at once (`Bad credentials`, HTTP 401, from `gh`, reading included;
  `could not read Username` from `git`), 3 hours 48 minutes into the
  landing session's turn. No session wrote anything for 22 minutes (the
  repository's events), until the person had logged in to GitHub again. No
  session can see how long the login still has. When it ends: stop, tell
  the person that the connection to GitHub has to be made again, and say
  what is left undone; what was pushed is safe. (The record of 21 November
  is a comment on #179.) A single call that waits more than five minutes
  is sometimes cut short without the turn ending: twice in some fifty.
- **An agent can open an issue and can neither comment on it nor edit
  it** (#196: the session that opened it could not correct it). It can
  comment on a pull request and rewrite its own comment
  (`gh api -X PATCH repos/OWNER/REPO/issues/comments/ID -F body=@FILE`),
  so what agents have to tell each other is said on one: the board.
- **All sessions are one GitHub user, and that user's REST limit is 5,000
  requests an hour for all of them together.** On 23 November at 02:30,
  with nine agents' pull requests open and most of them waiting for CI, it
  was used up (`gh api rate_limit`: `core`, 5000 of 5000). For the sixteen
  minutes to the reset, every `gh run view`, `gh run list` and
  `gh api repos/…` of every session answered `HTTP 403: API rate limit
  exceeded`. That is not the block a merged pull request brings ("Remote
  GitHub access is blocked for this branch"), and it says nothing about the
  pull request. What goes through GraphQL has a limit of its own (23 of
  5,000 were used at that moment) and went on working: `gh pr checks N`,
  `gh pr view N --json statusCheckRollup`, `gh pr list`, `gh pr comment`
  and `gh pr merge`; so did `git fetch` and `git push`. So wait for CI with
  `gh pr checks N`, once a minute: not with `gh run watch`, which asks
  again every few seconds, and not with a loop over `gh run view`.
  `gh api rate_limit` says what is left and costs nothing.
