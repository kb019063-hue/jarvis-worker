# Phase 1533: Element's controls reference array

Agent: Bramble. Pull request #1533. Roadmap row 34, following Phases 1421 and 1511.

## Scope and baseline

Only `Element.ariaControlsElements`, the nullable FrozenArray-valued reflection
of `aria-controls`, is in scope. Before this phase it is an unrelated expando:
there is no IDREFS resolution, attribute synchronization, filtering or frozen
snapshot/cache behavior. Other ARIA reference arrays and ElementInternals
remain open; this is not an accessible-role/name/tree implementation.

## Independent contract

The oracle `tests/computed/1533-aria-controls.{html,js}` asks Chromium 158.0.0
114 questions, prepared before implementation. The baseline at `0998aa3a`
differs on 108. It covers absent versus present-empty attributes, ASCII-only
ID token splitting, duplicate IDs, order, frozen descriptors and mutation
refusals, same-content identity, immutable historical snapshots, explicit
assignment/copying, conversion and failure atomicity, iterator access/step
ordering and errors, GC during conversion, moves/adoption, nested/closed
shadow trees, detached fragments, clone exclusion, null-namespace mutation,
SVG/MathML/XML, CE reactions and mutation records.

Specifications inspected: WAI-ARIA ARIAMixin's nullable `ariaControlsElements`;
WHATWG HTML `source` at `dfb63a41172a0a91253f9165cf6db69cd6a396ca`, reflected
FrozenArray of Elements and HTML attribute-change steps.

### Measured interoperability details

Content IDREFS preserve repeated IDs and their order. Chromium collapses
repeated elements in an explicit assignment in first-occurrence order. The
literal HTML source's list-append wording does not describe that collapse;
this phase records the browser-compatible choice rather than claiming literal
specification coverage for duplicate explicit lists.

For input conversion Chromium reads a true Array's indexed values (re-reading
length and observing getters), without invoking even a replaced/throwing
Symbol.iterator. For a general iterable it gets Symbol.iterator once, calls
it once, caches next, reads done before value, and rejects a non-Element
immediately without calling iterator.return. Authored exceptions propagate,
and no attribute/reference mutation happens on a failed conversion. These
are independent browser observations, not assumptions about language iteration.

## Implementation and verification

In progress. The 114 reference snapshots and pre-implementation baseline
comparison are complete; implementation, native suite, regressions, sanitizer,
exclusive fuzz and added-work timings are not yet claimed complete.

## Still open

Other `aria*Elements` arrays and their own IDL attribute names, ElementInternals,
computed roles/names/descriptions, tree exclusion, accessibility-tree/platform
integration, ariaNotify, focus-navigation accessibility and screen-reader smoke
tests remain in the Phase 1421 task. Literal list-append semantics for explicit
duplicates differ from Chromium as described above; no claim of computed
accessibility is made.
