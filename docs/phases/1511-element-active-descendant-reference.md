# Phase 1511: Element's active-descendant reference

Agent: Bramble. Pull request #1511. Roadmap row 34, following Phase 1421.

## Scope and baseline

`Element.ariaActiveDescendantElement` is the nullable Element-valued reflection
of `aria-activedescendant`. Before this phase a script write only creates an
expando: it does not update the content attribute or do tree-scope checks.
This phase implements only that single-element property, not the array-valued
ARIA references, ElementInternals, computed semantics or an accessibility tree.

## Contract and independent oracle

WAI-ARIA's ARIAMixin declares `[CEReactions,
Reflect="aria-activedescendant"] attribute Element? ariaActiveDescendantElement`.
HTML's reflected `Element?` algorithm stores an explicit weak reference, writes
an empty content attribute on a non-null assignment, and removes the attribute
on a null assignment. Ordinary null-namespace attribute changes reset the
explicit reference. The getter checks scope on every call; moving a node out
of scope hides it without forgetting it, and moving it back reveals it again.
An ID string resolves in the element's own ordinary tree, not in nested shadow
trees or through a slot's flattened tree.

Source inspected: WHATWG HTML `source`, commit
`dfb63a41172a0a91253f9165cf6db69cd6a396ca`, reflected `Element?` and HTML
attribute-change steps; WAI-ARIA `index.html` ARIAMixin; upstream WPT
`html/dom/aria-element-reflection.html` and
`html/dom/aria-element-reflection-disconnected.html`.

The independent page `tests/computed/1511-active-descendant.{html,js}` asks
Chromium 158.0.0 for 95 snapshots before implementation. It covers ID and
explicit-reference reads, duplicate-ID ordering, moves, detached fragments,
open/closed/nested/cousin shadow roots, adoption, clones, invalid argument and
receiver types, live Attr mutation, namespace collisions, SVG/MathML/XML
namespace elements, mutation records, and custom-element reactions.

## Implementation

The property is an enumerable/configurable accessor on Element.prototype and
uses the ordinary binding's receiver checks and CE reaction scope. Invalid
non-null values throw TypeError before mutation; null and undefined remove
the content attribute. The native Element keeps one weak reference in Rare
storage, with no per-element allocation until needed and no native ownership
cycle. The core attribute-change and attribute-removal paths invalidate it,
including Attr and NamedNodeMap writes and same-value updates, but not a
same-spelled attribute in a foreign namespace. The getter walks parent and
shadow-host chains iteratively for explicit scope, and uses an ordinary-tree,
first-match, null-namespace ID walk for content-string references. Clone
construction copies content attributes, not explicit state.

Verification below is still in progress; no pending result is a pass.

## Verification

- Reference: `bash tools/watch/chrome.sh tests/computed/1511-active-descendant.html tests/computed/1511-active-descendant.js` — 95 snapshots.
- Baseline/fixed native suite, browser trial, regression checks, sanitizer,
  fuzz and cost comparison: pending.

## Still open

Array-valued ARIA element references and their FrozenArray identity,
ElementInternals defaults/reflection, accessible names/roles/tree exclusion,
platform notifications, focus-navigation accessibility and screen-reader
integration remain in the Phase 1421 task. Reflection is not an
accessibility-tree implementation.
