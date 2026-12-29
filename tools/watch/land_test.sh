#!/bin/bash
# What `build`, `land`, `landed` and `between` of tools/watch/watch.sh do, in
# a made-up repository:
#
#   bash tools/watch/land_test.sh [WATCH_SH]
#
# `land` is the one command of the landing session that writes to main: it
# merges the pull requests of a lot whose CI run has passed. Until 28
# November 2026 it had no test. What it does was known from the lots it had
# landed, and what it does when GitHub says no (a rule on main, in force
# since that day) had been written with no rule to try it on and had never
# happened.
#
# Here watch.sh itself runs, whole, in a world made for each case:
#
#   - `origin.git`, a bare repository with a `main` and two pull requests,
#     #7 and #8 (`refs/pull/N/head`), each adding one file;
#   - a clone of it, in which `watch.sh build 7 8` builds the lot;
#   - a `gh` that answers what the case says (what a pull request is now,
#     the check runs of a commit, what GitHub says of merging) and, asked to
#     merge, merges in `origin.git` as GitHub does, or refuses as it does.
#
# A case changes something in that world and says what is to come out: the
# status of `land`, words that are in what it printed, which pull requests
# were merged, and what main's tree is then (the lot's, as it was, or
# another). Status 1 when a case fails. It needs git 2.38 (`git merge-tree
# --write-tree`) and jq, no network, and writes nothing outside a temporary
# directory.
set -u
script="$(readlink -f "${1:-$(dirname "$0")/watch.sh}")"
[ -f "$script" ] || { echo "land_test: no $script"; exit 1; }
missing=""
command -v jq > /dev/null || missing="jq"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
export GIT_AUTHOR_NAME=test GIT_AUTHOR_EMAIL=test@example.invalid GIT_COMMITTER_NAME=test GIT_COMMITTER_EMAIL=test@example.invalid
export WATCH_NAME=Lander   # the session these cases run as, said out loud: watch.sh's default is Junco since 29 December 2026
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_SYSTEM=/dev/null GIT_TERMINAL_PROMPT=0
git init -q -b main "$T/probe" && git -C "$T/probe" commit -q --allow-empty -m probe \
  && git -C "$T/probe" merge-tree --write-tree HEAD HEAD > /dev/null 2>&1 || missing="${missing:+$missing and }git 2.38"
if [ -n "$missing" ]; then
  # On CI's machine both are there, and their absence is a failure, not a pass.
  echo "land_test: no $missing here: nothing was asked"; [ -z "${CI:-}" ]; exit $?
fi

mkdir -p "$T/bin"
cat > "$T/bin/gh" <<'GH'
#!/bin/bash
# The made-up GitHub of land_test.sh. In $WORLD: prN.json (state, headRefOid,
# title, isDraft, mergeStateStatus, body of #N), checks.SHA (the check runs
# of a commit, as the API lists them), run.ID (the run of that number: its
# status, conclusion, head_sha), origin.git, refuse (numbers whose merge is
# refused although it said they could be merged), merged (what it merged, in
# order), calls (what it was asked).
W="$WORLD"; echo "$*" >> "$W/calls"
jqf=""; a=()
while [ $# -gt 0 ]; do
  case "$1" in
    --jq) jqf="$2"; shift 2 ;;
    *) a+=("$1"); shift ;;
  esac
done
say() { if [ -n "$jqf" ]; then jq -r "$jqf"; else cat; fi; }
case "${a[0]:-} ${a[1]:-}" in
  "pr view")
    # Under a rule that asks for the gate's status ($W/rule), a head without it is BLOCKED whatever else is true of it.
    if [ -f "$W/rule" ] && [ ! -f "$W/status.$(jq -r .headRefOid "$W/pr${a[2]}.json")" ]; then jq '.mergeStateStatus = "BLOCKED"' "$W/pr${a[2]}.json" | say
    else say < "$W/pr${a[2]}.json"; fi ;;
  "pr list") jq -s '[.[] | select(.state == "OPEN")]' "$W"/pr*.json | say ;;
  "pr comment") echo "https://github.invalid/pull/${a[2]}#issuecomment-1" ;;
  "pr ready")
    # `gh pr ready N` makes it ready, `gh pr ready N --undo` a draft.
    d=false; for x in "${a[@]:3}"; do [ "$x" = --undo ] && d=true; done
    jq ".isDraft = $d" "$W/pr${a[2]}.json" > "$W/pr${a[2]}.new" && mv "$W/pr${a[2]}.new" "$W/pr${a[2]}.json" ;;
  "pr merge")
    n="${a[2]}"; sha=""; body=""
    for ((i = 3; i < ${#a[@]}; i++)); do
      case "${a[i]}" in --match-head-commit) sha="${a[i+1]}" ;; --body-file) body="${a[i+1]}" ;; esac
    done
    state="$(jq -r .state "$W/pr$n.json")"; head="$(jq -r .headRefOid "$W/pr$n.json")"
    [ "$state" = OPEN ] || { echo "Pull request #$n is not open" >&2; exit 1; }
    [ "$sha" = "$head" ] || { echo "Head branch was modified. Review and try the merge again." >&2; exit 1; }
    [ "$(jq -r .isDraft "$W/pr$n.json")" = false ] || { echo "Pull Request is still a draft" >&2; exit 1; }
    if [ "$(jq -r .mergeStateStatus "$W/pr$n.json")" = BLOCKED ] || grep -qx "$n" "$W/refuse" 2>/dev/null \
       || { [ -f "$W/rule" ] && [ ! -f "$W/status.$head" ]; }; then
      echo "Pull request #$n is not mergeable: the base branch policy prohibits the merge." >&2; exit 1
    fi
    out="$(git -C "$W/origin.git" merge-tree --write-tree refs/heads/main "$head")" \
      || { echo "Pull request #$n is not mergeable: the merge commit cannot be cleanly created." >&2; exit 1; }
    new="$(git -C "$W/origin.git" commit-tree "$(echo "$out" | head -1)" -p refs/heads/main -p "$head" -F "$body")" || exit 1
    git -C "$W/origin.git" update-ref refs/heads/main "$new"
    jq '.state = "MERGED" | .mergedAt = "2026-12-04T17:56:00Z"' "$W/pr$n.json" > "$W/pr$n.new" && mv "$W/pr$n.new" "$W/pr$n.json"
    echo "$n" >> "$W/merged"
    # A merge that GitHub made and answered with an error (30 November 2026).
    if grep -qx "$n" "$W/garble" 2>/dev/null; then echo 'non-200 OK status code: 502 Bad Gateway body: "<html>"' >&2; exit 1; fi ;;
  "api -X")
    # The request for the gate (tools/ci/gate.py): the event is taken, and the made-up workflow does what
    # $W/gate says: `open` posts the status on every head named, `refuse` ends its run without one and
    # leaves an annotation, `late` does nothing. With no $W/gate the request is refused, as by a
    # repository that has no such permission.
    case "${a[*]}" in *"/dispatches "*|*"/dispatches") ;; *) echo "gh (made up): no answer for ${a[*]}" >&2; exit 1 ;; esac
    [ -f "$W/gate" ] || { echo "gh: Resource not accessible by integration (HTTP 403)" >&2; exit 1; }
    cat > "$W/dispatched"
    case "$(cat "$W/gate")" in
      # What the gate writes on a head (tools/ci/gate.py, `description`): the status file holds it.
      open) for pair in $(jq -r .client_payload.heads "$W/dispatched"); do
              sha="${pair#*:}"; echo "$(jq -r .client_payload.name "$W/dispatched")'s watch lands #${pair%%:*} at ${sha:0:7} now (12:00:00 UTC). Nobody else merges it." > "$W/status.$sha"
            done ;;
      refuse) : > "$W/gaterun" ;;
    esac ;;
  "api "*)
    case "${a[1]}" in
      */commits/*/statuses*)
        sha="$(echo "${a[1]}" | sed -E 's#.*/commits/([0-9a-f]+)/statuses.*#\1#')"
        if [ -f "$W/status.$sha" ]; then jq -n --arg said "$(cat "$W/status.$sha")" '[{context: "Lands through a watch", state: "success", description: $said}]'; else echo '[]'; fi | say ;;
      */rules/branches/main)
        if [ -f "$W/rule" ]; then echo '[{"type":"deletion"},{"type":"required_status_checks","parameters":{"required_status_checks":[{"context":"Build & unit tests"},{"context":"Documentation shape"},{"context":"Lands through a watch"}]}}]'
        else echo '[{"type":"deletion"},{"type":"required_status_checks","parameters":{"required_status_checks":[{"context":"Build & unit tests"},{"context":"Documentation shape"}]}}]'; fi | say ;;
      */actions/runs\?event=repository_dispatch*)
        if [ -f "$W/gaterun" ]; then jq '{workflow_runs: [{id: 77, status: "completed", display_title: ("The gate: " + .client_payload.line)}]}' "$W/dispatched"
        else echo '{"workflow_runs":[]}'; fi | say ;;
      */actions/runs/77/jobs) echo '{"jobs":[{"id":5}]}' | say ;;
      */check-runs/5/annotations) echo '[{"annotation_level":"warning","message":"Node.js 20 is deprecated."},{"annotation_level":"failure","title":"The gate stays shut","message":"#8 is a draft"}]' | say ;;
      */issues/*/comments\?since=*)
        # What was written in #N ($W/comments.N, a list as the API gives it; 1 is the board) since an hour;
        # with $W/unreadable GitHub does not answer.
        [ ! -f "$W/unreadable" ] || { echo "gh: HTTP 502" >&2; exit 1; }
        n="$(echo "${a[1]}" | sed -E 's#.*/issues/([0-9]+)/comments.*#\1#')"
        if [ -f "$W/comments.$n" ]; then cat "$W/comments.$n"; else echo '[]'; fi | say ;;
      */commits/*/check-runs*)
        sha="$(echo "${a[1]}" | sed -E 's#.*/commits/([0-9a-f]+)/check-runs.*#\1#')"
        if [ -f "$W/checks.$sha" ]; then cat "$W/checks.$sha"; else echo '{"check_runs":[]}'; fi | say ;;
      */actions/runs/[0-9]*)
        # As `gh api` does of a run that is not there: GitHub's answer on stdout, whatever --jq says, and status 1.
        [ -f "$W/run.${a[1]##*/}" ] || { echo '{"message":"Not Found","documentation_url":"https://docs.github.com/rest","status":"404"}'; echo "gh: Not Found (HTTP 404)" >&2; exit 1; }
        say < "$W/run.${a[1]##*/}" ;;
      *) echo "gh (made up): no answer for api ${a[1]}" >&2; exit 1 ;;
    esac ;;
  *) echo "gh (made up): no answer for ${a[*]}" >&2; exit 1 ;;
