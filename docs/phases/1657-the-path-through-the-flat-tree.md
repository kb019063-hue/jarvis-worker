# Phase 1657 — the path through the flat tree

`ROADMAP.md`'s wave 5, row 30 ("Shadow DOM complete") said the distribution was
wired and the event side was not: "`::part`, event retargeting and shadow-tree
edge cases remain open". Two readings were measured on 10 December 2026 before
anything was changed, and both are still today's answers to a page:

1. a light node assigned to a `<slot>` was dispatched along its *parent* links,
   so its `<slot>` and every node of the shadow tree it is distributed into
   never heard the event, and `composedPath()` read `light>host>BODY>HTML>`
   where Chromium reads `light>s1>inner>#document-fragment>host>BODY>HTML>`;
2. `document.activeElement` answered the focused element itself where it is in
   a shadow tree, and a shadow root's `activeElement` answered `null` where the
   focus is in a tree inside that root; Chromium answers the host the page may
   see (`document`) and the host inside that tree (`shadowRoot`).

A third fell out of the first while measuring: a `relatedTarget` that
retargeting turns into the target ends the path.

## What the oracle said

Chromium 158.0.0, 10 December 2026, through `tools/watch/chrome.sh`, over the
page and script the phase wrote (`#host` with `<b id=light>`, a `<span
slot=x>` and an `<i slot=y>`; a shadow tree `<div id=inner><slot id=s1><slot
name=x id=sx><div id=focusme>`). "The engine" is `main`'s answer before the
change.

| asked | Chromium 158 | the engine |
| :--- | :--- | :--- |
| `composedPath()` of `light`, composed | `light>s1>inner>#document-fragment>host>BODY>HTML>#document>` | `light>host>BODY>HTML>#document>` |
| the same, not composed | the same line | the same line (`light>host>…`: its tree is the document's) |
| who hears it (`doc`, `host`, `sr`, `inner`, `slot`) | all five, `target=light` | `doc`, `host` only |
| `not composed` felt at the shadow root | `inner>#document-fragment`, host silent | the same |
| `#named` (`slot=x`) | `named>sx>inner>#document-fragment>host>…` | `named>host>…` |
| `#stray` (`slot=y`, no such slot) | `stray>host>…`, only `doc` and `host` hear it | the same |
| a slot that is itself slotted | `deep>ns>nwrap>#document-fragment>nested>osa>owrap>#document-fragment>outer>…` | the same, once the slot step is in |
| `light` inside a **closed** tree | `clight>chost>BODY>HTML>#document>Window` | the same (finding 946 hides the closed nodes) |
| `document.activeElement` after `focusme.focus()` | `host` | `focusme` |
| `sr.activeElement` when the focus is in a tree inside `sr` | `inner` | `null` |
| `document.activeElement` after a light child `focus()` | `light` | `light` |
| `mouseover` on `leaf`, `relatedTarget=inner` | `leaf`, `inner`, `sr` hear it; **`host` and `doc` do not** | all five, `rel=inner` |
| `mouseover` on `host`, `relatedTarget=inner` | nobody hears it | `host`, `doc` |
| `mouseover` on `host`, `relatedTarget=light` | `host`, `doc` | the same |
| the same element twice, no tree between | `A`, `doc`, path `A>BODY>HTML>#document>` | the same |

The `composedPath()` a listener inside the shadow tree saw, on the first row,
was already truncated — `leaf>inner>#document-fragment`, no host — so the
relatedTarget rule is a rule of the path, not of a listener.

## What changed

- `include/litebird/dom/ShadowRoot.hpp`, `src/dom/ShadowRoot.cpp` — three
  helpers beside the distribution ones:
  `assigned_slot_of(node)` (the first slot of the node's name in the shadow tree
  its parent hosts, the default slot for a node that names none, nothing when no
  slot takes it — DOM §4.2.2's "find a slot", closed trees included, since only
  the *reading* of `Element.assignedSlot` is hidden),
  `retargeted_into(node, root)` (the node, or the host of the outermost shadow
  tree between it and `root`, or null when it is in no tree of `root` — §2.7's
  retargeting) and `tree_of(node)`.
- `src/js/DomEventBindings.cpp`, `dispatch` — the walk from the target steps to
  the assigned slot instead of the parent, so the slot, the shadow tree's own
  ancestors and `#document-fragment` are on the path before the host; the
  composed gate now stops at the edge of **the tree the target is in** rather
  than at every shadow root (§2.7's "get the parent": a light node's tree is the
  document's, so its non-composed event walks out through the tree it is
  distributed into); the target is retargeted to the host only when it *was* in
  the tree being left; and a step whose retargeted `relatedTarget` equals the
  retargeted target ends the path there.
- `src/js/DomDocumentBindings.cpp` — `document.activeElement` retargets the
  focused node into the document's tree.
- `src/js/DomElementBindings.cpp` — `ShadowRoot.activeElement` retargets it into
  that root's tree (`null` when it is not in it), and `Element.assignedSlot` is
  the new helper behind its open-tree check.

## What is measured, and by what

`tests/suites/1657-a-slotted-node-is-dispatched-through-its-slot.cpp`: one
assert holding 27 lines, every one of them Chromium 158.0.0's own output for the
page and script above — the five paths, who hears the slotted node, the
non-composed stop, the named and unmatched slots, the nested-slot walk, the
closed tree's `composedPath()`, three `activeElement` readings, and the eight
`relatedTarget` cases including the flat control.

Before the phase the suite fails on its first line (`light>host>…`); after it,
`make suite SUITE=tests/suites/1657-a-slotted-node-is-dispatched-through-its-slot.cpp`
passes, and the whole of `make test` passes.

## Still open

- `::part()` is #1652's, and the closed tree's `composedPath()` is finding 946's;
  neither is touched here.
- Two shapes were not measured: the `eventPhase` a host reports when the path it
  is on was retargeted (the engine still marks the host a target, as it did
  before this phase), and a `relatedTarget` of a `FocusEvent` across a tree
  boundary (the rule above is one code path for every event, measured with a
  `MouseEvent` only).
- The rule Chromium follows is written here as it was measured, not as it is
  implemented there: the path stops where the retargeted relatedTarget meets the
  retargeted target, and a pair that retargeting does not touch still bubbles.
  Two trees between the two ends were not walked.
