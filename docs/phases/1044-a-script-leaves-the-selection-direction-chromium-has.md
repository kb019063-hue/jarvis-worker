# Phase 1044 — a script leaves the selection the direction Chromium has

**Finding:** [`docs/findings/1044-a-script-leaves-the-selection-direction-chromium-has.md`](../findings/1044-a-script-leaves-the-selection-direction-chromium-has.md)

Phase 911 gave the selection a direction beside its ordered range and
said what it did not know: what a script's own mutation of the held
Range does to it, whether `collapseToStart`/`collapseToEnd` keeps the
Range object, how a boundary outside the document's tree is treated, and
how a shadow tree counts. This phase measured all four against
Chromium 158 with `tools/conformance/selection_mutation_probe.py` — 86
cases over jsdom 31, Chromium 158 and this engine, each on its own
page — and fixed the engine to the browser's answers. The references
disagree on 67 of the 85 cases all three could answer (jsdom implements
no `direction`, ignores cross-tree pairs and preserves the direction a
script edits); where they disagree Chromium is the oracle, and where
they agree (the Range identity and the detached-node rows) the fix was
required by both.

## What changed

- **`src/js/DomTraversalBindings.cpp` — `SelectionDirection`,
  `direction_of`, `direction_from`, `RangeState::direction`:** the
  direction moved onto the Range the selection holds. A range's
  direction reads from its ends — none for a caret, forwards for an
  ordered pair — and every method that sets the ends itself re-reads it.
  That is what a script's edit resets: `setStart`, `setEnd`, the four
  relative setters, `collapse`, `selectNode`, `selectNodeContents`,
  `deleteContents`, `extractContents` and `surroundContents` all leave
  the selection forwards (or a directionless caret) where it was
  backwards, measured a1–a16, a18–a21 — including a no-op edit, which
  resets just the same (a12, a13), and an edit that collapses the range,
  which reads `none` (a7, a18, a19, a20). `insertNode` is the measured
  exception: it moves the points only as a side effect and leaves a
  backwards selection backwards (a17, a30), so on a range that already
  selects something it does not re-read — but a caret that gains the
  inserted node becomes a selection of one character and reads forwards
  like the browser's (a29, the line this phase was sent back for), so
  there it re-reads. The
  selection's own methods set the direction from their comparison:
  `setBaseAndExtent` and `extend` answer `none` for equal points (a22–a24),
  `addRange` re-reads the adopted range so adding back the range of a
  backwards selection reads forwards (b4), and `collapseToStart`,
  `collapseToEnd`, `collapse` and `deleteFromDocument` leave a caret
  with no direction (b1, b2, a10, d2).
- **`src/js/DomTraversalBindings.cpp` — `each_boundary`:** a range the
  tree moves, and that ends up a caret, has no direction left (a25:
  deleting the rest of a backwards selection reads `none`); a range that
  stays two-ended keeps the direction it had (a26, and suite 911's
  deleteData rows, which still read `4:1:true:true`).
- **`src/js/DomTraversalBindings.cpp` — `collapseToStart`,
  `collapseToEnd`:** both hand the selection a **new** Range instead of
  collapsing the held one in place: both references report
  `getRangeAt(0) !== r` afterwards (b1, b2), where the old code read
  `=== r`. `Selection.deleteFromDocument` keeps its identity (b6), as
  both references report there too.
- **`src/js/DomTraversalBindings.cpp` — `in_document_tree`,
  `composed_parent`, and the root checks in `setBaseAndExtent`,
  `collapse`, `selectAllChildren`, `extend`:** a node outside the
  document's tree is ignored — and a shadow tree counts as being in it,
  since it hangs off a host that is. The detached rows are ignored
  after any offset has been checked, which is the order Chromium runs
  them in: a bad offset on a detached node throws `IndexSizeError`
  (c12–c16), a good one leaves the selection alone (c1–c6, c9, c11);
  `extend` keeps the check-first order of phase 948, now walking to the
  document through shadow hosts (c17), so a shadow node with a bad
  offset throws where the old root walk ignored it (d23). Same-tree
  shadow selections were already taken and stay taken (d1, d2, d5, d6,
  d13, d14, c18) — that is jsdom's disagreement, not the engine's.
- **`src/js/DomTraversalBindings.cpp` — `composed_compare`,
  `composed_boundary`, and the cross-tree halves of `setBaseAndExtent`
  and `extend`:** a pair whose ends sit in different trees cannot be
  held as one range. Chromium's answers, measured in both directions
  and with the host first and last (d7, d8, d15, d16, d18, d19, d21,
  d22b, d22c, d25a–c): `setBaseAndExtent` collapses onto whichever end
  comes later in composed order — a boundary inside a shadow tree
  compares as just after its host's start boundary, and wins a tie
  against it — and keeps the raw comparison of base and extent as the
  direction, so a caret there still reads `forward` or `backward`
  rather than `none`. `extend` collapses onto the new focus with no
  direction instead (d9, d17, d20). The old code built a range whose
  start and end were in different trees — one `compareBoundaryPoints`
  would have called `WrongDocumentError` on it.
- **`tests/suites/911-backwards-selection.cpp`:** two lines flip to
  Chromium's answers with the phase note: the range a script edits now
  reads `2:4:forward` and `2:5:forward` where the suite pinned jsdom's
  preserved `4:2` and `5:2` (the suite's own header says which reference
  it pinned). Everything else in it — the identity asserts, the
  `collapseToStart` line, the DOM-mutation section — still reads as it
  did, now for the right reason.
- **`tests/suites/1044-a-script-leaves-the-selection-direction-chromium-has.cpp`:**
  the phase's suite: the four groups above, every expectation a row of
  the probe's Chromium column.
