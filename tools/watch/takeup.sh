#!/bin/bash
# Takes up a watch that was cut off:
#
#   tools/watch/takeup.sh                      what tools/watch/setup.sh runs at its end
#   tools/watch/takeup.sh rows [SINCE [UNTIL]] the rows of `watch.sh table`, from the board
#
# A turn of the landing session can end in the middle of a watch: on 4
# December 2026 one did, at 04:55 UTC, with seven lots landed and an eighth
# pushed. The turn that follows begins in a new sandbox. What the watch
# knew was in /tmp and is gone; what is left is on GitHub:
#
#   - the session's branch, at the head `watch.sh full` pushed last: main as
#     it was, the pull requests of the lot ("Lot: merge #N (head abc1234) as
#     it is"), the watch's own commits (picked there from the branch `own`,
#     each with a line "(cherry picked from commit ...)"), the carried
#     ("Carry #N (head abc1234) ..."), the rows;
#   - the board, with one line for every lot that landed ("Lander: landed,
#     each as it was: #N (Agent), ...; the lot's run RUN passed, ...").
#
# That day it was put back by hand, in five steps that were written down
# afterwards. This does them, each only where there is something to put
# back and nothing in its place:
#
#   1. the checkout is put on that head, when its files are that head's
#      files already (the sandbox is given them, not the commit). Files
#      that differ are left as they are, and named;
#   2. the watch's own commits are put on the branch `own`, in /tmp/own, in
#      their order and without the line the picking added. It stops at one
#      that does not apply to main as it is now, and says which;
#   3. $WATCH_STATE/carry names the carried again;
#   4. $WATCH_STATE/lots.md has a row again for every lot the board says
#      has landed since the last watch ended, as `watch.sh landed` wrote
#      it: the run's times are asked of GitHub again. (A pull request that
#      was merged at once loses the words "at once" of its row.)
#
# And it says what it cannot put back: the lot that was in test (its pull
# requests are read again and `watch.sh full` builds it on main as it is
# now), and the commits made by hand on top of a head.
#
# With no watch cut off it says nothing and changes nothing: the branch is
# not on GitHub, or all of it is on main, or a watch is on in this sandbox
# (`watch.sh start` was run here, and the head on GitHub is the lot it is
# testing). Status 0 but for `rows` when the board cannot be read.
# tools/watch/takeup_test.sh runs it in a made-up repository.
set -u
cd "$(git rev-parse --show-toplevel)" || exit 9
STATE="${WATCH_STATE:-/tmp/watch}"; OWN="${WATCH_OWN:-/tmp/own}"; NAME="${WATCH_NAME:-Lander}"
RUN_REPORT="${RUN_REPORT:-tools/ci/run_report.py}"
PICKED='^\(cherry picked from commit [0-9a-f]{40}\)$'
mkdir -p "$STATE"

parse_landed() {  # a "landed" line of the board -> "#N Agent, #M Agent<TAB>RUN" (RUN empty when the line names none)
  sed -nE 's/^[A-Za-z]+: landed, each as it was: ([^;]*); (.*)$/\1\t\2/p' | while IFS=$'\t' read -r names how; do
    printf '%s\t%s\n' "$(echo "$names" | sed -E 's/ \(([^)]*)\)/ \1/g')" "$(echo "$how" | grep -oE '[0-9]{8,}' | head -1)"
  done
}

case "${1:-}" in
parse)   # for the test: what is read out of the lines given
  parse_landed; exit 0 ;;
