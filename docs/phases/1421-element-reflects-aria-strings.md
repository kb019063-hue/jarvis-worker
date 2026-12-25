# Phase 1421 — Element reflects role and ARIA strings

## What was wrong

[ROADMAP row 34](../../ROADMAP.md) lists ARIA reflection as an accessibility
gap. On base `9176dc21145d4bf6c49979c5d7cd5cb17c2eb330`, Element has no
string-valued `aria*` accessors. Reading those IDL names yields undefined;
writing creates an unrelated expando. `role` exists only on HTMLElement and
uses non-nullable DOMString rules: missing reads empty, and null/undefined
become literal strings instead of removing the attribute.
A page that assigns `button.ariaLabel = 'Close'` therefore leaves no
`aria-label` for DOM consumers to read.

## What changes

`src/js/DomElementBindings.cpp` registers the 44 nullable DOMString members
of ARIAMixin: `role` and the 43 string-valued `aria*` properties. This uses
[WAI-ARIA's IDL and correspondence table](https://github.com/w3c/aria/blob/7c5538393f1653df2170e16c5912f1e4ba4bc71b/index.html),
and removes HTMLElement’s old shadowing `role` accessor in
`src/js/DomHtmlBindings.cpp`. This is not a camel-case-to-hyphen heuristic: e.g. `ariaAutoComplete` corresponds to
`aria-autocomplete`, not `aria-auto-complete`.

- Missing content attributes read as null, empty values as the empty string.
- Non-nullish writes use DOMString conversion, preserve raw whitespace/case
  and even invalid ARIA tokens, and write the content attribute. These are
  strings, including the boolean- and number-looking ARIA states.
- Both null and undefined remove the attribute. A failed conversion leaves
  the previous attribute intact and preserves the thrown value.
- Reflection explicitly addresses the null namespace, including on SVG,
  MathML and XML Elements. A namespaced attribute with the same qualified
  name is neither read nor changed.
- Existing attribute mutation hooks handle observers, live Attr objects and
  custom-element reactions. No second storage or attribute notification path.
- The accessors live on Element.prototype, with normal receiver checks and
  property descriptors, not as own properties on individual elements.

This is not accessible-name computation, token validation, an accessibility
tree, or a computed-role API. A native button's reflected role is null without
a `role` content attribute even though its implicit semantic role is button.
The [follow-up](../tasks/1421-accessibility-beyond-aria-strings.md) keeps the
remaining accessibility work explicit.

## Verification

The independent page `tests/computed/1421-aria-reflection.{html,js}` asks
238 snapshot questions: all 44 members on HTML, SVG, MathML and XML; each
prototype descriptor and receiver check; namespace collisions; raw strings,
null/undefined, booleans, numbers and failed conversion; cloning, shadow DOM,
attribute-node identity; observer records and synchronous custom reactions.
Chromium 158 supplies the expected answers committed in
`tests/suites/1421-element-reflects-aria-strings.cpp`.

Replay:

```
make -j2 all
make suite SUITE=element_reflects_role_and_aria_strings
# WATCH_STATE/pm/litebird is the saved base executable.
TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh tests/computed/1421-aria-reflection
```

Validation results will be recorded on the tested implementation before the
ready handoff. No README suite count, expected ledger or floor changes.
