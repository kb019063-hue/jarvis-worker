# The `!important` declaration stood where it was written

**Finding 1445.** A declaration block's listing walked its stored entries in
application order, so an `!important` declaration was `item(0)` when it was
typed first: `color: red !important; width: 10px; height: 20px` answered
`color, width, height` and `cssText` `color: red !important; width: 10px;
height: 20px`, where Chromium 158 answers `width, height, color` and
`width: 10px; height: 20px; color: red !important;`.

The store is right, and the read was not. `Block` keeps one `Entry` per
property with an `important` flag, and importance already decided the *value* —
Phase 879's suite holds that a later normal declaration does not replace an
important one — but nothing partitioned the listing. CSSOM §6.2 says to
serialise in two passes, normal declarations first; Chromium does it, and this
engine never had.

## What the browser actually answers

Chromium 158's partition stops at a block of two: `color: red !important;
width: 10px` answers `color, width`, the written order, and jsdom 31 answers the
written order for every block. So the references agree on the small block, and
they disagree on every larger one where the important declaration is not
already last — which is exactly where a differential lane cannot grade and does
not look. `make diff-declarations` was **0 disagreements** on the tree before
this phase, and the probe found 16 differing lines out of 24: ten rule blocks,
a `cssText` write and an inserted rule.

Two lessons for the next reader:

- **An empty differential ledger is not an empty gap.** The declarations lane
  grades only where jsdom and Chromium agree, so the priority cases were in its
  `195 excluded` and its silence was structural, not evidence. A hand page
  measured against the browser is what found the 16 lines.
- **A quirk can be the agreement.** Partitioning unconditionally would have
  matched the standard and broken the two-property block of a rule and a `style`
  attribute, where both references keep the written order. The rule that
  matches everything measured is "the written order up to two listed
  properties, the partition from three", and the suite holds both halves so
  that a later tidying cannot quietly drop the second.

- **The order is decided at the parse, not read from the entries.** The first
  cut of this phase partitioned at every listing — `listed_count`, `item(i)`
  and `cssText` computed the order from the entries each time — and it matched
  the browser on every rule page. It was wrong: Chromium freezes the order when
  the block is parsed, and a script write afterwards replaces in place or
  appends at the end. `#c {color: red; width: 10px; height: 20px}` then
  `setProperty('color', 'red', 'important')` is `color, width, height` in
  Chromium, not `width, height, color`; `csd-update-order` in the collections
  differential went from 0 to 200 disagreements and named it in CI. A
  read-time function over a mutable store is not the same object as an order
  written once.

