#!/bin/bash
# What tools/watch/takeup.sh does, in a made-up repository:
#
#   bash tools/watch/takeup_test.sh [TAKEUP_SH]
#
# takeup.sh puts back what a watch that was cut off has left on GitHub. It
# moves the checkout (`git reset --hard`) and writes commits, in the first
# minute of a turn, when nothing has been looked at yet: what it does when
# the files are not the ones it expects, or when main has moved, is asked
# here and not found out in a watch.
#
# A world is:
#
#   - `origin.git`, with a `main`, and the branch `session` at the head a
#     watch pushed last: the lot's commit, the merge of #7, two commits of
#     the watch's own (as `watch.sh full` picks them, with the line that
#     names where each was picked from), #9 carried, the rows' commit, and
#     one commit made by hand;
#   - a new sandbox: a clone on `session` at main, with the files of that
#     head in it and none of its commits, and a worktree `own` at main;
#   - a `gh` that answers the board's comments, when a pull request was
#     merged and which commit a run was on, and a run_report.py that
#     answers the three cells of a row.
#
# Status 1 when a case fails. No network; nothing is written outside a
# temporary directory.
set -u
script="$(readlink -f "${1:-$(dirname "$0")/takeup.sh}")"
[ -f "$script" ] || { echo "takeup_test: no $script"; exit 1; }
if ! command -v jq > /dev/null; then echo "takeup_test: no jq here: nothing was asked"; [ -z "${CI:-}" ]; exit $?; fi
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
export GIT_AUTHOR_NAME=test GIT_AUTHOR_EMAIL=test@example.invalid GIT_COMMITTER_NAME=test GIT_COMMITTER_EMAIL=test@example.invalid
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_SYSTEM=/dev/null GIT_TERMINAL_PROMPT=0

mkdir -p "$T/bin"
cat > "$T/bin/gh" <<'GH'
#!/bin/bash
# The made-up GitHub of takeup_test.sh. In $WORLD: board.json (the board's
# comments, as the API lists them), merged.N (when #N was merged).
jqf=""; a=()
while [ $# -gt 0 ]; do
  case "$1" in
    --jq) jqf="$2"; shift 2 ;;
    *) a+=("$1"); shift ;;
  esac
done
say() { if [ -n "$jqf" ]; then jq -r "$jqf"; else cat; fi; }
case "${a[0]:-} ${a[1]:-}" in
  "pr view") echo "{\"mergedAt\":\"$(cat "$WORLD/merged.${a[2]}" 2>/dev/null)\"}" | say ;;
  "api "*)
    case "${a[1]}" in
      */issues/*/comments*) [ -f "$WORLD/board.json" ] || { echo "gh (made up): no board" >&2; exit 1; }; say < "$WORLD/board.json" ;;
      */actions/runs/*) echo "{\"head_sha\":\"${a[1]##*/}\"}" | say ;;   # the run RUN was on the commit called RUN
      *) echo "gh (made up): no answer for api ${a[1]}" >&2; exit 1 ;;
    esac ;;
  *) echo "gh (made up): no answer for ${a[*]}" >&2; exit 1 ;;
esac
GH
chmod +x "$T/bin/gh"
cat > "$T/run_report.py" <<'PY'
import sys
print("03:07\t03:16\t%s, 8.8 min" % sys.argv[2])
PY
export PATH="$T/bin:$PATH" RUN_REPORT="$T/run_report.py" CHECK_PR_BOARD=1
PICK1=1111111111111111111111111111111111111111; PICK2=2222222222222222222222222222222222222222