esac
GH
chmod +x "$T/bin/gh"
: > "$T/check_docs.py"   # `takeable` asks check_docs.py what a merge takes out of AGENTS.md: nothing, here
# `landed` asks run_report.py for the row of a commit's run: $WORLD/row.SHA, when the case made one.
printf 'import os, sys\nrow = os.path.join(os.environ["WORLD"], "row." + sys.argv[2])\nif not os.path.exists(row):\n    sys.exit(2)\nprint(open(row).read().rstrip("\\n"))\n' > "$T/run_report.py"
export PATH="$T/bin:$PATH" CHECK_DOCS="$T/check_docs.py" RUN_REPORT="$T/run_report.py" CHECK_PR_BOARD=1
export GATE_PAUSE=0     # the gate is asked again without a wait

checks() {  # checks SHA whole|short|going|failed: the check runs GitHub lists for a commit
  local runs="" id=0 i
  job() { id=$((id + 1)); runs="$runs{\"id\":$id,\"name\":\"job $id\",\"status\":\"$1\",\"conclusion\":$2},"; }
  case "$2" in
    whole)  for i in $(seq 18); do job completed '"success"'; done ;;
    short)  for i in $(seq 7); do job completed '"success"'; done; for i in $(seq 11); do job completed '"skipped"'; done ;;
    going)  for i in $(seq 5); do job in_progress null; done; for i in $(seq 2); do job queued null; done ;;
    failed) job completed '"failure"'; for i in $(seq 6); do job completed '"success"'; done ;;
  esac
  echo "{\"check_runs\":[${runs%,}]}" > "$W/checks.$1"
}
pr() {  # pr N FIELD JSON: what GitHub says of #N from now on (`pr 8 isDraft true`, `pr 8 title '"WIP: eight"'`)
  jq ".$2 = $3" "$W/pr$1.json" > "$W/pr$1.new" && mv "$W/pr$1.new" "$W/pr$1.json"
}
push_to() {  # push_to N [FILE]: #N's agent pushes one more commit (an empty one with no FILE); its short run passes
  git -C "$W/work" checkout -q "pr$1"
  if [ -n "${2:-}" ]; then echo more > "$W/work/$2"; git -C "$W/work" add -A; fi
  git -C "$W/work" commit -q --allow-empty -m "one more of #$1"
  git -C "$W/work" push -q "$W/origin.git" "pr$1:refs/pull/$1/head"
  pr "$1" headRefOid "\"$(git -C "$W/work" rev-parse HEAD)\""; checks "$(git -C "$W/work" rev-parse HEAD)" short
}
worlds=0
world() {  # a new world: main, #7 and #8 finished and green, and a lot of both whose run has passed
  local n head
  worlds=$((worlds + 1)); W="$T/w$worlds"; mkdir -p "$W/state"; export WORLD="$W" WATCH_STATE="$W/state"
  : > "$W/merged"; : > "$W/calls"
  git init -q --bare -b main "$W/origin.git"; git init -q -b main "$W/work"
  mkdir "$W/work/src"; echo base > "$W/work/src/base.txt"
  git -C "$W/work" add -A; git -C "$W/work" commit -q -m "main"; git -C "$W/work" push -q "$W/origin.git" main
  for n in 7 8; do
    git -C "$W/work" checkout -q -b "pr$n" main; echo "$n" > "$W/work/src/$n.txt"
    git -C "$W/work" add -A; git -C "$W/work" commit -q -m "the change of #$n"
    git -C "$W/work" push -q "$W/origin.git" "pr$n:refs/pull/$n/head"
    head="$(git -C "$W/work" rev-parse HEAD)"
    printf '{"number":%s,"state":"OPEN","headRefOid":"%s","title":"The change of #%s","isDraft":false,"mergeStateStatus":"CLEAN","body":"Agent: A%s"}\n' "$n" "$head" "$n" "$n" > "$W/pr$n.json"
    checks "$head" short
  done
  git clone -q "$W/origin.git" "$W/clone"; git -C "$W/clone" checkout -q -b watch
  MAIN0="$(git -C "$W/origin.git" rev-parse 'refs/heads/main^{tree}')"
  built="$(cd "$W/clone" && "$script" build 7 8 2>&1)" || { echo "  [FAIL] world $worlds: \`build 7 8\` said: $built"; failed=$((failed + 1)); return 1; }
  LOT="$(cat "$W/state/lot.head")"; checks "$LOT" whole
}
failed=0; cases=0
# A merge is the session's own command, never the script's: `land` checks,
# opens the gate, writes each merge's text and prints the first merge;
# `merged N` after each asks what became of it and prints the next. Here the
# session is this: it runs each printed command as it stands, through the
# made-up gh, and `merged N` after it, until no command is printed.
session() {  # session "what land printed": in SESSION_OUT what the commands and `merged` printed, in SESSION_RC the last status
  local said="$1" cmd n more
  SESSION_OUT=""; SESSION_RC=0
  while :; do
    cmd="$(echo "$said" | sed -n 's/^  \(gh pr merge [0-9][0-9]* .*\)$/\1/p' | tail -1)"
    [ -n "$cmd" ] || return 0
    n="$(echo "$cmd" | awk '{print $4}')"
    more="$(cd "$W/clone" && eval "$cmd" 2>&1)"
    said="$(cd "$W/clone" && "$script" merged "$n" 2>&1)"; SESSION_RC=$?
    SESSION_OUT="$SESSION_OUT"$'\n'"$more"$'\n'"$said"
    [ "$SESSION_RC" -eq 0 ] || return 0
  done
}
land_all() {  # land_all [last]: `land`, then the session's part; all that was printed, and the status of the last step
  local out rc
  out="$(cd "$W/clone" && "$script" land "$@" 2>&1)"; rc=$?
  if [ $rc -eq 0 ]; then session "$out"; out="$out$SESSION_OUT"; rc=$SESSION_RC; fi
  echo "$out"; return $rc
}
try() {  # try "what the case is" STATUS "words in what it printed" "merged, in order" lot|before|another [last]
  local out rc merged tree now
  out="$(land_all ${6:-})"; rc=$?
  merged="$(tr '\n' ' ' < "$W/merged" 2>/dev/null | sed 's/ $//')"
  now="$(git -C "$W/origin.git" rev-parse 'refs/heads/main^{tree}')"
  if [ "$now" = "$(git -C "$W/clone" rev-parse "$(cat "$W/state/lot.asis")^{tree}")" ]; then tree=lot
  elif [ "$now" = "$MAIN0" ]; then tree=before; else tree=another; fi
  cases=$((cases + 1))
  if [ "$rc" = "$2" ] && [[ "$out" == *"$3"* ]] && [ "$merged" = "$4" ] && [ "$tree" = "$5" ]; then echo "  [ok  ] $1"
  else
    echo "  [FAIL] $1"; echo "         wanted status $2, merged '$4', main's tree: $5, and the words '$3'"
    echo "         got    status $rc, merged '$merged', main's tree: $tree, and:"; echo "$out" | sed 's/^/           /'
    failed=$((failed + 1))
  fi
}
marks() {  # which mark each merge on main carries, oldest first: "skip" ([skip ci]), "objects" ([objects only]), "none"
  git -C "$W/origin.git" log --first-parent --reverse --format='%H' refs/heads/main | tail -n +2 | while read -r c; do
    m="$(git -C "$W/origin.git" log -1 --format=%B "$c")"
    case "$m" in *"[skip ci]"*) printf 'skip ' ;; *"[objects only]"*) printf 'objects ' ;; *) printf 'none ' ;; esac
  done
}
same() {  # same "what the case is" "got" "wanted"
  cases=$((cases + 1))
  if [ "$2" = "$3" ]; then echo "  [ok  ] $1"; else echo "  [FAIL] $1"; echo "         wanted '$3'"; echo "         got    '$2'"; failed=$((failed + 1)); fi
}

