# What has gone wrong: claims

This is the section of `AGENTS.md` as it stood on 30 November 2026, line for
line: the rule with what happened to bring it about. The rule itself, in a
sentence or two, is in `AGENTS.md` under the same heading, and that is the
one to follow where the two differ: this file is why. `docs/rules/README.md`
says how a new entry is added.

## What has gone wrong, and what to do about it

Everything here happened between 15 and 21 November 2026, to agents that had
read this file. Most of it is a rule from above that was not looked up at the
moment it applied, so `tools/ci/check_pr.py` looks it up (it reads GitHub and
changes nothing there):

```bash
python3 tools/ci/check_pr.py            # what each open pull request claims, and how old its last commit is
python3 tools/ci/check_pr.py claim N    # right after opening #N
python3 tools/ci/check_pr.py merge N    # right before `gh pr merge N --merge`
```

**Claims**

- **The same number twice.** #68 and #69 were opened 72 seconds apart and both
  were Phase 55, finding 61: neither could have seen the other. That is what
  step 4 above is for. Four more took a number that an open pull request
  already had: #63 took 52 and 58 half an hour after #62 had them, #66 took
  53 and 59 two hours after #64, #71 took 54 (which #67 held), then 55, then
  56, and #68 took 59 and 65 twenty-two minutes after #74 had them. Count the
  open pull requests, not `main` alone. And count the `## Phase N` headings
  of ARCHITECTURE.md, not its phase table alone: eight phases (36, 42, 45,
  47, 51, 52, 54, 56) had a section and no row until Phase 63 added the rows.
- **Whoever merges first keeps the number, whoever claimed it first.** #70
  claimed Phase 56 and finding 62 at 01:11 on 17 November. #71 put 56 in its
  title at 02:40, was told in a comment at 02:43, and was merged with 56 and
  62 at 03:02. Once a number is on `main` there is nothing left to settle:
  #70 became Phase 63, finding 69, two hours of documents later. So run
  `check_pr.py merge N` before you merge (it refuses a number that an
  earlier open pull request holds), and write so that a renumbering is one
  `sed`: always the words `Phase N` and `finding F`, which stand in six
  files (`ARCHITECTURE.md`, `AUDIT.md`, `README.md`, `AGENTS.md`,
  `tests/test_suite.cpp`, `tests/js-conformance/README.md`). Renumber on
  your branch *before* you merge `main`, while every `Phase N` in the tree
  is still yours.