worlds=0
world() {  # a new world, and a new sandbox in it
  local w
  worlds=$((worlds + 1)); W="$T/w$worlds"; mkdir -p "$W/state"; export WORLD="$W" WATCH_STATE="$W/state" WATCH_OWN="$W/own"
  git init -q --bare -b main "$W/origin.git"; git init -q -b main "$W/work"; w="$W/work"
  mkdir "$w/tools" "$w/src"; echo "tool, as main has it" > "$w/tools/a.sh"; echo "the rules" > "$w/AGENTS.md"; echo base > "$w/src/base.txt"
  git -C "$w" add -A; git -C "$w" commit -q -m "main"; git -C "$w" push -q "$W/origin.git" main
  for n in 7 9; do
    git -C "$w" checkout -q -b "pr$n" main; echo "$n" > "$w/src/$n.txt"; git -C "$w" add -A; git -C "$w" commit -q -m "the change of #$n"
  done
  git -C "$w" checkout -q -b session main
  git -C "$w" commit -q --allow-empty -m "WATCH: the lot of 04:55 UTC, 4 December [skip ci]"
  git -C "$w" merge -q --no-ff -m "Lot: merge #7 (head abc1234) as it is" pr7
  echo "tool, as the watch mended it" > "$w/tools/a.sh"; git -C "$w" add -A
  git -C "$w" commit -q -m "own one: the tool is mended" -m "Why it was." -m "Agent: Lander
(cherry picked from commit $PICK1)"
  echo "a new tool" > "$w/tools/b.sh"; git -C "$w" add -A
  git -C "$w" commit -q -m "own two: a new tool" -m "Agent: Lander
(cherry picked from commit $PICK2)"
  git -C "$w" merge -q --no-ff -m "Carry #9 (head 1234567): it merges as it is now" pr9
  echo "the rules, and a row" > "$w/AGENTS.md"; git -C "$w" add -A
  git -C "$w" commit -q -m "Empty rows in \"Open tasks\" where no open pull request holds a row; README's count of suites"
  git -C "$w" mv src/9.txt src/9-renamed.txt; git -C "$w" commit -q -m "Carry #9: its file is called by its number"
  git -C "$w" push -q "$W/origin.git" session
  HEAD_="$(git -C "$w" rev-parse session)"; MAIN_="$(git -C "$w" rev-parse main)"
}
sandbox() {  # sandbox [BRANCH]: the new sandbox: on BRANCH at main, with the files of the head and none of its commits
  git clone -q "$W/origin.git" "$W/sandbox"; S="$W/sandbox"
  git -C "$S" checkout -q -b "${1:-session}" origin/main
  if [ "${1:-session}" = session ]; then git -C "$S" restore --source origin/session --worktree . ; fi
  git -C "$S" worktree add -q -b own "$W/own" origin/main
}
run() { OUT="$(cd "$S" && WATCH_NO_ROWS="${NO_ROWS-1}" bash "$script" "$@" 2>&1)"; RC=$?; }
failed=0; cases=0
same() {  # same "what the case is" "got" "wanted"
  cases=$((cases + 1))
  if [ "$2" = "$3" ]; then echo "  [ok  ] $1"; else echo "  [FAIL] $1"; echo "         wanted '$3'"; echo "         got    '$2'"; echo "$OUT" | sed 's/^/           /'; failed=$((failed + 1)); fi
}
says() {  # says "what the case is" "words in what it printed"
  cases=$((cases + 1))
  if [[ "$OUT" == *"$2"* ]]; then echo "  [ok  ] $1"; else echo "  [FAIL] $1"; echo "         wanted the words '$2' in:"; echo "$OUT" | sed 's/^/           /'; failed=$((failed + 1)); fi
}
own_subjects() { git -C "$W/own" log --reverse --format=%s origin/main..HEAD | tr '\n' '|'; }

