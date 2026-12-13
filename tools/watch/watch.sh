#!/bin/bash
# The landing session's tools for one watch (AGENTS.md, "Working together",
# point 4). A sandbox is new at every turn and /tmp with it, so they are here
# and not in /tmp, where they were written again at the start of every watch
# until 24 November 2026.
#
#   tools/watch/watch.sh start "YYYY-MM-DD HH:MM"   the hour the status comment names; the first look.
#                                        With another hour while a watch is on, it moves the hour:
#                                        once (`hour`, below, says why, and what `anyway` is for)
#   tools/watch/watch.sh look            the beat, and what changed since the look before. (The beat
#                                        is also written by `cands`, `lot`, `full`, `land`, `taken`,
#                                        `landed` and `sendback`, when the last is a minute old.)
#   tools/watch/watch.sh st              a look, the lot, and the CI state of every open pull request
#   tools/watch/watch.sh cands           the pull requests that can be taken now, one line of numbers
#                                        (why not, and why without a green run of its own, on stderr)
#   tools/watch/watch.sh plan N [N...]   which of them merge after one another onto main (one line of
#                                        numbers); the others, and the files, on stderr. Changes nothing
#   tools/watch/watch.sh build N [N...]  this branch = main + an empty commit + those heads in the
#                                        order given (not pushed). 0 built; 5 built without one that
#                                        conflicts (it says which, in which files); 6 one is not
#                                        finished and green; 7 the tree is not the one a chain of
#                                        merges gives
#   tools/watch/watch.sh full [N...]     `build`, and on the lot what only this branch brings to main:
#                                        the commits of the branch `own`, the carried pull requests
#                                        ($STATE/carry; $STATE/hand/N.sh does to #N's merge what
#                                        needs a judgement, and its lines go into the commit), the
#                                        empty rows, README's count; the checks that read them;
#                                        `push`. 9 when anything said no (not pushed)
#   tools/watch/watch.sh alone           may GitHub refuse the watch's own pull request if this lot
#                                        lands as the last one? `full` asks. 1, and the files, when
#                                        the head does not merge with main and the lot's pull
#                                        requests from main alone: a warning (GitHub merged one
#                                        such on 5 December), and `endcheck` asks GitHub
#   tools/watch/watch.sh push            push the lot (forced, with lease); its run starts
#   tools/watch/watch.sh lot             0 READY; 2 main moved or a job failed; 3 a head moved or a
#                                        pull request is not open; 4 running; 5 the own run of one
#                                        that was taken while it was still going has failed
#   tools/watch/watch.sh rehead          after `lot` said 3: go on with the heads as they are now, when
#                                        main and they still give the lot's tree (an agent that only
#                                        merged main into its branch)
#   tools/watch/watch.sh wait [SECONDS]  `lot` every 20 s, until it is not 4 or the time is up; a look
#   tools/watch/watch.sh land [last]     the lot is landed: every member is asked about, the gate is
#                                        opened, the text of each merge is written, and the FIRST
#                                        MERGE IS PRINTED. It merges nothing: a merge is the
#                                        session's own command (`gh pr merge N ...`, alone, its
#                                        output not redirected), and `merged N` after it prints the
#                                        next. `last`: the watch's own merge follows, so no merge
#                                        starts a run on main, and the tree to reach is
#                                        $STATE/lot.asis. 6, and nothing to merge: GitHub refuses
#                                        one of them (a rule the person set on main, or the gate
#                                        stays shut). `last`, of a lot of which `alone` said no:
#                                        `merged` of its last member says "ask GitHub now"
#                                        (`endcheck W`)
#   tools/watch/watch.sh between COMMIT [TO]   what was merged into main since COMMIT (the merge that
#                                        ended the last watch) and up to TO (main as it is), by
#                                        whoever merged it. Asked when a watch begins, before its
#                                        first landing: for each merge, was main in the head, is the
#                                        merge's tree the head's, did every job pass on the head. A
#                                        line that begins !! for each that was not so, with what
#                                        main's own run said of it. 1 when there is one. Not !!:
#                                        a head that lacked only documents of main's, and a pull
#                                        request of documents only, as `merge N` allows both. (A lot's
#                                        members are such merges by design: main has the lot's tree
#                                        after the last of them, not after each.)
#   tools/watch/watch.sh endcheck N      after the last landing, before #N (the watch's own pull request)
#                                        is made ready and its text written: is it what its merge is
#                                        to put on main? The branch on GitHub is the lot's head; main
#                                        has the lot's pull requests and nothing else; main and the
#                                        head merge to the head's tree; every job passed on the head;
#                                        GitHub says it can merge #N; nothing is finished and waiting.
#                                        0 yes; 1 no, with a line that begins NO for each
#   tools/watch/watch.sh once N          #N is green with main in its head and no lot is in test: it
#                                        can be merged at once. Checks, the gate, the text, and the
#                                        merge is printed for the session to run; then `merged N`
#   tools/watch/watch.sh taken HH:MM     a "taken" note in each pull request of the lot, a board line
#                                        (3, and nothing sent, when one of them is no longer open at
#                                        the head it was taken at: the lot is not in test)
#   tools/watch/watch.sh landed [N...]   the lot that `land` landed last (or those of it): a "landed"
#                                        note in each, a board line, a row for `table`. The run in
#                                        them is looked up on that lot's head, not typed
#   tools/watch/watch.sh landed "how" N [N...]   the same of one that `once` merged or that was
#                                        carried, in the caller's words. 3 and nothing sent when
#                                        they name a run that did not pass on a head that is theirs
#   tools/watch/watch.sh table           the lots that landed in this watch, as the table its own pull
#                                        request ends with: when each run began and passed, when it
#                                        was merged, whose pull requests, the run and its length
#   tools/watch/watch.sh why N           everything that stands in #N's way at its head: what the
#                                        landing session refuses, and what `check_pr.py merge N` says
#                                        NO to. `sendback` wants it asked first
#   tools/watch/watch.sh sendback N "why, and what to do"   the line that sends #N back, in #N and
#                                        on the board; #N is then left alone until its head moves.
#                                        One that GitHub would still merge as it is (no conflict)
#                                        is made a draft, and the line says so; `nodraft` as a
#                                        third or fourth word leaves it as it is.
#                                        Status 3 and nothing posted when #N's head is not the one
#                                        that was fetched here (origin/prN), was not read
#                                        (tools/watch/readpr.sh N), or `why N` was not asked at
#                                        it; `anyway` as a third word posts all the same
#   tools/watch/watch.sh worse N FILE [board]   #N was merged by its agent and made main worse in one
#                                        thing: FILE (its first line "Lander: #N made main worse in
#                                        one thing: what") in #N, that line on the board. `board`:
#                                        the board alone. Status 3 and nothing posted of one that is
#                                        still open: that one goes back (`sendback`), whatever else
#                                        it mends (the person, 8 December 2026)
#   tools/watch/watch.sh rule N FILE [board]    the same for "Lander: #N was merged against a rule:
#                                        which" (while a watch was on, on the short run: `between`
#                                        says `!!` of both). tools/watch/record.py reads the board for
#                                        these two and for `sendback`'s line, agent by agent
#   tools/watch/watch.sh note N FILE     comment FILE on #N, print the comment's id. Status 3 and
#                                        nothing posted when #N is open and was not read at its head
#                                        (tools/watch/readpr.sh N)
#   tools/watch/watch.sh drafts          every claim under WIP: that is no draft is made one, with a
#                                        note on it that says so and what its agent does at the end
#                                        (one its agent made ready under WIP: is told what its title
#                                        says, and the command that takes the WIP: off)
#   tools/watch/watch.sh ready N         #N is finished (no WIP: in its title) and still a draft:
#                                        `gh pr ready N` and a note on it; `cands` then takes it.
#                                        3 and nothing done when its title is still under WIP:
#   tools/watch/watch.sh rule            what rule GitHub has on main, read back, and what in it would
#                                        stop a merge or a lot (tools/watch/rule.py; 0 as asked for,
#                                        1 none, 3 something to change)
#   tools/watch/watch.sh merged N        after each merge `land` or `once` printed and the session ran
#                                        (a merge is the session's own command, never this script's):
#                                        what became of #N, and the next merge, or that main has the
#                                        lot's tree. 4 when #N is not merged at the lot's head
#   tools/watch/watch.sh gate N [N...]   open the gate for #N at the head it has now: the status
#                                        "Lands through a watch", which the rule on main can ask for
#                                        and the workflow on main posts when this asks (tools/ci/gate.py).
#                                        For the watch's own pull request, right before its merge and
#                                        before `off`; `land` and `once` ask by themselves. 6 when the
#                                        rule asks for it and it did not open
#   tools/watch/watch.sh off "what it did"   the watch has ended: the status comment says OFF, and
#                                        nothing here writes a beat after it
#   tools/watch/watch.sh notits N        #N's own run failed and its change is not why (read
#                                        `python3 tools/ci/run_report.py N` first): it is taken at the
#                                        head it has now all the same; the lot's run does every job
#
# State is in $WATCH_STATE (default /tmp/watch): lots.md (the rows of `table`), end (the hour), lot.heads
# (lines "N SHORTSHA"), lot.main, lot.head, lot.asis, sentback (lines
# "N SHORTSHA"), notits (lines "N SHORTSHA"), once (one number a line: what `once` merged), ignore (one
# number a line: a pull request that has no agent
# and is left alone, as #193 is), lot.pushed (when the lot's head was pushed,
# in seconds), land/ (the bodies of the merges and the notes; ofN, the lot's
# head and its main, of each #N that `land` merged; last, the numbers of the
# lot it landed last).
#
# Nothing here pushes to anybody else's branch or closes a pull request.

set -u
cd "$(git rev-parse --show-toplevel)" || exit 9
# This is the landing session: check_pr.py writes the watch's status on the
# board for nobody else (`not_the_landing_session` there says why).
export CHECK_PR_LANDING=1
STATE="${WATCH_STATE:-/tmp/watch}"
NAME="${WATCH_NAME:-Lander}"
mkdir -p "$STATE/land"
R="$(git remote get-url origin | sed -E 's#^.*github\.com[:/]##; s#\.git$##')"
BRANCH="$(git rev-parse --abbrev-ref HEAD)"
BOARD="${CHECK_PR_BOARD:-$(timeout 30 gh pr list --state open --limit 100 --json number,title --jq '[.[] | select(.title | test("^BOARD:"))][0].number' 2>/dev/null)}"

