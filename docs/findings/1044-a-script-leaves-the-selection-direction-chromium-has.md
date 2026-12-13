# Finding 1044 — a script leaves the selection the direction Chromium has

**Severity:** a page that edits the selection's own Range — or reads a
selection the DOM moved — reads the wrong ends or the wrong direction,
and a selection made across a tree boundary is either kept illegally or
dropped. Phase 911's direction model stored a bit beside the ordered
range and derived everything from it; that is right until something
other than the selection's own methods touches the range. Measured
against Chromium 158 (`tools/conformance/selection_mutation_probe.py`,
86 cases): a script's `setStart`/`setEnd`/`selectNode` on a backwards
selection left it reading `backward` where Chromium reads `forward`
(a1, a2, a12–a15) — a toolbar restoring a selection from a stored
Range, an editor splicing the selected text, anything that reads
`direction` after its own edit, gets the old answer; `collapseToStart`
and `collapseToEnd` collapsed the Range script still held, so
`getRangeAt(0) === r` stayed `true` where both references say `false`
(b1, b2); a detached boundary was *taken* into the selection where both
references ignore it (c1–c6, c9, c11); and a cross-tree pair built a
Range whose start and end were in different trees — an object
`compareBoundaryPoints` would refuse — or dropped a shadow focus that
Chromium takes (d9, d15–d17, d23).

**Found by:** the phase-911 write-up itself, which named every one of
these as open ("Still open: … jsdom preserves the backward anchor/focus
when a script changes the Range, but Chromium resets it … Existing
disconnected and shadow-tree handling and `collapseToStart`/
`collapseToEnd` Range replacement are also not addressed"), measured
here row by row against Chromium 158 with
`tools/conformance/selection_mutation_probe.py`.

**What changed:** the direction lives on the Range the selection holds
and every method that sets that Range's ends re-reads it — forwards
while the range still selects something, none once it is a caret
(a1–a16, a18–a21; `insertNode` the measured exception on a two-ended
range, a17 and a30 — while a caret that gains the inserted node becomes
a selection of one character and reads forwards, which this head first
left at `none` and suite 1044 pins, a29) — and a
range the tree moves into a caret has none left (a25), while one that
stays two-ended keeps its direction (a26, suite 911). `collapseToStart`
and `collapseToEnd` hand the selection a new Range (b1, b2);
`deleteFromDocument` keeps its identity (b6). A boundary outside the
document's tree is ignored after its offset has been checked, shadow
trees counting as in it (c1–c16, c17, d23); and a cross-tree pair can no
longer be held as one range: `setBaseAndExtent` collapses onto the later
end in composed order and keeps the raw comparison as the direction,
`extend` collapses onto the new focus with no direction (d7–d25c).
Suite 911's two jsdom-pinned lines flip to Chromium's answers, and
suite 1044 pins all four groups.

**What this does not fix:**

- Chromium's `type`/`toString` on a cross-tree `setBaseAndExtent` read
  an internal spanning state (`type === "Range"` with `isCollapsed`
  true, a `toString` of the document's text against equal ends — d15,
  d16), and `selectAllChildren` of an empty host reads `type ===
  "Range"`, `isCollapsed === false` against equal ends (d14). No
  function of the exposed ends produces both pairs; the engine answers
  the spec's `Caret`/`""` and the recorded rows are the only
  disagreements left out of 85 (83 matching Chromium exactly). Ends,
  `direction` and `rangeCount` agree everywhere.
- The stale direction bit of a cross-tree caret after an *unrelated*
  DOM move (which neither collapses nor touches its nodes) was not
  measured and is not pinned.
- jsdom's answers on the script-edit and shadow rows disagree with
  Chromium by construction — no `direction` property, cross-tree pairs
  dropped — so the lane excludes them; the browser is the oracle and
  `make diff-selection` stays exact (4,239 graded, 0 disagreements).
