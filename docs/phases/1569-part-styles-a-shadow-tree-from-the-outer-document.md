# `::part()` styles a shadow tree's parts from the outer document

**Phase 1569** makes a rule of the document written `host::part(name)` style the element of the
host's shadow tree whose `part` attribute names `name` (CSS Shadow Parts §3), in the cascade that
`getComputedStyle` reads and in the one that paints. Until this phase the selector parsed and
matched nothing: a `::part()` is a pseudo-element, the matchers had no rule for one, so the rule
did nothing. Finding 1569 says why.

This phase is ROADMAP.md rows 14 and 30, which both name `::part` as still open. Event
retargeting, the other thing row 30 names, already matches Chromium 158 on every probe
(a listener outside a shadow tree sees the host as the target, one inside sees the node).

What changed:

- `include/litebird/dom/Selector.hpp`, `src/dom/Selector.cpp`: `::part(name)` is read as a
  pseudo-element whose argument is one identifier (`PseudoPart::part_name`), and
  `SelectorList::matching_specificity_for_part` answers, for a shadow host and a list of part
  names, the most specific selector whose subject is `::part(name)` and whose other parts the
  host matches. The pseudo-element is left out of the match and counted as a type.
- `src/css/StyleResolver.cpp` (the layout and paint cascade): for an element of a shadow tree with
  a `part` attribute, the rules of the host's own tree (its shadow root's sheets, or the
  document's when the host is in the document) that name one of its parts are matched against the
  host. `MatchedRule::from_outer_tree` carries the tree context, and the comparator ranks it:
  an outer `::part()` beats the shadow's own rules for a normal declaration whatever their
  specificity, and loses to them for `!important`.
- `src/js/DomStyleBindings.cpp` (the cascade `getComputedStyle` reads): the same collection, in an
  `outer_parts_mode` of the rule walk that considers only `::part()` selectors, and the same
  comparator rule through `Matched::from_outer_tree`.
- `src/css/StyleResolver.cpp`, `part_name_of`: a pseudo-class written after `::part()` (for
  example `:hover`, a state of the part element) makes the rule no part rule. The DOM parser
  already refuses that selector, so the two cascades agree; before this, the layout cascade would
  have asked the host's `:hover`.

## Verification

- Chromium 158.0.0 and the engine agree on the colours of every element of the phase's pages
  (`.scratch-next/shadow/`, not committed): the basic form (`#host::part(p)`), a part with two
  names (`part="p q"`), a part of a host in the document, the outer normal rule beating a shadow rule of higher specificity and a
  class selector, the shadow's `!important` beating the outer normal one, an outer `!important`
  beating an outer normal one of the same specificity and source order, a rule whose part the host
  does not have, a descendant combinator the host must satisfy (`#wrap #host::part(p)`), and a
  one-colon `:part(p)`, which is not a pseudo-element and matches nothing.
- The painted rectangles of the same pages agree with the backgrounds Chromium computes (the
  layout cascade is the one a paint reads); the blocks have a fixed size, so the check does not
  depend on the font.
- The suite `tests/suites/1569-part-styles-a-shadow-tree-from-the-outer-document.cpp` holds the
  colours, the painted rectangles and the negative cases to those answers.
- `make test` is exit 0 with 1341 `PASSED` lines and no failure, the new suite among them.
- `make reference-diff`: 36 pages agree with Chromium, 321 boxes graded, 0 disagree.
- `make render-conformance`: 95/95 and 41/41 pages match their reference pixels.
- `make reftests`: 502 pairs from 808 pages; 368 agree, 134 disagree, 0 ungraded (the ledger's
  numbers, unchanged by the comparator change).
- `tools/ci/check_docs.py`, `tools/ci/check_suites.py`, `make check-numbers`: each 0 failures.

## Still open

- `exportparts`, which hands a part of a nested shadow tree to the tree above it under another
  name.
- A pseudo-class after `::part()`. Chromium applies `::part(p):hover` to the part element while it
  is hovered; this engine has no state for the part and makes such a rule no part rule. The rule is
  refused, not evaluated against the host.
- A `::part()` in a shadow tree's own sheet that reaches a host nested inside it: not checked here.
