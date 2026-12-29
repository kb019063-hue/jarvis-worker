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
an initial 536 snapshots, expanded to 545 with definition-conversion and
receiver probes: constructor/attachment descriptor and brands, every member's
nullable string conversion and host-attribute independence, invalid token
round trips, conversion throws and GC, instance isolation, absence of
mutation/reaction side effects, `new`/createElement/upgrade constructors,
unupgraded/undefined/built-in rejection, disabledFeatures conversion/capture,
retry after failed define, cloning, adoption and retained internals lifetime.

Sources: [WHATWG HTML](https://github.com/whatwg/html/blob/dfb63a41172a0a91253f9165cf6db69cd6a396ca/source)
attachInternals, ElementInternals and accessibility semantics/defaults;
[WAI-ARIA ARIAMixin](https://github.com/w3c/aria/blob/7c5538393f1653df2170e16c5912f1e4ba4bc71b/index.html)
nullable string IDL. The baseline `01bc640a9` differs on 540 of the expanded
545 browser answers. The original 536-answer native negative control failed
its assertion before implementation (signal 6, make exit 2).

## Implementation and verification

The binding stores a branded exotic with a raw-string defaults map and a
GC-traced target wrapper. A private slot on that wrapper keeps the attached
internals object: a traceable collector graph, not native shared ownership or
a process-wide root. Host content attributes, mutation hooks and CE callbacks
are untouched by default setters. ToString completes before a default changes;
receiver/argument roots span conversion callbacks and GC.

Custom-element definitions capture the `internals` disabled-feature bit after
streaming sequence conversion. A failed getter/entry conversion leaves no
definition installed and the existing defining guard unwinds. The attachment
gate reads the existing definition/state and taken construction-stack entry,
which recognizes the upgrade's precustomized window without admitting a
permanently failed or unupgraded element. No custom-element state transition
is changed. The element's wrapper slot records the single attachment.

Verification is in progress: expanded focused suite/lifetime checks, browser
trial, plain regressions, own sanitizer, exclusive fuzz and costs are pending.

## Still open

All omitted ElementInternals members above, semantic accessibility and
platform integration remain in the Phase 1421 task. Nothing here claims that
assistive technology can inspect the defaults, or that host `element.role`
becomes a computed role.
