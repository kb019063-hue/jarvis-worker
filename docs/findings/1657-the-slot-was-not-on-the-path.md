# Finding 1657 — the slot was not on the path

## What was asked

`ROADMAP.md`'s wave 5, row 30 lists Shadow DOM's open end as "`::part`, event
retargeting and shadow-tree edge cases". Retargeting itself has been in
`src/js/DomEventBindings.cpp` since the tree walk was written: the path is built
from the target upward and `seen_target` becomes the host when the walk leaves a
shadow root, so `target` reads as the host outside and as the node inside, and
`composedPath()` is not retargeted for an open tree. What no phase had asked is
whether the walk *finds* the nodes the event should pass through on the way out.

## What the oracle said

Chromium 158.0.0, 10 December 2026, `tools/watch/chrome.sh`:

    light (assigned to <slot id=s1>) composed:
      Chromium  light>s1>inner>#document-fragment>host>BODY>HTML>#document>
      engine    light>host>BODY>HTML>#document>
    who hears it: Chromium doc, host, sr, inner, slot   engine doc, host
    document.activeElement, focus in a shadow tree:
      Chromium  host        engine  the focused element
    sr.activeElement, focus in a tree inside sr:
      Chromium  inner       engine  null
    relatedTarget=inner from leaf:
      Chromium  leaf, inner, sr                     engine  leaf, inner, sr, host, doc

## What the oracle found

Three rules, each of them the DOM standard's and none of them implemented:

- **"get the parent" is the flat tree's** (§2.7): a node with an assigned slot
  has that slot as its parent for the event's path, so a slotted node's event
  passes through the slot and the shadow tree it is distributed into. Both the
  slot and the shadow tree's ancestors are on the path with the *light* node as
  the target — nothing is retargeted, because the target is in the document's
  tree.
- **the composed gate is the target's tree, not every tree** (§2.7 again): the
  walk stops at a shadow root only when that root is the root of the tree the
  dispatch started in. That is why a slotted light node's *non-composed* event
  still leaves the shadow tree it is distributed into: the tree it is in is the
  document's.
- **`activeElement` is retargeted** (§2.7): a page that focused a node in a
  shadow tree is shown the host, and a tree that holds such a node is shown the
  host of the inner tree. The engine answered `document.focused_element()`
  itself and walked `parent()` links for the shadow root, which a node in a tree
  below that root has none of — hence `null`.

## Why it happened

Distribution was a *rendering* notion: `ShadowRoot::assigned_nodes` exists for
the paint and `Element.assignedSlot` for the getter, and the dispatch walk in
`src/js/DomEventBindings.cpp` went up `Node::parent()` links, where a light
node's parent is its host. Nothing on the event side ever asked who distributed
a node, so a page that put a `<slot>` between the two ends of an event heard
nothing of it. `activeElement` had the same shape of answer: it named the node
that has the focus rather than the node the caller may see.

## What it cost

`assigned_slot_of`, `retargeted_into` and `tree_of` on `ShadowRoot`, and the
walk in `dispatch` reading the first of them instead of `parent()`. The
distribution rule lives in one place now for the getter, the renderer's
`assignedNodes` and the event's parent, and the closed-tree case needed no extra
code: the path is the same, and finding 946's filter hides the closed nodes from
`composedPath()` as it did before (measured: `clight>chost>BODY>HTML>#document>`
in both).

The relatedTarget rule came as a surprise and is the one part of the phase that
was found by measuring rather than by reading: Chromium *ends the path* where
the retargeted relatedTarget meets the retargeted target (`leaf`, `inner`, `sr`
hear the event, `host` and `doc` do not; a dispatch on the host with a related
target inside its own tree is heard by nobody; the same element twice in one
tree still bubbles to `doc`). The engine dispatched it everywhere with the
relatedTarget as it was written.