world; sandbox; run
same "a watch was cut off, and the sandbox is new: status 0" "$RC" "0"
same "...the checkout, whose files were the head's, is on that head" "$(git -C "$S" rev-parse HEAD) $(git -C "$S" rev-parse --abbrev-ref HEAD) $(git -C "$S" status --porcelain | wc -l | tr -d ' ')" "$HEAD_ session 0"
same "...the watch's two commits are on \`own\`, in their order, and nothing else of that head is" "$(own_subjects)" "own one: the tool is mended|own two: a new tool|"
same "...with their messages, without the line the picking added" "$(git -C "$W/own" log --format=%B origin/main..HEAD | grep -c -e 'cherry picked' -e '^$' -e 'Why it was' -e 'Agent: Lander' | tr -d ' ') $(git -C "$W/own" log --format=%B origin/main..HEAD | grep -c 'cherry picked')" "$(git -C "$W/own" log --format=%B origin/main..HEAD | grep -c -e '^$' -e 'Why it was' -e 'Agent: Lander' | tr -d ' ') 0"
same "...and with the files they changed" "$(cat "$W/own/tools/a.sh"); $(cat "$W/own/tools/b.sh"); $(ls "$W/own/src" | tr '\n' ' ')" "tool, as the watch mended it; a new tool; base.txt "
same "...the carried is named again" "$(cat "$W/state/carry")" "9 1234567"
says "...the lot that was in test is named, and not put back" "the lot in that head: #7 (abc1234) -- not put back"
says "...and the commit made by hand on the head" "Carry #9: its file is called by its number"
says "...and the main it was built on, for \`between\`" "watch.sh between ${MAIN_:0:7}"
run
same "asked again in the same sandbox: nothing is done twice" "$(own_subjects) $(cat "$W/state/carry")" "own one: the tool is mended|own two: a new tool| 9 1234567"
says "...the checkout is where it was put" "the checkout: at that head already"
says "...and \`own\`, which has commits now, is left" "has commits or changes of its own: left as it is"

world; sandbox; echo "something of mine" >> "$S/src/base.txt"; run
same "the files in the sandbox are not the head's (one was changed): the checkout is not moved, and the file is as it was" \
     "$(git -C "$S" rev-parse HEAD) $(tail -1 "$S/src/base.txt")" "$MAIN_ something of mine"
says "...and it says so, with that file and no other" "the checkout: NOT moved. Its files are not that head's: src/base.txt (1 differ)"
same "...the watch's commits are on \`own\` all the same" "$(own_subjects)" "own one: the tool is mended|own two: a new tool|"

world; sandbox other; run
same "the session's branch is not on GitHub (a watch that pushed nothing, or a new session): nothing is said and nothing changes" \
     "$RC|$OUT|$(git -C "$S" rev-parse HEAD)|$(own_subjects)" "0||$MAIN_|"
world; sandbox; echo "2026-12-04 15:30" > "$W/state/end"; run
same "a watch is on in this sandbox (it has its hour), and the head on GitHub is the lot it is testing: nothing is said and nothing changes" \
     "$RC|$OUT|$(git -C "$S" rev-parse HEAD)|$(own_subjects)|$(ls "$W/state" | tr '\n' ' ')" "0||$MAIN_||end "
world; git -C "$W/work" checkout -q main; git -C "$W/work" merge -q --no-ff -m "the watch's own merge" session; git -C "$W/work" push -q "$W/origin.git" main
git clone -q "$W/origin.git" "$W/sandbox"; S="$W/sandbox"; git -C "$S" checkout -q -b session origin/main; git -C "$S" worktree add -q -b own "$W/own" origin/main; run
same "all of the branch is on main (the watch ended with its merge): nothing is said and nothing changes" "$RC|$OUT|$(own_subjects)" "0||"
world; git -C "$W/work" checkout -q -b stray main; echo x > "$W/work/src/x.txt"; git -C "$W/work" add -A; git -C "$W/work" commit -q -m "something else"
git -C "$W/work" push -q -f "$W/origin.git" stray:session; sandbox other; git -C "$S" checkout -q -b session origin/main; run
says "the branch on GitHub holds something that is no lot of a watch: left alone, and said" "no lot of a watch among them: nothing taken up"
same "...and \`own\` has nothing" "$(own_subjects)" ""