world && try "both green, the lot's run passed: both merged in the lot's order, and main has the tree that run passed on" 0 "its tree is the lot's" "7 8" lot
same "...one CI run on main for the lot: the first merge carries the mark that skips CI, the last runs the two jobs that save the objects" "$(marks)" "skip objects "
world && try "\`land last\`, the last lot of a watch: both merged" 0 "its tree is the lot's" "7 8" lot last
same "...and no run on main for either: the merge of the watch's own pull request follows, and runs it" "$(marks)" "skip skip "

world && checks "$LOT" going
try "the lot's run is still going: nothing merged" 1 "STOP: the lot is not READY" "" before
world && checks "$LOT" failed
try "a job of the lot's run failed: nothing merged" 1 "STOP: the lot is not READY" "" before
world && git -C "$W/work" checkout -q main && echo new > "$W/work/src/new.txt" && git -C "$W/work" add -A \
  && git -C "$W/work" commit -q -m "somebody's merge" && git -C "$W/work" push -q "$W/origin.git" main
try "main moved since the lot was built: nothing merged" 1 "MAIN MOVED" "" another

# Under the rule on main. #8 was taken while its own run was going, the
# lot's run has passed, and #8's has not yet: GitHub says BLOCKED of it.
world && checks "$(jq -r .headRefOid "$W/pr8.json")" going && pr 8 mergeStateStatus '"BLOCKED"'
try "a member's own run is still going under the rule (BLOCKED): the lot is not READY, and nothing is merged, the one before it neither" 1 \
    "#8's own run is still going" "" before
same "...and GitHub was not asked to merge anything" "$(grep -c '^pr merge' "$W/calls")" "0"
same "...\`lot\` says it as a run that is still going (4), so that \`wait\` waits for it (#547, 28 November)" \
     "$(cd "$W/clone" && "$script" lot > /dev/null 2>&1; echo $?)" "4"
checks "$(jq -r .headRefOid "$W/pr8.json")" short; pr 8 mergeStateStatus '"CLEAN"'
try "...and when that run has passed, the same command lands both" 0 "its tree is the lot's" "7 8" lot
# BLOCKED with nothing going on its head: \`lot\` has no run to wait for, and
# \`land\` asks GitHub of every member itself before the first merge.
world && pr 8 mergeStateStatus '"BLOCKED"'
try "GitHub reports BLOCKED of a member whose run passed (a rule that wants something else): nothing merged, and the person is to be told" 6 \
    "STOP, nothing merged: #8: GitHub reports BLOCKED though the run on its head" "" before
world && checks "$(jq -r .headRefOid "$W/pr8.json")" failed
try "a member's own run failed after it was taken: nothing merged, and the lot is to be built again without it" 1 "#8's own run failed" "" before
world && rm "$W/checks.$(jq -r .headRefOid "$W/pr8.json")" && pr 8 mergeStateStatus '"BLOCKED"'
try "a member with no run on its head at all: nothing merged" 3 "STOP, nothing merged: #8 is not green" "" before

# No run on the lot's head, minutes after it was pushed: GitHub is late with
# it (4 December 2026, four and a half minutes), and a second run started by
# the label ends the first when both have come.
world && rm "$W/checks.$LOT" && echo $(( $(date +%s) - 200 )) > "$W/state/lot.pushed"
same "the lot's head was pushed 200 seconds ago and has no run: \`lot\` says that GitHub is late with it, and to wait" \
     "$(cd "$W/clone" && "$script" lot 2>&1 | grep -c 'no run 3 min [0-9]* s after the push: GitHub is late with it. Wait for it')" "1"
echo $(( $(date +%s) - 20 )) > "$W/state/lot.pushed"
same "...and nothing of the kind 20 seconds after the push" "$(cd "$W/clone" && "$script" lot 2>&1 | grep -c 'GitHub is late')" "0"

# What another wrote of a member while the lot was in test. On 11 December
# 2026 two of three landed sixteen and seven minutes after the other landing
# session had written on the board that each loses lines main has right:
# `land` asked the gate and GitHub and not the board.
wrote() {  # wrote WHERE "text" [SECONDS]: a comment in #WHERE (1 is the board), SECONDS from now (10)
  local f="$W/comments.$1"
  [ -f "$f" ] || echo '[]' > "$f"
  jq --arg b "$2" --arg at "$(date -u -d "+${3:-10} seconds" '+%Y-%m-%dT%H:%M:%SZ')" '. + [{id: (length + 100), created_at: $at, body: $b}]' "$f" > "$f.new" && mv "$f.new" "$f"
}
world && wrote 1 "Junco: URGENT for Lander, please stop the lot before landing #8: 56 lines lost of 13,825"
try "another session wrote of #8 on the board after the lot was pushed, and it has no answer: nothing merged, and the line is shown" 8 "56 lines lost of 13,825" "" before
world && wrote 1 "Junco: URGENT for Lander, please stop the lot before landing #8: 56 lines lost of 13,825" \
  && wrote 1 "Lander: #8: I read comment 100 and ran its page: the 56 are lines main has wrong too. It stays in the lot" 20
try "...the landing session wrote after it, on the board, a line that names #8: the lot lands" 0 "its tree is the lot's" "7 8" lot
world && wrote 1 "Junco: stop #7 please" && wrote 7 "Lander: I read the line on the board and ran the page; it stays" 20
try "...or in the pull request itself, where every line is about it" 0 "its tree is the lot's" "7 8" lot
world && wrote 8 "A8: read the note; nothing in it for me to do" && (cd "$W/clone" && "$script" answer 8 "A8's line is an acknowledgment; #8 stays" > /dev/null 2>&1) \
  && wrote 8 "$(cat "$W/state/land/answer8.md")" 20
try "...\`answer N\` writes that line: \"Lander: #8: read. why it stays\"" 0 "its tree is the lot's" "7 8" lot
same "...in these words" "$(cat "$W/state/land/answer8.md")" "Lander: #8: read. A8's line is an acknowledgment; #8 stays"
world && wrote 8 "A8: I found a fault in this after all. Please wait with it"
try "a comment in #8 itself, by its agent: nothing merged" 8 "I found a fault in this after all" "" before
world && wrote 1 "Junco: #9 loses 3 lines; #80 and #18 hold, and #78 too"
try "a line that names other pull requests (#9, #80, #18, #78) is about neither #7 nor #8: the lot lands" 0 "its tree is the lot's" "7 8" lot
world && wrote 1 "Junco: stop #7 please" && wrote 1 "Lander: lot of 12:00 UTC: #7 (\`abc1234\`), #8 (\`def5678\`) with \`main\` \`1234567\`, one CI run." 20 \
  && wrote 7 "Lander: #7 is taken, as it is at head \`abc1234\`. Push nothing more to it" 20
try "what \`taken\` wrote by itself, on the board and in #7, is no answer" 8 "stop #7 please" "" before
world && wrote 1 "Lander: #7 stays, I have read everything" 5 && wrote 1 "Junco: stop #7 please" 10
try "an answer that is older than the line is none" 8 "stop #7 please" "" before
world && wrote 1 "Lander: #7 and #8 hold, both tried again on main as it is now" 10
try "the landing session's own lines stop nothing" 0 "its tree is the lot's" "7 8" lot
world && touch "$W/unreadable"
try "what was written cannot be read: nothing merged, and it says to ask again" 8 "could not be read" "" before

# A member that is not what the lot holds any more.
world && pr 8 isDraft true
try "a member was made a draft again (GitHub says CLEAN of it, and would refuse its merge after the first): nothing merged" 1 \
    "lot: #8 is 'OPEN $(jq -r '.headRefOid[0:7]' "$W/pr8.json") WIP', the lot holds it finished" "" before
world && pr 7 title '"WIP: the change of #7"'
try "a member has \`WIP:\` in its title again (GitHub would merge it): nothing merged" 1 "is not OPEN and finished" "" before
world && pr 7 state '"MERGED"'
try "a member was merged by somebody else: nothing more merged" 1 "lot: #7 is 'MERGED" "" before
world && push_to 8 src/more.txt
try "a member's agent pushed a change under the lot: nothing merged" 1 "another tree than the lot's" "" before
world && push_to 8
try "a member's head moved and the tree did not (an empty commit; main merged in by git alone): the lot goes on" 0 "its tree is the lot's" "7 8" lot
same "...and what is merged is the head as it is now" "$(git -C "$W/origin.git" rev-parse 'refs/heads/main^2')" "$(jq -r .headRefOid "$W/pr8.json")"

# The gate (tools/ci/gate.py): the status "Lands through a watch" on a head,
# which the rule on main can ask for and which a workflow on main posts when
# `land` asks. Asked for whether the rule wants it or not.
gate() { echo "$1" > "$W/gate"; }   # what the made-up workflow does with a request
world && gate open
try "the gate, while the rule does not ask for it: asked to open all the same, it opens, and both are merged" 0 "the gate: open for #7 " "7 8" lot
same "...one request for the whole lot, under the session's name, with whole commits" \
     "$(jq -c '[.event_type, .client_payload.name, (.client_payload.heads | test("^7:[0-9a-f]{40} 8:[0-9a-f]{40}$")), (.client_payload.line | test("^Lander opens #7 [0-9a-f]{7}, #8 [0-9a-f]{7} \\("))]' "$W/dispatched")" '["landing","Lander",true,true]'