# What the check runs of a commit say, as one line: of each job the check run
# that came last. A job that ran twice on one commit leaves two, and GitHub
# goes by the later one. On 28 November two runs began on #522's head in one
# second and the one cancelled the other (one run for a pull request,
# .github/workflows/ci.yml): seven jobs cancelled, the same seven passed.
# GitHub reported CLEAN. Counted all together they were "not green" here for
# good, and on the head of a lot the same would have read as a job that
# failed. (tools/watch/takeable_test.sh asks this of what GitHub answered.)
#
# "Came last" is the later run, and not the higher number of a check run.
# Until 8 December 2026 this took the highest `.id` of each name. On #941's
# head (`87b2743`) a short run was cancelled three seconds into it by the
# full one, and GitHub wrote six of the cancelled run's `skipped` records
# after the full run's jobs had theirs, so they had the higher numbers:
# "16 passed, 6 skipped" where all 22 had passed. `between` took that for a
# merge on the short run, the landing session wrote
# `#941 was merged against a rule` at 12:55, and the report to the person
# named its agent for it. The agent said at 20:11 what had happened; the
# line was taken back at 22:50. A check run names its suite, one suite a
# run, and the later run has the higher suite: that is asked first now.
RUNS_JQ='[.check_runs | group_by(.name)[] | max_by([.check_suite.id, .id]) | "\(.status)/\(.conclusion)"] | group_by(.) | map("\(.[0]) x\(length)") | join(", ")'
runs_of() {  # runs_of FULLSHA -> "completed/success x12" and the like
  timeout 30 gh api "repos/$R/commits/$1/check-runs?per_page=100" --jq "$RUNS_JQ"
}
# Every file that differs between two commits is a document or a check that
# reads them: `QUICK` of tools/ci/check_pr.py, by which `merge N` decides
# that a `main` that has moved asks no new CI run. It is read from there, so
# that the two cannot come apart. 1 when a file is of another kind, and when
# check_pr.py cannot be read: not knowing the files is not knowing that.
quick_only() {  # quick_only FROM TO
  local ci; ci="$(dirname "$0")/../ci"; [ -f "$ci/check_pr.py" ] || ci="tools/ci"
  git diff --name-only "$1" "$2" | python3 -B -c '
import sys
sys.path.insert(0, sys.argv[1])
import check_pr
names = [name for name in sys.stdin.read().split("\n") if name]
sys.exit(0 if all(check_pr.QUICK.search(name) for name in names) else 1)' "$ci" 2>/dev/null
}
whole() {  # whole FULLSHA: every check run of it has ended in success, and there are ten or more
  local runs; runs="$(runs_of "$1")"
  [[ "$runs" =~ ^completed/success\ x([0-9]+)$ ]] && [ "${BASH_REMATCH[1]}" -ge 10 ]
}
green() {  # green FULLSHA: `whole`, or the short run of a pull request passed (every push's run):
           # two jobs or more in success and the rest skipped (.github/workflows/ci.yml). Enough for
           # a pull request to be taken into a lot, whose own run is every job; never for the lot.
  local runs; runs="$(runs_of "$1")"
  [[ "$runs" =~ ^completed/success\ x([0-9]+)$ ]] && [ "${BASH_REMATCH[1]}" -ge 10 ] && return 0
  [[ "$runs" =~ ^completed/skipped\ x([0-9]+),\ completed/success\ x([0-9]+)$ ]] && [ "${BASH_REMATCH[2]}" -ge 2 ]
}
# The gate (tools/ci/gate.py says what it is, and what it is not): the commit
# status "$GATE" on a head. The rule on main can ask for it, no run of a pull
# request gives it, and no session's token may post it: the workflow
# landing.yml on main does, when this sends the repository the event it
# listens for, with this session's name and the heads. So GitHub itself
# refuses a merge that is not a watch's (#1004 and #1014 were merged by their
# agent on 10 December 2026, under two watches, with the tool's "do not
# merge" printed above the command).
#
# Asked for whether the rule wants it or not: before the person had added
# it to the rule (it is the person's to add: tools/watch/rule.py says where)
# every lot opened it all the same, so that what the rule would hang on had
# been seen to work. Only when the rule wants it does a gate that stays shut
# stop a merge.
GATE="Lands through a watch"
gate_wanted() {  # the rule on main asks for the gate's status: GitHub merges no head without it
  [ "$(timeout 30 gh api "repos/$R/rules/branches/main" --jq '[.[] | select(.type == "required_status_checks") | .parameters.required_status_checks[]?.context] | index("'"$GATE"'") != null' 2>/dev/null)" = "true" ]
}
gate_has() {  # gate_has FULLSHA: the gate is open for this head (of the statuses of a commit the newest of a name counts, and is listed first)
  [ "$(timeout 30 gh api "repos/$R/commits/$1/statuses?per_page=100" --jq '[.[] | select(.context == "'"$GATE"'")][0].state' 2>/dev/null)" = "success" ]
}
gate_said() {  # gate_said FULLSHA -> what the gate wrote on this head when it opened ("Lander's watch lands #1038 at b55346f now (20:55:58 UTC). Nobody else merges it."), or nothing
  timeout 30 gh api "repos/$R/commits/$1/statuses?per_page=100" --jq '[.[] | select(.context == "'"$GATE"'" and .state == "success")][0].description // empty' 2>/dev/null
}
gate_missing() {  # gate_missing N:FULLSHA... -> those of them the gate is not open for
  local p out=""
  for p in "$@"; do gate_has "${p#*:}" || out="$out $p"; done
  echo $out
}
gate_open() {  # gate_open SECONDS N:FULLSHA...: ask for the gate to open for these heads and wait that long.
               # 0 open for all; 1 refused (why is printed); 2 no answer in time; 3 the request could not be sent
  local limit="$1"; shift
  local need said line start i=0 id="" st="" job
  need="$(gate_missing "$@")"
  said="$(echo "$*" | sed -E 's/([0-9]+):([0-9a-f]{7})[0-9a-f]*/#\1 \2/g; s/ #/, #/g')"
  [ -n "$need" ] || { echo "the gate: open already for $said"; return 0; }
  said="$(echo "$need" | sed -E 's/([0-9]+):([0-9a-f]{7})[0-9a-f]*/#\1 \2/g; s/ #/, #/g')"
  # The line is the title of the run that answers (landing.yml, `run-name`): by it this finds its own run.
  line="$NAME opens $said ($(date -u '+%H:%M:%S'))"
  jq -n --arg name "$NAME" --arg heads "$need" --arg line "$line" '{event_type: "landing", client_payload: {name: $name, heads: $heads, line: $line}}' \
    | timeout 30 gh api -X POST "repos/$R/dispatches" --input - > "$STATE/gate.out" 2>&1 \
    || { echo "the gate: the request could not be sent: $(tail -1 "$STATE/gate.out" | cut -c1-160)"; return 3; }
  start="$(date +%s)"
  while :; do
    sleep "${GATE_PAUSE:-5}"; i=$((i + 1))
    if [ -z "$(gate_missing $need)" ]; then echo "the gate: open for $said, $(( $(date +%s) - start )) s after it was asked for"; return 0; fi
    if [ $((i % 3)) -eq 0 ]; then
      # A run that has ended and left a head without the status refused it: a refusal fails no job
      # (the run belongs to main's head, and a failed job there reads as a broken main), it is an
      # annotation of a job that passed.
      read -r id st <<< "$(timeout 30 gh api "repos/$R/actions/runs?event=repository_dispatch&per_page=20" --jq '[.workflow_runs[] | select(.display_title == "The gate: '"$line"'")][0] | "\(.id) \(.status)"' 2>/dev/null)"
      if [ "$st" = "completed" ]; then
        sleep "${GATE_PAUSE:-5}"
        if [ -z "$(gate_missing $need)" ]; then echo "the gate: open for $said, $(( $(date +%s) - start )) s after it was asked for"; return 0; fi
        echo "the gate stays shut for $said (run $id of landing.yml):"
        for job in $(timeout 30 gh api "repos/$R/actions/runs/$id/jobs" --jq '.jobs[].id' 2>/dev/null); do
          # Its own lines are the errors; a runner's warnings are annotations too (on 10 December 2026 the
          # first refusal was printed with "Node.js 20 is deprecated ..." above it, which is actions/checkout's).
          timeout 30 gh api "repos/$R/check-runs/$job/annotations" --jq '.[] | select(.annotation_level == "failure") | "   " + .message' 2>/dev/null
        done
        return 1
      fi
    fi
    if [ $(( $(date +%s) - start )) -ge "$limit" ]; then
      echo "the gate: no answer $limit s after it was asked for $said$([ -n "$id" ] && [ "$id" != null ] && echo " (run $id is $st)"): GitHub is late with the run of landing.yml, or main has no such workflow"
      return 2
    fi
  done
}
gate_for() {  # gate_for N:FULLSHA...: before a merge. 0 go on; 6 stop, and nothing is merged
  if gate_wanted; then
    gate_open "${GATE_WAIT:-600}" "$@" && return 0
    echo "STOP, nothing merged: the rule on main asks for the status \"$GATE\" on a head, and it did not come (above). The same command asks again. If it stays shut for a lot whose run passed, nothing lands: write it for Lander and in the reply to the person, who can take the check out of the rule (tools/watch/rule.py says where)"
    return 6
  fi
  gate_open "${GATE_WAIT:-150}" "$@" \
    || echo "the gate did not open, and the rule on main does not ask for it yet: going on without it. Write what is printed above for Lander (\`for Lander:\` on the board)"
  return 0
}
github_says_open() {  # github_says N, after the gate was opened for it: GitHub takes some seconds to count a new status
  local s i
  for i in 1 2 3 4 5 6 7 8; do
    s="$(github_says "$1")"
    [ "$s" = "BLOCKED" ] || break
    sleep "${GATE_PAUSE:-5}"
  done
  echo "$s"
}
next_of_queue() {  # the first merge of $STATE/land/queue that `merged` has not seen made: "N FULLSHA --merge|--squash BODYFILE"
  local n rest
  while read -r n rest; do
    grep -qx "$n" "$STATE/land/done" 2>/dev/null || { echo "$n $rest"; return 0; }
  done < "$STATE/land/queue"
}
next_merge() {  # print the merge the session runs next; 7 when main with the last member would not be the lot's tree
  local n full how body kind head main7 want t left
  read -r n full how body <<< "$(next_of_queue)"
  [ -n "$n" ] || return 0
  read -r kind head main7 want <<< "$(cat "$STATE/land/kind")"
  left="$(grep -c . "$STATE/land/queue")"; t="$(grep -c . "$STATE/land/done" 2>/dev/null)"; left=$(( left - ${t:-0} ))
  if [ "$kind" = "lot" ] && [ "$left" -eq 1 ]; then
    # The last of the lot: main with it is the tree the lot's run passed on, or nothing more is merged.
    timeout 30 git fetch -q origin main
    t="$(git merge-tree --write-tree origin/main "$full" | head -1)"
    [ "$t" = "$want" ] || { echo "STOP before #$n: main with it gives ${t:0:12}, the lot's tree is ${want:0:12}"; return 7; }
  fi
  date +%s > "$STATE/land/printed"
  echo "the gate is open and GitHub has nothing against it. Run this now, as a command of its own: nothing after it, its output not redirected (\`cd\` before it with && is all that may stand in front). If more than five minutes pass before you can run it (a turn that ended, a session that paused), do not run it: \`land\` again first, which looks at the lot and at main once more. For as long as it has not been run, the gate stands open for that head."
  echo "  gh pr merge $n $how --match-head-commit $full --body-file $body"
  echo "then: tools/watch/watch.sh merged $n$([ "$left" -gt 1 ] && echo "   ($((left - 1)) more of this lot after it)")"
}
came_back_without_a_run() {  # came_back_without_a_run N FULLSHA
  # AGENTS.md, "Working together", point 4: a pull request that went back for
  # a conflict in documents comes back as `main` merged into the head that
  # was green, with [skip ci], and is taken with no run of its own.
  local n="$1" head="$2" first second old auto
  git log -1 --format=%B "$head" | grep -qF '[skip ci]' || return 1
  first="$(git rev-parse -q --verify "$head^1")" || return 1
  second="$(git rev-parse -q --verify "$head^2")" || return 1
  old="$(grep -E "^$n " "$STATE/sentback" 2>/dev/null | tail -1 | cut -d' ' -f2)"
  [ -n "$old" ] && [ "$(git rev-parse --short=7 "$first")" = "$old" ] || return 1
  git merge-base --is-ancestor "$second" origin/main || return 1
  # what git makes of the two alone, conflict marks and all, against what the
  # agent made: they may differ in documents only
  auto="$(git merge-tree --write-tree "$first" "$second" 2>/dev/null | head -1)"
  [ -n "$auto" ] || return 1
  [ -z "$(git diff --name-only "$auto" "$head^{tree}" | grep -vE '\.md$')" ]
}
code_was_green() {  # code_was_green FULLSHA
  # A head whose code is code that was green: a commit of the branch before
  # it has a green run, and the head is that commit, merged with `main` by
  # git alone where `main` was merged since, with changes to documents only
  # on top (a conflict in AGENTS.md resolved, a write-up finished). Its own
  # run, if it has one, need not be waited for: the lot is `main` with this
  # head merged in, the same tree, and the lot's run is the test. On 24
  # November #313 lay finished for 25 minutes with such a head: its agent
  # had merged `main` with the mark that skips CI, and the commit that was to
  # start a run again carried the mark in its message too.
  local head="$1" c g="" m auto changed runs
  for c in $(git rev-list --first-parent -8 "$head" | tail -n +2); do
    git merge-base --is-ancestor "$c" origin/main && return 1   # nothing of its own was ever tested
    runs="$(runs_of "$c")"
    case "$runs" in *failure*|*timed_out*) return 1 ;; esac
    if green "$c"; then g="$c"; break; fi   # a run the next push cancelled says nothing
  done
  [ -n "$g" ] || return 1
  m="$(git merge-base "$head" origin/main)"
  if git merge-base --is-ancestor "$m" "$g"; then auto="$(git rev-parse "$g^{tree}")"
  else auto="$(git merge-tree --write-tree "$g" "$m" 2>/dev/null | head -1)"; fi
  [ -n "$auto" ] || return 1
  changed="$(git diff --name-only "$auto" "$head^{tree}" | grep -vE '^([^/]+\.md|docs/.+|tests/[^/]+/README\.md)$')"
  [ -z "$changed" ]
}
github_says() {  # github_says N -> what GitHub says of merging #N now: CLEAN, UNSTABLE, BLOCKED, BEHIND, DIRTY
  # (UNKNOWN for some seconds after a push or a merge: asked three times)
  local s="" i
  for i in 1 2 3; do
    s="$(timeout 30 gh pr view "$1" --json mergeStateStatus --jq .mergeStateStatus 2>/dev/null)"
    [ -n "$s" ] && [ "$s" != "UNKNOWN" ] && break
    sleep 4
  done
  echo "${s:-UNKNOWN}"
}
ruled_out() {  # ruled_out N FULLSHA [STATE]: GitHub refuses to merge #N as it is; why in $WHY (left alone otherwise)
  # Nothing in the repository can stop a merge (#449, 25 November: no run, 59
  # seconds). A rule on main that wants a passed run of named checks on the
  # head commit can, and only the person can set it. No session can read
  # such a rule whole (403); what GitHub says of one pull request it can:
  # BLOCKED is the rule saying no, BEHIND is a rule that wants main in the
  # branch. Under such a rule a head with no passed run of its own is not
  # merged, whatever the lot's run said: one that came back with main merged
  # under the mark that skips CI, one whose code was green a commit earlier,
  # one whose own run failed for a reason that is not its change. Written on
  # 28 November in the morning, against a `gh` that made the answers up. The
  # person's rule was on main from 11:28 UTC that day, and BLOCKED was seen
  # for the first time: of every head with no run on it, which was each
  # claim, and the watch's own pull request when it was ready with no run,
  # which `gh pr merge` then refused ("the base branch policy prohibits the
  # merge", 11:34). #521, taken at 11:45 while its own run was going, was
  # BLOCKED then and CLEAN a minute later, and `land` merged it at 11:51.
  local gs runs ago; gs="${3:-$(github_says "$1")}"
  case "$gs" in
    BLOCKED)
      runs="$(runs_of "$2")"
      if green "$2" && gate_wanted && ! gate_has "$2"; then
        WHY="GitHub reports BLOCKED and the run on its head ${2:0:7} passed: the rule on main asks for the status \"$GATE\" as well, which \`land\`, \`once\` and \`gate N\` get right before a merge (tools/ci/gate.py). Nothing is wrong with the pull request"
      elif green "$2"; then
        WHY="GitHub reports BLOCKED though the run on its head ${2:0:7} passed: the rule on main wants something that run does not give (\`gh pr checks $1 --required\` shows what). The person has to be told"
      elif [[ "$runs" == *in_progress* || "$runs" == *queued* || "$runs" == *pending* ]]; then
        WHY="GitHub reports BLOCKED: the rule on main wants a passed run on its head ${2:0:7}, and that run is still going (${runs:0:90}). Wait for it"
      elif [ -z "$runs" ] && ago="$(pushed_ago "$2")" && [ -n "$ago" ]; then
        # A head that is seconds old has no run because GitHub has not begun
        # it. #698 was pushed at 17:57:07 on 3 December 2026 and asked about
        # at 17:57:09: "no run at all. It needs a push without the mark", and
        # "its agent has to be told". Its run began in the same minute.
        WHY="its head ${2:0:7} was committed $ago s ago, without the mark that skips CI, and GitHub has begun no run on it yet: look again in a minute. Nothing is to be told to its agent"
      else
        WHY="GitHub reports BLOCKED: the rule on main wants a passed run on its head ${2:0:7}, which has: ${runs:-no run at all}. It needs a push without the mark that skips CI (an empty commit will do) and that push's run to pass"
      fi
      return 0 ;;
    BEHIND) WHY="GitHub reports BEHIND: a rule on main wants main in the branch. No lot can land under that: the person has to take \"Require branches to be up to date before merging\" off"; return 0 ;;
  esac
  return 1
}
# Whether GitHub will merge the watch's own pull request once this lot has
# landed as the last one. Its head is then the lot's head, and that head and
# main have two merge bases: main as it was before the lot, and the head of
# each member. git merges the bases first, and `git merge-tree` here says
# the two merge. GitHub has not said the same every time. Until 5 December
# 2026 all that was seen fitted one rule, that it merges from main as it was
# before the lot alone:
#   29 November (#577)      in conflict from that base       GitHub: DIRTY
#   3 December (#664)       clean from it, in conflict from the member's head   CLEAN
#   3 December (#672), 03:26  in conflict from both          DIRTY
#   3 December (#672), 03:45  clean from it, in conflict from the member's head   CLEAN
#   5 December (#810)       in conflict from it, clean from the member's head   CLEAN
# The fifth does not fit. #813 had added its rows at the end of the table of
# "Open tasks", three lines under struck rows the watch moved away; `alone`
# said that GitHub would find #810 in conflict once #813 had landed, and
# that the lot could not be the last. Asked when #813 was on main, GitHub
# said MERGEABLE. Had the watch ended there, the guess would have cost a
# run of every job for nothing. So what this finds is a warning, and GitHub
# is asked when the lot is on main (`land last`, `endcheck`).
# From that base main will have what the members changed, and this branch
# has that and what it puts on top (the commits of `own`, the rows): the two
# conflict where the top changes a line a member changed, or one beside it.
# On 3 December that was the last line of AGENTS.md, a row #675 had added
# with no line end, which check_rows.py --write gave one. `endcheck` said so
# when #675 had landed, and the end of that watch waited for one more run of
# every job. Here it is asked before the lot is pushed.
from_main_alone() {  # from_main_alone ASIS HEAD MAIN: the files in conflict, one a line; 1 when there is one
  local asis="$1" head="$2" main="$3" d f bad=0
  d="$(mktemp -d)"
  while read -r f; do
    [ -n "$f" ] || continue
    git show "$asis:$f" > "$d/ours" 2>/dev/null || : > "$d/ours"
    git show "$main:$f" > "$d/base" 2>/dev/null || : > "$d/base"
    cmp -s "$d/ours" "$d/base" && continue          # no member changed it
    git show "$head:$f" > "$d/theirs" 2>/dev/null || : > "$d/theirs"
    git merge-file -p "$d/ours" "$d/base" "$d/theirs" > /dev/null 2>&1 || { echo "$f"; bad=1; }
  done < <(git diff --name-only "$asis" "$head")
  rm -rf "$d"; return $bad
}
takeable() {  # takeable N FULLSHA; says why in $WHY
  local runs wrong was
  # Its `Agent:` line has the name of a chat the person has retired
  # (tools/ci/retired.txt, as main has it). Finished and green, it is still
  # not taken, and nothing is posted on it: the person is told. On 3 December
  # 2026 the person retired two chats, one of which had opened a pull request
  # under a new name twelve hours before; nothing here knew either name.
  was="$(retired_name "$1")"
  [ -z "$was" ] || { WHY="its \`Agent:\` line names $was on the person's word (tools/ci/retired.txt): it is not taken, and the person is told"; return 1; }
  # What it adds where every pull request adds its own files is called by its
  # own number. #393 was taken on 25 November with a phase, a finding and a
  # suite called 387-..., which is #387's number; its agent renamed them two
  # minutes later, and the lot was built again, with #388 waiting in it.
  # (docs/tasks/ since 30 November 2026: the file of a task it found and left open.)
  wrong="$(git diff --name-only --diff-filter=A "origin/main...$2" -- docs/phases docs/findings tests/suites docs/tasks 2>/dev/null \
           | grep -Ev "^(docs/phases|docs/findings|tests/suites|docs/tasks)/$1-" | head -2 | tr '\n' ' ')"
  [ -z "$wrong" ] || { WHY="it adds ${wrong}and a file added there is called by its own number ($1-...)"; return 1; }
  # What its merge with main would take out of AGENTS.md (check_docs.py,
  # MAY_LOSE_ROWS). #452 came back on 26 November with a copy of the file
  # from the afternoon before on top of that morning's main, 206 lines short
  # (58 rows of "Open tasks" and six passages of the rules), and it merged
  # cleanly. Its own run asks the same since that day, but a pull request
  # that was green before, or one taken while its run is going, has not been
  # asked. $CHECK_DOCS is for a copy of this script outside the clone.
  # Only of a merge that is clean: a merge in conflict gives a tree too, with
  # the marks of the conflict in its files, and on 30 November 2026 the rows
  # of such an AGENTS.md were counted: #583, in conflict with main in one row
  # since #605 had landed, was said to take 79 rows of 83 out. What is done
  # with a conflict is `plan`'s to say.
  local merged tree lost
  merged="$(git merge-tree --write-tree --name-only origin/main "$2" 2>/dev/null)"
  if [ $? -eq 0 ] && tree="$(echo "$merged" | head -1)" && [ -n "$tree" ]; then
    lost="$(python3 "${CHECK_DOCS:-tools/ci/check_docs.py}" --base origin/main --kept "$tree" 2>&1 | sed -n 's/^ *FAIL *AGENTS.md: //p' | head -1)"
    [ -z "$lost" ] || { WHY="its merge takes out of AGENTS.md what main has: ${lost:0:170}"; return 1; }
  fi
  # It changes no row of "Open tasks" but its own (check_pr.py,
  # rows_of_others). #609 came back on 30 November with a run that had
  # passed and two numbers changed in two other tasks' rows: `claim 609`
  # said NO twice, to whoever read it, and this had it down as one to take.
  local others
  others="$(python3 "${CHECK_PR:-tools/ci/check_pr.py}" rows "$1" "$2" 2>/dev/null | head -1)"
  [ -z "$others" ] || { WHY="${others:0:420}"; return 1; }
  WHY="green"; green "$2" && return 0
  # Its own run failed, the landing session has read why (`run_report.py N`),
  # and what failed was not its change: `main` was broken under it, or a
  # download failed on CI's machine. `watch.sh notits N` wrote "N SHORTSHA" in
  # $STATE/notits, and it is taken at that head: the lot's run does every job
  # again. Twice on 25 November such a pull request was in no list: #430
  # (an `npm install` failed on CI's machine), and #450, whose run was a
  # run on `main` as #449 had left it.
  if grep -qx "$1 ${2:0:7}" "$STATE/notits" 2>/dev/null; then
    ruled_out "$1" "$2" && return 1
    WHY="its own run failed for a reason that is not its change"; return 0
  fi
  runs="$(runs_of "$2")"
  case "$runs" in *failure*|*timed_out*) WHY="its own run failed"; return 1 ;; esac
  if came_back_without_a_run "$1" "$2" || code_was_green "$2"; then
    if ! ruled_out "$1" "$2"; then WHY="its code was green"; return 0; fi
    # A rule on main wants a passed run on this head. With none at all it is
    # not taken, and its agent is told to push without the mark ($WHY).
    # With one that is going it is taken as any finished pull request is
    # (below), and `land` waits for that run: a merge of main pushed without
    # the mark, which is how a pull request comes back since the rule is on.
    # (As this was written on the morning of 28 November, such a head was
    # refused here with "wait for it", in a list of things to tell its agent.)
    [[ "$runs" == *in_progress* || "$runs" == *queued* || "$runs" == *pending* ]] || return 1
  fi
  # A finished pull request whose own run is still going is taken as well
  # (WATCH_EAGER=0 turns that off): its run and the lot's go side by side, and
  # it lands when the lot's has passed. Waiting for its own run first cost
  # every pull request one run's length, 8 to 12 minutes, before the lot's
  # run began. If its own run fails, `lot` says so (5) and the lot is built
  # again without it; main still gets only a tree a whole run passed on.
  # A head with no run at all is not taken this way: a claim's empty commit
  # under a title that has lost its WIP: would be merged as the pull request.
  # Not when its head was pushed after it was made ready: its agent has
  # not done with it. `WIP:` comes off and `gh pr ready` is run with the last
  # push ("Working together", point 3), so a push after that is a sign of
  # more to come, and a push under the lot costs every pull request in it a
  # new run. On 4 December 2026 #751 was made ready at 04:20 and pushed to
  # at 04:22; it was taken at 04:25 with #701 and #729 while its run went,
  # a commit came at 04:27, and the lot was built again without it. The
  # same agent's #733 had done the same on 3 December. Such a head is taken
  # when its own run has passed (`green`, above): it has stood for a run's
  # length by then.
  local late; late="$(pushed_after_ready "$1" "$2")"
  if [ -n "$late" ] && [ -n "$runs" ]; then
    WHY="it was $late UTC, and its own run is still going: its agent may not have done with it. It is taken when that run has passed and the head is still the same"
    return 1
  fi
  WHY="eager: its own run is still going"
  [ "${WATCH_EAGER:-1}" = "1" ] && [ -n "$runs" ] && return 0
  # No run at all. Under a rule on main that is said as GitHub's refusal,
  # with what starts a run, because it is a thing to tell the agent: #548
  # (28 November, 14:36) was three documents, every push under the mark,
  # finished and made ready. Before the rule such a head was taken with the
  # lot's run as its own, and `check_pr.py watch` still listed it so, while
  # `cands` left it out and said nothing: the reason below was in no list
  # of reasons that are printed.
  if [ -z "$runs" ] && ruled_out "$1" "$2"; then return 1; fi
  WHY="no run on its head, and its code was never green"; return 1
}
# What a pull request of a lot is now, as one line: "OPEN FULLSHA finished",
# or WIP in the place of the last word when its title begins with WIP or it
# is a draft. Asked by `build`, `lot`, `rehead` and `land`.
MEMBER_JQ='"\(.state) \(.headRefOid) \(if (.isDraft or (.title | test("^WIP"))) then "WIP" else "finished" end)"'
member_now() { timeout 30 gh pr view "$1" --json state,headRefOid,title,isDraft --jq "$MEMBER_JQ"; }
unread_about() {  # unread_about SINCE N...: status 8, and the lines, when another wrote of #N since then (epoch seconds) and this session has not answered
  # On 11 December 2026 the landing session merged #1050 and #994 sixteen
  # and seven minutes after Junco had written on the board, under "URGENT
  # for Lander", that each loses lines main has right, with the page. The
  # lot's run was green, `land` asked the gate and GitHub, and nobody asked
  # the board: the session had not read it since the lot was pushed. So
  # `land` and `once` ask it. Whatever another wrote since then, on the
  # board where it names #N and in #N itself, is printed, and nothing is
  # merged until this session has written after it, on the board or in
  # #N, a line that names #N (what it read, and why #N stays), or has
  # built the lot without #N. What `taken` writes by itself is no answer.
  local since="$1" iso n where rows at id body theirs mine lines bad=0; shift
  iso="$(date -u -d "@$since" '+%Y-%m-%dT%H:%M:%SZ' 2>/dev/null)" || { echo "STOP, nothing merged: no hour to read the board from ('$since')"; return 8; }
  for n in "$@"; do
    theirs=""; mine=""; lines=""
    for where in $BOARD $n; do
      rows="$(timeout 40 gh api "repos/$R/issues/$where/comments?since=$iso&per_page=100" \
        --jq ".[] | select(.created_at >= \"$iso\") | [.created_at, (.id | tostring), (.body | gsub(\"[\\n\\r\\t]\"; \" \") | .[0:300])] | @tsv" 2>/dev/null)" \
        || { echo "STOP, nothing merged: what was written in #$where since $iso could not be read. Ask again: \`land\`"; return 8; }
      [ "$(printf '%s\n' "$rows" | grep -c .)" -lt 100 ] \
        || { echo "STOP, nothing merged: a hundred comments or more in #$where since $iso, more than this reads. Read #$where yourself, build the lot again (\`full\`), and \`land\` then"; return 8; }
      while IFS=$'\t' read -r at id body; do
        [ -n "$at" ] || continue
        # On the board a line is about #N when it names it; in #N every line is.
        if [ "$where" != "$n" ]; then printf '%s' "$body" | grep -Eq "#$n([^0-9]|\$)" || continue; fi
        case "$body" in
          "$NAME: #$n is taken, as it is at head"*|"$NAME: #$n is carried, at head"*|"$NAME: lot of "*" UTC: "*) ;;
          "$NAME:"*) [[ "$at" > "$mine" ]] && mine="$at" ;;
          *) [[ "$at" > "$theirs" ]] && theirs="$at"
             lines="$lines$at #$where, comment $id: $body"$'\n' ;;
        esac
      done <<< "$rows"
    done
    [ -n "$theirs" ] || continue
    [[ "$mine" > "$theirs" ]] && continue
    bad=$((bad + 1))
    echo "#$n: written since the lot was pushed, and not answered by $NAME:"
    printf '%s' "$lines" | while IFS= read -r row; do [[ "${row%% *}" > "$mine" ]] && echo "   ${row:11:8} UTC ${row#* }"; done
  done
  [ "$bad" -eq 0 ] && return 0
  echo "STOP, nothing merged: read each of these whole, where it stands. Then either the lot is built again without the pull request (\`full\` with the others), or you write in it what you read and why it stays (\`watch.sh answer N \"...\"\`), and \`land\` again. The lot's run says that it builds and that the suites pass; what a page loses with it, only whoever tried it knows."
  return 8
}
note() {  # note N FILE -> "#N COMMENTID"
  # Every comment here comes from one account, so a note with no name at its
  # head is nobody's, and tools/watch/record.py takes it for the answer of
  # the agent it was written to. On 8 December 2026 seven notes went out so,
  # and the record called the lines in #940 and #944 answered: by the
  # landing session's own notes. The name is put there when the file has not
  # got it.
  local file="$2" url
  if [ "$(head -c "$(( ${#NAME} + 1 ))" "$file")" != "$NAME:" ]; then
    mkdir -p "$STATE/land"; file="$STATE/land/named$1.md"
    { printf '%s: ' "$NAME"; cat "$2"; } > "$file"
  fi
  url="$(timeout 40 gh pr comment "$1" --body-file "$file" 2>&1 | tail -1)"
  echo "#$1 ${url##*-}"
}
open_ones() {  # "N FULLSHA fin|WIP|WIP-no-draft|draft MERGEABLE..." of every open pull request that is a claim
  # A draft is work in progress whatever its title says, as it is for
  # check_pr.py: GitHub does not merge one. On 24 November #385, a draft
  # whose title had lost its WIP:, was taken into a lot for three minutes.
  timeout 40 gh pr list --state open --limit 100 --json number,title,headRefOid,mergeable,isDraft \
    --jq '.[] | select((.title | test("^(BOARD|WATCH):")) | not) | "\(.number) \(.headRefOid) \(if (.title | test("^WIP")) then (if .isDraft then "WIP" else "WIP-no-draft" end) elif .isDraft then "draft" else "fin" end) \(.mergeable)"' | sort -n
}
fetch_pr() { timeout 60 git fetch -q origin "+refs/pull/$1/head:refs/remotes/origin/pr$1"; }
sent_back_at() {  # sent_back_at N FULLSHA: 0 when the landing session sent #N back at this head: this watch's list, or its own line on #N from a watch before (a new /tmp has no list)
  grep -qx "$1 ${2:0:7}" "$STATE/sentback" 2>/dev/null && return 0
  [ "$(timeout 30 gh api "repos/$R/issues/$1/comments?per_page=100" --jq "[.[] | select(.body | startswith(\"$NAME: #$1 is yours again (head ${2:0:7})\"))] | length" 2>/dev/null)" -gt 0 ] 2>/dev/null
}
pushed_after_ready() {  # pushed_after_ready N FULLSHA -> "made ready HH:MM and pushed to at HH:MM" when #N's head was pushed after #N was last made ready; nothing otherwise
  # The push is the one that put FULLSHA on the branch (GitHub's activity of
  # the branch; a commit's own date is when it was made, not when it came).
  # Nothing is said when either time cannot be read, or the pull request was
  # never a draft: `takeable` then does what it did before.
  local ready branch pushed
  ready="$(timeout 30 gh api "repos/$R/issues/$1/events?per_page=100" --jq '[.[] | select(.event == "ready_for_review") | .created_at] | last // empty' 2>/dev/null)"
  [ -n "$ready" ] || return 0
  branch="$(timeout 30 gh pr view "$1" --json headRefName --jq .headRefName 2>/dev/null)"
  [ -n "$branch" ] || return 0
  pushed="$(timeout 30 gh api "repos/$R/activity?ref=refs/heads/$branch&per_page=30" --jq "[.[] | select(.after == \"$2\") | .timestamp] | first // empty" 2>/dev/null)"
  [ -n "$pushed" ] || return 0
  [[ "${pushed:0:19}" > "${ready:0:19}" ]] && echo "made ready ${ready:11:5} and pushed to at ${pushed:11:5}"
  return 0
}
wip_off_at() {  # wip_off_at N -> HH:MM:SS (UTC; with the day when it was not today) at which the last change of #N's title took WIP: off; nothing when it did not
  # A title that loses its WIP: is its agent's word that the work is
  # finished ("Working together", point 3). The first 100 events of the pull
  # request are read; no claim here has had that many.
  timeout 30 gh api "repos/$R/issues/$1/events?per_page=100" \
    --jq '[.[] | select(.event == "renamed")] | last | select(. != null) | select((.rename.from | test("^WIP")) and ((.rename.to | test("^WIP")) | not)) | .created_at as $t | if $t[0:10] == (now | strftime("%Y-%m-%d")) then $t[11:19] else $t[0:10] + " " + $t[11:16] end' 2>/dev/null
}
# The name in the `Agent:` line of #N's text. "no name given" where there is
# none, which the board's line and the table then say (#536 and #544 on 28
# November; #533 that day gave its name in a sentence, and stood as "-").
agent_of() { timeout 30 gh pr view "$1" --json body --jq '([.body | match("(?m)^Agent: *(\\w+)") | .captures[0].string] | first) // "no name given"' 2>/dev/null; }

pushed_ago() {  # pushed_ago FULLSHA -> the seconds since that commit was made, when they are under 120 and its message has no mark that skips CI
  local at ago
  at="$(git log -1 --format=%ct "$1" 2>/dev/null)"; [ -n "$at" ] || return 0
  ago=$(( $(date +%s) - at )); [ "$ago" -ge 0 ] && [ "$ago" -lt 120 ] || return 0
  git log -1 --format=%B "$1" | grep -q -F -e '[skip ci]' -e '[ci skip]' -e '[no ci]' -e '[skip actions]' -e '[actions skip]' && return 0
  echo "$ago"
}
retired_name() {  # retired_name N -> "NAME, retired on DAY" when #N's `Agent:` line has a name of tools/ci/retired.txt on main
  local name; name="$(agent_of "$1")"
  git show origin/main:tools/ci/retired.txt 2>/dev/null \
    | awk -v n="$name" 'tolower($1) == tolower(n) && $2 ~ /^[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]$/ { print $1 ", retired on " $2; exit }'
}

beat() {  # beat [due]: write the look into the status comment of the board; `due`: only when the last is a minute old
  # A watch counts as none 30 minutes after its last look (AGENTS.md,
  # "Working together"), so that a landing session whose login has ended
  # holds nobody up. Until 28 November 2026 only `look` wrote the look. That
  # day a watch went on for half an hour with `cands`, `lot` and `land`
  # alone, landing four pull requests, and at 04:43 `check_pr.py` told the
  # agents that no watch was on: within a minute two of them had merged
  # `main` into pull requests that were finished, one of them under the lot
  # it was being tested in, and both had put `WIP:` back (#478, #481).
  local end now last
  end="$(cat "$STATE/end" 2>/dev/null)"; [ -n "$end" ] || return 0   # no watch: `start` was not run, or `off` was
  if [ -e "$STATE/end.refused" ]; then
    # See below, where the mark is written: only `start` begins a watch.
    echo "$NAME: no watch of yours is on. The hour $end UTC was said while another session's watch was on, and began none (\`$cmd\` wrote nothing to the board). When the board says OFF, that watch's hour has come, or it has not looked for half an hour: \`tools/watch/watch.sh start \"YYYY-MM-DD HH:MM\"\`" >&2
    [ "$cmd" = "cands" ] || exit 8
    return 0
  fi
  now="$(date +%s)"; last="$(cat "$STATE/beat.at" 2>/dev/null)"
  # A minute, five until 29 November 2026: the look is where a status that
  # is not the watch's own is found (`stray_status` in check_pr.py), and
  # for as long as it stands an agent on an older checkout is told that no
  # watch is on. The two of 28 November stood 91 seconds and three minutes
  # and a half. A look costs one answer of GitHub's and one write.
  if [ "${1:-}" = "due" ] && [ -n "$last" ] && [ $((now - last)) -lt "${WATCH_BEAT_SECONDS:-60}" ]; then return 0; fi
  # --name: until 8 December 2026 the status was written under check_pr.py's
  # own default, "Lander", whatever WATCH_NAME said, so a second landing
  # session would have signed the first one's name, and check_pr.py could
  # not have told the two apart.
  if timeout 60 python3 tools/ci/check_pr.py watch --beat "$end" --name "$NAME" > "$STATE/beat.out" 2>&1; then echo "$now" > "$STATE/beat.at"
  else
    echo "the beat failed: $(tail -1 "$STATE/beat.out" | cut -c1-200)" >&2
    # Two landing sessions since 8 December 2026 (docs/rules/landing.md).
    # check_pr.py writes no status under one name while the other's watch
    # is on. Until that evening this function said "the beat failed" in one
    # line and went on, so `full` and `land` under the second name would
    # have built and merged a lot beside a watch that knew nothing of it.
    # It stops here now, and with it every command that begins with the
    # beat but `cands`, which only reads. `note`, `why`, `between` and
    # tools/watch/try.sh do not begin with it: they are what is done beside
    # the other's watch.
    if grep -q "'s watch is on until .*one watch at a time holds" "$STATE/beat.out"; then
      echo "$NAME: this is not your watch, so nothing is built, sent back or merged under it (\`$cmd\` did nothing). \`cands\`, \`note\`, \`why\`, \`between\` and tools/watch/try.sh are yours beside it" >&2
      # The hour that stands in $STATE/end began no watch (or its watch
      # lapsed and the other session took over). On 13 December 2026, 00:42,
      # `start "… 02:00" anyway` was refused this way beside Junco's watch,
      # and the hour stayed in $STATE/end: the first `cands` or `lot` after
      # Junco's OFF would have written "WATCH ON until 02:00" under this
      # name, a watch begun by a look, at an hour said an hour earlier for
      # another purpose, with no line on the board. The mark stops that:
      # until `start` is run again, nothing is written (see the top of this
      # function). The hour itself is left, so that `full` and `land` still
      # stop here.
      : > "$STATE/end.refused"
      [ "$cmd" = "cands" ] || exit 8
    fi
  fi
  # What the look found on the board that is not the watch's own (a status
  # somebody else wrote under it): said every time, to be dealt with.
  grep '^!!' "$STATE/beat.out" >&2
  # The hour the comment names is the watch's end as well: past it, a look
  # that is fresh still says "over".
  local ends; ends="$(date -u -d "$end" +%s 2>/dev/null)"
  if [ -n "$ends" ] && [ $((ends - now)) -lt 600 ]; then
    # Until 4 December 2026 this line said "`start` again to go on past it",
    # and that day it was done four times in a row (see `hour`).
    echo "the watch is announced until $end UTC, $(( (ends - now) / 60 )) minute(s) from now: the lot in test is the last (\`land last\`, then the end), and no other is begun. \`start\` with another hour moves it, once" >&2
  fi
}

cmd="${1:-}"; [ $# -gt 0 ] && shift
case "$cmd" in cands|lot|full|land|taken|landed|sendback|once|gate|merged) beat due ;; esac
case "$cmd" in
hour)
  # The hour a watch ends at: `start` asks this before anything else.
  #
  # It is said once, at the start, and on the board. Given again with
  # another hour it is moved, and that is done one time: the second move is
  # refused. On 4 December 2026 a watch that began at 03:02 moved its hour
  # four times (from 04:05 to 04:20, 04:35, 04:50 and 05:00), because each
  # time a pull request had just become finished. The turn was cut off at
  # 04:55 with a lot pushed and nobody told. For six hours the board said a
  # watch was on, seven finished pull requests waited, and what had landed
  # had no closing merge and no report. A watch that ends when it said, with
  # one lot left to the next, costs its agent one Continue; one that is cut
  # off costs everybody the hours.
  #
  # So: the lot in test at the hour is the last, and what becomes finished
  # behind it is left to its agent or to the next watch. `anyway` after the
  # hour moves it all the same; the reason goes into the report.
  # (tools/watch/land_test.sh asks each of these.)
  new="${1:?hour \"YYYY-MM-DD HH:MM\" [anyway]}"
  at="$(date -u -d "$new" +%s 2>/dev/null)" || at=""
  [ -n "$at" ] || { echo "hour: \"$new\" is no hour: \"YYYY-MM-DD HH:MM\", UTC. Nothing changed"; exit 9; }
  [ "$at" -gt "$(date +%s)" ] || { echo "hour: $new UTC is past (it is $(date -u '+%Y-%m-%d %H:%M')). Nothing changed"; exit 9; }
  old="$(cat "$STATE/end" 2>/dev/null)"
  # An hour that was refused beside another session's watch began no watch
  # (`beat`): this one begins, and its one move is its own.
  if [ -e "$STATE/end.refused" ]; then old=""; rm -f "$STATE/end.refused"; fi
  if [ -z "$old" ]; then
    : > "$STATE/end.moves"   # a watch begins: `off` took the hour away, or the sandbox is new
    date +%s > "$STATE/began"   # for `between`: what is merged from now on is merged while a watch is on
  elif [ "$old" != "$new" ]; then
    if [ -s "$STATE/end.moves" ] && [ "${2:-}" != "anyway" ]; then
      echo "hour: not moved, it stays $old UTC. It was moved once already ($(tail -1 "$STATE/end.moves")), and a watch moves its hour one time: the lot in test at $old is the last (\`land last\`, then the end), and what is finished behind it is left to its agent or to the next watch. (\`start \"$new\" anyway\` moves it, and the report says why.)"
      exit 8
    fi
    echo "from $old to $new, at $(date -u +%H:%M)" >> "$STATE/end.moves"
    echo "hour: moved from $old to $new UTC. It is not moved again: the lot in test at $new is the last"
  fi
  echo "$new" > "$STATE/end" ;;

start)
  "$0" hour "$@" || exit 8
  # What earlier watches sent back is on the board and nowhere else: $STATE
  # is new with every sandbox. `cands` reads $STATE/sentback, so without
  # these lines a pull request that was sent back in the watch before, and
  # has not moved, is a candidate again as soon as its old run counts as
  # green. On 24 November #366, sent back eight hours earlier for a crash,
  # was put into a lot that way; it was out again thirty seconds later,
  # before anything was written to it.
  if [ -n "$BOARD" ]; then
    # sentback.when has the hour of each of those lines beside it ("N SHORTSHA
    # 2026-12-03T02:27:18Z"), for `cands`, which says after a quarter of an
    # hour (half an hour until 6 December 2026) what the rule says of a pull
    # request that went back and got no answer.
    timeout 90 gh pr view "$BOARD" --json comments --jq '.comments[] | "\(.createdAt) \(.body | split("\n")[0])"' 2>/dev/null \
      | sed -nE 's/^([0-9TZ:-]+) [A-Za-z]+: #([0-9]+) is yours again \(head ([0-9a-f]{7})[0-9a-f]*\).*/\2 \3 \1/p' > "$STATE/sentback.when.board"
    cut -d' ' -f1,2 "$STATE/sentback.when.board" > "$STATE/sentback.board"
    cat "$STATE/sentback.when.board" "$STATE/sentback.when" 2>/dev/null | awk '!seen[$0]++' > "$STATE/sentback.when.new" && mv "$STATE/sentback.when.new" "$STATE/sentback.when"
    [ -s "$STATE/sentback.board" ] || echo "note: no line of the board says a pull request was sent back (or the board could not be read)" >&2
    cat "$STATE/sentback.board" "$STATE/sentback" 2>/dev/null | awk '!seen[$0]++' > "$STATE/sentback.new" && mv "$STATE/sentback.new" "$STATE/sentback"
  fi
  exec "$0" look ;;

look)
  end="$(cat "$STATE/end" 2>/dev/null)"; [ -n "$end" ] || { echo "no hour: tools/watch/watch.sh start \"YYYY-MM-DD HH:MM\" first"; exit 9; }
  beat
  # Until 25 November 2026 this put the label `lot` on every open pull
  # request, which was what made its runs short while a watch was on. Every
  # run a push starts on a pull request is short now, label or no label
  # (.github/workflows/ci.yml), so nothing is labelled here: the label is
  # only what `check_pr.py merge N` puts on and takes off to start every job
  # when no watch is on.
  if [ -f "$STATE/watch.now" ]; then cp "$STATE/watch.now" "$STATE/watch.before"; else : > "$STATE/watch.before"; fi
  timeout 90 python3 tools/ci/check_pr.py watch > "$STATE/watch.now" 2>&1
  echo "look $(date -u '+%H:%M:%S')  main $(timeout 20 git ls-remote origin refs/heads/main | cut -c1-7)"
  diff "$STATE/watch.before" "$STATE/watch.now" | grep '^[<>]' | grep -v 'a watch is on' | cut -c1-200
  echo "to take: $(grep -E 'into the lot|at once' "$STATE/watch.now" | sed -E 's/^ *#([0-9]+) \[([^]]*)\] ([0-9a-f]+).*/#\1[\2]\3/' | tr '\n' ' ')" ;;

st)
  "$0" look | tail -12
  "$0" lot > "$STATE/lot.out" 2>&1; echo "lot: exit $?: $(tail -2 "$STATE/lot.out" | tr '\n' ' ')"
  open_ones | while read -r n full wip mergeable; do
    echo "  #$n ${full:0:7} $wip $mergeable $(timeout 30 gh api "repos/$R/commits/$full/check-runs?per_page=100" --jq '([.check_runs[] | select(.conclusion == "success")] | length | tostring) + "/" + (.check_runs | length | tostring) + (([.check_runs[] | select(.conclusion == "skipped" or .conclusion == "neutral")] | length) as $left | if $left > 0 then " (" + ($left | tostring) + " left out)" else "" end) + (([.check_runs[] | select(.conclusion != null and .conclusion != "success" and .conclusion != "skipped" and .conclusion != "neutral") | .name]) as $bad | if ($bad | length) > 0 then " FAILED: " + ($bad | join(", ")) else "" end) + " since " + ((([.check_runs[].started_at] | min) // "-----------     ") | .[11:16])')"
  done
  date -u '+%H:%M:%S' ;;

cands)
  timeout 60 git fetch -q origin main
  # A pull request whose phase or finding number is on main, or was another
  # open one's first, will be renumbered by its agent (`check_pr.py merge N`
  # tells it to), and that push would move it under the lot: it is taken
  # when it has moved. To take one all the same, give its number to `plan`.
  clashes="$(timeout 90 python3 tools/ci/check_pr.py numbers 2>/dev/null)"
  open_ones | while read -r n full wip mergeable; do
    if [ "$wip" = "draft" ]; then
      # A draft whose title has lost its WIP: is in no list, and GitHub
      # merges none. Either its agent is not finished and took the WIP: off
      # early, or it is finished and `gh pr ready` did not happen: #425
      # stood so for thirteen hours on 25 November, and #508 for eleven
      # minutes of a watch on 28 November, renamed at 07:52:18 like its
      # agent's two before it, which had been made ready in the same second.
      # Since that day every claim is a draft, so this is said every time.
      runs="$(runs_of "$full" 2>/dev/null)"; case "$runs" in ""|"{"*) runs="its runs could not be read" ;; esac
      off="$(wip_off_at "$n")"
      if [ -n "$off" ]; then
        # What is said of it hangs on what its run says. Until 5 December
        # 2026 the words were "finished and not made ready ... it is taken at
        # the next look" whatever the run said. Of #820 they were printed at
        # 13:47 UTC with "completed/failure x1" in the same line: its own new
        # suite had failed in "Build & unit tests" ten minutes before. Made
        # ready on that advice, it would have been refused at the next look
        # for the failed run, and then sent back.
        #
        # And a head with no run at all is a claim. On 7 December 2026 #878
        # was opened at 02:31:40 with one commit, "WIP: ... [skip ci]", no
        # file in it, and its title lost the WIP: six seconds later; `cands`
        # said "finished and not made ready" of it for the rest of the watch.
        case "$runs" in
          "its runs could not be read")
            echo "#$n ${full:0:7}: NOT taken: a draft, and the WIP: came off its title at $off UTC, but its head has no run: a claim (a commit that says [skip ci]), or a push GitHub has not run yet. It is not finished, and \`ready\` is not for it" >&2 ;;
          *failure*|*cancelled*|*timed_out*)
            echo "#$n ${full:0:7}: NOT taken: a draft, and the WIP: came off its title at $off UTC, but its own run did not pass ($runs): it is not finished, and \`ready\` would not make it so. \`python3 tools/ci/run_report.py --run RUN\` says what failed. When its agent has not moved for a while, a line on it (\`note $n FILE\`) says that to whoever takes it up" >&2 ;;
          *in_progress*|*queued*|*pending*)
            echo "#$n ${full:0:7}: NOT taken: a draft, and the WIP: came off its title at $off UTC; its own run is still going ($runs). Look again when it has ended: \`tools/watch/watch.sh ready $n\` when it has passed and \`gh pr ready\` still did not happen" >&2 ;;
          *)
            # And one the landing session itself made a draft, by sending it
            # back at this head, is its agent's: on 7 December 2026 #893 went
            # back at 10:40 UTC, and from 10:45 on this said "finished and
            # not made ready" of it, with the command that would have taken
            # it into the next lot.
            if sent_back_at "$n" "$full"; then
              echo "#$n ${full:0:7}: NOT taken: the landing session sent it back at this head and made it a draft then. It is its agent's until its head moves; \`ready\` is not for it" >&2
              continue
            fi
            echo "#$n ${full:0:7}: NOT taken: a draft, and the WIP: came off its title at $off UTC ($runs): finished and not made ready. \`tools/watch/watch.sh ready $n\` makes it ready and says so on it; it is taken at the next look" >&2 ;;
        esac
      else
        echo "#$n ${full:0:7}: NOT taken: a draft whose title has no WIP: and never lost one ($runs). Opened without WIP:, or finished? Read it; \`tools/watch/watch.sh ready $n\` when it is finished" >&2
      fi
      continue
    fi
    if [ "$wip" = "WIP-no-draft" ]; then
      echo "#$n ${full:0:7}: a claim under WIP: that is no draft, which GitHub would merge for whoever asked: \`tools/watch/watch.sh drafts\` makes it one and says so on it" >&2
      continue
    fi
    [ "$wip" = "fin" ] || continue
    if grep -q "^$n ${full:0:7}$" "$STATE/sentback" 2>/dev/null; then   # sent back, and has not moved
      # Left alone, and not for ever. Half an hour with no answer means its
      # agent's turn ended before the watch did: it is carried then, if what
      # it lacks needs no judgement, or it waits for the person (docs/rules/
      # working-together.md, point 4). On 3 December 2026 #673 went back at
      # 02:27 UTC for the name of one file, a `git mv`, and this passed over
      # it in silence through two watches. The landing session told the
      # person, twice, that a Continue in its chat would land it; it landed
      # twelve hours later, when the person had done that. Said once in a
      # watch for each head.
      # What the person then says is the answer. On 4 December 2026 #793 went
      # back at 20:54 UTC for what its write-up said: its own commands did not
      # print it. Nothing in its code was wrong and every check passed. It
      # lay for twelve hours. Its agent's chat told the person that it was
      # waiting for the landing session, and the landing session's reports
      # told the person, twice, that it was its agent's. The person said
      # "be sure to take #793 too". `full 793` took it as it was (`build`
      # asks whether a head is finished and green, not whether it went
      # back), and what had been measured was written at the top of its
      # phase file afterwards, under the landing session's name, in the
      # watch's own branch.
      when="$(grep "^$n ${full:0:7} " "$STATE/sentback.when" 2>/dev/null | tail -1 | cut -d' ' -f3)"
      if [ -n "$when" ] && [ ! -e "$STATE/land/back$n.${full:0:7}.said" ]; then
        mins=$(( ( $(date -u +%s) - $(date -u -d "$when" +%s) ) / 60 ))
        if [ "$mins" -ge 15 ]; then
          echo "#$n ${full:0:7}: sent back $((mins / 60)) h $((mins % 60)) min ago, and its head has not moved: its agent's turn has ended. Does what it lacks need no judgement (a name, a number, a row)? Then it is carried, in this branch, and that is said in #$n. If it does, it waits for the person, and the report at the end says so (docs/rules/working-together.md, point 4: \"what it cannot land goes back\", and \"Carried\"). When the person says to take it, \`full $n\` takes it as it is" >&2
          mkdir -p "$STATE/land"; : > "$STATE/land/back$n.${full:0:7}.said"
        fi
      fi
      continue
    fi
    grep -qx "$n" "$STATE/ignore" 2>/dev/null && continue                     # nobody's: left alone
    if echo "$clashes" | grep -q "^#$n: "; then
      echo "#$n ${full:0:7}: not taken, it has a number to change: $(echo "$clashes" | grep "^#$n: " | head -1 | cut -d' ' -f2-)" >&2; continue
    fi
    fetch_pr "$n" || continue
    # Why a finished pull request is not taken is always said. (Until 28
    # November only three kinds of reason were, and #548 was the fourth.)
    if takeable "$n" "$full"; then printf '%s ' "$n"; [ "$WHY" = "green" ] || echo "#$n ${full:0:7}: $WHY" >&2
    else case "$WHY" in
      "its merge takes out"*|"it adds "*|"GitHub reports "*) echo "#$n ${full:0:7}: NOT taken, and its agent has to be told: $WHY" >&2 ;;
      *) echo "#$n ${full:0:7}: NOT taken: $WHY" >&2 ;;
    esac; fi
  done; echo ;;