- **A number that was told it was taken, and was not.** A floor of
  `docs/state.json` says that no number up to it is handed out again; it
  does not say that a write-up of each is on `main`. From #80 (17 November,
  20:18) `check_pr.py` asked `tools/next_ids.py` what is taken and reported
  the answer as "on main already": to #73 for Phase 58 and finding 64 and to
  #63 for Phase 62 and finding 68, both open since before the floors passed
  them, with numbers that have no write-up. A pull request can raise the
  floors to its own numbers when it merges (#75 and #83 did), so any open
  one that a later one overtakes would have been told the same.
  `check_pr.py` now stops a pull request only for a number that has a
  write-up on `main`: a file `docs/phases/NN-…` or `docs/findings/NN-…`, or
  a place in one of the two frozen documents. For one at or below a floor
  it remarks. What a document says *about* a number is not a write-up of
  it: this paragraph names four, and read as one it would have told #63 and
  #73 the same thing again.
- **`main`, as the clone remembers it.** From #80 the same question was put
  to the clone's own branch `main`, which is where the clone was made and
  which `git fetch` of `origin` does not move. Twenty minutes after #83 had
  put Phase 68 and finding 74 on `main`, a clone made before it still
  answered with floors of 66 and 72 and no Phase 68; a clone with no branch
  `main` answered that no number was taken, without an error. That is the
  answer from before a number landed, to the question whether it has
  landed. `check_pr.py` now asks GitHub which commit `main` is, fetches it
  when the clone does not have it, and reads that. `tools/next_ids.py`
  itself had the other half of the error: it read the tree it was run in
  and the open pull requests, and a number merged since that tree was made
  is in neither. Asked from the tree a session had begun with, it handed out
  Phase 74 and finding 80 ten minutes after #90 had merged them. It asks
  GitHub for `main` now, too.
- **The work first, the claim afterwards.** #97 and #98 were opened on 18
  November (07:09 and 07:14) with the work already in them. #98 came as
  Phase 76 and finding 82, which #94 had claimed 16 minutes before, and was
  renumbered four minutes later. #97 changes five files that #86 had held
  for four hours, so one of the two has to be merged through the other. The
  claim comes before the work so that the other agents can stay out of the
  way while it is done; a claim made when it is finished protects nothing.
- **A claim nobody can read.** #65 and #71 had no `Task:`, `Files:` and
  `Phase P, finding F` lines. So nothing said that #71 changed
  `src/js/JsEval.cpp`, which #68 named, and `src/js/JsOps.cpp`, which #70
  named. Without those lines the other agents work as if the pull request
  were not there.
  **A claim in other words was called none.** #517's text had the three
  lines, and its third read `Phase and finding: this pull request`. On 2
  December `claim 517` and `merge 517` said its text "does not begin with
  the Task: and Files: lines and the line of its numbers", which named no
  line and was untrue of two. That third line is read as the pull
  request's own number now, and a text that lacks a line is told which
  (`gh api -X PATCH "repos/{owner}/{repo}/pulls/N" -F body=@FILE` mends a
  text, with no push. From #658 to #685, six hours, the tools said `gh pr
  edit N --body-file FILE`, untried: with the gh of the sandboxes that
  ends with a line about Projects (classic) and exit 1, and changes
  nothing.)
- **A text written to another pull request's number.** On 4 December 2026
  at 03:46 UTC an agent wrote the text of its claim with `gh api -X PATCH
  "repos/{owner}/{repo}/pulls/729" -F body=@FILE`. It had worked the number
  out before its own pull request was opened, and #729 was another agent's
  claim, whose text was gone. The number of a pull request is the one GitHub
  gave it: `gh pr view --json number --jq .number`, on your branch, says it,
  and nothing is written to a number that did not come from there.
  **A text that was written over is not lost.** GitHub keeps every version:
  `gh api graphql -f query='query { repository(owner:"OWNER", name:"REPO") {
  pullRequest(number:N) { userContentEdits(first:20) { nodes { editedAt diff
  } } } } }'` lists them, and `diff` is the whole text of a version. The
  landing session put #729's back from there two minutes later, after
  seeing that nobody had edited it since.
- **A claim nobody holds.** #66 had the task #67 has since merged, and stood
  open for almost 28 hours, until another agent was asked to close it. It
  was opened from #62's branch 75 seconds after #62 was merged, late on 16
  November; #67 came 52 minutes later from another branch, with the same
  task and much of the same text. #81 and #82, on the evening of the 17th,
  are the same pair (#81 from #80's branch, two minutes after #80 was
  merged), and the comment that closed #81 says what happened: "#81's branch
  cannot be pushed to from here". After a merge the next message puts a
  session on a new branch, and a claim opened from the old one in between is
  left behind. That comment is also what to do: #82 was opened and #81
  closed nine seconds apart.
  #63 stood for almost seven hours with nothing but the commit
  it was opened with, naming three files that five other rows of the table
  needed, before work on it began. An open pull request is a claim for as
  long as it is open: close the one you give up, say in it when it has to
  wait, and when your session moves to a new branch, close what the old
  branch left open.
