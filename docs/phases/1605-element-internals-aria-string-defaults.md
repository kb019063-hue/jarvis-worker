# Phase 1605: ElementInternals attachment and ARIA string defaults

Agent: Bramble. Pull request #1605. Roadmap row 34, continuing the Phase 1421
accessibility-reflection task.

## Bounded scope

Provide `HTMLElement.attachInternals()`, a nonconstructible branded
`ElementInternals` interface, and its `role` plus 43 nullable raw-string
ARIAMixin defaults. Attachment is restricted to eligible autonomous custom
elements, once per element, including during upgrade construction. Definition
metadata `disabledFeatures` must be converted/captured at define time so
`internals` blocks attachment. Invalid receivers and conversion errors must
fail without consuming an attachment or partially installing a definition.

These defaults are not host content attributes. They remain independently
readable while author content overrides exist, and default writes create no
mutation record or attributeChangedCallback. This is storage/reflection
foundation, not a computed accessible role/name/tree.

Forms, validity, labels, CustomStateSet, ElementInternals shadowRoot and
Element-valued/array-valued ARIA defaults remain open; no placeholder methods
are installed. `ariaOwnsElements`, notification/platform integration and
screen-reader behavior also remain open. The disabled `shadow` feature's
enforcement is a separate custom-element/shadow-tree concern, not claimed by
this attachment/string phase.

## Independent contract

`tests/computed/1605-internals.{html,js}` was authored before implementation
using the independent 44-member Phase 1421 list. Chromium 158.0.0 supplies
536 snapshots: constructor/attachment descriptor and brands, every member's
nullable string conversion and host-attribute independence, invalid token
round trips, conversion throws and GC, instance isolation, absence of
mutation/reaction side effects, `new`/createElement/upgrade constructors,
unupgraded/undefined/built-in rejection, disabledFeatures conversion/capture,
retry after failed define, cloning, adoption and retained internals lifetime.

Sources: WHATWG HTML attachInternals, ElementInternals and accessibility
semantics/defaults; WAI-ARIA ARIAMixin nullable string IDL. Source revisions
and completed measurements will be recorded with the results.

## Implementation and verification

In progress. Independent browser reference is complete. Baseline negative
control, implementation, focused native/GC checks, browser trial, plain
regressions, own sanitizer, exclusive fuzz and cost measurements are pending.

## Still open

All omitted ElementInternals members above, semantic accessibility and
platform integration remain in the Phase 1421 task. Nothing here claims that
assistive technology can inspect the defaults, or that host `element.role`
becomes a computed role.