plan)
  # Which of these merge after one another onto main, in the order given:
  # their numbers on one line; the ones that do not, and the files, on stderr.
  # Nothing is changed. Ask this before `build` when a lot is in test, with
  # the lot's own numbers first: a newcomer that conflicts must not start the
  # lot's run again for nothing, and must not put out one that was taken
  # (both happened on 24 November, the second to #325 for two minutes).
  timeout 60 git fetch -q origin main || { echo "could not fetch main" >&2; exit 9; }
  prev="$(git rev-parse origin/main)"; ok=""
  for n in "$@"; do   # in the order given: the ones a lot in test holds first, so that no newcomer puts one of them out
    fetch_pr "$n" || { echo "could not fetch #$n" >&2; continue; }
    full="$(git rev-parse "origin/pr$n")"
    if out="$(git merge-tree --write-tree --name-only "$prev" "$full" 2>/dev/null)"; then
      prev="$(git commit-tree "$(echo "$out" | head -1)" -p "$prev" -p "$full" -m "chain $n")"; ok="$ok$n "
    else
      files="$(echo "$out" | sed -n '2,/^$/p' | tr '\n' ' ')"
      # With `main` alone, or only after the ones before it? And when the
      # table "Open tasks" is all of it: can it be carried? (On 24 November
      # working that out by hand for #358 held a lot of four back for two
      # minutes: an empty row had been put in above the row it rewrote.)
      if git merge-tree --write-tree "$(git rev-parse origin/main)" "$full" > /dev/null 2>&1; then with="with the ones before it, not with main"; else with="with main alone too"; fi
      rowsay=""
      [ "$(echo $files)" = "AGENTS.md" ] && rowsay="; $(python3 tools/watch/carry_rows.py --check "$prev" "$full" 2>&1 | head -1 | cut -c1-200)"
      echo "CONFLICT #$n (after ${ok:-nothing}): $files: $with$rowsay" >&2
    fi
  done
  echo "$ok" ;;

