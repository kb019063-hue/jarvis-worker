# Finding 1641: the engine had no computed role at all

Before Phase 1641 an element exposed only its reflected `role` content
attribute (and `ariaLabel`/`ariaChecked`/… from an earlier phase). There was
no way to ask "what role does this element present to assistive technology?",
so a screen reader could not distinguish a `<nav>` from a `<div>`.

`computed_role()` now answers that question: the `role` attribute when set,
else the HTML-AAM default role for the element, else the empty string. The
suite's 12 checks pass against independent Chromium 158 answers, and nothing
in the previously-green corpora (test262, WPT, dom-conformance, render
conformance) moved.

Scope note: this is content-attribute-driven default role computation, not
token validation, abstract-role resolution, accessible name/description, or
the accessibility tree. Those stay open.
