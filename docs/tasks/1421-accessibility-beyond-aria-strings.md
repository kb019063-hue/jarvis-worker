# Accessibility beyond Element's ARIA string reflection

[Phase 1421](../phases/1421-element-reflects-aria-strings.md) implements
`Element.role` and the 43 string-valued ARIAMixin members as nullable
reflections of their null-namespace content attributes. This is the
script-facing part of [ROADMAP row 34](../../ROADMAP.md), not an accessibility
tree or a claim that assistive technology can read the page.

## Still open

- `ariaOwnsElements`: WAI-ARIA IDL lists this array-valued relationship, but
  Chromium 158 still exposes no accessor. The other five browser-supported
  arrays (`ariaDescribedByElements`, `ariaDetailsElements`,
  `ariaErrorMessageElements`, `ariaFlowToElements`, `ariaLabelledByElements`)
  are implemented in [Phase 1577](../phases/1577-five-more-aria-reference-arrays.md):
  independent weak explicit lists and frozen-array caches, ordered IDREFS and
  per-attribute native invalidation, measured by 797 Chromium snapshots across
  all six supported arrays and state/cache isolation (601 mended, 0 lost).
  `ariaControlsElements` is implemented in
  [Phase 1533](../phases/1533-element-controls-reference-array.md): ordered
  IDREFS, explicit weak references, tree-scope filtering and cached frozen
  snapshots, measured by 130 Chromium snapshots (118 mended, 0 lost),
  including style/ARIA mutation-hook integration after merging main. The
  phase records the browser's explicit-duplicate and conversion semantics
  rather than claiming literal specification coverage for those details. The single-element
  `ariaActiveDescendantElement` is implemented in
  [Phase 1511](../phases/1511-element-active-descendant-reference.md): ID lookup,
  explicit weak references, current tree-scope checks and null-namespace
  mutation invalidation, measured by 95 Chromium snapshots (0 lost).
- Remaining `ElementInternals` members: array-valued ARIA defaults,
  form association/values/validity/labels and custom states. The single-element
  `ariaActiveDescendantElement` stored default is being added in
  [Phase 1804](../phases/1804-internals-active-descendant-default.md): a branded,
  nullable Element setter and weak relationship independent of host attributes.
  Its measured Chromium getter is unfiltered across tree/document moves;
  convergence with HTML's shared scope algorithm and open proposal 8932 is
  unresolved, not claimed as completed normative reference reflection.
  [Phase 1638](../phases/1638-element-internals-shadow-root.md) adds read-only
  shadow-root access with creation-time availability gating, including eligible
  closed roots without changing the host's public getter. It landed after full
  landing-lot CI passed all 22 jobs, including both sanitizer-unit halves;
  historical runtime/headroom causal tasks remain open. Declarative shadow
  parsing remains open.
  [Phase 1605](../phases/1605-element-internals-aria-string-defaults.md) adds
  eligible autonomous custom-element attachment and the 44 nullable raw-string
  defaults (`role` plus string ARIAMixin members), independent of host content
  attributes, verified by 545 Chromium snapshots (540 mended, 0 lost),
  attachment gates and native GC retention/cycle-release checks. This is
  default storage, not computed accessibility or form-associated support.
- Computed semantic roles, accessible-name/description computation, tree
  exclusion and platform accessibility-tree construction. A native button's
  reflected `role` remains null without a content attribute; it is not a
  computed-role API.
- Platform notification delivery (`ariaNotify`) and screen-reader smoke tests.
- General focus-navigation and editing accessibility beyond the existing
  DOM focus support.

The independent `tests/computed/1421-aria-reflection.{html,js}` page measures
string reflection only: raw tokens are preserved, not validated or converted
into semantic states. It includes HTML, SVG, MathML and XML, namespace
collisions, custom-element reactions and mutation records. Invalid ARIA tokens
must remain round-trippable even when a future accessibility tree ignores them.

## Files for later work

`src/js/DomElementBindings.cpp`, `src/js/DomHtmlBindings.cpp`,
`include/litebird/dom/Element.hpp`, and a future platform accessibility layer.