build)
  timeout 60 git fetch -q origin main || { echo "could not fetch main"; exit 9; }
  nums="$*"   # in the order given (`plan` says which order merges)
  : > "$STATE/lot.heads.new"
  for n in $nums; do
    fetch_pr "$n" || { echo "could not fetch #$n"; exit 9; }
    full="$(git rev-parse "origin/pr$n")"
    st="$(member_now "$n")"
    [ "$st" = "OPEN $full finished" ] || { echo "#$n: '$st' is not OPEN and finished at ${full:0:7}"; exit 6; }
    takeable "$n" "$full" || { echo "#$n ${full:0:7} is not taken: $WHY ($(runs_of "$full"))"; exit 6; }
    echo "$n ${full:0:7}" >> "$STATE/lot.heads.new"
  done
  git checkout -q -B "$BRANCH" origin/main || exit 9
  git commit -q --allow-empty -m "WATCH: the lot of $(date -u '+%H:%M UTC, %-d %B') [skip ci]

The landing session's branch: main and the heads of the pull requests it
is testing together. Do not merge.

Agent: $NAME" || exit 9
  prev="$(git rev-parse origin/main)"; bad=0
  for n in $nums; do
    full="$(git rev-parse "origin/pr$n")"
    if git merge --no-ff -q -m "Lot: merge #$n (head ${full:0:7}) as it is

Agent: $NAME" "origin/pr$n" > "$STATE/merge.$n.log" 2>&1; then
      tree="$(git merge-tree --write-tree "$prev" "$full" | head -1)"
      prev="$(git commit-tree "$tree" -p "$prev" -p "$full" -m "chain $n")"
    else
      echo "CONFLICT #$n: $(git diff --name-only --diff-filter=U | tr '\n' ' ')"; git merge --abort; bad=5
      sed -i "/^$n /d" "$STATE/lot.heads.new"
    fi
  done
  if [ "$(git rev-parse 'HEAD^{tree}')" != "$(git rev-parse "$prev^{tree}")" ]; then echo "TREE MISMATCH"; exit 7; fi
  mv "$STATE/lot.heads.new" "$STATE/lot.heads"
  git rev-parse --short=7 origin/main > "$STATE/lot.main"; git rev-parse HEAD > "$STATE/lot.head"; git rev-parse HEAD > "$STATE/lot.asis"; rm -f "$STATE/lot.dirty"
  echo "lot built: head $(git rev-parse --short=7 HEAD) on main $(cat "$STATE/lot.main"): $(tr '\n' ' ' < "$STATE/lot.heads")"
  exit $bad ;;

full)
  # The lot (the numbers given, as they are; there may be none), and on it
  # what only this branch brings to main when the watch's own pull request
  # is merged: the commits of the branch `own` (the watch's changes to its
  # tools, written in a worktree beside the lot: `git worktree add -b own
  # /tmp/own origin/main`), the carried pull requests ($STATE/carry, lines
  # "N SHORTSHA"), the empty rows of "Open tasks", README's count of suites.
  # Then the checks that read them, and the push. Nothing is pushed when
  # one of those says no.
  # No pull request goes into a lot unread. "Taken as it is" is said of one
  # the landing session has read (tools/watch/readpr.sh N: its files, its
  # claim, what its merge changes outside its own files), and twice in three
  # watches on 29 November one was in a lot before that: #561 and #580 had
  # become finished between the reading of another and a command line that
  # ran `cands`, `plan` and `full` in one go. Nothing was wrong with either,
  # and nothing had looked.
  # A head that went back is taken when it is named here, and that is said.
  # `cands` leaves such a head alone until it moves; `build` asks whether a
  # head is finished and merges, not whether it went back. On 5 December
  # 2026 #793 was taken so, twelve hours after it had gone back, on the
  # person's word; that was meant, and nothing printed it. A number typed
  # from an old list would have gone in the same way.
  wentback=""
  for n in "$@"; do
    fetch_pr "$n" || { echo "full: could not fetch #$n; nothing was built"; exit 9; }
    h="$(git rev-parse "origin/pr$n")"
    if [ "$(cat "$STATE/read/$n" 2>/dev/null)" != "$h" ] && [ -z "${WATCH_UNREAD:-}" ]; then
      echo "full: #$n is at ${h:0:7} and was not read at that head: \`tools/watch/readpr.sh $n\` first. Nothing was built"
      exit 9
    fi
    if grep -qx "$n ${h:0:7}" "$STATE/sentback" 2>/dev/null; then
      wentback="$wentback #$n"
      echo "full: #$n went back at this head (${h:0:7}) and has not moved since. \`cands\` leaves it alone; it is taken here because it was named, and the report says on whose word"
    fi
  done
  "$0" build "$@"; rc=$?
  [ $rc -eq 0 ] || { echo "full: build said $rc; nothing more done"; exit 9; }
  asis="$(cut -d' ' -f1 "$STATE/lot.heads" | tr '\n' ',' | sed 's/,$//')"
  if git rev-parse -q --verify own > /dev/null; then
    base="$(git merge-base origin/main own)"
    if [ "$(git rev-parse own)" != "$base" ]; then
      git cherry-pick -x "$base..own" > "$STATE/land/pick.log" 2>&1 \
        || { echo "full: own's commits do not apply:"; tail -5 "$STATE/land/pick.log"; git cherry-pick --abort; exit 9; }
      echo "own: $(git rev-list --count "$base..own") commit(s)"
    fi
  fi
  carried=""
  : > "$STATE/lot.carried"   # lines "N SHORTSHA": what this lot carries, for `taken` and `endcheck`
  if [ -s "$STATE/carry" ]; then
    while read -r n want; do
      [ -n "$n" ] || continue
      fetch_pr "$n" || { echo "full: could not fetch #$n"; exit 9; }
      h="$(git rev-parse --short=7 "origin/pr$n")"
      st="$(timeout 30 gh pr view "$n" --json state --jq .state)"
      [ "$st" = "OPEN" ] || { echo "full: #$n is $st: not carried"; continue; }
      [ "$h" = "$want" ] || echo "full: #$n is at $h, it was at $want when it was first carried"
      # What needs a judgement is done by a script of the watch's own,
      # $STATE/hand/N.sh, between the merge and its commit: it is run in the
      # lot's tree with the merge begun, mends the files it names and adds
      # them, and prints what it did. Its output and its own lines go into
      # the commit, so that what was judged, and how, is on main with the
      # result. Until 7 December 2026 there was no such place: #870 (a
      # retired agent's, carried on the person's word) needed its ledger
      # written again from a run of the engine on the merge, the two numbers
      # of its row of README.md with it, and the row of its task struck, and
      # each tool here refuses all three by design. What the script leaves
      # unmerged goes on to the tools below, as before.
      hand="$STATE/hand/$n.sh"; handsaid=""
      git merge --no-ff --no-commit "origin/pr$n" > /dev/null 2>&1; mrc=$?
      u0="$(git diff --name-only --diff-filter=U | tr '\n' ' ')"
      if [ -f "$hand" ]; then
        if ! WATCH_PR="$n" WATCH_STATE="$STATE" bash "$hand" > "$STATE/land/hand$n.txt" 2>&1; then
          echo "full: #$n: $hand failed: $(tail -1 "$STATE/land/hand$n.txt" | cut -c1-200); left out"; git merge --abort; continue
        fi
        handsaid="
By hand, by a script of this watch ($hand), which printed:

$(fold -s -w 74 "$STATE/land/hand$n.txt" | sed 's/^/  /' | head -60)

The script:

$(grep -v '^[[:space:]]*$' "$hand" | cut -c1-160 | sed 's/^/  /' | head -80)
"
      fi
      if [ $mrc -eq 0 ] && [ -z "$handsaid" ]; then
        git commit -q -m "Carry #$n (head $h): it merges as it is now

Agent: $NAME" || echo "full: #$n: nothing to commit"
        echo "carried #$n $h: merged as it is"
      elif [ -n "$handsaid" ] && [ -z "$(git diff --name-only --diff-filter=U)" ]; then
        # The script left nothing unmerged (or nothing was, and it changed
        # what it changed).
        git commit -q -m "Carry #$n (head $h): its merge with main, with what was done to it by hand