world && gate open && touch "$W/rule"
try "the rule asks for it (GitHub says BLOCKED of both and would refuse either merge): it opens, then both are merged" 0 "the gate: open for #7 " "7 8" lot
world && gate refuse && touch "$W/rule"
try "...the gate stays shut: nothing merged, and why is read from the run that refused" 6 "#8 is a draft" "" before
same "...and a runner's warning among the run's annotations is not printed as a reason" "$(cd "$W/clone" && "$script" gate 7 2>&1 | grep -c 'Node.js')" "0"
world && gate late && touch "$W/rule"
GATE_WAIT=0 try "...no run answers: nothing merged, and it says that the same command asks again" 6 "The same command asks again" "" before
world && touch "$W/rule"
try "...the request cannot be sent: nothing merged" 6 "the request could not be sent" "" before
world && gate late
GATE_WAIT=0 try "no run answers and the rule does not ask for it yet: it says so, for Lander, and lands the lot" 0 "going on without it" "7 8" lot
world && touch "$W/rule" && for n in 7 8; do touch "$W/status.$(jq -r .headRefOid "$W/pr$n.json")"; done
try "the gate is open for both already (a \`land\` that stopped after it had opened): both merged" 0 "the gate: open already for #7 " "7 8" lot
same "...and no second request was sent" "$(grep -c 'dispatches' "$W/calls")" "0"
world && gate open && touch "$W/rule"
same "\`gate 7\`, for the watch's own pull request before its merge: it opens for that one" \
     "$(cd "$W/clone" && "$script" gate 7 2>&1 | tail -1 | cut -c1-22; echo "$?"; jq -r .client_payload.heads "$W/dispatched" | cut -c1-2)" "$(printf 'the gate: open for #7 \n0\n7:')"
world && gate refuse && touch "$W/rule"
same "...and 6 when it stays shut under the rule" "$(cd "$W/clone" && "$script" gate 7 > /dev/null 2>&1; echo $?)" "6"
world && gate open
same "under another name the request carries that name" "$(cd "$W/clone" && WATCH_NAME=Junco "$script" gate 8 > /dev/null 2>&1; jq -r '.client_payload | .name + " / " + (.line | split(" ")[0])' "$W/dispatched")" "Junco / Junco"

# What asking every member first is there to prevent, when it happens all
# the same: GitHub said yes of both and refuses the second merge.
world && echo 8 > "$W/refuse"
try "GitHub refuses the second merge after it said yes: it stops there and says so; main has #7 alone, a tree no run passed on" 4 \
    "STOP: gh pr merge 8 failed" "7" another

# GitHub merges the first and answers "502 Bad Gateway" to the command that
# asked. On 30 November 2026 `land` stopped there, as for a refusal, with #630
# on main and #634 not: the lot was landed by hand, the second merge with the
# text `land` had written for it. It asks what became of the pull request.
world && echo 7 > "$W/garble"
try "GitHub merges the first and answers an error: \`merged 7\` asks, finds it merged at that head, and prints the next" 0 \
    "502 Bad Gateway" "7 8" lot
world && echo 8 > "$W/garble"
try "...the same of the last one: the lot is on main, and it says so" 0 "its tree is the lot's" "7 8" lot

# The merges are the session's commands (10 December 2026): `land` makes none.
world && said="$(cd "$W/clone" && "$script" land 2>&1)"
same "\`land\` merges nothing itself: it prints the first merge, with the whole head and the text's file, and what to run after it" \
     "$(tr '\n' ' ' < "$W/merged"; echo "$said" | grep -c "^  gh pr merge 7 --merge --match-head-commit $(jq -r .headRefOid "$W/pr7.json") --body-file $W/state/land/body7.txt\$"; echo "$said" | grep -c '^then: tools/watch/watch.sh merged 7')" "$(printf '1\n1')"
same "...\`merged 7\` before that command has run: it says that #7 is not merged, and prints nothing to run" \
     "$(cd "$W/clone" && "$script" merged 7 2>&1 | grep -c 'STOP: gh pr merge 7 failed'; cd "$W/clone" && "$script" merged 7 > /dev/null 2>&1; echo $?)" "$(printf '1\n4')"
same "...\`merged 8\` while #7 is the next: refused" "$(cd "$W/clone" && "$script" merged 8 2>&1 | tail -1; cd "$W/clone" && "$script" merged 8 > /dev/null 2>&1; echo $?)" "$(printf 'merged: #8 is not the next of this lot: #7 is\n9')"
(cd "$W/clone" && gh pr merge 7 --merge --match-head-commit "$(jq -r .headRefOid "$W/pr7.json")" --body-file "$W/state/land/body7.txt") > /dev/null 2>&1
said="$(cd "$W/clone" && "$script" merged 7 2>&1)"
same "...the command run, then \`merged 7\`: it says so and prints the merge of #8, the last" \
     "$(echo "$said" | grep -c '^merged #7 '; echo "$said" | grep -c "^  gh pr merge 8 --merge --match-head-commit $(jq -r .headRefOid "$W/pr8.json") ")" "$(printf '1\n1')"
git -C "$W/work" checkout -q main && git -C "$W/work" pull -q "$W/origin.git" main && echo new > "$W/work/src/new.txt" && git -C "$W/work" add -A \
  && git -C "$W/work" commit -q -m "somebody's change" && git -C "$W/work" push -q "$W/origin.git" main
world && said="$(cd "$W/clone" && "$script" land 2>&1)" && (cd "$W/clone" && gh pr merge 7 --merge --match-head-commit "$(jq -r .headRefOid "$W/pr7.json")" --body-file "$W/state/land/body7.txt") > /dev/null 2>&1 \
  && git -C "$W/work" checkout -q main && git -C "$W/work" pull -q "$W/origin.git" main && echo new > "$W/work/src/new.txt" && git -C "$W/work" add -A \
  && git -C "$W/work" commit -q -m "somebody's change" && git -C "$W/work" push -q "$W/origin.git" main
said="$(cd "$W/clone" && "$script" merged 7 2>&1)"; rc=$?
same "main got something else between the two merges: \`merged 7\` prints no merge of the last, and says what main with it would be" \
     "$(echo "$said" | grep -c 'STOP before #8: main with it gives'; echo "$said" | grep -c '^  gh pr merge'; echo $rc)" "$(printf '1\n0\n7')"
world && said="$(cd "$W/clone" && "$script" land 2>&1)" && (cd "$W/clone" && gh pr merge 7 --merge --match-head-commit "$(jq -r .headRefOid "$W/pr7.json")" --body-file "$W/state/land/body7.txt") > /dev/null 2>&1 \
  && echo "$(( $(date +%s) - 1140 ))" > "$W/state/land/printed"
same "the merge was run nineteen minutes after it was printed (a session that paused: #995, 10 December): \`merged\` says for how long the gate stood open" \
     "$(cd "$W/clone" && "$script" merged 7 2>&1 | grep -c '^!! the merge of #7 was run 19 minutes after it was printed')" "1"
same "...and \`land\` says with the merge it prints what to do when it cannot be run at once" "$(echo "$said" | grep -c 'If more than five minutes pass before you can run it')" "1"

# The end of a watch: `endcheck N` of the watch's own pull request, #9 here.
endtry() {  # endtry "what the case is" STATUS "words in what it printed"
  local out rc
  out="$(cd "$W/clone" && "$script" endcheck 9 2>&1)"; rc=$?
  cases=$((cases + 1))
  if [ "$rc" = "$2" ] && [[ "$out" == *"$3"* ]]; then echo "  [ok  ] $1"
  else
    echo "  [FAIL] $1"; echo "         wanted status $2 and the words '$3'"
    echo "         got    status $rc, and:"; echo "$out" | sed 's/^/           /'
    failed=$((failed + 1))
  fi
}
own_pr() { printf '{"number":9,"state":"OPEN","headRefOid":"%s","title":"WATCH: a watch","isDraft":true,"mergeStateStatus":"CLEAN"}\n' "$LOT" > "$W/pr9.json"; }
ended() {  # the lot has landed with `land last`, the branch is pushed, and #9 is a draft that GitHub can merge
  world && land_all last > /dev/null 2>&1 && (cd "$W/clone" && "$script" push > /dev/null 2>&1) && own_pr
}
ended && endtry "the end of a watch: the lot has landed, the branch on GitHub is its head, every job passed on it, GitHub can merge it, nothing waits" 0 \
    "ok  GitHub says it can merge #9"
ended && pr 9 mergeStateStatus '"DIRTY"'
endtry "GitHub says the watch's own pull request is in conflict where git here merges it (#577, 29 November): no, and what to do" 1 \
    "NO  GitHub says #9 is in conflict with main, whatever git says here"
ended && checks "$LOT" going
endtry "...a job is still going on its head: no" 1 "NO  not every job has passed on"
ended && git -C "$W/work" checkout -q main && git -C "$W/work" pull -q "$W/origin.git" main && echo new > "$W/work/src/new.txt" \
  && git -C "$W/work" add -A && git -C "$W/work" commit -q -m "somebody's merge" && git -C "$W/work" push -q "$W/origin.git" main