rows)
  R="$(git remote get-url origin | sed -E 's#^.*github\.com[:/]##; s#\.git$##')"
  BOARD="${CHECK_PR_BOARD:-$(timeout 30 gh pr list --state open --limit 100 --json number,title --jq '[.[] | select(.title | test("^BOARD:"))][0].number' 2>/dev/null)}"
  [ -n "$BOARD" ] || { echo "takeup rows: no board" >&2; exit 2; }
  # Since two days ago, by the clock. The test has a board of its own, dated
  # 4 December 2026, and says since when with TAKEUP_SINCE: until 6 December
  # it said nothing, and at 03:04 UTC that day its board was two days old.
  # Every run of "Documentation shape" failed from then on, the first of
  # them `main`'s own, on the merge of the watch that had mended a test
  # that fails sometimes.
  since="${2:-${TAKEUP_SINCE:-$(date -u -d '2 days ago' '+%Y-%m-%dT%H:%M:%SZ')}}"; until="${3:-9999}"
  lines="$(timeout 90 gh api "repos/$R/issues/$BOARD/comments?per_page=100&since=$since" --paginate \
      --jq ".[] | select(.created_at >= \"$since\" and .created_at < \"$until\") | .body | split(\"\n\")[0]")" \
    || { echo "takeup rows: the board (#$BOARD) could not be read" >&2; exit 2; }
  # The lots of the watch that is on: those after the line that ended the
  # watch before it.
  echo "$lines" | awk -v name="$NAME" '
      index($0, name ": the watch of ") == 1 && / is over/ { n = 0; next }
      index($0, name ": landed, each as it was: ") == 1 { line[++n] = $0 }
      END { for (i = 1; i <= n; i++) print line[i] }' \
  | while IFS= read -r line; do
      IFS=$'\t' read -r names run <<< "$(echo "$line" | parse_landed)"
      [ -n "$names" ] || continue
      last="$(echo "$names" | grep -oE '#[0-9]+' | tail -1 | tr -d '#')"
      merged="$(timeout 30 gh pr view "$last" --json mergedAt --jq '.mergedAt // ""' 2>/dev/null | sed -nE 's/.*T([0-9]+:[0-9]+):.*/\1/p')"
      began=""; ended=""; cell=""
      if [ -n "$run" ]; then
        sha="$(timeout 30 gh api "repos/$R/actions/runs/$run" --jq .head_sha 2>/dev/null)"
        [ -z "$sha" ] || IFS=$'\t' read -r began ended cell <<< "$(timeout 60 python3 "$RUN_REPORT" --row "$sha" 2>/dev/null)"
      fi
      printf '| %s | %s | %s | %s | %s |\n' "${began:-?}" "${ended:-?}" "${merged:-?}" "$names" "${cell:-?}"
    done
  exit 0 ;;
"") ;;
*) echo "takeup: no such thing as \"$1\" (nothing, or \`rows [SINCE [UNTIL]]\`)"; exit 9 ;;
esac

[ ! -s "$STATE/end" ] || exit 0                                                                           # a watch is on here
branch="$(git rev-parse --abbrev-ref HEAD)"
[ "$branch" != "HEAD" ] || exit 0
timeout 60 git fetch -q origin "+refs/heads/$branch:refs/remotes/origin/$branch" 2> /dev/null || exit 0   # not on GitHub: nothing was pushed
head="$(git rev-parse "origin/$branch")"
! git merge-base --is-ancestor "$head" origin/main || exit 0                                              # all of it is on main
subjects="$(git log --first-parent --reverse --format=%s "origin/main..$head")"
if ! echo "$subjects" | grep -q '^WATCH: the lot of '; then
  echo "takeup: the branch on GitHub ($branch, ${head:0:7}) has commits main has not, and no lot of a watch among them: nothing taken up"
  exit 0
fi
base="$(git merge-base origin/main "$head")"
echo "takeup: a watch was cut off. On GitHub the branch is at ${head:0:7} ($(echo "$subjects" | grep '^WATCH: the lot of ' | tail -1 | sed -E 's/^WATCH: (.*) \[skip ci\]$/\1/')), built on main ${base:0:7}$([ "$base" = "$(git rev-parse origin/main)" ] || echo "; main is $(git rev-parse --short=7 origin/main) now, $(git rev-list --count --first-parent "$base..origin/main") merge(s) later")"

# 1. The checkout.
if [ "$(git rev-parse HEAD)" = "$head" ]; then
  echo "  the checkout: at that head already"
else
  # The files as they are here, with those git has not been told of, as a
  # tree: in an index of its own, so that the checkout's is not touched.
  index="$(mktemp -u)"
  here="$(export GIT_INDEX_FILE="$index"; git read-tree HEAD && git add -A . > /dev/null 2>&1 && git write-tree)"
  if [ -n "$here" ] && [ "$here" = "$(git rev-parse "$head^{tree}")" ]; then
    git reset -q --hard "$head" && echo "  the checkout: its files were that head's; the branch is at ${head:0:7} now"
  else
    differ="$(GIT_INDEX_FILE="$index" git diff --cached --name-only "$head" 2> /dev/null)"
    echo "  the checkout: NOT moved. Its files are not that head's: $(echo "$differ" | head -5 | tr '\n' ' ')($(echo "$differ" | grep -c .) differ). When nothing of them is to be kept: \`git reset --hard origin/$branch\`"
  fi
  rm -f "$index"
fi

