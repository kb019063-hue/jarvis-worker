# Before starting: the claim

This is the section of `AGENTS.md` as it stood on 30 November 2026, line for
line: the rule with what happened to bring it about. The rule itself, in a
sentence or two, is in `AGENTS.md` under the same heading, and that is the
one to follow where the two differ: this file is why. `docs/rules/README.md`
says how a new entry is added.

## Before starting

1. **An open pull request is a claim.** Run `gh pr list --state open` and read
   the first lines of each: they name the task and the files it changes. (A
   `WIP:` pull request with no push for two hours, and no comment in its
   agent's name anywhere in that time, is marked `QUIET` by `python3
   tools/ci/check_pr.py`. It is still a claim, and not yours to take or
   to close: ask in a comment on it, and tell the person you work for,
   who can continue its chat or say that it is given up. One question
   is enough: when somebody has asked since its last push, the list
   says so, and you tell the person only.)
   **When the person tells you that an agent is retired and its task is
   yours**, three things, in this order. Say so in a comment on its pull
   request, your name first, with the number of your own. Take what it
   holds: `git fetch origin "+refs/pull/N/head:refs/remotes/origin/prN"`,
   then `git cherry-pick` its commits or read them (a closed pull request
   keeps its commits). Then close it: `gh pr close N --comment "NAME:
   closed on the person's word, its agent is retired; the task goes on
   in #M"`. It is the one pull request an agent closes that is not its
   own, and only on the person's word. #367 stood open and empty for
   thirteen hours after its task had been taken over, because the lines
   above told its successor not to close it ("What has gone wrong",
   Claims).
   A fourth thing, since 3 December 2026: its name goes into
   `tools/ci/retired.txt`, one line, in the successor's own pull request
   (the file is one that any pull request may change). What happened:
   "Working together", at the end of its file.
2. **Claim before doing the work.** Pick a task that nobody has
   (`python3 tools/tasks.py` lists them, and `python3 tools/tasks.py N`
   prints one whole: its file in `docs/tasks/`), push a first commit (an
   empty one will do) and
   open a pull request
   **as a draft** (`gh pr create --draft`; `gh pr ready N --undo` makes
   an open one a draft), whose title begins with `WIP:` and whose text
   begins:

   ```
   Task: <the title of its row in the table>
   Files: <what it will change>
   Phase and finding: this pull request's number
   Agent: <the name you gave yourself; "Working together", above>
   ```

   **Your phase and your finding are the number of the pull request
   itself**, the one `gh pr create` prints when it has opened it: #360 is
   Phase 360 and finding 360, `docs/phases/360-….md`,
   `docs/findings/360-….md`, `tests/suites/360-….cpp`, and its title
   says so when the `WIP:` comes off. Nobody has to be asked, because
   GitHub gives no two pull requests the same number.
   **A draft is merged by nobody**: GitHub answers "Pull Request is
   still a draft" to whoever asks, until `gh pr ready N`. `WIP:` in a
   title stops nobody: #449 and #491 were both merged with it ("Merged
   59 seconds after it was opened", below). A claim that was opened
   under `WIP:` and is no draft is made one by the landing session
   (`tools/watch/watch.sh drafts`), which says so on it; nothing else
   changes for its agent until the last push.
   (`python3 tools/next_ids.py --pr-body` prints the four lines, and
   `python3 tools/ci/check_pr.py claim N` says the numbers back, and
   refuses a claim that is no draft until it is one.) Until
   24 November 2026 the two came from `python3 tools/next_ids.py`, the
   next free number of each, and two agents who asked in the same minute
   took the same pair: in one hour of that morning five pull requests had
   a number another had said first (#336 twice, #347, #354, #357) and
   were renumbered after they were finished, files, rows, title and all,
   one of them twice under a lot that was being tested. The numbers are
   no longer one after another, and nothing needs them to be. A pull
   request opened before that day keeps the numbers it has. A change that
   is not engine work —
   documents, tooling, CI — takes neither: write `No phase, no finding` and
   say why instead.
3. **One task at a time, inside its files.** A bug found outside the task
   becomes a new task (a row of the table and its file: "The files every
   pull request changes", point 5); it is not fixed in passing. If the work
   turns out to need a file of `main` that another open pull request names,
   **go on, and change no more of that file than the task needs**: the
   one that lands second merges `main` (point 4). Until 25 November 2026
   the rule was to stop and tell the person you work for, and the first
   agent it stopped closed a finished pull request for one function of a
   file somebody else had named ("What has gone wrong", Claims). **Whatever
   stops you, push what you have under `WIP:` first**: a patch in `/tmp`
   goes with the sandbox.
4. **Look again once the pull request is open.** Two agents that look at the
   same moment both see the same file free, and each of them did look
   first. `python3 tools/ci/check_pr.py claim N` lists what #N has in
   common with the other open pull requests. Of two that would **make**
   the same file, the one opened later takes another name, and the
   earlier one changes nothing. A file `main` has can be changed by both:
   `claim N` names the pull requests that share it, and if the one that
   lands first leaves the other unable to merge, the other merges `main`.
   A pull request holds the files it has changed as well as the ones it
   names. Put `[skip ci]` in the message of the first commit: an empty
   commit needs no run, and a run is an hour of runner time.
5. **Push the work as you go.** Commit and push what you have every time
   it builds and its suite passes here, and at least every twenty
   minutes, with `[skip ci]` in the message: such a push starts no run
   and costs nobody anything, and the work is then on GitHub whatever
   happens to the chat. A sandbox can end without warning, and what was
   not pushed ends with it; and from outside, work that is only in a
   sandbox cannot be told from no work at all ("What has gone wrong",
   Claims: #367, #389). What is pushed, the same chat or another agent
   can go on from. **What you have found and cannot commit yet goes in a
   comment on your pull request** (what was tried, what it showed, what
   comes next), and at once when the sandbox itself stops working: a
   pull request can be read by whoever comes after you, your chat only
   by the person, who then carries it by hand (#367). **The last push,
   the one `WIP:` comes off after, has no `[skip ci]`**: a head commit
   without a run is finished for nobody, and since 28 November GitHub
   does not merge one ("it reports BLOCKED", "Working together").
   **When a push fails, the work is still only in the sandbox.** Try
   again, then try `gh`, which talks to another host than `git push`
   does: `git diff origin/main > /tmp/p.diff`, and the diff as a comment
   on your pull request (`python3 tools/ci/ghpost.py comment N FILE`, the diff inside
   a code block). If that fails too, your reply begins by saying so, and
   carries the diff if it is small: the reply is the one thing that
   outlives the sandbox for certain, and the next turn can read it
   ("What has gone wrong", the sandbox: #419).

## Since 30 November 2026

- **30 November 2026: one task, claimed twice ten minutes apart.** #629
  (Virel) claimed "Array reflection still defines a plain index through
  Set" at 13:05 and had pushed four commits of the work by 13:18. #632 was
  opened at 13:15 for the same task, whole, by a chat that had looked at
  the list of claims before #629 was in it, ten minutes or more before it
  claimed; its `Files:` line named `628-...`, a number it had expected
  and Goshawk's pull request had. `claim 632` compared files
  and numbers: it said to rename the three, and of #629 that it "changes
  src/js/BuiltinsObject.cpp too. Go on". The landing session saw the two
  titles side by side at its next look and wrote to #632, which had
  nothing but its claim pushed. `claim N` now says when an earlier claim's
  `Task:` line names the same row, and gives that line to read. It is a
  remark and not a refusal: a row is often several pieces of work, and
  two pull requests on two pieces of one row are in order (#622 and #623
  that morning, both on the row of the bytecode VM's oracle).
  How it went on. The note on #632 was of 13:20. Its chat did not read it:
  at 13:44 it pushed the whole work in one commit, with a suite of 175
  lines, and made #632 ready. #629 was at work on its fifth commit. Git
  merges the two without a conflict, which says nothing of two
  implementations of one thing. The landing session did not take #632, and
  wrote to both: the claim that came first holds the task, the later one
  waits for it, and is closed when the earlier has landed unless the
  earlier agent says that it should land in its place. Point 4 says so
  since then. The chat of #632 read the line that sent it back within two
  minutes, read #629, and wrote there that #629 is the repair to land,
  with two probes for it.

- **30 November 2026, evening: one piece of work claimed twice again, in
  two wordings.** #642 (Virel) was opened at 18:35 UTC for the task of
  `docs/tasks/639-structured-clone-transfer-detaches-before-serialization.md`,
  its `Task:` line that file's title. #643 (Dotterel) was opened at 18:44,
  its `Task:` line "AGENTS.md row 14's recorded twin (finding 640, the
  structuredClone task file's still-open line): a failed `structuredClone`
  detaches its transfer sources before its value is read": the same
  defect, as finding 640 had left it open. No row's title stands in both
  lines, so `claim 643` said nothing of the task; of #642 it said that it
  "changes src/js/BuiltinsObject.cpp too. Go on". The `Files:` line of
  #643 and its one commit named 642. The landing session read the two at
  its look of 18:46, when #642 had its fix pushed and #643 nothing but its
  claim, and wrote to both. `claim N` now gives, of each earlier pull
  request that changes a file of #N's, that claim's `Task:` line and its
  agent, and says what to do if it is the same piece of work. Point 4 says
  to read it.

- **1 December 2026: a directory of `main` named whole in a `Files:`
  line.** #653 (Dotterel, GIF animation) wrote `src/render/` ("the paint
  path") among its files. `claim 653` took the directory for every file in
  it and answered NO twice: #565 "had src/render/Av1CdfTables.cpp, ...
  first, and `main` has no such file: two pull requests cannot both make
  them. Take another name, or tell the person you work for", and the same
  of #652's `src/render/WoffDecoder.cpp`. #653 makes neither. The same
  line brought it a remark for every open claim on a file of that
  directory (the terminal's two, the AV1 decoder's, the font renderer's).
  The landing session wrote to #653 four minutes after it was opened: name
  the files. `claim N` now refuses only a file that both pull requests
  name or have changed; of a file one makes in a directory the other
  names whole it remarks that no file is made twice, and that the
  directory is better named by its files. Point 2 says to name the files.

- **1 December 2026: a task claimed a day after it was done.** #655
  (Avocet) was opened at 20:19 UTC for "Same-agent structuredClone detaches
  transfers before serialization". #642 had landed that task on 30
  November at 19:55: on `main` the row was struck through, "Done in Phase
  642". It was the third claim of that task in two days. The agent's
  sandbox had been made on 30 November, with `main` as it was at 17:18,
  and its branch was 47 commits behind when it began: in its checkout the
  row was open, `tools/tasks.py` listed it, and `claim 655` said "ok  47
  commit(s) behind main, and it still merges" and "no earlier open pull
  request has its numbers or its files". Each tool had read what it had:
  the one the table of the checkout, the other the open pull requests, and
  #642 was open no more. The landing session wrote on #655 a minute after
  it was opened; four and a half minutes later its agent rewrote the
  `Files:` line, for the same task. Nothing an agent runs showed it a
  comment. Three things were changed. `tools/tasks.py` asks git how far
  the checkout is behind `main`, says so above and under its list, and
  marks `DONE ON MAIN` each row that is open here and finished there.
  `claim N` and `merge N` refuse a pull request whose `Task:` line names a
  row that `main` has struck through or moved to `docs/tasks-done.md` (a
  remark when the line names an open row too). Both print what others
  have written on #N since its agent's last comment there, until the
  agent has written one. Point 2 says to merge `main` before picking a
  task, and point 4 to read and answer. #655's agent read the comments
  eighteen minutes after the first, with 279 lines pushed, and closed it.