endtry "...main has something that the lot has not: no" 1 "has not the tree of main with the lot's pull requests"
world && land_all last > /dev/null 2>&1 && own_pr
endtry "...the branch was not pushed: no" 1 "NO  the branch on GitHub is at"
ended && printf '{"number":10,"state":"OPEN","headRefOid":"%s","title":"A finished one","isDraft":false,"mergeStateStatus":"CLEAN"}\n' "$LOT" > "$W/pr10.json"
endtry "...a pull request is finished and was not taken: no" 1 "NO  finished and not taken: #10"
echo "10 ${LOT:0:7}" >> "$W/state/sentback"
endtry "...it was sent back and its head has not moved since: its agent's, and nothing waits (#673, 3 December)" 0 \
    "ok  nothing is finished and waiting (#10: sent back"
echo "10 0000000" > "$W/state/sentback"
endtry "...it was sent back at another head, and has moved since: no" 1 "NO  finished and not taken: #10"

# A line written by hand on a pull request (`note`), and the line that sends
# one back (`sendback`): each wants the pull request looked at first, at the
# head it has.
say7() {  # say7 "what the case is" STATUS "words in what it printed" COMMENTS-ON-7 COMMAND...
  local what="$1" want="$2" words="$3" posted="$4" out rc n; shift 4
  out="$(cd "$W/clone" && "$script" "$@" 2>&1)"; rc=$?
  n="$(grep -c '^pr comment 7 ' "$W/calls")"
  cases=$((cases + 1))
  if [ "$rc" = "$want" ] && [[ "$out" == *"$words"* ]] && [ "$n" = "$posted" ]; then echo "  [ok  ] $what"
  else
    echo "  [FAIL] $what"; echo "         wanted status $want, $posted comment(s) on #7 so far, and the words '$words'"
    echo "         got    status $rc, $n comment(s), and:"; echo "$out" | sed 's/^/           /'
    failed=$((failed + 1))
  fi
}
world; echo "a line" > "$W/line.md"; H7="$(git -C "$W/clone" rev-parse origin/pr7)"
printf 'print("ok  the title has no WIP:")\nprint("NO  a file is added under no number")\nprint("not ready")\n' > "$W/check_pr.py"
export CHECK_PR="$W/check_pr.py"
say7 "a line by hand on a pull request that was not read: nothing is posted (#677, 3 December)" 3 "was not read at that head" 0 note 7 "$W/line.md"
mkdir -p "$W/state/read"; echo "$H7" > "$W/state/read/7"
say7 "...read at its head: posted" 0 "#7 " 1 note 7 "$W/line.md"
posted7() { head -c 40 "$(grep '^pr comment 7 ' "$W/calls" | tail -1 | sed 's/.*--body-file //')"; }
same "...with the landing session's name at its head, which the file had not (8 December: seven notes were nobody's)" "$(posted7)" "Lander: a line"
echo "Lander: a line with its name" > "$W/named.md"
(cd "$W/clone" && "$script" note 7 "$W/named.md" > /dev/null 2>&1)
same "...and one that has the name is posted as it is" "$(posted7)" "Lander: a line with its name"
sed -i '$d' "$W/calls"  # that second note is not one of the comments counted below
say7 "one is sent back before all that stands in its way was asked: nothing is posted (#673, 3 December)" 3 "was not asked" 1 sendback 7 "a reason"
say7 "\`why\` says what the landing session has against it, and what \`merge N\` has" 0 "NO  a file is added under no number" 1 why 7
echo "0000000000000000000000000000000000000000" > "$W/state/read/7"
say7 "...asked, and fetched by that, but read at another head: nothing is posted (#814, 5 December)" 3 "was not read at that head" 1 sendback 7 "a reason"
echo "$H7" > "$W/state/read/7"
say7 "...and then it is sent back, in #7 and on the board" 0 "" 2 sendback 7 "a reason"
same "...and is left alone while its head is that one" "$(cat "$W/state/sentback" 2>/dev/null)" "7 ${H7:0:7}"
same "...and is a draft from then on: GitHub would have merged it as it was (6 December)" "$(jq -r .isDraft "$W/pr7.json")" "true"
same "...which the line says, with the command that makes it ready again" \
    "$(grep -c 'It is a draft from now on, so that nobody merges it as it is: `gh pr ready 7` with the push that mends it\.$' "$W/state/land/back7.md")" "1"
say7 "...of which \`why\` then says first that it went back at this head, and not that it is taken (#710, 3 December)" 0 \
    "the landing session does not take #7 at ${H7:0:7}: it was sent back at this head (" 2 why 7
# One that conflicts goes back as it is: GitHub refuses that merge by itself,
# and a draft would be out of the lot it could be carried in.
pr 7 isDraft false; pr 7 mergeStateStatus '"DIRTY"'
say7 "one that conflicts with main goes back and is no draft for it" 0 "" 3 sendback 7 "a conflict"
same "...no draft" "$(jq -r .isDraft "$W/pr7.json")" "false"
same "...and the line says nothing of one" "$(grep -c 'It is a draft' "$W/state/land/back7.md")" "0"
pr 7 mergeStateStatus '"CLEAN"'
say7 "\`nodraft\` leaves one that GitHub would merge as it is, too" 0 "" 4 sendback 7 "a reason" nodraft
same "...no draft" "$(jq -r .isDraft "$W/pr7.json")" "false"
# The two other lines that tools/watch/record.py reads on the board (`worse`,
# `rule`): the note in #N, its first line on the board, and nothing when the
# first line is not the line.
board_lines() { grep -c "^pr comment 1 " "$W/calls"; }
printf 'Lander: #7 is worse than main, I think\n\nThe page.\n' > "$W/worse.md"; b0="$(board_lines)"
say7 "\`worse\` with a first line that is not the line: nothing is posted" 3 "has to begin \"Lander: #7 made main worse in one thing: \"" 4 worse 7 "$W/worse.md"
printf 'Lander: #7 made main worse in one thing: a `not` is dropped.\n\nThe page, and both answers.\n' > "$W/worse.md"
# The person, 8 December 2026: one that breaks something main has right goes
# back. `worse` is left for a pull request that is on main already.
say7 "...the line, and #7 is still open: nothing is posted, the word is \`sendback\`" 3 "is still open, and a pull request that breaks something main has right goes back" 4 worse 7 "$W/worse.md"
same "...nor on the board" "$(board_lines)" "$b0"
pr 7 state '"CLOSED"'
say7 "...closed and not merged: nothing either" 3 "GitHub did not say that #7 is merged (it said: 'CLOSED')" 4 worse 7 "$W/worse.md"
pr 7 state '"MERGED"'
say7 "...merged by its agent: the note in #7" 0 "" 5 worse 7 "$W/worse.md"
same "...and its first line, alone, on the board" "$(board_lines) $(cat "$W/state/land/worse7.md")" "$((b0 + 1)) Lander: #7 made main worse in one thing: a \`not\` is dropped."
printf 'Lander: #7 was merged against a rule: while a watch was on.\n' > "$W/rule.md"
say7 "\`rule\`, with \`board\`: the board alone" 0 "" 5 rule 7 "$W/rule.md" board
same "...its line" "$(board_lines) $(cat "$W/state/land/rule7.md")" "$((b0 + 2)) Lander: #7 was merged against a rule: while a watch was on."
pr 7 state '"OPEN"'
unset CHECK_PR

# Whether GitHub will merge the watch's own pull request after `land last`
# (`alone`, which `full` asks of every lot): the head and main then have two
# merge bases, and GitHub has merged from main as it was before the lot alone
# four times, and once (5 December) has not: a warning, and GitHub is asked.
alonetry() {  # alonetry "what the case is" STATUS "words in what it printed"
  local out rc
  out="$(cd "$W/clone" && "$script" alone 2>&1)"; rc=$?
  cases=$((cases + 1))
  if [ "$rc" = "$2" ] && [[ "$out" == *"$3"* ]]; then echo "  [ok  ] $1"
  else
    echo "  [FAIL] $1"; echo "         wanted status $2 and the words '$3'"
    echo "         got    status $rc, and:"; echo "$out" | sed 's/^/           /'
    failed=$((failed + 1))
  fi
}
top() {  # top FILE TEXT: one commit on top of the lot that writes TEXT into FILE; the lot's run passes on it
  echo "$2" > "$W/clone/$1"; git -C "$W/clone" add -A; git -C "$W/clone" commit -q -m "on top of the lot: $1"
  LOT="$(git -C "$W/clone" rev-parse HEAD)"; echo "$LOT" > "$W/state/lot.head"; checks "$LOT" whole
}
world && top src/base.txt "base, and a line of the watch's"
alonetry "what the watch puts on top of a lot changes a file that no member changed: from main alone it merges" 0 ""
world && top src/7.txt "7, and its line end"
alonetry "...it changes a line that a member put in (#675's row, 3 December): from main alone it does not, and the file is named" 1 \
    "do not merge: src/7.txt"
try "...\`land last\` of that lot lands it all the same, and says to ask GitHub, which found no conflict on 5 December (#810)" 0 \
    "ask GitHub now" "7 8" lot last
world && top src/7.txt "7, and its line end"; (cd "$W/clone" && "$script" alone > /dev/null 2>&1) || true
try "...\`land\` of it: both merged, main has the lot's tree, and nothing is said of GitHub: the lot is not the last" 0 "its tree is the lot's" "7 8" lot
world && top src/7.txt "7, and its line end" && (cd "$W/clone" && "$script" alone > /dev/null 2>&1; "$script" build 7 8 > /dev/null 2>&1) \
  && LOT="$(cat "$W/state/lot.head")" && checks "$LOT" whole