world; git -C "$W/work" checkout -q main; echo "tool, as somebody else changed it since" > "$W/work/tools/a.sh"; git -C "$W/work" add -A
git -C "$W/work" commit -q -m "somebody's merge"; git -C "$W/work" push -q "$W/origin.git" main; sandbox; run
says "main has moved since, in the file the first of the watch's commits changes: it stops there and says which" "own: STOPPED at"
says "...with the file" "it does not apply to main as it is now (tools/a.sh)"
same "...\`own\` has neither commit, and no half of one" "$(own_subjects)|$(git -C "$W/own" status --porcelain)" "|"
says "...main's move is said" "merge(s) later"
world; git -C "$W/work" checkout -q main; echo "tool, as the watch mended it" > "$W/work/tools/a.sh"; git -C "$W/work" add -A
git -C "$W/work" commit -q -m "the same change, come to main another way"; git -C "$W/work" push -q "$W/origin.git" main; sandbox; run
says "main has the change of one of them already: that one is left out, and said" "changes nothing on main as it is now: left out"
same "...and the other is on \`own\`" "$(own_subjects)" "own two: a new tool|"

# The rows, from the board: the lots of this watch are those after the line
# that ended the watch before.
# The board below is dated 4 December 2026, and `takeup.sh rows` reads the
# board since two days ago by the clock unless it is told since when.
export TAKEUP_SINCE="2026-12-04T00:00:00Z"
board() {  # board LINE...: the board's comments, a minute apart
  local i=0 l; for l in "$@"; do i=$((i + 1)); jq -n --arg b "$l" --arg t "$(printf '2026-12-04T03:%02d:00Z' "$i")" '{created_at: $t, body: $b}'; done | jq -s . > "$W/board.json"
}
world; sandbox
board "Lander: landed, each as it was: #3 (Auk); the lot's run 47000000001 passed, every job, with main aaaaaaa. \`main\` is \`bbbbbbb\`." \
      "Lander: the watch of 3 December is over (#5). Landed: #3 Auk." \
      "Lander: WATCH ON until 2026-12-04 04:05 UTC. Last look 2026-12-04 03:43 UTC." \
      "Lander: landed, each as it was: #7 (Tern), #8 (Gannet); the lot's run 47259602128 passed, every job, with main 4740451. \`main\` is \`bade67e\`.
a second line" \
      "Lander: #9 is yours again (head 1234567): a suite fails" \
      "Lander: landed, each as it was: #11 (Sanderling); green on its own head, with main in it. \`main\` is \`4740451\`." \
      "Whimbrel: landed, each as it was: #12 (Whimbrel); not the landing session's line"
echo "2026-12-04T03:42:10Z" > "$W/merged.8"; echo "2026-12-04T03:17:59Z" > "$W/merged.11"
run rows
same "\`rows\`: a row for each lot the board says landed since the last watch ended, as \`landed\` writes it; one that names no run has ? for its run" "$OUT" \
"| 03:07 | 03:16 | 03:42 | #7 Tern, #8 Gannet | 47259602128, 8.8 min |
| ? | ? | 03:17 | #11 Sanderling | ? |"
NO_ROWS="" run
same "...and taking up the watch puts them into the table" "$(cat "$W/state/lots.md")" \
"| 03:07 | 03:16 | 03:42 | #7 Tern, #8 Gannet | 47259602128, 8.8 min |
| ? | ? | 03:17 | #11 Sanderling | ? |"
world; sandbox; echo "| a row that is there |" > "$W/state/lots.md"; board "Lander: landed, each as it was: #7 (Tern); the lot's run 47259602128 passed."; NO_ROWS="" run
same "a table that is there is left as it is" "$(cat "$W/state/lots.md")" "| a row that is there |"
world; sandbox; NO_ROWS="" run
says "the board cannot be read: no row, and it says so; the rest is done" "the table: no row. takeup rows: the board (#1) could not be read"
same "...status 0, and the watch's commits are on \`own\`" "$RC $(own_subjects)" "0 own one: the tool is mended|own two: a new tool|"

echo "$((cases - failed))/$cases pass"
[ "$failed" -eq 0 ]