${u0:+#$n does not merge with main, in: $u0
}Every other file is its own, as it is at $h.
$handsaid
Agent: $NAME" || echo "full: #$n: nothing to commit"
        echo "carried #$n $h: by hand: $(tail -1 "$STATE/land/hand$n.txt" | cut -c1-160)"
      else
        u="$(git diff --name-only --diff-filter=U | tr '\n' ' ')"
        # Two conflicts need no judgement: the table "Open tasks" of
        # AGENTS.md, and a ledger of answers that may only fall, which two
        # pull requests have each made shorter. On 5 December 2026 #817 and
        # #818 had each taken answers out of tests/computed/ledger.txt
        # (twenty and twelve) and changed the count in its first lines;
        # #818 landed, #817 went back for the ledger at 13:51 UTC, and its
        # agent's turn had ended. Until then anything but AGENTS.md was
        # "left out" here.
        # A third, since 6 December 2026: lines of README.md or ROADMAP.md
        # that each side changed in place and none of them both, which git
        # calls a conflict when the lines are neighbours (the rows of the
        # five lanes: #838 waited through three watches for them).
        # tools/watch/carry_lines.py takes each line from the side that
        # changed it, and refuses anything else.
        ledgers=""; lines=""; rest=""
        for f in $u; do
          case "$f" in tests/*ledger.txt) ledgers="$ledgers$f " ;; README.md|ROADMAP.md) lines="$lines$f " ;; *) rest="$rest$f " ;; esac
        done
        if [ -n "$rest" ] && [ "$rest" != "AGENTS.md " ]; then echo "full: #$n conflicts in: $u; left out"; git merge --abort; continue; fi
        : > "$STATE/land/carry$n.txt"
        if [ -n "$lines" ]; then
          # shellcheck disable=SC2086
          if ! python3 tools/watch/carry_lines.py $lines >> "$STATE/land/carry$n.txt" 2>&1; then
            echo "full: #$n: carry_lines refused: $(tail -1 "$STATE/land/carry$n.txt")"; git merge --abort; continue
          fi
          # shellcheck disable=SC2086
          git add $lines
        fi
        if [ -n "$ledgers" ]; then
          # shellcheck disable=SC2086
          if ! python3 tools/watch/carry_ledger.py "origin/pr$n" $ledgers >> "$STATE/land/carry$n.txt" 2>&1; then
            echo "full: #$n: carry_ledger refused: $(tail -1 "$STATE/land/carry$n.txt")"; git merge --abort; continue
          fi
          # shellcheck disable=SC2086
          git add $ledgers
        fi
        if [ -n "$rest" ]; then
          if ! python3 tools/watch/carry_rows.py "origin/pr$n" >> "$STATE/land/carry$n.txt" 2>&1; then
            echo "full: #$n: carry_rows refused: $(tail -1 "$STATE/land/carry$n.txt")"; git merge --abort; continue
          fi
          git add AGENTS.md docs/tasks
        fi
        git commit -q -m "Carry #$n (head $h): its conflict with main needed no judgement

#$n does not merge with main, in: $u
Every other file is its own, as it is at $h. What it did to the table
\"Open tasks\" was read from its own diff and done again to the table as it
is here (tools/watch/carry_rows.py); what it took out of a ledger of
answers was taken out of the ledger as it is here, and the count in its
head written again (tools/watch/carry_ledger.py, which does not run the
engine: the lane says whether the ledger is exact); a line of README.md or
ROADMAP.md that one side changed is that side's (tools/watch/carry_lines.py):

$(fold -s -w 74 "$STATE/land/carry$n.txt" | sed 's/^/  /' | head -40)
$handsaid
Agent: $NAME"
        echo "carried #$n $h: $(tail -1 "$STATE/land/carry$n.txt")"
      fi
      carried="$carried$n,"
      echo "$n $h" >> "$STATE/lot.carried"
    done < "$STATE/carry"
  fi
  # What holds no row any more: the pull requests this branch carried, whose
  # changes reach main through this branch alone. Not the members that are
  # merged as they are: until 29 November 2026 those were left out too, on
  # the grounds that their rows are in this tree. They are, and they reach
  # main by the member's own merge as well. At the end of that day's second
  # watch the move had taken out a finished row that stood under the row #568
  # had rewritten, #568 landed as it was, and GitHub would not merge the
  # watch's own pull request: with main as it was before #568 for a base,
  # main had changed a row and this branch had taken out the lines beside
  # it. (`git merge-tree` here merged it, from both bases.) A change beside
  # a member's row waits for the next watch, when the member is on main.
  except="$(echo "$carried" | sed 's/,$//')"
  # The table is for what is open: the rows whose task is finished go to
  # docs/tasks-done.md (since 29 November 2026; 29 of the 101 rows that
  # day), but for those that an open pull request holds or stands beside.
  # shellcheck disable=SC2086
  python3 tools/ci/check_rows.py --move-done ${except:+--except "$except"} > "$STATE/land/done.log" 2>&1 \
    || { echo "full: check_rows.py --move-done failed"; tail -3 "$STATE/land/done.log"; exit 9; }
  tail -1 "$STATE/land/done.log"
  # A row is its title and a link, and its text a file of docs/tasks/ (since
  # 30 November 2026: 270 of the 389 KB of AGENTS.md were the rows). A row
  # that an open pull request holds is a line that pull request is
  # rewriting, and stays whole until it has landed: so this is done again
  # with every lot, on main as it is then, and not once in a commit.
  # shellcheck disable=SC2086
  python3 tools/ci/check_rows.py --split ${except:+--except "$except"} > "$STATE/land/split.log" 2>&1 \
    || { echo "full: check_rows.py --split failed"; tail -3 "$STATE/land/split.log"; exit 9; }
  grep "not four cells" "$STATE/land/split.log" | head -5; tail -1 "$STATE/land/split.log"
  # shellcheck disable=SC2086
  python3 tools/ci/check_rows.py --write ${except:+--except "$except"} > "$STATE/land/rows.log" 2>&1; tail -1 "$STATE/land/rows.log"
  make metrics-suites > "$STATE/land/metrics.log" 2>&1 || { echo "full: make metrics-suites failed"; tail -3 "$STATE/land/metrics.log"; exit 9; }
  if [ -n "$(git status --porcelain)" ]; then
    git add -A
    git commit -q -m "Empty rows in \"Open tasks\" where no open pull request holds a row; README's count of suites

$(tail -1 "$STATE/land/done.log" | fold -s -w 76)
$(tail -1 "$STATE/land/split.log" | fold -s -w 76)
$(tail -1 "$STATE/land/rows.log" | fold -s -w 76)
README's count of suites is the one make metrics-suites writes: $(ls tests/suites/*.cpp | wc -l) files
in tests/suites and the suites of tests/test_suite.cpp.

Agent: $NAME"
  fi
  bad=0
  python3 tools/ci/check_docs.py --base origin/main > "$STATE/land/docs.log" 2>&1 || { bad=1; echo "check_docs failed"; grep -i 'fail' "$STATE/land/docs.log" | head -5; }
  python3 tools/ci/check_numbers.py > "$STATE/land/numbers.log" 2>&1 || { bad=1; echo "check_numbers failed"; tail -3 "$STATE/land/numbers.log"; }
  python3 tools/ci/check_suites.py > "$STATE/land/suites.log" 2>&1 || { bad=1; echo "check_suites failed"; tail -3 "$STATE/land/suites.log"; }
  for t in tools/ci/check_rows.py tools/ci/check_pr.py tools/ci/check_numbers.py tools/ci/check_suites.py tools/ci/check_ci_parts.py tools/watch/carry_rows.py tools/watch/carry_ledger.py tools/watch/carry_lines.py tools/ci/run_stretches.py; do
    python3 "$t" --self-test > "$STATE/land/self.log" 2>&1 || { bad=1; echo "$t --self-test failed"; tail -2 "$STATE/land/self.log"; }
  done
  [ "$(git log -1 --format=%B | grep -c 'skip ci')" = "0" ] || { bad=1; echo "the head commit's message holds the mark: no run would start"; }
  [ $bad -eq 0 ] || { echo "full: not pushed"; exit 9; }
  "$0" alone
  # `push` says "NOT pushed" with status 7 when GitHub does not have this
  # head (see there): the lot is then built here and tested by no run, and
  # nothing of it is announced.
  "$0" push > "$STATE/push.out" 2>&1; pushed=$?; tail -1 "$STATE/push.out"
  [ "$pushed" = 0 ] || { echo "full: the lot is built here and is NOT on GitHub, so no run tests it: mend what the line above says, then \`tools/watch/watch.sh push\`. Do not run \`taken\` before that says pushed"; exit 7; }
  git log --format='  %h %s' "$(cat "$STATE/lot.asis")..HEAD" --first-parent | cut -c1-110
  echo "full: as is: ${asis:-none}; carried: ${carried:-none}; head $(git rev-parse --short=7 HEAD) on main $(cat "$STATE/lot.main")${wentback:+; taken at a head that went back:$wentback}"
  # What comes next is said here. `taken` tells each pull request of the lot
  # that it is in test, and to push nothing more. On the evening of 30
  # November 2026 #609 was in a lot for twelve minutes and landed without
  # having been told: the command was not typed.
  [ -z "${asis:-}${carried:-}" ] || echo "next: tools/watch/watch.sh taken $(date -u +%H:%M)"
  # The lot is what was named to `full`, and what was named came from a
  # list. On 8 December 2026 (the watch of 19:15 UTC) the list was the one
  # of the watch's first minute, which has only what can be taken as it is:
  # #966, finished 76 minutes before the watch and in conflict with main in
  # one line of README.md that the landing session carries, waited through
  # the watch untried, and #930's new head, pushed two minutes before the
  # lot was built, was seen eighteen minutes after. `cands` has both.
  echo "next: tools/watch/watch.sh cands (what is finished and in no lot: one in conflict with main that can be carried, a new head on one that went back)" ;;

alone)
  # `full` asks this of every lot; `land last` says, of a lot of which it
  # said no, that GitHub is to be asked. (tools/watch/land_test.sh has both.)
  [ -s "$STATE/lot.asis" ] && [ -s "$STATE/lot.main" ] || { echo "alone: no lot was built"; exit 9; }
  if files="$(from_main_alone "$(cat "$STATE/lot.asis")" HEAD "$(cat "$STATE/lot.main")")"; then
    rm -f "$STATE/lot.dirty"
    [ "$(git rev-parse "$(cat "$STATE/lot.asis")^{tree}")" = "$(git rev-parse "$(cat "$STATE/lot.main")^{tree}")" ] \
      || echo "alone: from main alone, the head merges with main and the lot's pull requests"
    exit 0
  fi
  echo "$files" > "$STATE/lot.dirty"
  echo "alone: from main alone, the head and main with the lot's pull requests do not merge: $(echo $files). Landed as the last lot (\`land last\`), GitHub may find the watch's own pull request in conflict with main: it did on 29 November and on 3 December, and it did not on 5 December. What is put on top of the lot changes a line that a member changed, or one beside it: \`git diff $(cut -c1-7 "$STATE/lot.asis") HEAD -- $(echo $files)\`. The lot is tested and landed as it is, as the last one too; \`endcheck\` asks GitHub when it is on main, and when GitHub says no, the end of the watch wants \`full\` with no number and its run"
  exit 1 ;;

push)
  git rev-parse HEAD > "$STATE/lot.head"
  # "pushed" is said of what GitHub has, and of nothing else. Until 11
  # December 2026 this was `git push … | tail -1; date '+pushed %H:%M:%S'`:
  # the status was tail's, and the word was printed whatever git had said.
  # That night a push of Junco's was refused (its checkout had no
  # remote-tracking ref of the branch, so the lease had nothing to compare
  # with), the tool said "pushed", and the lot was announced on the board
  # as in test with no run behind it; Junco found it by asking the remote
  # (#219, 7608642708). So the remote is asked here: status 7 and "NOT
  # pushed" unless the branch there is this head.
  pushout="$(git push -q --force-with-lease origin "$BRANCH" 2>&1)"; pushrc=$?
  there="$(timeout 40 git ls-remote origin "refs/heads/$BRANCH" 2>/dev/null | cut -f1)"
  if [ "$pushrc" != 0 ] || [ "$there" != "$(cat "$STATE/lot.head")" ]; then
    echo "NOT pushed: git push ended with status $pushrc and GitHub has ${there:-nothing} as $BRANCH, where the lot's head is $(cat "$STATE/lot.head"): $(echo "$pushout" | tail -1 | cut -c1-200)"
    exit 7
  fi
  date -u '+pushed %H:%M:%S'; date +%s > "$STATE/lot.pushed" ;;

lot)
  [ -s "$STATE/lot.head" ] || { echo "no lot"; exit 4; }
  head="$(cat "$STATE/lot.head")"
  main_now="$(timeout 20 git ls-remote origin refs/heads/main | cut -c1-7)"
  [ -n "$main_now" ] || { echo "lot: could not read main"; exit 4; }
  if [ "$main_now" != "$(cat "$STATE/lot.main")" ]; then echo "lot: MAIN MOVED $(cat "$STATE/lot.main") -> $main_now"; exit 2; fi
  # Every member is open, at the head the lot holds, and finished still. An
  # agent that finds something after its last push makes its pull request a
  # draft again and puts `WIP:` back (#523 did, 28 November, 13:06, with no
  # watch on). Until that day nothing here asked: GitHub says CLEAN of a
  # draft whose run passed, so `land` would have merged the members before
  # it and been refused at the draft, with a part of the lot on main; and
  # one that only had its `WIP:` back would have been merged as it was.
  # (tools/watch/land_test.sh has both.)
  while read -r n sha; do
    [ -n "$n" ] || continue
    read -r is at word <<< "$(member_now "$n")"; st="$is ${at:0:7} $word"
    # No answer is not an answer: on 29 November, with GitHub giving 504s, this
    # said "#574 is '  '" of a member that had not changed, and 3 for it.
    [ -n "$is" ] || { echo "lot: #$n could not be read (no answer from GitHub): ask again"; exit 4; }
    if [ "$st" != "OPEN $sha finished" ]; then echo "lot: #$n is '$st', the lot holds it finished at $sha"; exit 3; fi
  done < "$STATE/lot.heads"
  while read -r n sha; do   # a member that was taken while its own run was going: has that run failed?
    [ -n "$n" ] || continue
    grep -qx "$n $sha" "$STATE/notits" 2>/dev/null && continue   # failed before it was taken, and not for its change
    own="$(runs_of "$(git rev-parse "origin/pr$n")")"
    case "$own" in *failure*|*timed_out*) echo "lot: #$n's own run failed ($own): build the lot again without it"; exit 5 ;; esac
  done < "$STATE/lot.heads"
  runs="$(runs_of "$head")"
  echo "lot $(date -u '+%H:%M:%S') ${head:0:7} main $main_now: ${runs:-no check runs yet}"
  # No run, minutes after the push: GitHub is late with it, and it comes. On
  # 4 December 2026 the head pushed at 00:40:40 had no run at 00:43, and the
  # landing session put the label `lot` on its pull request and took it off,
  # which starts a run as a push does. GitHub was late with both: one run
  # came at 00:45:12 and the other at 00:51:29, and the second ended the
  # first, six minutes in, with 14 of its 21 jobs passed. (`main`'s run after
  # that watch's last merge came twelve minutes late.) So this says to wait.
  if [ -z "$runs" ] && [ -s "$STATE/lot.pushed" ]; then
    late=$(( $(date +%s) - $(cat "$STATE/lot.pushed") ))
    [ "$late" -lt 90 ] || echo "lot: no run $((late / 60)) min $((late % 60)) s after the push: GitHub is late with it. Wait for it: a run started another way (the label \`lot\` on and off) comes as well, late too, and ends this one"
  fi
  if whole "$head"; then
    # READY is "`land` will merge it". Under the rule on main it will not
    # while a run is going on a member's own head: GitHub goes by the last
    # check run of each job, and reports BLOCKED until the two it wants have
    # passed again. On 28 November at 17:07:46 somebody put the label `lot`
    # on #547 and took it off, five minutes after it was taken, which starts
    # every job; the lot's run passed 26 seconds later, this said READY, and
    # `land` answered "STOP, nothing merged ... Wait for it" for three
    # minutes and a half. That wait is said here now, as a run still going.
    while read -r n sha; do
      [ -n "$n" ] || continue
      full="$(git rev-parse "origin/pr$n")"
      [ "$(github_says "$n")" = "BLOCKED" ] || continue
      own="$(runs_of "$full")"
      if [[ "$own" == *in_progress* || "$own" == *queued* || "$own" == *pending* ]]; then
        echo "lot: the lot's run has passed, and #$n's own run is still going (${own:0:90}): GitHub reports BLOCKED until the two checks of the rule on main have passed on ${full:0:7} again"
        exit 4
      fi
    done < "$STATE/lot.heads"
    echo READY; exit 0
  fi
  case "$runs" in
    *failure*|*cancelled*|*timed_out*)
      timeout 30 gh api "repos/$R/commits/$head/check-runs?per_page=100" --jq '.check_runs[] | select(.conclusion != "success" and .conclusion != null) | "   \(.name): \(.conclusion) (job \(.id))"'; exit 2 ;;
    *) exit 4 ;;
  esac ;;

rehead)
  # A head moved under the lot (exit 3 of `lot`). When its agent only merged
  # `main` into it, `main` and the heads as they are now still give the tree
  # the lot holds: the run that is going is a run on them, and the lot goes
  # on with the new head. 0 it does; 2 main moved; 3 a head that is not
  # takeable, or a conflict; 7 another tree.
  timeout 60 git fetch -q origin main || exit 9
  [ "$(git rev-parse --short=7 origin/main)" = "$(cat "$STATE/lot.main")" ] || { echo "main moved"; exit 2; }
  prev="$(git rev-parse origin/main)"; : > "$STATE/lot.heads.new"; moved=""
  while read -r n sha; do
    fetch_pr "$n" || exit 9
    full="$(git rev-parse "origin/pr$n")"
    st="$(member_now "$n")"
    [ "$st" = "OPEN $full finished" ] || { echo "#$n: '$st' is not OPEN and finished at ${full:0:7}"; exit 3; }
    if [ "${full:0:7}" != "$sha" ]; then
      takeable "$n" "$full" || { echo "#$n moved to ${full:0:7}, and that head cannot be taken: $(runs_of "$full")"; exit 3; }
      moved="$moved #$n $sha->${full:0:7}"
    fi
    tree="$(git merge-tree --write-tree "$prev" "$full" | head -1)"
    git merge-tree --write-tree "$prev" "$full" >/dev/null 2>&1 || { echo "#$n at ${full:0:7} does not merge after the ones before it"; exit 3; }
    prev="$(git commit-tree "$tree" -p "$prev" -p "$full" -m "chain $n")"
    echo "$n ${full:0:7}" >> "$STATE/lot.heads.new"
  done < "$STATE/lot.heads"
  if [ "$(git rev-parse "$prev^{tree}")" = "$(git rev-parse "$(cat "$STATE/lot.asis")^{tree}")" ]; then
    mv "$STATE/lot.heads.new" "$STATE/lot.heads"; echo "the lot goes on, on the same tree:${moved:- no head had moved}"
  else
    echo "main and the heads as they are now give another tree than the lot's:$moved"; exit 7
  fi ;;

between)
  # Since 10 December 2026 nobody merges their own pull request: everything
  # lands through a watch, and what stands between two watches of this
  # session is the other landing session's lots and its own pull request.
  # Each is read here: a member of a lot by the lot's run and, for the last,
  # by the tree that run passed on; a merge by its agent is `!!` when the
  # head had the rule (its tools/ci/check_pr.py has NOBODY_MERGES, so its own
  # `merge N` said "do not merge"), and `ok` with that said when the head was
  # older than the rule and was still told "ready". What follows is how it
  # was until then, and still what is asked of such an older head.
  #
  # With no watch on, each agent merged its own pull request when
  # `check_pr.py merge N` said "ready": main in the head, every job passed on
  # that commit. Nothing but that command asks, and GitHub's rule wants the
  # two checks on the head and no more (it cannot want main in the branch: a
  # lot of several pull requests could not land). So the landing session
  # reads, at the start of a watch, what was merged since the last one. It
  # did so with a line of shell that it wrote anew each time. On 30 November
  # 2026 that line showed #590, merged 31 commits behind main on a run three
  # hours old: a tree no run had passed on, which main's own run then passed.
  #
  # `merge N` says "ready" without main in the head in two cases, and both
  # are meant: main has moved by commits that change only documents and the
  # checks that read them, or the pull request itself changes nothing else
  # (`merge_lines` in tools/ci/check_pr.py: "no new CI run for that"). Until
  # 5 December 2026 this command called both `!!`, as it does a head that
  # lacks main's code. On the 4th, at 21:17 and 21:33, Tern merged #794 (four
  # rows of the table struck) and Whimbrel #790 (three commits behind, which
  # were #794's): each had asked `merge N`, each said so on its pull request,
  # and the next watch began with two lines that said they had not. Now such
  # a merge is `ok`, with the reason and with what main's own run said: that
  # run is then the first on the merged tree, and `!!` when it failed.
  since="${1:-}"; [ -n "$since" ] || { echo "between COMMIT [TO]: the merge on main that ended the last watch"; exit 9; }
  timeout 60 git fetch -q origin main || { echo "between: main could not be fetched"; exit 9; }
  bad=0
  for m in $(git log --first-parent --reverse --format=%H "$since..${2:-origin/main}"); do
    p1="$(git rev-parse "$m^1")"; p2="$(git rev-parse -q --verify "$m^2")"
    what="$(git log -1 --format=%s "$m" | grep -o '#[0-9]*' | head -1) $(git log -1 --format=%cd --date=format:'%d %H:%M' "$m")"
    [ -n "$p2" ] || { echo "!! ${m:0:7} $what: a commit straight on main, no merge: $(git log -1 --format=%s "$m" | cut -c1-70)"; bad=1; continue; }
    text="$(git log -1 --format=%B "$m")"
    by="$(echo "$text" | grep -o 'Landed by the landing session ([A-Za-z]*)' | head -1 | sed 's/.*(//; s/)//')"
    if [ -n "$by" ] && echo "$text" | grep -q 'of this lot (' && echo "$text" | grep -q 'in one CI run on [0-9a-f]\{7,40\}'; then
      # A member of a lot, landed by a landing session as it was: main is not
      # in its head and its own run is the short one, both by design. What is
      # asked is the lot's run, on the commit the text names, and of the last
      # member that main got the tree that run passed on.
      lot="$(echo "$text" | grep -o 'in one CI run on [0-9a-f]\{7,40\}' | head -1 | sed 's/.* //')"
      members="$(echo "$text" | grep -o 'of this lot ([^)]*)' | head -1 | sed 's/of this lot //')"
      full="$(git rev-parse -q --verify "$lot^{commit}" 2>/dev/null)"
      # A lot's head is on GitHub but not under any branch once the watch's
      # branch has been built again, and a commit like that is fetched by
      # its whole name only: GitHub is asked for it. (Junco keeps one
      # `WATCH:` pull request for all its watches, so every lot of its is
      # such a commit by the next one: `!! #995 ... 154f44a is not to be
      # had`, 10 December 2026.)
      if [ -z "$full" ]; then
        whole_name="$(timeout 30 gh api "repos/$R/commits/$lot" --jq .sha 2>/dev/null)"
        [[ "$whole_name" =~ ^[0-9a-f]{40}$ ]] && timeout 60 git fetch -q origin "$whole_name" 2>/dev/null
        full="$(git rev-parse -q --verify "${whole_name:-$lot}^{commit}" 2>/dev/null)"
      fi
      lruns="$(runs_of "${full:-$lot}")"; why=""
      case "$lruns" in *failure*|*timed_out*|*cancelled*|*in_progress*|*queued*|*skipped*|"") why="the lot's run on ${lot:-a commit the text does not name}: ${lruns:-no check runs}" ;; esac
      if echo "$text" | grep -q 'the last of this lot'; then
        if [ -z "$full" ]; then why="${why:+$why; }the lot's commit $lot is not to be had, so the tree is not compared"
        else
          # What main is to have after the last member is main with the
          # members as they were: the lot's head less what only the watch's
          # own pull request brings (its commits, README's count). That is
          # the lot's last `Lot: merge #N` commit. The head itself is the
          # tree only when the watch brings nothing of its own.
          asis="$(git log --first-parent --format='%H %s' "$full" 2>/dev/null | grep -m1 -E '^[0-9a-f]{40} Lot: merge #' | cut -d' ' -f1)"
          if [ "$(git rev-parse "$m^{tree}")" = "$(git rev-parse "$full^{tree}")" ]; then last=", the last: main's tree after it is the tree of $lot"
          elif [ -n "$asis" ] && [ "$(git rev-parse "$m^{tree}")" = "$(git rev-parse "$asis^{tree}")" ]; then last=", the last: main's tree after it is main with the lot's members as they were (${asis:0:7}, in $lot)"
          else why="${why:+$why; }main's tree after it is not the tree of $lot, which the lot's run passed on, nor that of main with its members"; last=""; fi
        fi
      else last=""; fi
      if [ -n "$why" ]; then echo "!! $what ${p2:0:7}: landed by $by in the lot $members: $why"; bad=1
      else echo "ok $what ${p2:0:7}: landed by $by in the lot $members, whose run on $lot passed ($lruns)$last"; fi
      continue
    fi
    # A watch's own pull request: its merge says so in the first line of its
    # text, or the gate does. The text is what a session wrote that day. On
    # 10 December 2026, at 20:56 UTC, the text of #1038's merge began "The
    # landing session's own pull request for the watch of ..." (written anew
    # for that watch, the title line left out), and at 22:29 Junco's `between`
    # said `!! #1038 ... merged by its agent` of a watch's own pull request
    # for which the gate had opened 22 seconds before its merge. What the
    # gate did stands on the head: its status, which GitHub's token posts and
    # no session's can, names the session whose watch landed that commit
    # (tools/ci/gate.py, `description`), and the gate opens for a session's
    # own pull request only when it is its watch's (`WATCH:` in its title).
    # GitHub is asked for the two only where the text does not say.
    own_watch=""; echo "$text" | sed -n 3p | grep -q -E '^(WATCH:|The watch of )' && own_watch=1
    gated=""
    if [ -z "$own_watch" ] && [ -z "$by" ]; then
      gated="$(gate_said "$p2")"; gated="${gated%% now (*}"; num="${what%% *}"; num="${num#\#}"
      if [[ "$gated" == *"'s watch lands #$num at "* ]] && [[ "$(timeout 30 gh pr view "$num" --json title --jq .title 2>/dev/null)" == WATCH:* ]]; then own_watch=2; fi
    fi
    runs="$(runs_of "$p2")"; why=""; meant=""; lotted=""
    if ! git merge-base --is-ancestor "$p1" "$p2"; then
      behind="$(git rev-list --count "$p2..$p1")"; base="$(git merge-base "$p1" "$p2")"
      # A watch's own pull request after `land last`: main has its lot's
      # members as GitHub's merges, the head has them as the lot's own, so
      # main is never in the head by its commits, and the merge puts the
      # head's tree on main: the tree every job passed on. Until 10 December
      # 2026 this was read by the commits alone, and Junco's `between` said
      # `!! #1023 ... main was not in the head (2 commits behind)` of
      # Lander's watch, whose two members had landed a minute before.
      if [ -n "$own_watch" ] && [ "$(git rev-parse "$m^{tree}")" = "$(git rev-parse "$p2^{tree}")" ]; then
        lotted="main had $behind commit(s) that the head had not, GitHub's merges of what its lot landed, and the merge's tree is the head's"
      elif quick_only "$base" "$p1"; then meant="main had $behind commit(s) that the head had not, and they change only documents and the checks that read them"
      elif quick_only "$base" "$p2"; then meant="main had $behind commit(s) that the head had not, and the pull request changes only documents and the checks that read them"
      else why="main was not in the head ($behind commits behind)"
      fi
    fi
    # With main not in the head the merge's tree cannot be the head's: that is
    # said once, by the line above or by `meant`.
    [ -n "$meant" ] || [ "$(git rev-parse "$m^{tree}")" = "$(git rev-parse "$p2^{tree}")" ] || why="${why:+$why; }the merge's tree is not the head's"
    case "$runs" in *failure*|*timed_out*|*cancelled*|*in_progress*|*queued*|"") why="${why:+$why; }on the head: ${runs:-no check runs}" ;; esac
    # Two more that are not the landing session's own merges (those say
    # "Landed by the landing session" in their text, and a member of a lot is
    # taken on its short run by design: the lot's run had every job). On 6
    # December 2026, at 15:05:58 UTC, #859 was merged by its agent five and a
    # half minutes after its last push, on the eleven jobs of the short run,
    # while a watch was on and 27 seconds after the run of a lot of nine had
    # passed: main moved under the lot, which was built and run again. This
    # command said "ok #859" of it: main was in its head and nothing had
    # failed. `merge N` starts every job and says "not ready" until they have
    # passed, and says "do not merge" while a watch is on.
    if ! git log -1 --format=%B "$m" | grep -q "Landed by the landing session"; then
      case "$runs" in *skipped*)
        quick_only "$(git merge-base "$p1" "$p2")" "$p2" \
          || why="${why:+$why; }merged on the short run, which \`merge N\` never calls ready: jobs were skipped on the head ($runs), and it changes more than documents" ;;
      esac
      began="$(cat "$STATE/began" 2>/dev/null)"
      if [ -n "$began" ] && [ -f "$STATE/end" ] && [ "$(git log -1 --format=%ct "$m")" -ge "$began" ]; then
        why="${why:+$why; }merged at $(git log -1 --format=%cd --date=format:'%H:%M:%S' "$m") UTC while this watch was on, and not by the landing session"
      fi
    fi
    own=""; [ -z "$why$meant" ] || own="$(runs_of "$m")"
    case "$meant:$own" in ?*:*failure*|?*:*timed_out*|?*:*cancelled*) why="$meant, and main's own run, the first on that tree, did not pass" ;; esac
    # Who merged it. Not a landing session, and not a watch's own: its agent.
    who=""
    if [ "$own_watch" = 2 ]; then who="; a watch's own pull request, by the gate (\"$gated\") and its title: its merge's text does not say so"
    elif [ -n "$own_watch" ]; then who="; a watch's own pull request"
    elif [ -z "$by" ]; then
      # The gate opened under a landing session's name and the merge is not
      # the tool's: that session merged another's pull request by hand, or a
      # session that is none used its name (tools/ci/gate.py: "it is no
      # identity"). Said with the `!!`, for the landing session to read.
      [ -z "$gated" ] || why="${why:+$why; }the gate had opened for this head (\"$gated\"), and the merge's text is not a landing session's"
      if git show "$p2:tools/ci/check_pr.py" 2>/dev/null | grep -q '^NOBODY_MERGES = '; then
        why="${why:+$why; }merged by its agent at $(git log -1 --format=%cd --date=format:'%H:%M:%S' "$m") UTC, and nobody merges their own pull request since 10 December 2026: its head had that rule, and its own \`merge N\` said \"do not merge\" (\`watch.sh rule N FILE\`)"
      else
        who="; merged by its agent, on a head older than the rule of 10 December 2026 (its own \`merge N\` still said \"ready\"): it is tried in the browser like one of a lot"
      fi
    fi
    if [ -n "$why" ]; then
      echo "!! $what ${p2:0:7}: $why. main's own run on ${m:0:7}: $own"; bad=1
    elif [ -n "$lotted" ]; then
      echo "ok $what ${p2:0:7}: $lotted; on the head: $runs$who"
    elif [ -n "$meant" ]; then
      echo "ok $what ${p2:0:7}: $meant: \`merge N\` asks no new run for that. On the head: $runs; main's own run on ${m:0:7}: ${own:-none yet}$who"
    else
      echo "ok $what ${p2:0:7}: main in the head, the merge's tree is the head's; $runs$who"
    fi
  done
  exit $bad ;;

squash)
  # A pull request whose history must not reach main lands as one commit:
  # `gh pr merge --squash` gives main the tree a merge would have given, and
  # none of the pull request's own commits. On 30 November 2026 #621 had
  # committed 1,480 files of node_modules/ and taken them out again in a
  # second commit, as it was told: its tree was right, and a merge would
  # have put 1,601 objects, 17.9 MB of them, into the history of main for
  # good (2.8 MB packed, where the whole repository was 31).
  # The lot's branch has merged its head, so that branch must not be what
  # the watch's own pull request ends with: `endcheck` says no until `full`
  # with no number has built the branch again.
  n="${1:?squash N why}"; why="${2:?squash N why}"
  grep -qx "$n" "$STATE/squash" 2>/dev/null || echo "$n" >> "$STATE/squash"
  echo "$n $why" >> "$STATE/squash.why"
  echo "squash: #$n lands as one commit ($why). After it has landed: \`full\` with no number, so that this branch has none of its commits" ;;

endcheck)
  # The checks of the end of a watch, in one place. Until 29 November 2026
  # they were made by hand, and one was missing: whether GitHub will merge
  # the watch's own pull request was asked of git here (`merge-tree`), not of
  # GitHub. That afternoon git here said yes and GitHub said "dirty", after
  # the text had been written (#577 tells it); it was put right by building
  # the branch again on main, which took ten minutes.
  n="${1:-}"; bad=0
  [ -n "$n" ] || { echo "endcheck N: the number of the watch's own pull request"; exit 9; }
  [ -s "$STATE/lot.head" ] && [ -s "$STATE/lot.asis" ] || { echo "endcheck: no lot was built"; exit 9; }
  head="$(cat "$STATE/lot.head")"
  timeout 60 git fetch -q origin main || { echo "endcheck: main could not be fetched: ask again"; exit 9; }
  no() { echo "NO  $*"; bad=1; }
  remote="$(timeout 30 git ls-remote origin "refs/heads/$BRANCH" | cut -c1-40)"
  if [ "$remote" = "$head" ]; then echo "ok  the branch on GitHub is the lot's head, ${head:0:7}"
  else no "the branch on GitHub is at ${remote:0:7}, and the lot's head is ${head:0:7}: \`push\`, and let its run pass"; fi
  if [ "$(git rev-parse 'origin/main^{tree}')" = "$(git rev-parse "$(cat "$STATE/lot.asis")^{tree}")" ]; then
    echo "ok  main ($(git rev-parse --short=7 origin/main)) has the tree of main with the lot's pull requests as they were"
  else no "main ($(git rev-parse --short=7 origin/main)) has not the tree of main with the lot's pull requests: one of them is not merged, or something else was. \`full\` again on main as it is"; fi
  tree="$(git merge-tree --write-tree origin/main "$head" 2>/dev/null | head -1)"
  if [ -n "$tree" ] && [ "$tree" = "$(git rev-parse "$head^{tree}")" ]; then echo "ok  main and the head merge, here, to the head's tree"
  else no "main and the head do not merge to the head's tree here"; fi
  if whole "$head"; then echo "ok  every job passed on ${head:0:7}"; else no "not every job has passed on ${head:0:7}: $(runs_of "$head")"; fi
  gs="$(github_says "$n")"
  case "$gs" in
    CLEAN|UNSTABLE) echo "ok  GitHub says it can merge #$n ($gs)" ;;
    BLOCKED) echo "ok  GitHub finds no conflict in #$n (BLOCKED: what the rule on main wants has not passed on its head yet)" ;;
    BEHIND) no "GitHub says #$n is BEHIND: a rule on main wants main in the branch (\`tools/watch/watch.sh rule\` says what is in force)" ;;
    DIRTY) no "GitHub says #$n is in conflict with main, whatever git says here. Do not write its text yet: \`full\` with no number builds the branch again on main as it is, with one merge base where there were two, and its run has to pass" ;;
    *) no "GitHub has not said whether it can merge #$n ('$gs'): ask again in a few seconds" ;;
  esac
  # One that was sent back and has not moved since is its agent's again, and
  # not waiting for anybody here: `cands` leaves it alone for that. Until
  # 3 December 2026 this line counted it: asked at 02:55 UTC it said NO of
  # #673, which had been sent back at 02:27 for the name of a file, with
  # nothing from its agent after.
  waiting=""; back=""
  while read -r m full what _; do
    [ "$what" = "fin" ] && [ "$m" != "$n" ] || continue
    # One that this lot carries is not waiting: it is in the head that is
    # asked about here. On 7 December 2026 this said NO of #894 with the
    # lot that carried it in test.
    if grep -q "^$m ${full:0:7}$" "$STATE/lot.carried" 2>/dev/null; then continue; fi
    if grep -q "^$m ${full:0:7}$" "$STATE/sentback" 2>/dev/null; then back="$back#$m "; else waiting="$waiting#$m "; fi
  done < <(open_ones)
  if [ -n "$waiting" ]; then no "finished and not taken: $waiting"
  elif [ -n "$back" ]; then echo "ok  nothing is finished and waiting (${back% }: sent back, and its head has not moved since; say so under \"Open at the end\")"
  else echo "ok  nothing is finished and waiting"; fi
  while read -r m; do
    [ -n "$m" ] || continue
    if git merge-base --is-ancestor "origin/pr$m" "$head" 2>/dev/null; then
      no "the branch has the commits of #$m, which landed as one commit so that they do not reach main: \`full\` with no number builds it again without them"
    else echo "ok  the branch has none of the commits of #$m, which landed as one commit"; fi
  done < <(cat "$STATE/squash" 2>/dev/null)
  exit $bad ;;

wait)
  limit="${1:-240}"; start="$(date +%s)"; rc=4
  while :; do
    "$0" lot > "$STATE/lot.out" 2>&1; rc=$?
    if [ $rc -eq 3 ] && "$0" rehead > "$STATE/rehead.out" 2>&1; then cat "$STATE/rehead.out"; continue; fi
    [ $rc -ne 4 ] && break
    [ $(( $(date +%s) - start + 20 )) -ge "$limit" ] && break
    sleep 20
  done
  tail -3 "$STATE/lot.out"; echo "lot: exit $rc"
  "$0" look | tail -8
  exit $rc ;;

land)
  # tools/watch/land_test.sh runs this in a made-up repository: what is
  # merged, in which order and under which mark, and each way of stopping.
  last="${1:-}"
  # A lot of which `alone` said no lands as the last one all the same, and
  # GitHub is asked about the watch's own pull request when the lot is on
  # main. Until 5 December 2026 this stopped here ("nothing merged"), on a
  # guess that was wrong that day (see `from_main_alone`). The members are
  # tested and land in either case; what the guess is about is whether the
  # end of the watch needs one more run.
  maybe=""
  if [ "$last" = "last" ] && [ -s "$STATE/lot.dirty" ]; then maybe="$(tr '\n' ' ' < "$STATE/lot.dirty")"; fi
  "$0" lot > "$STATE/lot.out" 2>&1; rc=$?
  if [ $rc -eq 3 ] && "$0" rehead; then "$0" lot > "$STATE/lot.out" 2>&1; rc=$?; fi
  [ $rc -eq 0 ] || { cat "$STATE/lot.out"; echo "STOP: the lot is not READY"; exit 1; }
  head="$(cat "$STATE/lot.head")"; main7="$(cat "$STATE/lot.main")"
  want="$(git rev-parse "$(cat "$STATE/lot.asis")^{tree}")"
  nums="$(cut -d' ' -f1 "$STATE/lot.heads" | tr '\n' ' ')"; final="$(tail -1 "$STATE/lot.heads" | cut -d' ' -f1)"
  all="$(echo $nums | sed -E 's/([0-9]+)/#\1/g; s/ /, /g')"
  while read -r n sha; do
    full="$(git rev-parse "origin/pr$n")"
    st="$(member_now "$n")"
    [ "$st" = "OPEN $full finished" ] || { echo "STOP, nothing merged: #$n is '$st', the lot holds it finished at ${full:0:7}"; exit 3; }
    takeable "$n" "$full" || { echo "STOP, nothing merged: #$n is not green on ${full:0:7}: $(runs_of "$full")"; exit 3; }
  done < "$STATE/lot.heads"
  # The board first (`unread_about` says why): what another wrote of a
  # member since the lot was pushed is read and answered before the gate
  # is asked for anything.
  # shellcheck disable=SC2086
  unread_about "$(cat "$STATE/lot.pushed" 2>/dev/null || stat -c %Y "$STATE/lot.head")" $nums || exit 8
  # The gate, for the whole lot at once and before GitHub is asked: under a
  # rule that wants its status every head is BLOCKED until it is there.
  pairs=""
  while read -r n sha; do pairs="$pairs $n:$(git rev-parse "origin/pr$n")"; done < "$STATE/lot.heads"
  [ -z "$pairs" ] || gate_for $pairs || exit 6
  while read -r n sha; do
    full="$(git rev-parse "origin/pr$n")"
    # Asked of every one before the first is merged: a lot of which GitHub
    # merges the first and refuses the second leaves main with a tree that no
    # run passed on. An own run that is still going under a rule on main is
    # BLOCKED too: wait for it, and land again. (DIRTY is not asked for: one
    # that carries the head of the one before it can be in conflict with
    # main until that one is merged.)
    gs="$(github_says_open "$n")"
    case "$gs" in BLOCKED|BEHIND) ruled_out "$n" "$full" "$gs"; echo "STOP, nothing merged: #$n: $WHY"; exit 6 ;; esac
    title="$(timeout 30 gh pr view "$n" --json title --jq .title)"
    if [ "$n" = "$final" ] && [ "$last" != "last" ]; then
      printf '%s\n\nLanded by the landing session (%s) as it is at %s: the last of this lot (%s), tested together with main %s in one CI run on %s, every job passed. With this merge main has the tree that run passed on, and its own run is there to save the compiled objects for the runs that follow: [objects only] (.github/workflows/ci.yml).\n' "$title" "$NAME" "${full:0:7}" "$all" "$main7" "${head:0:7}" > "$STATE/land/body$n.txt"
    else
      printf '%s\n\n[skip ci] Landed by the landing session (%s) as it is at %s: one of this lot (%s), tested together with main %s in one CI run on %s, every job passed. CI runs on main once for the lot, with the last of its merges.\n' "$title" "$NAME" "${full:0:7}" "$all" "$main7" "${head:0:7}" > "$STATE/land/body$n.txt"
    fi
  done < "$STATE/lot.heads"
  # The merges are the session's own commands, not this script's. Until 10
  # December 2026 the loop that stood here ran `gh pr merge` itself, with
  # its output in a file. A session's merge is a command of its own, the
  # last of its chain, with its output and its status in the open (the
  # platform's rule for every session; it is how a merge is seen to have
  # happened), and Junco, bound by that rule, would not run `land` and
  # said so, after it had merged a lot by hand for the same reason
  # (#1005, #993). So this writes the lot's merges down in their order
  # and prints the first; `merged N` after each asks GitHub what became of
  # it and prints the next.
  : > "$STATE/land/queue"; : > "$STATE/land/done"
  while read -r n sha; do
    how="--merge"; grep -qx "$n" "$STATE/squash" 2>/dev/null && how="--squash"   # `squash N`: one commit, see there
    echo "$n $(git rev-parse "origin/pr$n") $how $STATE/land/body$n.txt" >> "$STATE/land/queue"
  done < "$STATE/lot.heads"
  echo "lot $head $main7 $want" > "$STATE/land/kind"; echo "$maybe" > "$STATE/land/maybe"
  next_merge; exit $? ;;

merged)
  # After each merge of `land` or `once`: what became of #N, and what is next.
  n="${1:?merged N}"
  [ -s "$STATE/land/queue" ] || { echo "merged: no lot is being landed (\`land\` or \`once N\` first)"; exit 9; }
  read -r qn full how body <<< "$(next_of_queue)"
  [ -n "$qn" ] || { echo "merged: every merge of this lot has been made"; exit 0; }
  [ "$qn" = "$n" ] || { echo "merged: #$n is not the next of this lot: #$qn is"; exit 9; }
  is=""; for i in 1 2 3; do
    is="$(timeout 30 gh pr view "$n" --json state,headRefOid --jq '"\(.state) \(.headRefOid)"' 2>/dev/null)"
    [ "$is" = "MERGED $full" ] && break
    sleep "${GATE_PAUSE:-3}"
  done
  # Asked of GitHub whatever the command answered: on 30 November 2026 it
  # merged #630 and answered "502 Bad Gateway".
  [ "$is" = "MERGED $full" ] || { echo "STOP: gh pr merge $n failed: #$n is '${is:-not to be read}', and not merged at ${full:0:7}. What the command printed says why; the same command again when that is mended, or \`land\` again when the lot has to be looked at"; exit 4; }
  read -r kind head main7 want <<< "$(cat "$STATE/land/kind")"
  echo "$n" >> "$STATE/land/done"
  # How long the gate stood open before the merge. On 10 December 2026 Junco's
  # session paused between the printed merge of #995 and the merge itself:
  # nineteen minutes, past its watch's hour, with the gate open for that head.
  took=$(( $(date +%s) - $(cat "$STATE/land/printed" 2>/dev/null || date +%s) ))
  [ "$took" -lt 300 ] || echo "!! the merge of #$n was run $((took / 60)) minutes after it was printed: for that long the gate stood open for its head, and anybody could have merged it. Say so on the board, with why"
  if [ "$kind" = "once" ]; then
    timeout 30 git fetch -q origin main
    echo "$n" >> "$STATE/once"   # for `landed`: the run of its row is its own
    echo "merged #$n ${full:0:7} $(date -u '+%H:%M:%S'); main $(git rev-parse --short=7 origin/main), its tree $([ "$(git rev-parse 'origin/main^{tree}')" = "$want" ] && echo "the same as that head's" || echo "DIFFERENT")"
    exit 0
  fi
  echo "$head $main7" > "$STATE/land/of$n"   # for `landed`: the lot it landed with
  echo "merged #$n ${full:0:7} $(date -u '+%H:%M:%S')$([ "$how" = "--squash" ] && echo " as one commit")"
  if [ -n "$(next_of_queue)" ]; then next_merge; exit $?; fi
  cut -d' ' -f1 "$STATE/land/queue" > "$STATE/land/last"   # for `landed` with no number: the lot that landed last
  timeout 30 git fetch -q origin main
  now="$(git rev-parse 'origin/main^{tree}')"
  echo "main $(git rev-parse --short=7 origin/main): its tree is $([ "$now" = "$want" ] && echo "the lot's" || echo "NOT the lot's (${now:0:12} against ${want:0:12})")"
  [ "$now" = "$want" ] || exit 7
  maybe="$(cat "$STATE/land/maybe" 2>/dev/null)"
  [ -z "$maybe" ] || echo "ask GitHub now: \`alone\` said that it may find the watch's own pull request in conflict with main, in ${maybe}now that this lot is on main. \`tools/watch/watch.sh endcheck W\` asks it. When it says no: \`full\` with no number, and its run, before the end"
  exit 0 ;;

once)
  n="$1"
  timeout 60 git fetch -q origin main && fetch_pr "$n" || exit 9
  full="$(git rev-parse "origin/pr$n")"
  if [ "$(cat "$STATE/read/$n" 2>/dev/null)" != "$full" ] && [ -z "${WATCH_UNREAD:-}" ]; then
    echo "STOP: #$n is at ${full:0:7} and was not read at that head: \`tools/watch/readpr.sh $n\` first"; exit 9
  fi
  git merge-base --is-ancestor origin/main "$full" || { echo "STOP: main is not in #$n's head"; exit 2; }
  out="$(timeout 90 python3 tools/ci/check_pr.py merge "$n" --landing 2>&1)"; echo "$out" | tail -3
  echo "$out" | grep -q '^ready' || { echo "STOP: check_pr.py does not say ready"; exit 3; }
  # What another wrote of it since this session read it (`unread_about`).
  unread_about "$(stat -c %Y "$STATE/read/$n" 2>/dev/null || date +%s)" "$n" || exit 8
  gate_for "$n:$full" || exit 6
  gs="$(github_says_open "$n")"
  case "$gs" in BLOCKED|BEHIND) ruled_out "$n" "$full" "$gs"; echo "STOP: #$n: $WHY"; exit 6 ;; esac
  title="$(timeout 30 gh pr view "$n" --json title --jq .title)"
  printf '%s\n\nLanded by the landing session (%s) as it is at %s: green on its own head with main %s in it, so its own CI run was a run on the tree this merge puts on main.\n' "$title" "$NAME" "${full:0:7}" "$(git rev-parse --short=7 origin/main)" > "$STATE/land/once$n.txt"
  want="$(git rev-parse "$full^{tree}")"
  # The merge is the session's own command (see `land`).
  echo "$n $full --merge $STATE/land/once$n.txt" > "$STATE/land/queue"; : > "$STATE/land/done"
  echo "once $full $(git rev-parse --short=7 origin/main) $want" > "$STATE/land/kind"; : > "$STATE/land/maybe"
  next_merge; exit $? ;;

gate)
  # The watch's own pull request is merged by hand at the end (`gh pr merge W`):
  # this is what `land` and `once` do before theirs.
  [ $# -ge 1 ] || { echo "usage: tools/watch/watch.sh gate N [N...]"; exit 9; }
  pairs=""
  for n in "$@"; do
    full="$(timeout 30 gh pr view "$n" --json headRefOid --jq .headRefOid 2>/dev/null)"
    [[ "$full" =~ ^[0-9a-f]{40}$ ]] || { echo "gate: #$n could not be read: ask again"; exit 4; }
    pairs="$pairs $n:$full"
  done
  gate_for $pairs; rc=$?
  [ "$rc" -eq 0 ] || exit "$rc"
  # The watch's own pull request: the text of its merge is written here,
  # its title first, and the merge is printed as `land` prints a member's.
  # `between` knows a watch's own pull request by that first line (and by
  # the gate, since the day the line was missing: #1038, 10 December 2026;
  # the session had written the text itself, anew at each watch's end). What
  # the session wants said below the title is $STATE/mergebody.txt.
  mkdir -p "$STATE/land"
  for p in $pairs; do
    n="${p%%:*}"; full="${p#*:}"
    title="$(timeout 30 gh pr view "$n" --json title --jq .title 2>/dev/null)"
    [[ "$title" == WATCH:* ]] || continue
    { echo "$title"; echo
      if [ -s "$STATE/mergebody.txt" ]; then
        # The same title at the head of the session's own text is not said twice.
        if [ "$(head -1 "$STATE/mergebody.txt")" = "$title" ]; then tail -n +2 "$STATE/mergebody.txt" | sed '1{/^$/d}'; else cat "$STATE/mergebody.txt"; fi
      else echo "The landing session's own pull request ($NAME)."; fi
    } > "$STATE/land/body$n.txt"
    echo "#$n is the watch's own pull request: the text of its merge is $STATE/land/body$n.txt, its title first$([ -s "$STATE/mergebody.txt" ] && echo ", then $STATE/mergebody.txt"). After the board's line and \`off\`, as a command of its own, nothing after it:"
    echo "  gh pr merge $n --merge --match-head-commit $full --body-file $STATE/land/body$n.txt"
  done
  exit 0 ;;

answer)
  # The line `land` waits for when another has written of a member of the
  # lot (`unread_about`): "NAME: #N: read. what was read, and why #N stays".
  # It goes into #N. `check_pr.py landed N` does not hand it to #N's agent as
  # a note to answer (NOTICE_RE there): an agent that waits answers every
  # note with a line of its own, `land` stops at that line, and without
  # this the two would answer each other for as long as the lot stood.
  n="${1:?answer N \"what was read, and why #N stays\"}"; why="${2:?answer N \"what was read, and why #N stays\"}"
  mkdir -p "$STATE/land"; printf '%s: #%s: read. %s\n' "$NAME" "$n" "$why" > "$STATE/land/answer$n.md"
  note "$n" "$STATE/land/answer$n.md" ;;

taken)
  at="$1"; main7="$(cat "$STATE/lot.main")"; list=""
  nums="$(cut -d' ' -f1 "$STATE/lot.heads" | tr '\n' ' ')"
  # A lot of the watch's own commits alone has nobody to tell. On 30
  # November it was told all the same, twice: "lot of 13:26 UTC:  with
  # `main` ...", a line on the board with no pull request in it.
  # A carried one is in the lot too, and its agent is told the same thing in
  # other words. On 7 December 2026 the lot of 11:03 UTC held #894 carried
  # and nothing else, this said "nobody is told", and Lapwing was told by
  # hand.
  carriednums="$(cut -d' ' -f1 "$STATE/lot.carried" 2>/dev/null | tr '\n' ' ')"
  [ -n "${nums// /}${carriednums// /}" ] || { echo "taken: no pull request is in this lot: nobody is told"; exit 0; }
  # Only for a lot that is in test: every one of its pull requests open, at
  # the head it was taken at. On 25 November at 20:50 `full` had refused a
  # pull request and built nothing, the next command of the same line was
  # this one, and #443, which had landed two minutes before with the lot
  # that was still written here, was told it was taken, and the board too.
  while read -r n sha; do
    st="$(timeout 30 gh pr view "$n" --json state,headRefOid --jq '"\(.state) \(.headRefOid[0:7])"')"
    [ "$st" = "OPEN $sha" ] || { echo "taken: #$n is '$st', not open at $sha: this lot is not in test. Nothing sent"; exit 3; }
  done < "$STATE/lot.heads"
  while read -r n sha; do
    others="$(for m in $nums; do [ "$m" != "$n" ] && printf '#%s, ' "$m"; done | sed 's/, $//')"
    printf '%s: #%s is taken, as it is at head `%s`. Push nothing more to it and do not merge `main` into it. It is being tested with `main` `%s`%s in one CI run (begun %s UTC), and lands when that run has passed; `python3 tools/ci/check_pr.py landed %s` says when.\n' "$NAME" "$n" "$sha" "$main7" "${others:+ and $others}" "$at" "$n" > "$STATE/land/taken$n.md"
    note "$n" "$STATE/land/taken$n.md"
    list="$list#$n (\`$sha\`), "
  done < "$STATE/lot.heads"
  clist=""
  while read -r n sha; do
    [ -n "$n" ] || continue
    printf '%s: #%s is carried, at head `%s`. It does not merge with `main` as it is, and what stood in the way is done on the landing session'"'"'s own branch, where it is being tested with `main` `%s` in one CI run (begun %s UTC). Push nothing more to it and do not merge `main` into it. It reaches `main` when the watch'"'"'s own pull request is merged, at the end of this watch, and shows as merged then.\n' "$NAME" "$n" "$sha" "$main7" "$at" > "$STATE/land/carried$n.md"
    note "$n" "$STATE/land/carried$n.md"
    clist="$clist#$n (\`$sha\`), "
  done < <(cat "$STATE/lot.carried" 2>/dev/null)
  {
    printf '%s: lot of %s UTC: ' "$NAME" "$at"
    [ -z "$list" ] || printf '%s with `main` `%s`, one CI run. Each lands as it is when the run has passed.' "$(echo "$list" | sed 's/, $//')" "$main7"
    [ -z "$list" ] || [ -z "$clist" ] || printf ' '
    [ -z "$clist" ] || printf 'Carried in it, on the landing session'"'"'s own branch, with `main` `%s`: %s. A carried one reaches `main` with the watch'"'"'s own pull request.' "$main7" "$(echo "$clist" | sed 's/, $//')"
    printf '\n'
  } > "$STATE/land/taken.board.md"
  [ -n "$BOARD" ] && note "$BOARD" "$STATE/land/taken.board.md" ;;

landed)
  # Three ways to say it:
  #   landed                  the lot that `land` landed last, all of it
  #   landed N [N...]         those, of one lot that `land` landed
  #   landed "how" N [N...]   one that `once` merged, or that was carried: the
  #                           words in the note are the caller's
  # In the first two nothing is typed. `land` writes down, as it merges #N,
  # the head of the lot and the main it was built on ($STATE/land/ofN), and
  # the note's words and the table's row are made here from that: the run is
  # the one GitHub has on that head.
  #
  # Until 4 December 2026 there was the third way alone, and the words came
  # with a run number in them that the landing session had typed. That
  # afternoon, for the lot of #765, #780 and #781, it typed 47389670901. The
  # lot's run was 47389792301. Four comments said the wrong number, on the
  # three pull requests and on the board, until they were changed by hand
  # forty seconds later. And the row: it was taken from $STATE/lot.head and
  # lot.heads, which are the lot in test, not the lot that landed. `full`
  # had built the next lot in between (to push it sooner), the three were
  # in no lot any more, and the row came out as "at once: its own run, on
  # its own head" with the run of #765's own head.
  #
  # So a run number that does come typed is asked of GitHub before anything
  # is sent: a run that passed, on the head of the lot or of a pull request
  # that is named.
  how=""; names=""; merged=""; began=""; ended=""; run=""; rowsha=""; atonce=""
  if [ $# -eq 0 ]; then
    [ -s "$STATE/land/last" ] || { echo "landed: \`land\` has landed no lot in this watch, nothing sent. Of one that \`once\` merged, or a carried one: landed \"how\" N"; exit 3; }
    set -- $(cat "$STATE/land/last")
  elif ! [[ "$1" =~ ^[0-9]+$ ]]; then
    how="$1"; shift
    [ $# -gt 0 ] || { echo "landed: of which pull request? landed \"how\" N [N...]"; exit 9; }
  fi
  if [ -z "$how" ]; then
    lotmain=""
    for n in "$@"; do
      [ -s "$STATE/land/of$n" ] || { echo "landed: \`land\` did not merge #$n in this watch, nothing sent. Of one that \`once\` merged, or a carried one: landed \"how\" $n"; exit 3; }
      read -r h m < "$STATE/land/of$n"
      [ -z "$rowsha" ] || [ "$h" = "$rowsha" ] || { echo "landed: #$n landed with the lot ${h:0:7} and #$1 with the lot ${rowsha:0:7}, nothing sent. Once for each lot"; exit 3; }
      rowsha="$h"; lotmain="$m"
    done
    IFS=$'\t' read -r began ended run <<< "$(timeout 60 python3 "${RUN_REPORT:-tools/ci/run_report.py}" --row "$rowsha" 2>/dev/null)"
    [[ "${run%%,*}" =~ ^[0-9]+$ ]] || { echo "landed: the run on the lot's head ${rowsha:0:7} could not be read (\`python3 tools/ci/run_report.py --row $rowsha\` says why), nothing sent. Ask again"; exit 2; }
    how="the lot's run ${run%%,*} passed, every job, with main $lotmain"
  else
    for id in $(grep -owE '[0-9]{9,}' <<< "$how"); do
      # Of a run that is not there `gh api` prints GitHub's answer all the
      # same ({"message":"Not Found",...}) and fails: only what it prints
      # when it succeeds is read.
      rs=""; rc=""; rh=""
      if is="$(timeout 30 gh api "repos/$R/actions/runs/$id" --jq '"\(.status) \(.conclusion) \(.head_sha)"' 2>/dev/null)"; then read -r rs rc rh <<< "$is"; fi
      known="$(cat "$STATE/lot.head" 2>/dev/null)"
      for n in "$@"; do
        known="$known $(cut -d' ' -f1 "$STATE/land/of$n" 2>/dev/null) $(timeout 30 gh pr view "$n" --json headRefOid --jq .headRefOid 2>/dev/null)"
      done
      if [ "$rs $rc" != "completed success" ] || [[ " $known " != *" $rh "* ]]; then
        echo "landed: the words name the run $id, and GitHub says of it: ${rs:-no such run} ${rc:-} ${rh:+on ${rh:0:7}}. That is not a run that passed on the head of the lot or of $(printf '#%s ' "$@"): nothing sent. Look the number up, or leave the words out (\`landed $*\`) for a lot that \`land\` landed"
        exit 3
      fi
    done
  fi
  for n in "$@"; do
    read -r st at sha <<< "$(timeout 30 gh pr view "$n" --json state,mergedAt,headRefOid --jq '"\(.state) \(.mergedAt) \(.headRefOid[0:7])"')"
    [ "$st" = "MERGED" ] || { echo "#$n is $st: no note"; continue; }
    merged="$(echo "$at" | sed -E 's/.*T([0-9]+:[0-9]+):.*/\1/')"
    as="merged as it was at"; grep -qx "$n" "$STATE/squash" 2>/dev/null && as="as one commit (squashed, so that the commits before its last do not reach main), with the tree it had at"
    printf '%s: #%s has landed: %s `%s`, %s UTC (%s). Your next task begins with the person'"'"'s Continue.\n' "$NAME" "$n" "$as" "$sha" "$(echo "$at" | sed -E 's/.*T([0-9]+:[0-9]+):.*/\1/')" "$how" > "$STATE/land/landed$n.md"
    note "$n" "$STATE/land/landed$n.md"
    names="$names#$n ($(agent_of "$n")), "
  done
  [ -n "$names" ] || exit 0
  printf '%s: landed, each as it was: %s; %s. `main` is `%s`.\n' "$NAME" "$(echo "$names" | sed 's/, $//')" "$how" "$(timeout 20 git ls-remote origin refs/heads/main | cut -c1-7)" > "$STATE/land/landed.board.md"
  [ -n "$BOARD" ] && note "$BOARD" "$STATE/land/landed.board.md"
  # The lot's row in the table the watch's own pull request ends with. It was
  # written by hand at the end of every watch, from run numbers and times
  # looked up again one by one.
  # Of a pull request that was merged at once (`once N`) the run is its own,
  # on its own head: it was in no lot. On 29 November the row of #572 came
  # out as "? | ? | 13:06 | #572 Dunlin | ?" and was filled in by hand; after
  # a lot it would have been given that lot's run.
  # And it can be in a lot's list and still have been merged at once: on 3
  # December #722 was taken with #710 at 23:25, #710's head moved under the
  # lot, and #722, with main in its head and every job passed on it, was
  # merged with `once` while lot.heads still named both. Its row was given
  # the run of that lot's head, which the next push had cancelled: "? | ? |
  # 23:30 | #722 Whimbrel | ?" again. So `once` writes down what it merged.
  if [ -z "$rowsha" ]; then   # the words were the caller's: which run the row is of is found here
    if [ -s "$STATE/land/of$1" ]; then read -r rowsha m < "$STATE/land/of$1"
    elif grep -qx "$1" "$STATE/once" 2>/dev/null || ! grep -q "^$1 " "$STATE/lot.heads" 2>/dev/null; then
      rowsha="$(timeout 30 gh pr view "$1" --json headRefOid --jq .headRefOid 2>/dev/null)"; atonce=" (at once: its own run, on its own head)"
    else rowsha="$(cat "$STATE/lot.head" 2>/dev/null)"
    fi
    IFS=$'\t' read -r began ended run <<< "$(timeout 60 python3 "${RUN_REPORT:-tools/ci/run_report.py}" --row "$rowsha" 2>/dev/null)"
  fi
  printf '| %s | %s | %s | %s%s | %s |\n' "${began:-?}" "${ended:-?}" "${merged:-?}" "$(echo "$names" | sed -E 's/, $//; s/ \(([^)]*)\)/ \1/g')" "$atonce" "${run:-?}" >> "$STATE/lots.md" ;;