try "...the lot built again without that commit: \`land last\` lands it" 0 "its tree is the lot's" "7 8" lot last

# What tells the agents that a lot has landed (`landed`): a note on each pull
# request, a line on the board, and the lot's row of the table. The run they
# name is the one GitHub has on the head of the lot that `land` landed.
landedtry() {  # landedtry "what the case is" STATUS "words in what it printed" COMMENTS-SO-FAR [WORD...]: `landed WORD...`
  local what="$1" want="$2" words="$3" posted="$4" out rc n; shift 4
  out="$(cd "$W/clone" && "$script" landed "$@" 2>&1)"; rc=$?
  n="$(grep -c '^pr comment ' "$W/calls")"
  cases=$((cases + 1))
  if [ "$rc" = "$want" ] && [[ "$out" == *"$words"* ]] && [ "$n" = "$posted" ]; then echo "  [ok  ] $what"
  else
    echo "  [FAIL] $what"; echo "         wanted status $want, $posted comment(s) posted so far, and the words '$words'"
    echo "         got    status $rc, $n comment(s), and:"; echo "$out" | sed 's/^/           /'
    failed=$((failed + 1))
  fi
}
landedworld() {  # the lot of #7 and #8 has landed; GitHub has the run 4242424242 on its head, 17:41 to 17:54
  world && land_all > /dev/null 2>&1 || return 1
  printf '17:41\t17:54\t4242424242, 12.7 min\n' > "$W/row.$LOT"
  printf '{"status":"completed","conclusion":"success","head_sha":"%s"}\n' "$LOT" > "$W/run.4242424242"
  M7="$(cat "$W/state/lot.main")"; ROW="| 17:41 | 17:54 | 17:56 | #7 A7, #8 A8 | 4242424242, 12.7 min |"
}
said() {  # in how many of the three texts (the note on #7, on #8, the board's line) the words are
  cat "$W/state/land/landed7.md" "$W/state/land/landed8.md" "$W/state/land/landed.board.md" 2>/dev/null | grep -c -F "$1"
}
landedworld
landedtry "\`landed\` after \`land\`, with nothing typed: a note on each pull request of the lot, and a line on the board" 0 "" 3
same "...which name the run GitHub has on the lot's head, and the main it was tested with" \
     "$(said "the lot's run 4242424242 passed, every job, with main $M7")" "3"
same "...and the table has the lot's row: when its run began and passed, when it was merged, whose they are, the run" "$(tail -1 "$W/state/lots.md")" "$ROW"
# 4 December 2026: `full` built the next lot before `landed` was said, and
# the row of #765, #780 and #781 was written as of a pull request merged at
# once, with the run of #765's own head.
landedworld && echo "9 0000000" > "$W/state/lot.heads" && git -C "$W/clone" rev-parse origin/main > "$W/state/lot.head"
landedtry "the next lot was built before \`landed\` was said (4 December): the notes are those of the lot that landed" 0 "" 3
same "...with that lot's run" "$(said "the lot's run 4242424242 passed, every job, with main $M7")" "3"
same "...and the row is that lot's, not \"at once\" with a member's own run" "$(tail -1 "$W/state/lots.md")" "$ROW"
landedworld
landedtry "\`landed 8\`: that one of the lot alone, and the board" 0 "" 2 8
same "...its row" "$(tail -1 "$W/state/lots.md")" "| 17:41 | 17:54 | 17:56 | #8 A8 | 4242424242, 12.7 min |"
landedtry "a number that \`land\` did not merge, with no words: nothing is sent, and what to say is said" 3 "\`land\` did not merge #9 in this watch" 2 9
# The same day: the words came typed, with 47389670901 for the lot's run
# 47389792301, and four comments said it.
landedworld
landedtry "a run number typed in the words that GitHub does not have (4 December, in four comments): nothing is sent" 3 \
    "the words name the run 47389670901, and GitHub says of it: no such run" 0 "the lot's run 47389670901 passed, every job, with main $M7" 7 8
printf '{"status":"completed","conclusion":"success","head_sha":"0123456789abcdef0123456789abcdef01234567"}\n' > "$W/run.47389670901"
landedtry "...a run that passed, on a commit that is neither the lot's head nor theirs: nothing is sent" 3 \
    "completed success on 0123456. That is not a run that passed on the head of the lot or of #7 #8" 0 "the lot's run 47389670901 passed, every job, with main $M7" 7 8
printf '{"status":"completed","conclusion":"failure","head_sha":"%s"}\n' "$LOT" > "$W/run.47389670901"
landedtry "...a run on the lot's head that failed: nothing is sent" 3 "completed failure on ${LOT:0:7}" 0 "the lot's run 47389670901 passed, every job, with main $M7" 7 8
same "...and no row is written for any of the three" "$(cat "$W/state/lots.md" 2>/dev/null | wc -l)" "0"
landedtry "...the lot's run, typed right: sent" 0 "" 3 "the lot's run 4242424242 passed, every job, with main $M7" 7 8
same "...and the row is the lot's" "$(tail -1 "$W/state/lots.md")" "$ROW"
world
landedtry "\`landed\` with nothing typed when \`land\` has landed no lot: nothing is sent" 3 "\`land\` has landed no lot in this watch" 0
landedworld && rm "$W/row.$LOT"
landedtry "GitHub has no answer about the run on the lot's head: nothing is sent, and it is to be asked again" 2 "could not be read" 0
same "...and no row is written with question marks in it" "$(cat "$W/state/lots.md" 2>/dev/null | wc -l)" "0"
# One that was in no lot: `once` merged it, on its own run. The words are the caller's.
world && pr 7 state '"MERGED"' && pr 7 mergedAt '"2026-12-04T13:06:00Z"' && echo 7 > "$W/state/once"
H7="$(jq -r .headRefOid "$W/pr7.json")"; printf '13:00\t13:05\t7777777777, 5.0 min\n' > "$W/row.$H7"
printf '{"status":"completed","conclusion":"success","head_sha":"%s"}\n' "$H7" > "$W/run.7777777777"
landedtry "one that \`once\` merged, in the caller's words, which name the run on its own head: sent" 0 "" 2 "green on its own head, run 7777777777, with main in it" 7
same "...and its row says that it was merged at once, on its own run" "$(tail -1 "$W/state/lots.md")" \
     "| 13:00 | 13:05 | 13:06 | #7 A7 (at once: its own run, on its own head) | 7777777777, 5.0 min |"
landedtry "...words that name no run are sent as they are" 0 "" 4 "green on its own head, with main in it" 7

# What was merged into main between two watches (`between`), each by its own
# agent when `merge N` said "ready". main in the head and a passed run is one
# way to be ready. `merge N` has two more, and means both: the head lacks only
# documents of main's, or the pull request is of documents only.
betweentry() {  # betweentry "what the case is" STATUS "words in what it printed" ["and these"]
  local out rc
  out="$(cd "$W/clone" && "$script" between "$SINCE" 2>&1)"; rc=$?
  cases=$((cases + 1))
  if [ "$rc" = "$2" ] && [[ "$out" == *"$3"* ]] && [[ "$out" == *"${4:-}"* ]]; then echo "  [ok  ] $1"
  else
    echo "  [FAIL] $1"; echo "         wanted status $2 and the words '$3'${4:+ and '$4'}"
    echo "         got    status $rc, and:"; echo "$out" | sed 's/^/           /'
    failed=$((failed + 1))
  fi
}
between_world() { world && SINCE="$(git -C "$W/origin.git" rev-parse refs/heads/main)"; }   # SINCE: main when the last watch ended
merged_by_its_agent() {  # merged_by_its_agent N [whole|failed]: #N's agent merges it as it is; then main's own run on that merge
  echo "Merge pull request #$1 from its agent's branch" > "$W/body.txt"
  (cd "$W/clone" && gh pr merge "$1" --match-head-commit "$(jq -r .headRefOid "$W/pr$1.json")" --body-file "$W/body.txt") || return 1
  checks "$(git -C "$W/origin.git" rev-parse refs/heads/main)" "${2:-whole}"
}
documents_pr() {  # documents_pr N: #N, made of main as it was at SINCE, adds docs/N.md and nothing else; its short run passed
  git -C "$W/work" checkout -q -b "pr$1" "$SINCE"; mkdir -p "$W/work/docs"; echo "$1" > "$W/work/docs/$1.md"
  git -C "$W/work" add -A; git -C "$W/work" commit -q -m "the documents of #$1"
  git -C "$W/work" push -q "$W/origin.git" "pr$1:refs/pull/$1/head"
  printf '{"number":%s,"state":"OPEN","headRefOid":"%s","title":"The documents of #%s","isDraft":false,"mergeStateStatus":"CLEAN","body":"Agent: A%s"}\n' \
    "$1" "$(git -C "$W/work" rev-parse HEAD)" "$1" "$1" > "$W/pr$1.json"
  checks "$(git -C "$W/work" rev-parse HEAD)" short
}
whole() { local n; for n in "$@"; do checks "$(jq -r .headRefOid "$W/pr$n.json")" whole; done; }   # every job passed on #N's head, as after `merge N`
between_world && whole 7 && merged_by_its_agent 7
betweentry "merged by its agent between two watches, main in its head and its run passed: ok" 0 "ok #7 " "main in the head, the merge's tree is the head's"
# Since 10 December 2026 nobody merges their own pull request. A head that is
# older than the rule was still told "ready" by its own `merge N`: ok, and said.
betweentry "...and it says who merged it: its agent, on a head older than the rule of 10 December" 0 "ok #7 " \
    "merged by its agent, on a head older than the rule of 10 December 2026"
