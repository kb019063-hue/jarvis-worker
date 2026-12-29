# Phase 1641: computed role per HTML-AAM

Agent: Oriole. Pull request #1641. Roadmap Tier 3 #34 (accessibility),
continuing the row-32 accessibility-tree task at step 2: the role of an
element.

## Bounded scope

`element.computedRole()` returns the element's `role` content attribute when it
is non-empty, otherwise the HTML-AAM 1.0 default role for the element
(`<nav>` → navigation, `<main>` → main, `<button>` → button,
`<h1>`–`<h6>` → heading, `<a href>` → link, `<input type=checkbox>` →
checkbox, …); the empty string when there is no role. It is a pure function
over the DOM and the element's tag name/type.

Content-attribute reflection (`ariaLabel`, `ariaChecked`, `role` as a
reflecting property) landed in an earlier phase and is not repeated here.
Token validation, abstract roles, the accessible name/description (accname
1.2), states, relations and the accessibility tree itself remain open for
later phases.

## Independent contract

`tests/suites/1641-computed-role.cpp` checks a handful of elements against
independent Chromium 158 answers: defaults by tag, the `role` attribute taking
precedence, `href`-gated links, `alt`-gated images and input-type refinement.
