# A related target crosses a shadow boundary raw

**Phase 1766.** `relatedTarget` is now retargeted into each listener's tree, the
way `target` already was: a node inside a shadow tree appears as that tree's host
to every listener outside it, so a closed tree's own node never reaches the
document. `dom/events/shadow-relatedTarget.html` asks it twice and this engine
answered both with `INPUT#shadowInput` where Chromium 158 answers `DIV#host`.

Task: [an offset within a closed tree](../tasks/1766-an-offset-within-a-closed-tree-is-measured-from-the-viewport.md),
whose `relatedTarget` half this phase takes.
Finding: [1766](../findings/1766-the-related-target-was-never-retargeted.md).

## What was wrong

`invoke_listeners` in `src/js/DomEventBindings.cpp` set `state.current_target`
and `state.target` per path struct and left the `relatedTarget` **field** as the
node the event was made with. The dispatch path only ever consulted it for the
"does the retargeting hide this pair" rule (Phase 1657), which is why a focus
inside one tree looked right: the field and the listener were in the same tree.

## What changed

- Each path struct retargets the field before its listeners run: the related
  node is walked up through the hosts of its shadow trees until it reaches the
  tree the struct's target is in (`ShadowRoot::retargeted_into`), and the field
  holds that value for the listeners of that struct. A related node the walk does
  not reach — another document's — and one already in that tree are left as they
  are, and so is a `relatedTarget` that is no node.
- The value is not put back after the struct: the last struct reached keeps its
  answer, as `target` does, because Chromium 158 reads `DIV#host` from the event
  after the dispatch.

## Verification

Rebased twice, last onto `main` `d3f4caa66` — the 11:22 lot and the seven landings
after it — and re-measured there: **20,328 of 20,856 in 521 files, 528 listed, 0
unlisted**, which is main's 20,326 and 530 with this phase's two, so `WPT_FLOOR` is
20,328 and the ledger, `README.md` and the family table say the same.

- `python3 tools/conformance/run_wpt.py --filter dom/events`: **617 of 869**,
  the two `shadow-relatedTarget.html` subtests among the passes and **0 failures
  not listed**. `python3 tools/conformance/run_wpt.py` over the whole pin reads
  **20,328 of 20,856 in 521 files, 528 listed, 0 unlisted**, from main's own
  20,326 and 530 on the rebase.
- `tests/suites/1766-a-related-target-crosses-a-shadow-boundary-raw.cpp`: 23
  lines, **identical through `tools/watch/chrome.sh` and through
  `build/litebird`** before the suite was written — the closed tree at the window
  and at the target (`DIV#host`), the same tree twice (the node itself), an open
  tree two levels deep with the inner tree, the outer tree, the outer host and
  the document each answering a different host, a composed and a non-composed
  `MouseEvent` across the boundary, the value kept after the dispatch, a related
  node in the document read from inside the tree, and a null.
- `make dom-conformance`: 678/678. `make diff-events`: 200 cases, 4,448 graded
  answers, 0 disagreements, ledger exact. `make suite` alone: 1657 (the path through
  the flat tree) and 1061 (`initEvent`) pass beside 1766.
- `./build/test_suite` in one process passes 996 suites and then stops at
  `getcomputedstyle_with_many_container_rules`, a timing assertion this two-core
  sandbox trips under load (210 ms of the 200 it allows; alone, 16 ms of 1,700).
  None of the DOM suites before it failed. CI's first run on this head
  (52930192540, job 163870967159) stopped on the same suite for the same reason —
  `218.11 ms` of the `200` it allows beside the other 973 of stretch 0 — which is
  `main`'s own failure in run 52913059398 (`210.392 ms`, same assertion, tree
  `4383fab`, whose re-run 52925607937 passed), and no engine suite of this branch
  failed. The run cannot be re-triggered from here (`gh run rerun` and the API
  both answer 403), so the head was pushed again, and run 52934020100 lost the
  same race by `203.038 ms`, and a third, 52935630413, by `214.339 ms`, on a suite
  that reads 16 ms of the 1,700 it allows when it runs alone. It is the fleet's:
  on the same afternoon #1746's branch (52935398065, `202.454 ms`), #1765's
  (52928206385, `208.402 ms`), #1755's (52926826785, `270.346 ms`) and `main`
  itself (52925874894, `241.632 ms`) lost it too, so the head is one flaky job
  away from green and its author cannot re-trigger the run from a sandbox.
- Bite proof: taking the block out of `invoke_listeners` again and rebuilding
  fails the suite at its first assertion with **six of the 23 lines** wrong — the
  window and the target of the closed tree (`INPUT#shadowInput` for `DIV#host`),
  the outer host where the open tree was left (`INPUT#deepInput` for `DIV#ohost`),
  and the three mouse lines, including the value kept after the dispatch. Both
  WPT subtests fail with it.

## Still open

`offsetX` and `offsetY` are the client coordinates and nothing else in this
engine: a `mousemove` handed `clientX: 130` reads `offsetX: 130` where Chromium
158 answers the position in the target's padding box (`25` for a box at
`left: 100px` with a `5px` border). The same measurement across a closed tree
shows the second half of the defect — Chromium answers against the box of the
*target the listener sees*, so `DIV#host`'s box, and the field cannot say that
either. It is [task 1766](../tasks/1766-an-offset-within-a-closed-tree-is-measured-from-the-viewport.md)'s
own open row.
