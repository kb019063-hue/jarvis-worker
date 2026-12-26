# Finding 1421 — ARIA properties were unrelated expandos

## What was wrong

`Element` had the attribute APIs but no ARIAMixin string accessors. A page
writing `el.ariaLabel = 'Close'` created an expando rather than the
`aria-label` content attribute. HTMLElement did have a `role` accessor, but
its non-nullable DOMString conversion turned null/undefined into literal
strings and the accessor did not exist on Element.prototype.

## What changes

[Phase 1421](../phases/1421-element-reflects-aria-strings.md) adds nullable
string reflection for `role` and 43 `aria*` members on Element.prototype.
Use null-namespace attribute lookup and mutation rather than qualified-name
lookup: even a foreign attribute spelled exactly `aria-label` must not supply
or intercept the reflection. Null/undefined remove; all other assignments
convert to strings without interpreting ARIA tokens. Existing mutation hooks
supply observer records, live Attr updates and custom-element reactions.

## Verification

The independent Chromium fixture and native suite ask 238 snapshot questions,
covering the full string-member surface on HTML/SVG/MathML/XML, descriptors,
conversion, namespaces and mutation hooks. Chromium and jsdom both agree
on every answer: **235 mended, LOST 0**, main 235 differences, fixed zero.
The native snapshot suite fails on the baseline and passes with the change.
All **1,238 plain suites + 114 cross-origin checks** pass. The phase records
commands and costs; broad HTML/JS/DOM/URL/XML/WPT checks and tree/XML
differentials pass, as do all five CSS/collection lanes with unchanged ledgers.
The own isolated ASan/UBSan suite also passes (exit 0, one compiler). Full
sanitizer/deep suites remain the landing lot’s CI. Exclusive `make -j1 fuzz`
also passes all seven lanes, zero findings and all four network controls caught.

## Still open

[Accessibility beyond string reflection](../tasks/1421-accessibility-beyond-aria-strings.md):
element references and their arrays, ElementInternals defaults, computed
semantic roles/names, a platform accessibility tree and notifications, and
screen-reader smoke tests. This phase does not claim assistive-technology
interoperability merely because these properties now reflect attributes.
