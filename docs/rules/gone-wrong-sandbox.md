# What has gone wrong: the sandbox

This is the section of `AGENTS.md` as it stood on 30 November 2026, line for
line: the rule with what happened to bring it about. The rule itself, in a
sentence or two, is in `AGENTS.md` under the same heading, and that is the
one to follow where the two differ: this file is why. `docs/rules/README.md`
says how a new entry is added.

**The sandbox**

- **It can be replaced in the middle of the work.** What comes back is the
  branch's base with the files of the last turn on top, `/tmp` and the build
  directories gone, and some binary test files damaged (seven under
  `tests/wpt/encoding/`). Do not commit that tree: `git fetch origin
  '+refs/heads/*:refs/remotes/origin/*'`, then `git reset --hard
  origin/BRANCH`. So commit and push after every step, and keep nothing that
  matters only in `/tmp`.
- **The clone is shallow: `git fetch --unshallow origin` before a merge, a
  `git merge-base` or a `git log`.** It takes seconds. This file used to say
  `git fetch --deepen=60 origin main`, and sixty commits do not reach the
  place where a branch left `main` once `main` has moved further than that.
  Git then cannot find the common commit, and says so in words that mean
  something else: "refusing to merge unrelated histories", or that a commit
  of `main` "is not an ancestor". On 22 November the agent of #226, 83
  commits behind, read that as `main` having been rewritten, and said so on
  the board. It had not been: the commit it missed, `e959811`, is the merge
  of #221 and is on `main` (`git log --first-parent origin/main`). When
  `main` looks rewritten, look at `git rev-parse --is-shallow-repository`
  first.
- **What is committed and not pushed is gone with it.** On 25 November
  the agent of #419 measured six places where an array's `length` was
  written through its "not writable", wrote the fix, saw it pass, and
  committed it. `git push` could not reach GitHub from that sandbox
  (`curl https://github.com` failed its TLS handshake, while two other
  hosts answered in the same shell), the turn ended, and the sandbox
  with it. The next turn found a branch with one commit, the claim, and
  did the work a second time as #428. A commit is not kept until it is
  pushed; "Before starting", point 5, says what to do when it cannot be.
- **It can be suspended, and its clock is not.** When a turn ends, what was
  running stops where it was and goes on when the next turn begins, hours
  later by the clock. A check that measures time then reports nonsense:
  `make asan` came back with two deep pages "timed out" after 6,703
  seconds. Do not leave a long check running across the end of a turn, and
  run again any check that was.
- **It is small: 2 cores, 3.9 GB, no swap, and a check that wants more
  can end it.** `make asan` and `make deep` are not run here (since 30
  November), and `make` itself refuses them on a machine this small
  (`tools/ci/enough_memory.sh`, from that day's second watch): the rule
  alone does not reach a chat that is at work, which read the old words
  when its task began. The rule changed at 01:41 UTC; at 01:54 #601's
  agent wrote that its run had been stopped at 3.8 GB, and at 01:58
  #602's that thirty minutes of `make -j1 asan` had not got through
  compiling. **Compiling the unit suites for the sanitizer build with
  CI's flags is itself too much**: it is one compiler for every suite
  there is, and the landing session ran it alone in its sandbox at
  02:20, under a limit of 3 GB: it held 2.8 GB after 116 seconds when
  it reached the limit, and was not done. With `-O0 -g0` for that one
  file, which #606's agent had found that night, it was done in 71
  seconds and had held 1.8 GB: that is what `make asan-suite` does
  (the Makefile, at `TEST_OBJ`). The rule of 01:41 had said "your own
  suite, alone" and not how, and had measured neither.
  To run, one stretch of those suites alone held 5 GB (the Makefile
  says so at `asan-unit`), and `make deep` runs two pages at a time
  here and ends one only when it holds 2 GB
  (`tools/fuzz/deep_pages.py`, `--jobs` and `--memory-mb`). On 29
  November Vega wrote twice that its sanitizer run had been stopped at
  the sandbox's memory limit in the deep-nesting suite (#563, #578).
  Two sandboxes have stopped answering for good ("Failed to reconnect
  E2B workspace"), the second with the work of #554 in it, which was
  not pushed; the person found that both agents had run the deep
  checks there. `make fuzz` needs the sanitizer build: nothing else
  runs beside it, or beside a timing.
- **A sandbox that has stopped answering for good comes back when the
  chat's pull request is closed.** #554's did: its chat had answered
  "Failed to reconnect E2B workspace" to every retry, the person had
  the landing session close #554 on 30 November, and reports that the
  chat had its sandbox back after that. (The landing session's own is
  new after every merge of its own pull request, with a new branch.)
  What was not pushed stays lost, so the rule above it stands; but a
  chat in that state is not stuck: it tells the person, and the person
  has the pull request closed, by its own chat if that can still reach
  GitHub or by the landing session.
- **CI's logs cannot be read from here; a failed job's annotations can.** See
  "What done means". A job that fails with nothing but "exit code 2" is a job
  that does not end with the annotations step.

## Since 30 November 2026

- **30 November 2026: the unit suites beside a build of the sanitizer
  engine, killed twice.** At 11:50 Dunlin wrote on #620 that its full unit
  run "was killed in deep_nesting_never_exhausts_the_native_stack while the
  focused sanitizer build was compiling concurrently", and at 13:33 Vega
  wrote the same of #630: "The full unit run was killed while the sanitizer
  engine was compiling concurrently". Both ran it again alone. `make -j2
  asan-suite` fits a sandbox by itself (1.8 GB, measured that night), and
  so does `make test`; the two together do not. `AGENTS.md` says since
  then: one heavy thing at a time.

- **4 December 2026: a sandbox came back detached from its own branch,
  on the turn that was to merge it.** #747's agent had pushed
  `80c6b8b` — Phase 747, its suite, three documents, the row — and the
  pull request was green on all ten checks. The next turn, the one the
  person opened with "Watch is active get your pr merged", began with
  `git log --oneline -1`, which answered `4740451`: the branch's base,
  with none of the work, and `git status` clean, so nothing looked
  missing. That is the rule above ("It can be replaced in the middle of
  the work") with its own particular lie — the restore rule had been
  followed, and the tree still was not the branch's. `git ls-remote`
  said `80c6b8bcabff` at `refs/heads/arena/c5c0ee13-jarvis-worker`, and
  `gh pr view 747 --json headRefOid` agreed, so the work was whole on
  GitHub and only the checkout was stale; `git fetch origin BRANCH`
  then `git reset --hard 80c6b8bcabff` put it back, and the tree was
  clean against the commit CI had passed on. Had it been merged from
  there instead, the merge would have put on `main` the tree of the
  pushed commit — `main` is written from what `origin` has — so the
  merge would have been correct and the agent would not have been able
  to see the files it was signing for. Nothing in the tools asks the
  local tree: `check_pr.py merge N` reads GitHub, and the "same tree"
  reasoning at the end of it compares the head commit with `git
  merge-tree`, both from `origin`. So the check before a merge is two
  hashes: `git rev-parse HEAD` and
  `git ls-remote origin refs/heads/BRANCH`, which must be equal.