table)
  printf '| run began | run passed | merged | pull requests | run |\n| :--- | :--- | :--- | :--- | :--- |\n'
  cat "$STATE/lots.md" 2>/dev/null ;;

sendback)
  n="$1"; why="$2"
  full="$(timeout 30 gh pr view "$n" --json headRefOid --jq .headRefOid)"; [ -n "$full" ] || exit 9
  # The line names the head it is about, and `landed N` tells the agent "it
  # is yours again" for as long as #N's head is that one. So nothing is
  # posted unless the head is the one that was read here: `cands` and `plan`
  # fetch it to origin/prN. On 28 November #492 was read at 1fe58a6, in
  # conflict with main in one row of ROADMAP.md. A minute later this posted
  # "#492 is yours again (head c681b16): it is in conflict", and c681b16,
  # pushed ten seconds before, was the agent's own merge of main with the
  # row put right. Both comments were changed by hand half a minute later.
  read_at="$(git rev-parse -q --verify "refs/remotes/origin/pr$n" 2>/dev/null)"
  if [ "$read_at" != "$full" ] && [ "${3:-}" != "anyway" ]; then
    was="${read_at:0:7}"
    echo "sendback: nothing is posted. #$n is at ${full:0:7} now, and what was read here is ${was:-nothing}: read it again (\`plan $n\` fetches it and says whether it still conflicts), or give \`anyway\` as a third word" >&2
    exit 3
  fi
  # What was fetched is not what was read: `why N` fetches #N as well. On 5
  # December 2026, at 09:56 UTC, `why 814` and `sendback 814` stood in one
  # command line. #814 had been read at 833cb93, where it was in conflict
  # with main in README.md since #818's merge at 09:51. Its agent had merged
  # main at 09:53 (6c23734), with the two rows as they should be. `why`
  # fetched 6c23734 and said so; nobody read what it said, both questions
  # above were answered by its fetch, and "#814 is yours again (head
  # 6c23734): it conflicts with main" was posted in #814 and on the board
  # about a head that did not conflict. Both were withdrawn a minute later.
  # `full` and `note` ask for the reading (tools/watch/readpr.sh N writes
  # $STATE/read/N); so does this, since then.
  if [ "$(cat "$STATE/read/$n" 2>/dev/null)" != "$full" ] && [ "${3:-}" != "anyway" ]; then
    echo "sendback: nothing is posted. #$n is at ${full:0:7} and was not read at that head: \`tools/watch/readpr.sh $n\` first (\`why $n\` fetches a head, and does not read it), or give \`anyway\` as a third word"
    exit 3
  fi
  if [ "$(cat "$STATE/why/$n" 2>/dev/null)" != "$full" ] && [ "${3:-}" != "anyway" ]; then
    echo "sendback: nothing is posted. What stands in #$n's way at ${full:0:7} was not asked: \`tools/watch/watch.sh why $n\` says all of it, the landing session's side and \`merge $n\`'s, and one line then says everything (or give \`anyway\` as a third word)" >&2
    exit 3
  fi
  # One that GitHub would still merge as it is becomes a draft with the line
  # (since 6 December 2026, the person's "you decide"). That is one that
  # goes back for what it does: the lot fails with it, or the trial found
  # it out. Until then it stayed green and without `WIP:`, `merge N` says no
  # to a head that went back only while a watch is on, and so, from the
  # minute the watch ended, the very head that had gone back was "ready".
  # In every list it looked like a pull request waiting to be landed, and
  # `cands` knows otherwise only from the lines of the board (#366, 24
  # November, above). One that conflicts (GitHub says DIRTY) is left as it
  # is: GitHub refuses that merge by itself, and a draft is out of every
  # lot, the last one too, where it would be carried. `nodraft` as a third
  # or fourth word leaves any of them as it is.
  mkdir -p "$STATE/land"
  draft=""
  if [ "${3:-}" != nodraft ] && [ "${4:-}" != nodraft ]; then
    gh_says="$(timeout 30 gh pr view "$n" --json mergeStateStatus,isDraft --jq '"\(.mergeStateStatus) \(.isDraft)"' 2>/dev/null)"
    if [ "${gh_says%% *}" = UNKNOWN ]; then
      sleep "${SENDBACK_ASK_AGAIN:-5}"
      gh_says="$(timeout 30 gh pr view "$n" --json mergeStateStatus,isDraft --jq '"\(.mergeStateStatus) \(.isDraft)"' 2>/dev/null)"
    fi
    case "$gh_says" in
      ""|"DIRTY "*|*" true") ;;          # no answer; a conflict; a draft already
      *) if timeout 30 gh pr ready "$n" --undo >/dev/null 2>&1; then draft=1
         else echo "sendback: #$n could not be made a draft (GitHub says ${gh_says%% *} of it): \`gh pr ready $n --undo\` by hand, and say so in #$n" >&2; fi ;;
    esac
  fi
  printf '%s: #%s is yours again (head %s): %s%s\n' "$NAME" "$n" "${full:0:7}" "$why" \
    "${draft:+ It is a draft from now on, so that nobody merges it as it is: \`gh pr ready $n\` with the push that mends it.}" > "$STATE/land/back$n.md"
  note "$n" "$STATE/land/back$n.md"; [ -n "$BOARD" ] && note "$BOARD" "$STATE/land/back$n.md"
  echo "$n ${full:0:7}" >> "$STATE/sentback"
  echo "$n ${full:0:7} $(date -u +%Y-%m-%dT%H:%M:%SZ)" >> "$STATE/sentback.when" ;;