- **`tools/conformance/selection_mutation_probe.py`:** the 84-case
  differential that measured them — four groups (script edits, Range
  identity, detached boundaries, shadow trees), one page per question,
  run against jsdom 31, Chromium 158 (through
  `tools/selectors/select_ask.cjs`) and `build/litebird`.

## Measured (Chromium 158; ✔ = this engine after the change)

| # | question | jsdom 31 | Chromium 158 | engine before | engine after |
|---|---|---|---|---|---|
| a1 | backwards, `r.setStart(a,2)` | keeps `a@5-a@2` | `a@2-a@5 forward` | keeps ✗ | ✔ |
| a2 | backwards, `r.setEnd(a,4)` | keeps | `a@1-a@4 forward` | keeps ✗ | ✔ |
| a12 | backwards, no-op `r.setEnd(a,4)` | keeps | `a@1-a@5 forward` | keeps ✗ | ✔ |
| a14 | backwards, `r.selectNode(q)` | `BODY@2-BODY@1` | `BODY@1-BODY@2 forward` | reversed ✗ | ✔ |
| a15 | backwards, `r.selectNodeContents(p)` | `P@1-P@0` | `P@0-P@1 forward` | reversed ✗ | ✔ |
| a17 | backwards, `r.insertNode(span)` | keeps | keeps `backward` | ✔ | ✔ |
| a29 | caret, `r.insertNode(X)` | `a@2-P@2` | `a@2-P@2 forward` | `none` ✗ | ✔ |
| a30 | forwards, `r.insertNode(X)` | `a@1-#text@3` | `a@1-#text@3 forward` | forward | ✔ |
| a18 | backwards, `r.deleteContents()` | caret | `none` | ✔ | ✔ |
| a21 | backwards, `r.surroundContents(span)` | `P@2-P@1` | `P@1-P@2 forward` | `backward` ✗ | ✔ |
| a25 | DOM `deleteData` collapses the range | caret | `none` | ✔ | ✔ |
| b1 | `collapseToStart`, `getRangeAt(0) === r` | `false` | `false` | `true` ✗ | ✔ |
| b2 | `collapseToEnd`, same | `false` | `false` | `true` ✗ | ✔ |
| c1 | `setBaseAndExtent(disc, …)` | ignores | ignores | takes ✗ | ✔ |
| c3 | `collapse(disc, 0)` | ignores | ignores | takes ✗ | ✔ |
| c9 | `selectAllChildren(disc)` | ignores | ignores | takes ✗ | ✔ |
| c12 | `collapse(disc, 99)` | `IndexSizeError` | `IndexSizeError` | takes ✗ | ✔ |
| c17 | `extend(disc, 99)` | ignores | ignores | ignores | ✔ |
| d1 | `setBaseAndExtent` inside open shadow | ignores | takes | takes | ✔ |
| d9 | `extend` back to light from shadow | `InvalidStateError` | caret at `a@2`, `none` | keeps shadow ✗ | ✔ |
| d14 | `selectAllChildren(host)` | takes | `DIV@0-DIV@0 none` | takes | ✔ |
| d16 | `setBaseAndExtent(a@1, inner@2)` | ignores | caret at `inner@2`, `forward` | spanning range ✗ | ✔ |
| d17 | `extend(inner, 2)` from light | keeps light | caret at `inner@2`, `none` | ignores ✗ | ✔ |
| d23 | `extend(inner, 99)` | keeps | `IndexSizeError` | ignores ✗ | ✔ |
| c18 | `selectAllChildren(span)` in shadow | keeps light | `SPAN@0-SPAN@1 forward` | takes | ✔ |

After the change the engine reads Chromium's answer on 83 of the 85
cases the three could all answer; the two that remain are recorded
below. `make diff-selection` stays exact — 4,239 graded answers, 0
disagreements — none of the lane's questions sits in the shapes this
phase changed.

## What this does not fix (recorded, measured)

- **`type` and `toString` on a cross-tree `setBaseAndExtent` (d15,
  d16):** Chromium answers `type === "Range"` on a selection whose
  `isCollapsed` is `true`, and its `toString` walks the span its
  internal state holds (`"bcdef\n\nghijkl\n\n"` where the collapsed ends
  read `""`). The engine answers `Caret` and `""` — the spec's own
  reading of the ends it now shares with Chromium. `selectAllChildren`
  of an empty host (d14) reads `type === "Range"`, `isCollapsed ===
  false` in Chromium against equal ends; the engine reads `Caret`,
  `true`. No function of the ends Chromium exposes can produce both
  pairs, so the three getters are recorded rather than replicated — the
  ends, `direction` and `rangeCount` the suite pins agree on every one
  of these rows.
- **A caret's `direction` after a pure DOM move that does not collapse
  the range** keeps the old bit (a26, suite 911) — measured and
  matched; what an unrelated DOM move does to the stale bit of a
  cross-tree caret was not measured and is not pinned.
- **jsdom's answers** on the A-group and the shadow group disagree with
  Chromium by construction; the lane excludes them as reference
  disagreements, and the phase's suite pins Chromium.

## Gates

- `./build/test_suite` — 960/960 suites.
- `make diff-selection` — 4,239 graded, 0 disagreements.
- `python3 tools/ci/check_suites.py` — clean.
- `security-worker`, `dom-conformance`, `check-numbers`,
  `check_docs.py --base origin/main` — run per push.
- `make -j2 asan-suite SUITE=tests/suites/1044-a-script-leaves-the-selection-direction-chromium-has.cpp`
  after the push.
