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
an initial 114 questions prepared before implementation, expanded to 120
with GC/snapshot and authored-call-throw probes. The baseline at `0998aa3a`
differs on 113. It covers absent versus present-empty attributes, ASCII-only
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

The native Element stores an optional vector of weak references in Rare
storage. Null-namespace native attribute changes/removals clear it; other
attributes do not. Content ID lookup splits on ASCII whitespace, resolves only
requested IDs in a single ordinary-tree walk (first matching element), then
emits the token order including repetitions. Explicit assignments collapse
duplicates and filter scope on every read without deleting hidden references.

The binding converts the entire input before mutation. Native values read
while script can run are rooted through the collector, including the current
iterator/next/result and entries converted so far. The private slot on the
source wrapper stores the cached frozen array; it is GC-traced, not an exposed
own property or native strong pointer. The cache compares the resolved native
element sequence, not attribute text or tree-version counters. Historical
snapshots are never mutated. Missing and present-empty relationships stay
distinct. The existing single-reference scope walk is shared without changing
its semantics and remains covered by suite 1511.

Validation is in progress: native suite, regressions, sanitizer, exclusive fuzz
and added-work timings are not yet claimed complete.

## Still open

Other `aria*Elements` arrays and their own IDL attribute names, ElementInternals,
computed roles/names/descriptions, tree exclusion, accessibility-tree/platform
integration, ariaNotify, focus-navigation accessibility and screen-reader smoke
tests remain in the Phase 1421 task. Literal list-append semantics for explicit
duplicates differ from Chromium as described above; no claim of computed
accessibility is made.