rule_pr() {  # rule_pr N: #N, made of main as it was at SINCE, whose tree has the rule: its own `merge N` says "do not merge"
  git -C "$W/work" checkout -q -b "pr$1" "$SINCE"; mkdir -p "$W/work/tools/ci"
  echo 'NOBODY_MERGES = "nobody merges their own pull request since 10 December 2026"' > "$W/work/tools/ci/check_pr.py"
  git -C "$W/work" add -A; git -C "$W/work" commit -q -m "a change of #$1, on a tree that has the rule"
  git -C "$W/work" push -q "$W/origin.git" "pr$1:refs/pull/$1/head"
  printf '{"number":%s,"state":"OPEN","headRefOid":"%s","title":"A change of #%s","isDraft":false,"mergeStateStatus":"CLEAN","body":"Agent: A%s"}\n' \
    "$1" "$(git -C "$W/work" rev-parse HEAD)" "$1" "$1" > "$W/pr$1.json"
  checks "$(git -C "$W/work" rev-parse HEAD)" whole
}
between_world && rule_pr 9 && merged_by_its_agent 9
betweentry "merged by its agent on a head that has the rule, every job passed and main in it: !! all the same" 1 "!! #9 " \
    "nobody merges their own pull request since 10 December 2026: its head had that rule"
between_world && whole 7 8 && merged_by_its_agent 7 && merged_by_its_agent 8
betweentry "...the next one merged without that one's code in its head (#590, 30 November): !!, and status 1" 1 "!! #8 " \
    "main was not in the head (2 commits behind); the merge's tree is not the head's"
between_world && whole 7 && merged_by_its_agent 7 && documents_pr 9 && merged_by_its_agent 9
betweentry "a pull request of documents only, merged without main's code in its head (#794, 4 December, called !! then): ok, and why" 0 "ok #9 " \
    "main had 2 commit(s) that the head had not, and the pull request changes only documents and the checks that read them: \`merge N\` asks no new run for that"
between_world && whole 8 && documents_pr 9 && merged_by_its_agent 9 && merged_by_its_agent 8
betweentry "a head that lacked only documents of main's (#790, the same day): ok, and why" 0 "ok #8 " \
    "main had 2 commit(s) that the head had not, and they change only documents and the checks that read them: \`merge N\` asks no new run for that"
between_world && whole 8 && documents_pr 9 && merged_by_its_agent 9 && merged_by_its_agent 8 failed
betweentry "...and main's own run on that merge, the first on its tree, failed: !!" 1 "!! #8 " "main's own run, the first on that tree, did not pass"
between_world && checks "$(jq -r .headRefOid "$W/pr7.json")" failed && merged_by_its_agent 7
betweentry "merged with main in its head on a run that failed: !!" 1 "!! #7 " "on the head: completed/failure"
# `QUICK` is read from tools/ci/check_pr.py, beside this script. Where it is
# not to be found nothing is known of the files, and that is not "documents".
between_world && whole 8 && documents_pr 9 && merged_by_its_agent 9 && merged_by_its_agent 8
kept="$script"; mkdir -p "$W/away/watch"; cp "$script" "$W/away/watch/watch.sh"; script="$W/away/watch/watch.sh"
betweentry "...a head that lacked only documents, asked where check_pr.py cannot be read: !!, as of a head that lacks code" 1 "!! #8 " \
    "main was not in the head (2 commits behind)"
script="$kept"
# Two merges that `merge N` never calls ready, and that this called ok until
# 6 December 2026 (#859): on the short run, and while a watch is on.
between_world && merged_by_its_agent 7
betweentry "merged by its agent on the short run, with code in it (#859, 6 December): !!" 1 "!! #7 " "merged on the short run, which \`merge N\` never calls ready"
between_world
echo "Merge pull request #7. Landed by the landing session (Lander) as it is at 7777777: one of this lot (#7, #8)" > "$W/body.txt"
(cd "$W/clone" && gh pr merge 7 --match-head-commit "$(jq -r .headRefOid "$W/pr7.json")" --body-file "$W/body.txt")
betweentry "a member of a lot, taken on its short run and merged by the landing session: ok" 0 "ok #7 " "main in the head"
between_world && whole 7
echo "$(( $(date +%s) - 3600 ))" > "$W/state/began"; echo "2099-01-01 00:00" > "$W/state/end"
merged_by_its_agent 7
betweentry "merged by its agent while this watch is on (#859): !!" 1 "!! #7 " "while this watch was on, and not by the landing session"
rm -f "$W/state/began" "$W/state/end"
# A lot whose head has more than its members (the watch's own commits, README's
# count), landed by `land`: main after the last member is main with the members
# as they were, which is the lot's last `Lot: merge #N` commit and not its head.
world && SINCE="$(git -C "$W/origin.git" rev-parse refs/heads/main)" && echo own > "$W/clone/own.txt" && git -C "$W/clone" add -A \
  && git -C "$W/clone" commit -q -m "the watch's own commit" && git -C "$W/clone" rev-parse HEAD > "$W/state/lot.head" && checks "$(cat "$W/state/lot.head")" whole \
  && git -C "$W/clone" push -q origin HEAD:refs/heads/lot && land_all > /dev/null 2>&1
betweentry "a lot whose head carries the watch's own commit, landed with \`land\`: the last member is read by main with the members as they were" 0 "ok #8 " \
    "the last: main's tree after it is main with the lot's members as they were"
world && SINCE="$(git -C "$W/origin.git" rev-parse refs/heads/main)" && land_all > /dev/null 2>&1 && git -C "$W/work" checkout -q main && git -C "$W/work" pull -q "$W/origin.git" main \
  && echo new > "$W/work/src/new.txt" && git -C "$W/work" add -A && git -C "$W/work" commit -q --amend -m "$(git -C "$W/work" log -1 --format=%B)" && git -C "$W/work" push -q -f "$W/origin.git" main
betweentry "...and when main after the last member is neither that nor the lot's head: !!" 1 "!! #8 " "nor that of main with its members"

# A watch's own pull request, merged after its lot landed with `land last`:
# main has the members as GitHub's merges and the head as the lot's own.
own_merged() {  # the lot lands, the branch is pushed, #9 is merged as GitHub merges it; SINCE is main before the watch
  world && SINCE="$(git -C "$W/origin.git" rev-parse refs/heads/main)" \
    && land_all last > /dev/null 2>&1 && (cd "$W/clone" && "$script" push > /dev/null 2>&1) && own_pr && pr 9 isDraft false || return 1
  [ -z "${1:-}" ] || { git -C "$W/work" checkout -q main && git -C "$W/work" pull -q "$W/origin.git" main && echo new > "$W/work/src/new.txt" \
    && git -C "$W/work" add -A && git -C "$W/work" commit -q -m "somebody's change" && git -C "$W/work" push -q "$W/origin.git" main; }
  printf "Merge pull request #9 from the watch's branch\n\nWATCH: a watch\n\nThe landing session's own pull request.\n" > "$W/body.txt"
  (cd "$W/clone" && gh pr merge 9 --match-head-commit "$LOT" --body-file "$W/body.txt") && checks "$(git -C "$W/origin.git" rev-parse refs/heads/main)" whole
}
own_merged
betweentry "a watch's own pull request after \`land last\` (#1023, 10 December, called !! then): main has the members as GitHub's merges, the merge's tree is the head's: ok" 0 \
    "ok #9 " "GitHub's merges of what its lot landed, and the merge's tree is the head's; on the head: completed/success x18; a watch's own pull request"
own_merged another
betweentry "...and when main got something else before it was merged, so that the merge's tree is not the head's: !!" 1 "!! #9 " "main was not in the head (3 commits behind)"

# A watch's own pull request whose merge's text does not say that it is one.
# On 10 December 2026 #1038's began "The landing session's own pull request
# for the watch of ...": the session had written the text anew and left the
# title line out, and `between` said "!! #1038 ... merged by its agent". What
# the gate did is on the head, and the title is GitHub's to say.
own_merged_plainly() {  # own_merged_plainly [nogate]: as own_merged, the merge's text beginning with other words; the gate had opened for #9, or had not
  world && SINCE="$(git -C "$W/origin.git" rev-parse refs/heads/main)" \
    && land_all last > /dev/null 2>&1 && (cd "$W/clone" && "$script" push > /dev/null 2>&1) && own_pr && pr 9 isDraft false || return 1
  [ -n "${1:-}" ] || echo "Lander's watch lands #9 at ${LOT:0:7} now (20:55:58 UTC). Nobody else merges it." > "$W/status.$LOT"
  printf "Merge pull request #9 from the watch's branch\n\nThe landing session's own pull request for the watch of that day.\n" > "$W/body.txt"
  (cd "$W/clone" && gh pr merge 9 --match-head-commit "$LOT" --body-file "$W/body.txt") && checks "$(git -C "$W/origin.git" rev-parse refs/heads/main)" whole
}
own_merged_plainly
betweentry "a watch's own pull request whose merge's text does not say so (#1038, 10 December, called !! then): the gate's status on its head and its title say it: ok" 0 \
    "ok #9 " "a watch's own pull request, by the gate (\"Lander's watch lands #9 at ${LOT:0:7}\") and its title: its merge's text does not say so"