worse|rule)
  # The two lines beside `sendback`'s that say something was wrong with a
  # pull request, each in #N and on the board, where tools/watch/record.py
  # reads all three for the person (6 December 2026: "look out on the other
  # agent which messes up on your side"):
  #
  #   Lander: #N made main worse in one thing: what          (worse)
  #   Lander: #N was merged against a rule: which            (rule)
  #
  # FILE is the note for #N: its first line is that line, whole, and says
  # the thing in one sentence; the pages, the answers and the question to
  # the agent come under it. #N gets the file and the board its first line.
  # `board` as a third word: the board alone, #N has its note already. On 6
  # December the first three such notes (#845, #857, #817) were written by
  # hand into the pull requests only: the board had one sentence about all
  # three at the end of the watch, and nothing could count them.
  #
  # `worse` is for a pull request that is on main already: one its agent
  # merged, found worse afterwards. From 6 to 8 December 2026 it was also
  # how one landed that a trial had seen to be worse ("it lands, with a
  # row"); the person took that back ("I'm having second thoughts about
  # having things which makes main worse land and become a row", "Change
  # it"), and such a one goes back. So of an open pull request nothing is
  # posted, and the word is `sendback`.
  n="${1:?$cmd N FILE [board]}"; file="${2:?$cmd N FILE [board]}"
  [ -f "$file" ] || { echo "$cmd: no file $file"; exit 9; }
  if [ "$cmd" = worse ]; then form="made main worse in one thing"; else form="was merged against a rule"; fi
  first="$(head -1 "$file")"
  case "$first" in
    "$NAME: #$n $form: "?*) ;;
    *) echo "$cmd: nothing is posted. The first line of $file has to begin \"$NAME: #$n $form: \" and say it in that line: tools/watch/record.py reads the board for it"; exit 3 ;;
  esac
  if [ "$cmd" = worse ]; then
    state="$(timeout 60 gh pr view "$n" --json state --jq .state 2>/dev/null)"
    case "$state" in
      MERGED) ;;
      OPEN) echo "worse: nothing is posted. #$n is still open, and a pull request that breaks something main has right goes back, whatever else it mends (the person, 8 December 2026): tools/watch/watch.sh why $n, then sendback $n \"...\" with the page and both answers. \`worse\` is for one its agent merged"; exit 3 ;;
      *) echo "worse: nothing is posted. GitHub did not say that #$n is merged (it said: '${state:-nothing}')"; exit 3 ;;
    esac
  fi
  if [ "${3:-}" != board ]; then "$0" note "$n" "$file" || exit 3; fi
  mkdir -p "$STATE/land"; printf '%s\n' "$first" > "$STATE/land/$cmd$n.md"
  [ -z "$BOARD" ] || note "$BOARD" "$STATE/land/$cmd$n.md" ;;