# 2. The watch's own commits.
picks="$(git log --first-parent --reverse --no-merges --format=%H -E --grep="$PICKED" "origin/main..$head")"
total="$(echo "$picks" | grep -c .)"
if [ "$total" -gt 0 ]; then
  if ! git -C "$OWN" rev-parse -q --verify HEAD > /dev/null 2>&1; then
    echo "  own: no worktree $OWN (tools/watch/setup.sh makes it): the watch's $total commit(s) are not put back"
  elif ! git merge-base --is-ancestor "$(git -C "$OWN" rev-parse HEAD)" origin/main || [ -n "$(git -C "$OWN" status --porcelain)" ]; then
    echo "  own: $OWN has commits or changes of its own: left as it is"
  else
    put=0
    for c in $picks; do
      if ! git -C "$OWN" cherry-pick -n "$c" > "$STATE/takeup.pick.log" 2>&1; then
        echo "  own: STOPPED at ${c:0:7} \"$(git log -1 --format=%s "$c" | cut -c1-80)\": it does not apply to main as it is now ($(git -C "$OWN" diff --name-only --diff-filter=U | tr '\n' ' ' | sed 's/ $//')). It and those after it are not on \`own\`: \`git -C $OWN cherry-pick -n ${c:0:7}\`, mend, commit"
        git -C "$OWN" reset -q --hard
        break
      fi
      if git -C "$OWN" diff --cached --quiet; then
        echo "  own: ${c:0:7} \"$(git log -1 --format=%s "$c" | cut -c1-80)\" changes nothing on main as it is now: left out"
        continue
      fi
      git log -1 --format=%B "$c" | sed -E "/$PICKED/d" \
        | git -C "$OWN" commit -q -F - --author="$(git log -1 --format='%an <%ae>' "$c")" --date="$(git log -1 --format=%aI "$c")" || break
      put=$((put + 1))
    done
    echo "  own: $put of the watch's $total commit(s) are on \`own\` again ($OWN):"
    git -C "$OWN" log --reverse --format='    %h %s' "origin/main..HEAD" | cut -c1-120
  fi
else
  echo "  own: that head has no commit of the watch's own"
fi

# 3. The carried.
carried="$(echo "$subjects" | sed -nE 's/^Carry #([0-9]+) \(head ([0-9a-f]{7})\).*/\1 \2/p')"
if [ -n "$carried" ]; then
  if [ -s "$STATE/carry" ]; then echo "  carried: $STATE/carry is there: left as it is"
  else echo "$carried" > "$STATE/carry"; echo "  carried: $(echo "$carried" | sed -E 's/^([0-9]+) (.*)/#\1 (\2)/' | tr '\n' ' ')are in $STATE/carry again: \`watch.sh full\` carries them on the last lot"; fi
fi

# 4. The table's rows.
if [ -s "$STATE/lots.md" ]; then echo "  the table: $STATE/lots.md is there: left as it is"
elif [ -n "${WATCH_NO_ROWS:-}" ]; then :
elif bash "$0" rows > "$STATE/lots.md.new" 2> "$STATE/takeup.rows.log" && [ -s "$STATE/lots.md.new" ]; then
  mv "$STATE/lots.md.new" "$STATE/lots.md"
  echo "  the table: $(grep -c . "$STATE/lots.md") lot(s) landed before the watch was cut off, by the board's lines; their rows are in $STATE/lots.md again:"
  sed 's/^/    /' "$STATE/lots.md" | cut -c1-160
else
  rm -f "$STATE/lots.md.new"
  echo "  the table: no row. $(cat "$STATE/takeup.rows.log" 2>/dev/null | tail -1)$([ -s "$STATE/takeup.rows.log" ] || echo "The board has no line of a lot that landed since the last watch ended")"
fi

# What is not put back.
lot="$(echo "$subjects" | sed -nE 's/^Lot: merge #([0-9]+) \(head ([0-9a-f]{7})\) as it is$/#\1 (\2)/p' | tr '\n' ' ')"
echo "  the lot in that head: ${lot:-no pull request }-- not put back: read each again (tools/watch/readpr.sh N), and \`watch.sh full N...\` builds it on main as it is now. Its run: \`python3 tools/ci/run_report.py --row $head\`"
hand="$(git log --first-parent --reverse --no-merges --format='%h %s' -E --invert-grep --grep="$PICKED" "origin/main..$head" \
  | grep -vE '^[0-9a-f]+ (WATCH: the lot of |Empty rows in "Open tasks")')"
[ -z "$hand" ] || { echo "  made by hand on that head, and not put back (\`full\` builds the head without them):"; echo "$hand" | sed 's/^/    /' | cut -c1-120; }
echo "  next: \`tools/watch/watch.sh start \"YYYY-MM-DD HH:MM\"\`, \`watch.sh between ${base:0:7}\` (what was merged since), \`tools/watch/look.sh SINCE\`"
exit 0