own_merged_plainly nogate
betweentry "...and with no status of the gate on its head it is read as it was: !!" 1 "!! #9 " "main was not in the head (2 commits behind)"
between_world && rule_pr 9 && echo "Lander's watch lands #9 at $(jq -r .headRefOid "$W/pr9.json" | cut -c1-7) now (20:55:58 UTC). Nobody else merges it." > "$W/status.$(jq -r .headRefOid "$W/pr9.json")" \
  && merged_by_its_agent 9
betweentry "a pull request that is no watch's own, merged by its agent after the gate had opened for it under a landing session's name: !!, and what the gate wrote is said" 1 \
    "!! #9 " "the gate had opened for this head (\"Lander's watch lands #9 at $(jq -r .headRefOid "$W/pr9.json" | cut -c1-7)\"), and the merge's text is not a landing session's; merged by its agent"
# `gate W` writes the text of that merge itself, the title first, and prints the merge.
world && SINCE="$(git -C "$W/origin.git" rev-parse refs/heads/main)" && land_all last > /dev/null 2>&1 && (cd "$W/clone" && "$script" push > /dev/null 2>&1) \
  && own_pr && pr 9 isDraft false && gate open && touch "$W/rule" && printf 'WATCH: a watch\n\nwhat this watch did\n' > "$W/state/mergebody.txt"
same "\`gate 9\`, the watch's own pull request: the gate opens, and the merge is printed with the text the tool wrote" \
     "$(cd "$W/clone" && "$script" gate 9 2>&1 | sed -n '1p;$p' | sed -E 's/, [0-9]+ s after it was asked for//')" \
     "$(printf 'the gate: open for #9 %s\n  gh pr merge 9 --merge --match-head-commit %s --body-file %s' "${LOT:0:7}" "$LOT" "$W/state/land/body9.txt")"
same "...the text: the title first and said once, then what the session wrote" "$(cat "$W/state/land/body9.txt")" "$(printf 'WATCH: a watch\n\nwhat this watch did')"
{ echo "Merge pull request #9 from the watch's branch"; echo; cat "$W/state/land/body9.txt"; } > "$W/body.txt"   # GitHub puts its own line first
(cd "$W/clone" && gh pr merge 9 --match-head-commit "$LOT" --body-file "$W/body.txt") && checks "$(git -C "$W/origin.git" rev-parse refs/heads/main)" whole
: > "$W/calls"
betweentry "...and merged with that text, \`between\` knows it by the text" 0 "ok #9 " "on the head: completed/success x18; a watch's own pull request"
same "...without asking GitHub for the gate's status or the title" "$(grep -c -E 'statuses|pr view 9 --json title' "$W/calls")" "0"
world && land_all last > /dev/null 2>&1 && (cd "$W/clone" && "$script" push > /dev/null 2>&1) && own_pr && pr 9 isDraft false && gate open && touch "$W/rule"
same "...with no text of the session's: the title and one line that says whose it is" \
     "$(cd "$W/clone" && "$script" gate 9 > /dev/null 2>&1; cat "$W/state/land/body9.txt")" "$(printf "WATCH: a watch\n\nThe landing session's own pull request (Lander).")"
world && gate open && touch "$W/rule"
same "...and \`gate 7\`, for one that is no watch's own, writes no text and prints no merge" \
     "$(cd "$W/clone" && "$script" gate 7 2>&1 | grep -c 'gh pr merge'; ls "$W/state/land/body7.txt" 2>/dev/null | wc -l)" "$(printf '0\n0')"

# The hour of a watch (`hour`, which `start` asks first): said once, moved
# once. No GitHub is asked.
hourtry() {  # hourtry "what the case is" STATUS "words in what it printed" "the hour that stands then" HOUR [anyway]
  local out rc
  out="$(cd "$W/clone" && "$script" hour "${@:5}" 2>&1)"; rc=$?
  cases=$((cases + 1))
  if [ "$rc" = "$2" ] && [[ "$out" == *"$3"* ]] && [ "$(cat "$W/state/end" 2>/dev/null)" = "$4" ]; then echo "  [ok  ] $1"
  else
    echo "  [FAIL] $1"; echo "         wanted status $2, the hour '$4', and the words '$3'"
    echo "         got    status $rc, the hour '$(cat "$W/state/end" 2>/dev/null)', and:"; echo "$out" | sed 's/^/           /'
    failed=$((failed + 1))
  fi
}
H1="$(date -u -d '+1 hour' '+%Y-%m-%d %H:%M')"; H2="$(date -u -d '+2 hours' '+%Y-%m-%d %H:%M')"
H3="$(date -u -d '+3 hours' '+%Y-%m-%d %H:%M')"; H4="$(date -u -d '+4 hours' '+%Y-%m-%d %H:%M')"
world
hourtry "the hour of a watch, said at its start" 0 "" "$H1" "$H1"
hourtry "...said again, the same: nothing is moved" 0 "" "$H1" "$H1"
hourtry "...another hour: moved, and told that this was the one move" 0 "It is not moved again" "$H2" "$H2"
hourtry "...the same hour again after the move: no second move" 0 "" "$H2" "$H2"
hourtry "...a third hour (4 December: four moves, and the turn was cut off in a lot): refused, the hour stays, and what to do is said" 8 \
    "the lot in test at $H2 is the last" "$H2" "$H3"
hourtry "...and it stays refused, with another hour as well" 8 "It was moved once already (from $H1 to $H2" "$H2" "$H4"
hourtry "...\`anyway\` moves it all the same" 0 "moved from $H2 to $H3" "$H3" "$H3" anyway
hourtry "an hour that is past: refused, nothing changed" 9 "is past" "$H3" "$(date -u -d '-1 hour' '+%Y-%m-%d %H:%M')"
hourtry "words that are no hour: refused, nothing changed" 9 "is no hour" "$H3" "in a while"
rm -f "$W/state/end"   # what \`off\` does at the end of a watch, and what a new sandbox is
hourtry "the next watch (\`off\` took the hour away): its hour is taken" 0 "" "$H1" "$H1"
hourtry "...and its one move is its own" 0 "moved from $H1 to $H4" "$H4" "$H4"


# A watch is begun by `start` and by nothing else (13 December 2026): an hour
# that was said beside another session's watch begins none, and no look
# writes it to the board afterwards. check_pr.py is a made-up one here that
# refuses as the real one does while the other session's watch is on, and
# counts how often it was asked.
mkdir -p "$W/clone/tools/ci"
cat > "$W/clone/tools/ci/check_pr.py" <<'STUB'
import sys
open(sys.argv[0] + ".calls", "a").write(" ".join(sys.argv[1:]) + "\n")
sys.exit("nothing was written. Junco's watch is on until 2026-12-13 01:45 UTC (last look 2026-12-13 00:40), and one watch at a time holds `main`: the one whose name the status bears.")
STUB
beattry() {  # beattry "what the case is" STATUS "words in what it printed" CALLS-OF-check_pr.py COMMAND...
  local out rc calls
  out="$(cd "$W/clone" && "$script" "${@:5}" 2>&1)"; rc=$?
  calls="$(cat "$W/clone/tools/ci/check_pr.py.calls" 2>/dev/null | wc -l)"
  cases=$((cases + 1))
  if [ "$rc" = "$2" ] && [[ "$out" == *"$3"* ]] && [ "$calls" = "$4" ]; then echo "  [ok  ] $1"
  else
    failed=$((failed + 1))
    echo "  [FAIL] $1"; echo "         wanted status $2, $4 call(s) of check_pr.py, and the words '$3'"
    echo "         got    status $rc, $calls call(s), and:"; echo "$out" | sed 's/^/           /'
  fi
}
rm -f "$W/state/end" "$W/state/end.moves" "$W/state/end.refused" "$W/clone/tools/ci/check_pr.py.calls"
hourtry "an hour said beside another session's watch" 0 "" "$H1" "$H1"
beattry "...the look that follows is refused: it is not this session's watch (the status was asked for once)" 8 "this is not your watch" 1 look
beattry "...a look after that asks for nothing and writes nothing: no watch began with that hour" 8 "no watch of yours is on" 1 look
beattry "...\`lot\`, which begins with the look, stops as well" 8 "no watch of yours is on" 1 lot
hourtry "...\`start\` again (its \`hour\`): a watch begins, with the hour it says" 0 "" "$H2" "$H2"
same "...and the mark of the refusal is gone" "$(ls "$W/state/end.refused" 2>/dev/null | wc -l)" "0"
hourtry "...and its one move is its own" 0 "moved from $H2 to $H3" "$H3" "$H3"
rm -f "$W/clone/tools/ci/check_pr.py" "$W/clone/tools/ci/check_pr.py.calls" "$W/state/end" "$W/state/end.moves"

echo "$((cases - failed))/$cases pass"
[ "$failed" -eq 0 ]