off)
  # The end of a watch. The hour is taken away first: a `cands` or a `lot`
  # after this would otherwise write "WATCH ON" again.
  rm -f "$STATE/end" "$STATE/end.moves" "$STATE/end.refused" "$STATE/beat.at" "$STATE/began"
  timeout 60 python3 tools/ci/check_pr.py watch --off "${1:?off \"what the watch did\"}" --name "$NAME" ;;

notits)
  n="$1"
  fetch_pr "$n" || { echo "could not fetch #$n"; exit 9; }
  sha="$(git rev-parse --short=7 "origin/pr$n")"
  grep -qx "$n $sha" "$STATE/notits" 2>/dev/null || echo "$n $sha" >> "$STATE/notits"
  echo "notits: #$n at $sha is taken though its own run failed ($(runs_of "$(git rev-parse "origin/pr$n")"))" ;;

note)
  # A line written by hand on a pull request is written when what is in it
  # has been read at the head it has (tools/watch/readpr.sh N), as a pull
  # request is read before it is taken. On 3 December 2026 the first line on
  # #677, the later of two claims for one piece of work, told it to take
  # another task or to close. It had the whole work in it, 736 lines, and
  # nothing here had looked. (Not asked of the board, nor of a pull request
  # that is no longer open.)
  #
  # And a note has a text. On 11 December 2026 the script that was to write
  # the note on #1000 failed one line before, the file was not there, and
  # this posted "Lander: " and nothing else on a pull request that was about
  # to be sent back (mended by hand 35 seconds later).
  if [ ! -s "${2:-}" ] || ! grep -q '[^[:space:]]' "$2"; then
    echo "note: nothing is posted. ${2:-no file} is not there or has nothing in it" >&2
    exit 3
  fi
  if [ "$1" != "$BOARD" ] && [ -z "${WATCH_UNREAD:-}" ]; then
    h="$(timeout 30 gh pr view "$1" --json headRefOid,state --jq 'select(.state == "OPEN") | .headRefOid')"
    if [ -n "$h" ] && [ "$(cat "$STATE/read/$1" 2>/dev/null)" != "$h" ]; then
      echo "note: nothing is posted. #$1 is at ${h:0:7} and was not read at that head: \`tools/watch/readpr.sh $1\` first" >&2
      exit 3
    fi
  fi
  note "$1" "$2" ;;

why)
  # Everything that stands in #N's way at the head it has, from both that
  # know: `takeable` (what the landing session refuses) and `check_pr.py
  # merge N` (what its agent is told). `sendback` wants it asked at that
  # head. On 3 December 2026 #673 was sent back at 02:24 UTC for the eight
  # TEST in its suite, on the word of `merge 673` and of CI, and at 02:27 for
  # the name of its task's file, which `takeable` had refused all along and
  # nobody had asked. Its agent answered the first within a minute and was
  # gone before the second, and #673 did not land in that watch.
  n="${1:?why N}"
  fetch_pr "$n" || { echo "why: could not fetch #$n"; exit 9; }
  full="$(git rev-parse "origin/pr$n")"
  # Under WIP: the first thing in its way is not the landing session's to
  # move. On 3 December 2026, at 14:47 UTC, the landing session took the
  # `WIP:` off #681, which had stood whole for ten hours, and made it ready:
  # this had said "takes #681 at 37a9459: green", and `merge 681` had named
  # the command for the title, which is written for its agent. The rule is
  # that nobody else takes the `WIP:` off (docs/rules/gone-wrong-claims.md,
  # "Work that was whole, and called work in progress"); the list had said
  # so too, 270 characters into a line that was read cut at 140. Put back
  # three minutes later, with nothing taken. Its agent called it finished
  # itself a minute after that, when the person had continued its chat.
  case "$(timeout 30 gh pr view "$n" --json title --jq .title 2> /dev/null)" in
    WIP*) echo "#$n is under WIP: its agent's to call finished, whatever is in it, and nobody else takes the WIP: off. What follows is for a line to its agent, or for the person: when it looks whole, a Continue in its chat may land it" ;;
  esac
  # Sent back at this head: it is left alone until its head is another
  # commit, whatever `takeable` says of it, and `cands` passes over it. On 3
  # December 2026 #710 went back at 19:44 UTC for a use after free in its
  # suite, which the lot's run had found and its own run cannot. Asked two
  # hours later, this began "the landing session takes #710 at 40f188b:
  # green", which is what its own run is, above the NO of `merge 710` that
  # said it had been sent back.
  back=""
  if grep -q "^$n ${full:0:7}$" "$STATE/sentback" 2>/dev/null; then
    back="$(grep "^$n ${full:0:7} " "$STATE/sentback.when" 2>/dev/null | tail -1 | cut -d' ' -f3)"
    back="it was sent back at this head${back:+ (${back:0:10} ${back:11:5} UTC)} and has not moved. It is left alone until its head is another commit; what it went back for is on the board (\`python3 tools/ci/check_pr.py landed $n\` prints it)"
  fi
  if takeable "$n" "$full"; then
    if [ -n "$back" ]; then echo "the landing session does not take #$n at ${full:0:7}: $back. Apart from that: $WHY"
    else echo "the landing session takes #$n at ${full:0:7}: $WHY"; fi
  else echo "the landing session does not take #$n at ${full:0:7}: ${back:+$back. And: }$WHY"; fi
  said="$(timeout 150 python3 "${CHECK_PR:-tools/ci/check_pr.py}" merge "$n" 2>&1)"
  echo "$said" | grep -q -E "^(ok|NO)  " || { echo "why: \`check_pr.py merge $n\` could not be asked: $(echo "$said" | tail -1 | cut -c1-200)"; exit 9; }
  if echo "$said" | grep -q -E "^NO  "; then echo "\`check_pr.py merge $n\` says:"; echo "$said" | grep -E "^NO  " | cut -c1-600
  else echo "\`check_pr.py merge $n\` says NO to nothing"; fi
  mkdir -p "$STATE/why"; echo "$full" > "$STATE/why/$n" ;;

rule)
  python3 tools/watch/rule.py ;;

ready)
  # A finished draft that its agent did not make ready: the landing session
  # does, and says so on it. Twice on 28 November: #508, whose agent had
  # made its two before ready in the second it renamed them and not this
  # one, and #515, which the landing session itself had made a draft 25
  # seconds before its last push. Not for a draft whose work is going on:
  # ready and without WIP: is "land this".
  n="${1:?ready N}"
  read -r state draft full title <<< "$(timeout 30 gh pr view "$n" --json state,isDraft,headRefOid,title --jq '"\(.state) \(.isDraft) \(.headRefOid) \(.title)"')"
  [ "$state" = "OPEN" ] || { echo "ready: #$n is not open (${state:-no answer})" >&2; exit 9; }
  [ "$draft" = "true" ] || { echo "ready: #$n is no draft: nothing to do"; exit 0; }
  case "$title" in WIP*) echo "ready: nothing is done. #$n is still under WIP: ($title): its agent has not said it is finished" >&2; exit 3 ;; esac
  off="$(wip_off_at "$n")"
  if [ -n "$off" ]; then when="Its \`WIP:\` came off at $off UTC"; else when="Its title has no \`WIP:\`"; fi
  timeout 30 gh pr ready "$n" > "$STATE/land/ready$n.out" 2>&1 || { echo "ready: gh pr ready $n failed: $(tail -1 "$STATE/land/ready$n.out" | cut -c1-160)" >&2; exit 9; }
  printf '%s: #%s is ready now: I ran `gh pr ready %s` at %s UTC. %s, and it had stayed a draft: a draft is in no list, and GitHub merges it for nobody. It is taken as it is at `%s`; say so here and push if it was not finished. The next one: `gh pr ready N` with the last push, when the `WIP:` comes off.\n' \
    "$NAME" "$n" "$n" "$(date -u +%H:%M)" "$when" "${full:0:7}" > "$STATE/land/ready$n.md"
  note "$n" "$STATE/land/ready$n.md" ;;

drafts)
  # A claim is a draft since 28 November 2026 (AGENTS.md, "Before starting",
  # point 2): GitHub merges a draft for nobody, and `WIP:` in a title stops
  # nobody (#449, #491). A chat that began before that day, or did not read
  # the point, opens its claim as before: of the first four claims opened
  # after the rule was on main, three were drafts and one was not. The landing
  # session makes such a claim a draft and says so on it, which is also
  # where its agent reads what to do with its last push. Nothing is said
  # twice: a claim that is a draft is not touched.
  timeout 40 gh pr list --state open --limit 100 --json number,title,isDraft \
    --jq '.[] | select((.title | test("^WIP")) and (.isDraft | not)) | .number' | sort -n | while read -r n; do
    # An agent that finishes takes `WIP:` off and makes its pull request
    # ready, in one order or the other, seconds apart. On 30 November 2026
    # #646 was made ready at 19:15:28 with `WIP:` still in its title, and
    # this made it a draft again 26 seconds later, in the middle of its
    # agent's last step. One that was made ready less than three minutes ago
    # is left as it is, and said so: the next look sees what it has become.
    made=$(timeout 40 gh api --paginate "repos/$R/issues/$n/events?per_page=100" \
      --jq '.[] | select(.event == "ready_for_review") | .created_at' 2> /dev/null | sort | tail -1)
    if [ -n "$made" ] && [ $(( $(date -u +%s) - $(date -u -d "$made" +%s) )) -lt 180 ]; then
      echo "#$n was made ready at ${made:11:8} UTC, less than three minutes ago, and its title still begins with WIP: its agent is at its last step. Left as it is; look again in a minute" >&2
      continue
    fi
    # One that its agent MADE ready, three minutes ago or more, is not a claim
    # that was opened the old way: its agent has done half of its last step,
    # and may think it did both. On 3 December 2026 #670 was made ready under
    # `WIP:` at 02:42, 04:03 and 04:52 UTC and its title was never renamed;
    # after the third its agent wrote "WIP: is off the title and the pull
    # request is ready". The note it got at 04:06 was the one below for a
    # claim, "nothing else changes for you". It is told now what its title
    # says, and the command that changes it.
    if timeout 30 gh pr ready "$n" --undo > "$STATE/land/draft$n.out" 2>&1; then
      if [ -n "$made" ]; then
        bare="$(timeout 30 gh pr view "$n" --json title --jq .title 2> /dev/null | sed -E 's/^WIP:? *//')"
        quoted="'$(printf '%s' "$bare" | sed "s/'/'\\\\''/g")'"
        printf '%s: #%s is a draft again: I ran `gh pr ready %s --undo`. It was made ready at %s UTC and **its title still begins with `WIP:`**, so to every tool it is not finished, and the landing session takes no pull request that is not. If it is finished, the title is what says so:\n\n    gh api -X PATCH "repos/{owner}/{repo}/pulls/%s" -f title=%s\n    gh pr ready %s\n    gh pr view %s --json title,isDraft\n\nThe third shows whether the first two took: `gh pr edit` fails in these sandboxes ("Projects (classic) is being deprecated", exit 1) and changes nothing. Then `python3 tools/ci/check_pr.py merge %s` as before. If it is not finished, nothing changes for you, and no run was started or stopped.\n' "$NAME" "$n" "$n" "${made:11:5}" "$n" "$quoted" "$n" "$n" "$n" > "$STATE/land/draft$n.md"
      else
        printf '%s: #%s is a draft now: I ran `gh pr ready %s --undo`. Every claim is one since 28 November (AGENTS.md, "Before starting", point 2), because GitHub merges a draft for nobody and `WIP:` in a title stops nobody. Nothing else changes for you, and no run was started or stopped. With your last push, when `WIP:` comes off the title: `gh pr ready %s`, then `python3 tools/ci/check_pr.py merge %s` as before.\n' "$NAME" "$n" "$n" "$n" "$n" > "$STATE/land/draft$n.md"
      fi
      note "$n" "$STATE/land/draft$n.md"
    else
      echo "#$n could not be made a draft: $(tail -1 "$STATE/land/draft$n.out" | cut -c1-160)" >&2
    fi
  done ;;

*)
  sed -n '2,40p' "$0" | sed 's/^# \{0,1\}//'; exit 9 ;;
esac