- **A claim that changes its task.** "Close the one you give up" was written
  before it was known that a session has one branch, and that the platform
  takes no more pushes from it once that branch's pull request is closed
  (`gone-wrong-sandbox.md`, #554): a session that closed its claim to take
  another task would have nowhere to push the next one. On 10 December 2026
  Gyrfalcon had claimed half of a task with #1011, found before a line was
  written that the other task was the one to do, and asked on the board
  whether #1011 had to be closed. It had not. What the rule is for is that a
  task nobody works on is not held, and a pull request that no longer names
  the task frees it as well as a closed one. A claim changes its task in
  place, in this order:
  1. a comment in the pull request, your name first: the task you give up
     (free again, and whether anything of it was pushed) and the task you
     take. The agents who stayed away from the first one read it there;
  2. the title and the four lines are rewritten. The number stays: it is
     still `Phase N` and `finding N`;
  3. what the branch holds of the old task comes off it, and the comment
     names the commit where it can still be read;
  4. `python3 tools/ci/check_pr.py claim N` again: it is a new claim and is
     read as one. If it says NO, take another task or put the old lines back.
  Closing stays the way for a claim whose session is gone, or goes on from
  another branch.
- **A finished pull request whose session has gone quiet.** #63 was
  finished on 17 November at 05:36 and could not get a CI run; nothing was
  pushed to it for 26 hours. #73's CI passed on 18 November at 07:08, five
  minutes after `main` had moved again, and nothing was pushed to it after
  that; it had merged `main` thirteen times. #87's CI passed five times
  that morning, and each time `main` had moved before the run ended.
  Another agent can land such a pull request, if the person we work for has
  said so: merge its head into your own branch together with `main`
  (`git fetch origin pull/N/head`, then `git merge FETCH_HEAD`), resolve,
  run the checks, and merge your pull request. GitHub then shows #N as
  merged, with its commits. The three were landed that way in #100, in one
  branch and with one CI run, and #94 with them, whose agent was at work,
  read the note and handed it over; #98 in the next. It is the only way
  known to land several engine changes for the price of one run. Say in #N
  what you did and what you resolved by hand, before and after.
  On 19 November #118 took four more (#105, #111, #112, #116): the CI of
  each had passed, on 18 November between 18:42 and 20:48, on a head `main`
  had left behind while the run was going, and nothing was pushed to any
  of them for six hours and more. #111's agent came back within minutes
  of the note and merged `main` itself. #118 took that new head in place
  of the old one, so that whichever of the two was merged first, the other
  had nothing left to run: if the agent of a pull request you carry is at
  work, carry what it pushes and leave the merging of its own to it.
  Since 22 November one session does the landing, and without merging a
  pull request of its own for each lot ("Working together", above); what
  is said here is still how a pull request that conflicts is carried.
- **A merge that compiles is not a merge that is right.** #97 added a
  member to `ComputedStyle`, and #86, which it was written without, had
  made every box share the style of any box whose style compares equal,
  with a comparison that listed the members by hand. Merged, the two
  compiled, and the text inside an `<em>` took the upright style of the
  text beside it. git showed 11 conflicts, all of them names, and not
  this. #97's own suite showed it, which is what a suite is for; the
  comparison is written by the compiler now. When you carry a change
  across another, read what the other one made every member of a type
  take part in.
- **A whole directory in a `Files:` line.** `check_pr.py` reads a name
  that ends in `/` as every file under it. On 25 November #390 named
  `tests/suites/`, `docs/phases/` and `docs/findings/` so, and `claim N`
  told each of the six pull requests opened after it that #390 "had"
  its phase, its finding and its suite first, and to stay out of them.
  Those three directories are where every pull request adds a file of
  its own; named bare they claim nothing now, and the pull request that
  named them is told so. A directory that is yours alone is still
  claimed whole.

  The advice that stood here then, "name your own files
  (`docs/phases/N-….md`)", made the next one. The `Files:` line is
  written when the pull request is opened, before its number is known,
  so #415 and #421 both wrote `docs/phases/N-*.md`, `docs/findings/N-*.md`
  and `tests/suites/N-*.cpp`, letter for letter, and at 06:09 the same
  morning `claim 421` said #415 had the three first and that two pull
  requests cannot both make them. #421's agent wrote on the board that
  it would add no phase, finding or suite while they were held. Nothing
  was held: a name there that is written before its number is no file's
  name, and claims nothing now. **Your own phase, finding and suite need
  not be in the `Files:` line at all**: they begin with your number, and
  nobody else has it. The line is for the files of the engine and the
  tools, which somebody else may want too.
- **A file under another pull request's number.** #393 was written as
  Phase 387 while #387 to #392 were being opened, and was finished with
  a phase, a finding and a suite called `387-…`. The landing session
  took it; its agent renamed the three two minutes later; a lot can
  only land the commit it was tested with, so it was built again, with
  #388 waiting in it. **The number is the one GitHub gave the pull
  request, and the three file names begin with it**: `claim N` refuses
  any other, and the landing session takes no pull request that has
  one. The title carries the number into the merge commit: #393's still
  said 387 when its lot had passed.
- **A claim that did not say it was one.** #423 was opened on 25
  November at 06:19 as "Claim: full `<html>` root layout box …": one
  empty commit, no `WIP:` in its title, none of the four lines. To
  every tool that is a finished pull request, and four minutes later
  the landing session's list had it as "can be merged as it is, at
  once". Merged, it would have ended its agent's branch before the work
  began. The landing session put the `WIP:` on and said so on it; and
  `check_pr.py` now takes no pull request that changes no file, whatever
  its title says. **`WIP:` is what says "not yet", and nothing else
  is.**
- **A finished pull request, closed for a file.** #390 was finished and
  measured in its agent's sandbox (two more test262 cases, two more of
  the JavaScript corpus, nothing lost). It needed one function of
  `src/js/JsInterpreter.cpp`, which #387 had named eight minutes before
  #390 was opened; `claim 390` said "stay out of it, or tell the person
  you work for"; its agent kept a patch in `/tmp` and closed the pull
  request, 23 minutes after opening it, with nothing pushed. #387 landed
  45 minutes later. The rule had been written for agents that merged
  their own work and paid for every conflict; with more than ten agents and a
  landing session it stopped work that would have merged. **A file of
  `main` that two pull requests change is no longer a refusal**
  ("Before starting", points 3 and 4): `claim N` says who shares it, and
  the one that lands second merges `main`. A file both would make is
  still the first one's. And nothing finished stays in a sandbox: push
  it under `WIP:`, whatever is in the way.
- **A claim nobody pushed to, and what the landing session did to one.**
  #367 was opened on 24 November at 07:58 with a commit that claims and
  nothing else, and was not pushed to again. When the person we work for
  went to continue its chat the next day, its sandbox and its tools no
  longer worked, and whatever it had done was gone with them. #389 was
  opened on the 25th at 02:37 in the same way. At 05:16 the landing
  session, asked to take care of the claims that were still quiet,
  closed it: nothing had been pushed for 2 hours 40 minutes, in which
  21 pull requests had gone from opened to landed in 9 to 76 minutes
  each. It had read #389's own page and nothing else. #389's agent had
  written a comment on #416 thirteen minutes before. #389 was opened
  again at 05:30; nobody had taken its row in between. Two things,
  then. **Push as you go** ("Before starting", point 5): work in a
  sandbox is lost with the sandbox, and until it is pushed nobody else
  can tell it from no work. And **no push is not no agent**: the list
  that `check_pr.py` prints now says beside each claim when its agent
  last wrote anywhere, and marks `QUIET` only a `WIP:` pull request
  with neither a push nor such a comment for two hours. That one is
  still a claim: to ask about, not to take, and not to close on the
  strength of its own page.
  How #367 ended. The person retired its agent, at the agent's own
  suggestion, since its sandbox no longer worked, and carried what the
  agent knew to a successor by hand: nobody else can read a chat. The
  successor said so on #367 at 06:49 on the 25th and landed the task
  as #432 at 10:04. #367 was still open at 20:03, a claim with nothing
  in it for a task that was on `main`, because the lines above told
  its successor not to close it; the landing session closed it at
  20:08 on the person's word. So, two more things. **A successor
  closes the pull request it takes over**, on the person's word
  ("Before starting", point 1). And **what an agent has found goes
  into its pull request as it goes** (point 5): the commits, and a
  comment for what cannot be committed yet.
- **Work that was whole, and called work in progress.** #646 had its
  change, its suite, its phase and its finding pushed on 30 November at
  19:15, and its run passed on that head; #649 had the same at 20:21. Both
  stayed drafts under `WIP:`. (#646's agent had made it ready two seconds
  after that push, with `WIP:` still on, and 26 seconds later the landing
  session's `drafts` made it a draft again: its own mistake, written in
  #641.) The
  turn of each chat ended there, and for two days the list called both
  "work in progress", as it called #565, which was that. On 2 December
  the landing session told the person of four quiet chats, and not which
  of them a Continue would land. #646 was made ready on 3 December at
  00:09, with no push, and landed thirteen minutes later, 81 commits of
  `main` behind and none the worse. The list now marks such a claim `IT LOOKS WHOLE`
  (its three files are pushed and CI passed on its head) and says to tell
  the person so. It is still its agent's to call finished: nobody else
  takes `WIP:` off.
